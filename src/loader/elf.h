// ELF64 loader for PlayStation executables.
//
// The PS5 uses standard ELF64 with Sony extensions, documented in public
// reverse-engineering references (psdevwiki SELF/SPRX, shadPS4's elf.h):
//   - e_type values ET_SCE_* (0xFE00-0xFE18) instead of plain ET_EXEC/ET_DYN
//   - program header types PT_SCE_* (0x60000000-0x6FFFFF01)
//   - EI_OSABI = FreeBSD (0x09)
// The parser is strict about bounds: every offset is validated against the
// file size before it is read.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::loader {

constexpr uint32_t kElfMagic = 0x464C457F;  // "\x7fELF" little-endian
constexpr uint8_t kElfClass64 = 2;
constexpr uint8_t kElfDataLittleEndian = 1;
constexpr uint8_t kElfOsAbiFreeBsd = 0x09;
constexpr uint16_t kMachineX86_64 = 62;

// Sony e_type values (psdevwiki, shadPS4 src/core/loader/elf.h).
constexpr uint16_t kEtSceExec = 0xFE00;     // executable, no ASLR
constexpr uint16_t kEtSceRelexec = 0xFE04;  // relocatable executable
constexpr uint16_t kEtSceStublib = 0xFE0C;  // SDK stub library
constexpr uint16_t kEtSceDynexec = 0xFE10;  // executable with ASLR (eboot)
constexpr uint16_t kEtSceDynamic = 0xFE18;  // shared library (SPRX)

// Sony program-header types.
constexpr uint32_t kPtSceRela = 0x60000000;
constexpr uint32_t kPtSceDynlibData = 0x61000000;
constexpr uint32_t kPtSceProcParam = 0x61000001;
constexpr uint32_t kPtSceModuleParam = 0x61000002;
constexpr uint32_t kPtSceRelro = 0x61000010;
constexpr uint32_t kPtSceComment = 0x6FFFFF00;
constexpr uint32_t kPtSceLibVersion = 0x6FFFFF01;

struct ElfHeader {
  uint8_t elf_class = 0;
  uint8_t data = 0;
  uint8_t osabi = 0;
  uint16_t type = 0;
  uint16_t machine = 0;
  uint32_t version = 0;
  uint64_t entry = 0;
  uint64_t phoff = 0;
  uint64_t shoff = 0;
  uint32_t flags = 0;
  uint16_t ehsize = 0;
  uint16_t phentsize = 0;
  uint16_t phnum = 0;
  uint16_t shentsize = 0;
  uint16_t shnum = 0;
  uint16_t shstrndx = 0;
};

struct ProgramHeader {
  uint32_t type = 0;
  uint32_t flags = 0;
  uint64_t offset = 0;
  uint64_t vaddr = 0;
  uint64_t paddr = 0;
  uint64_t filesz = 0;
  uint64_t memsz = 0;
  uint64_t align = 0;
};

struct SectionHeader {
  uint32_t name = 0;
  uint32_t type = 0;
  uint64_t flags = 0;
  uint64_t addr = 0;
  uint64_t offset = 0;
  uint64_t size = 0;
  uint32_t link = 0;
  uint32_t info = 0;
  uint64_t addralign = 0;
  uint64_t entsize = 0;
};

struct ElfFile {
  ElfHeader header;
  std::vector<ProgramHeader> programs;
  std::vector<SectionHeader> sections;
  std::vector<std::string> section_names;

  bool is_sce() const {
    return header.type == kEtSceExec || header.type == kEtSceRelexec ||
           header.type == kEtSceStublib || header.type == kEtSceDynexec ||
           header.type == kEtSceDynamic;
  }
  std::string type_name() const;
};

std::string elf_type_name(uint16_t type);
std::string program_type_name(uint32_t type);

// Parse an ELF64 file from memory. Returns false and fills `error` on any
// malformed input. Never throws on bad input.
bool parse_elf(const std::vector<uint8_t>& bytes, ElfFile& out, std::string& error);

// Read a whole file into memory.
bool load_file(const std::string& path, std::vector<uint8_t>& out, std::string& error);

// Human-readable dump (headers, segments, sections).
std::string dump_elf(const ElfFile& elf);

}  // namespace ps5emu::loader
