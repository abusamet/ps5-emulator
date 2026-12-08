// SELF (Signed Executable and Linkable Format) container parsing.
//
// PS5 executables ship as SELF files: a small header, a table of segment
// entries, then the ELF. Layout per public research (ps5-payload-dev
// elfldr `self_head_t`, psdevwiki SELF/SPRX):
//   magic u32: 0x1D3D154F (PS4) or 0xEEF51454 (PS5)
//   version/mode/endian/attrs u8, key_type u32, header_size u16,
//   meta_size u16, file_size u64, num_entries u16, flags u16  (0x20 total)
// Each segment entry (0x20 bytes): flags u64, offset u64,
// enc_size (encrypted/compressed size) u64, dec_size u64.
// Segment flags: ordered 0x1, encrypted 0x2, signed 0x4, deflated 0x8,
// block segment 0x800.
//
// This parser reads headers only. It never decrypts or decompresses
// anything: this project has no keys and no crypto.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::loader {

constexpr uint32_t kSelfPs4Magic = 0x1D3D154F;
constexpr uint32_t kSelfPs5Magic = 0xEEF51454;
constexpr size_t kSelfHeaderSize = 0x20;
constexpr size_t kSelfEntrySize = 0x20;

constexpr uint64_t kSelfFlagOrdered = 0x1;
constexpr uint64_t kSelfFlagEncrypted = 0x2;
constexpr uint64_t kSelfFlagSigned = 0x4;
constexpr uint64_t kSelfFlagDeflated = 0x8;
constexpr uint64_t kSelfFlagBlock = 0x800;

struct SelfHeader {
  uint32_t magic = 0;
  uint8_t version = 0;
  uint8_t mode = 0;
  uint8_t endian = 0;
  uint8_t attrs = 0;
  uint32_t key_type = 0;
  uint16_t header_size = 0;
  uint16_t meta_size = 0;
  uint64_t file_size = 0;
  uint16_t num_entries = 0;
  uint16_t flags = 0;
};

struct SelfEntry {
  uint64_t flags = 0;
  uint64_t offset = 0;
  uint64_t enc_size = 0;
  uint64_t dec_size = 0;
  bool is_ordered() const { return (flags & kSelfFlagOrdered) != 0; }
  bool is_encrypted() const { return (flags & kSelfFlagEncrypted) != 0; }
  bool is_signed() const { return (flags & kSelfFlagSigned) != 0; }
  bool is_compressed() const { return (flags & kSelfFlagDeflated) != 0; }
  bool is_block() const { return (flags & kSelfFlagBlock) != 0; }
};

struct SelfFile {
  SelfHeader header;
  std::vector<SelfEntry> entries;
  bool is_ps5() const { return header.magic == kSelfPs5Magic; }
  bool is_ps4() const { return header.magic == kSelfPs4Magic; }
  // Offset of the embedded ELF: end of the SELF header (header_size
  // covers the header plus the entry table).
  uint64_t embedded_elf_offset() const { return header.header_size; }
};

bool is_self(const std::vector<uint8_t>& bytes);
bool parse_self(const std::vector<uint8_t>& bytes, SelfFile& out, std::string& error);
std::string dump_self(const SelfFile& self);

}  // namespace ps5emu::loader
