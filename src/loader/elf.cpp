#include "loader/elf.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include "common/bytes.h"
#include "common/log.h"

namespace ps5emu::loader {
namespace {

bool in_range(uint64_t offset, uint64_t size, uint64_t total) {
  return offset <= total && size <= total - offset;
}

}  // namespace

std::string elf_type_name(uint16_t type) {
  switch (type) {
    case 0x00: return "ET_NONE";
    case 0x01: return "ET_REL";
    case 0x02: return "ET_EXEC";
    case 0x03: return "ET_DYN";
    case 0x04: return "ET_CORE";
    case kEtSceExec: return "ET_SCE_EXEC";
    case kEtSceRelexec: return "ET_SCE_RELEXEC";
    case kEtSceStublib: return "ET_SCE_STUBLIB";
    case kEtSceDynexec: return "ET_SCE_DYNEXEC";
    case kEtSceDynamic: return "ET_SCE_DYNAMIC";
    default: return "ET_UNKNOWN";
  }
}

std::string program_type_name(uint32_t type) {
  switch (type) {
    case 0x00: return "PT_NULL";
    case 0x01: return "PT_LOAD";
    case 0x02: return "PT_DYNAMIC";
    case 0x03: return "PT_INTERP";
    case 0x04: return "PT_NOTE";
    case 0x05: return "PT_SHLIB";
    case 0x06: return "PT_PHDR";
    case 0x07: return "PT_TLS";
    case kPtSceRela: return "PT_SCE_RELA";
    case kPtSceDynlibData: return "PT_SCE_DYNLIBDATA";
    case kPtSceProcParam: return "PT_SCE_PROCPARAM";
    case kPtSceModuleParam: return "PT_SCE_MODULE_PARAM";
    case kPtSceRelro: return "PT_SCE_RELRO";
    case kPtSceComment: return "PT_SCE_COMMENT";
    case kPtSceLibVersion: return "PT_SCE_LIBVERSION";
    case 0x6474E550: return "PT_GNU_EH_FRAME";
    case 0x6474E551: return "PT_GNU_STACK";
    case 0x6474E552: return "PT_GNU_RELRO";
    default: return "PT_UNKNOWN";
  }
}

std::string ElfFile::type_name() const { return elf_type_name(header.type); }

bool load_file(const std::string& path, std::vector<uint8_t>& out, std::string& error) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) {
    error = "cannot open file: " + path;
    return false;
  }
  std::streamsize size = in.tellg();
  if (size < 0) {
    error = "cannot stat file: " + path;
    return false;
  }
  out.resize(static_cast<size_t>(size));
  in.seekg(0, std::ios::beg);
  if (size > 0 && !in.read(reinterpret_cast<char*>(out.data()), size)) {
    error = "cannot read file: " + path;
    return false;
  }
  return true;
}

bool parse_elf(const std::vector<uint8_t>& bytes, ElfFile& out, std::string& error) {
  const uint64_t total = bytes.size();
  if (total < 64) {
    error = "file too small for an ELF64 header";
    return false;
  }
  const uint8_t* p = bytes.data();
  if (read_le32(p) != kElfMagic) {
    error = "bad ELF magic";
    return false;
  }
  out = ElfFile{};
  ElfHeader& h = out.header;
  h.elf_class = p[4];
  h.data = p[5];
  h.osabi = p[7];
  if (h.elf_class != kElfClass64) {
    error = "not a 64-bit ELF (EI_CLASS != 2)";
    return false;
  }
  if (h.data != kElfDataLittleEndian) {
    error = "not a little-endian ELF";
    return false;
  }
  h.type = read_le16(p + 16);
  h.machine = read_le16(p + 18);
  h.version = read_le32(p + 20);
  h.entry = read_le64(p + 24);
  h.phoff = read_le64(p + 32);
  h.shoff = read_le64(p + 40);
  h.flags = read_le32(p + 48);
  h.ehsize = read_le16(p + 52);
  h.phentsize = read_le16(p + 54);
  h.phnum = read_le16(p + 56);
  h.shentsize = read_le16(p + 58);
  h.shnum = read_le16(p + 60);
  h.shstrndx = read_le16(p + 62);

  if (h.machine != kMachineX86_64) {
    std::ostringstream ss;
    ss << "unsupported machine: 0x" << std::hex << h.machine << " (expected x86-64)";
    error = ss.str();
    return false;
  }
  if (h.phentsize != 0 && h.phentsize < 56) {
    error = "program header entry size too small";
    return false;
  }
  if (h.shentsize != 0 && h.shentsize < 64) {
    error = "section header entry size too small";
    return false;
  }

  // Program headers.
  if (h.phnum > 0) {
    uint64_t table_size = static_cast<uint64_t>(h.phnum) * h.phentsize;
    if (!in_range(h.phoff, table_size, total)) {
      error = "program header table out of bounds";
      return false;
    }
    out.programs.reserve(h.phnum);
    for (uint16_t i = 0; i < h.phnum; ++i) {
      const uint8_t* q = p + h.phoff + static_cast<uint64_t>(i) * h.phentsize;
      ProgramHeader ph;
      ph.type = read_le32(q);
      ph.flags = read_le32(q + 4);
      ph.offset = read_le64(q + 8);
      ph.vaddr = read_le64(q + 16);
      ph.paddr = read_le64(q + 24);
      ph.filesz = read_le64(q + 32);
      ph.memsz = read_le64(q + 40);
      ph.align = read_le64(q + 48);
      if (ph.type == 0x01 /* PT_LOAD */ && !in_range(ph.offset, ph.filesz, total)) {
        error = "PT_LOAD segment data out of bounds";
        return false;
      }
      out.programs.push_back(ph);
    }
  }

  // Section headers.
  if (h.shnum > 0) {
    uint64_t table_size = static_cast<uint64_t>(h.shnum) * h.shentsize;
    if (!in_range(h.shoff, table_size, total)) {
      error = "section header table out of bounds";
      return false;
    }
    out.sections.reserve(h.shnum);
    for (uint16_t i = 0; i < h.shnum; ++i) {
      const uint8_t* q = p + h.shoff + static_cast<uint64_t>(i) * h.shentsize;
      SectionHeader sh;
      sh.name = read_le32(q);
      sh.type = read_le32(q + 4);
      sh.flags = read_le64(q + 8);
      sh.addr = read_le64(q + 16);
      sh.offset = read_le64(q + 24);
      sh.size = read_le64(q + 32);
      sh.link = read_le32(q + 40);
      sh.info = read_le32(q + 44);
      sh.addralign = read_le64(q + 48);
      sh.entsize = read_le64(q + 56);
      out.sections.push_back(sh);
    }
    // Section names from the string table section.
    out.section_names.assign(h.shnum, "");
    if (h.shstrndx < h.shnum) {
      const SectionHeader& str = out.sections[h.shstrndx];
      if (str.type == 0x03 /* SHT_STRTAB */ && in_range(str.offset, str.size, total)) {
        const char* base = reinterpret_cast<const char*>(p + str.offset);
        for (uint16_t i = 0; i < h.shnum; ++i) {
          uint32_t off = out.sections[i].name;
          if (off < str.size) out.section_names[i] = std::string(base + off);
        }
      }
    }
  }
  return true;
}

std::string dump_elf(const ElfFile& elf) {
  std::ostringstream ss;
  const ElfHeader& h = elf.header;
  ss << "ELF64 " << elf.type_name() << " (0x" << std::hex << h.type << std::dec << ")\n";
  ss << "  machine: x86-64, osabi: " << static_cast<int>(h.osabi)
     << (h.osabi == kElfOsAbiFreeBsd ? " (FreeBSD/Orbis)" : "") << "\n";
  ss << "  entry: 0x" << std::hex << h.entry << std::dec << "\n";
  ss << "  program headers: " << elf.programs.size()
     << ", section headers: " << elf.sections.size() << "\n";
  for (size_t i = 0; i < elf.programs.size(); ++i) {
    const auto& ph = elf.programs[i];
    ss << "  PHDR[" << i << "] " << program_type_name(ph.type) << " flags="
       << (ph.flags & 4 ? "R" : "-") << (ph.flags & 2 ? "W" : "-")
       << (ph.flags & 1 ? "X" : "-") << " off=0x" << std::hex << ph.offset
       << " vaddr=0x" << ph.vaddr << " filesz=0x" << ph.filesz
       << " memsz=0x" << ph.memsz << std::dec << "\n";
  }
  for (size_t i = 0; i < elf.sections.size(); ++i) {
    const auto& sh = elf.sections[i];
    ss << "  SHDR[" << i << "] " << elf.section_names[i] << " type=" << sh.type
       << " addr=0x" << std::hex << sh.addr << " off=0x" << sh.offset
       << " size=0x" << sh.size << std::dec << "\n";
  }
  return ss.str();
}

}  // namespace ps5emu::loader
