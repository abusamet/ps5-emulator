#include "loader/self.h"

#include <sstream>

#include "common/bytes.h"

namespace ps5emu::loader {

bool is_self(const std::vector<uint8_t>& bytes) {
  if (bytes.size() < 4) return false;
  uint32_t magic = read_le32(bytes.data());
  return magic == kSelfPs4Magic || magic == kSelfPs5Magic;
}

bool parse_self(const std::vector<uint8_t>& bytes, SelfFile& out, std::string& error) {
  if (bytes.size() < kSelfHeaderSize) {
    error = "file too small for a SELF header";
    return false;
  }
  const uint8_t* p = bytes.data();
  out = SelfFile{};
  SelfHeader& h = out.header;
  h.magic = read_le32(p);
  if (h.magic != kSelfPs4Magic && h.magic != kSelfPs5Magic) {
    error = "bad SELF magic";
    return false;
  }
  h.version = p[4];
  h.mode = p[5];
  h.endian = p[6];
  h.attrs = p[7];
  h.key_type = read_le32(p + 8);
  h.header_size = read_le16(p + 12);
  h.meta_size = read_le16(p + 14);
  h.file_size = read_le64(p + 16);
  h.num_entries = read_le16(p + 24);
  h.flags = read_le16(p + 26);

  if (h.header_size < kSelfHeaderSize) {
    error = "SELF header_size too small";
    return false;
  }
  uint64_t table_end = static_cast<uint64_t>(h.header_size);
  if (table_end > bytes.size()) {
    error = "SELF header extends past end of file";
    return false;
  }
  // The entry table lives right after the 0x20-byte header.
  uint64_t need = kSelfHeaderSize + static_cast<uint64_t>(h.num_entries) * kSelfEntrySize;
  if (need > bytes.size()) {
    error = "SELF entry table extends past end of file";
    return false;
  }
  out.entries.reserve(h.num_entries);
  for (uint16_t i = 0; i < h.num_entries; ++i) {
    const uint8_t* q = p + kSelfHeaderSize + static_cast<uint64_t>(i) * kSelfEntrySize;
    SelfEntry e;
    e.flags = read_le64(q);
    e.offset = read_le64(q + 8);
    e.enc_size = read_le64(q + 16);
    e.dec_size = read_le64(q + 24);
    out.entries.push_back(e);
  }
  return true;
}

std::string dump_self(const SelfFile& self) {
  std::ostringstream ss;
  const SelfHeader& h = self.header;
  ss << "SELF (" << (self.is_ps5() ? "PS5" : "PS4") << " magic 0x" << std::hex << h.magic
     << std::dec << ")\n";
  ss << "  version: " << static_cast<int>(h.version)
     << ", mode: " << static_cast<int>(h.mode)
     << ", key_type: 0x" << std::hex << h.key_type << std::dec << "\n";
  ss << "  header_size: 0x" << std::hex << h.header_size
     << ", meta_size: 0x" << h.meta_size << ", file_size: 0x" << h.file_size << std::dec << "\n";
  ss << "  entries: " << self.entries.size() << "\n";
  for (size_t i = 0; i < self.entries.size(); ++i) {
    const auto& e = self.entries[i];
    ss << "  ENTRY[" << i << "] flags=0x" << std::hex << e.flags << std::dec
       << (e.is_encrypted() ? " ENCRYPTED" : "")
       << (e.is_signed() ? " SIGNED" : "")
       << (e.is_compressed() ? " COMPRESSED" : "")
       << (e.is_block() ? " BLOCK" : "")
       << " off=0x" << std::hex << e.offset << " enc=0x" << e.enc_size
       << " dec=0x" << e.dec_size << std::dec << "\n";
  }
  ss << "  embedded ELF at offset 0x" << std::hex << self.embedded_elf_offset() << std::dec
     << " (encrypted segments cannot be read without keys — not supported)\n";
  return ss.str();
}

}  // namespace ps5emu::loader
