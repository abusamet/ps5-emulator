// PKG package parsing.
//
// PS5 games are distributed as PKG files. The container header is
// documented publicly (psdevwiki "PKG files", 010 Editor template by
// SocraticBliss, ShadPKG HOWWORKS):
//   - magic 0x7F434E54 ("\x7F""CNT"), BIG-endian header (a PS3 holdover —
//     the rest of the console is little-endian)
//   - revision u16 @0x04, type u16 @0x06, file_count u32 @0x0C,
//     table_ents u32 @0x10, table_offset u32 @0x18,
//     body_offset u32 @0x24 (usually 0x200), body_size u32 @0x2C,
//     content_id (36-byte string) @0x40
//   - the file table is an array of 32-byte entries; entry ids include
//     DIGESTS 0x1, METAS 0x100, ENTRY_NAMES 0x200, SFO 0x1000,
//     ICON0_PNG 0x1200.
//   - file data lives in a PFS (PlayStation File System) image inside the
//     body. PFS parsing is future work; this module reads headers and the
//     entry table only.
//
// PKG files are encrypted/signed in practice. This parser reads metadata
// only and never decrypts anything.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::storage {

constexpr uint32_t kPkgMagic = 0x7F434E54;  // "\x7F""CNT" (big-endian read)
constexpr size_t kPkgHeaderMinSize = 0x80;
constexpr size_t kPkgEntrySize = 32;

// Well-known entry ids (psdevwiki / public PKG readers).
constexpr uint32_t kPkgEntryDigests = 0x00000001;
constexpr uint32_t kPkgEntryKeys = 0x00000010;
constexpr uint32_t kPkgEntryImageKey = 0x00000020;
constexpr uint32_t kPkgEntryMetas = 0x00000100;
constexpr uint32_t kPkgEntryNames = 0x00000200;
constexpr uint32_t kPkgEntryLicenseDat = 0x00000400;
constexpr uint32_t kPkgEntrySfo = 0x00001000;
constexpr uint32_t kPkgEntryIcon0 = 0x00001200;

struct PkgHeader {
  uint16_t revision = 0;
  uint16_t type = 0;
  uint32_t file_count = 0;
  uint32_t table_ents = 0;
  uint16_t sys_ents = 0;
  uint32_t table_offset = 0;
  uint32_t ent_data_size = 0;
  uint32_t body_offset = 0;
  uint32_t body_size = 0;
  std::string content_id;  // 36-byte string
};

struct PkgEntry {
  uint32_t id = 0;
  std::vector<uint8_t> raw;  // the full 32-byte record (layout: see docs)
};

struct PkgFile {
  PkgHeader header;
  std::vector<PkgEntry> entries;

  const PkgEntry* find_entry(uint32_t id) const;
};

bool is_pkg(const std::vector<uint8_t>& bytes);
bool parse_pkg(const std::vector<uint8_t>& bytes, PkgFile& out, std::string& error);
std::string dump_pkg(const PkgFile& pkg);
const char* pkg_entry_name(uint32_t id);

}  // namespace ps5emu::storage
