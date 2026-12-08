#include "storage/pkg.h"

#include <sstream>

#include "common/bytes.h"

namespace ps5emu::storage {

const char* pkg_entry_name(uint32_t id) {
  switch (id) {
    case kPkgEntryDigests: return "DIGESTS";
    case kPkgEntryKeys: return "ENTRY_KEYS";
    case kPkgEntryImageKey: return "IMAGE_KEY";
    case kPkgEntryMetas: return "METAS";
    case kPkgEntryNames: return "ENTRY_NAMES";
    case kPkgEntryLicenseDat: return "LICENSE_DAT";
    case kPkgEntrySfo: return "param.sfo";
    case kPkgEntryIcon0: return "icon0.png";
    default: return "UNKNOWN";
  }
}

bool is_pkg(const std::vector<uint8_t>& bytes) {
  if (bytes.size() < 4) return false;
  return read_be32(bytes.data()) == kPkgMagic;
}

bool parse_pkg(const std::vector<uint8_t>& bytes, PkgFile& out, std::string& error) {
  if (bytes.size() < kPkgHeaderMinSize) {
    error = "file too small for a PKG header";
    return false;
  }
  const uint8_t* p = bytes.data();
  if (read_be32(p) != kPkgMagic) {
    error = "bad PKG magic";
    return false;
  }
  out = PkgFile{};
  PkgHeader& h = out.header;
  h.revision = read_be16(p + 4);
  h.type = read_be16(p + 6);
  h.file_count = read_be32(p + 12);
  h.table_ents = read_be32(p + 16);
  h.sys_ents = read_be16(p + 20);
  h.table_offset = read_be32(p + 24);
  h.ent_data_size = read_be32(p + 28);
  h.body_offset = read_be32(p + 36);
  h.body_size = read_be32(p + 44);
  // content_id: 36 bytes at 0x40, NUL-terminated string.
  const char* cid = reinterpret_cast<const char*>(p + 64);
  size_t len = 0;
  while (len < 36 && cid[len] != '\0') ++len;
  h.content_id.assign(cid, len);

  if (h.table_ents > 4096) {
    error = "PKG entry count implausibly large";
    return false;
  }
  uint64_t table_end = static_cast<uint64_t>(h.table_offset) +
                       static_cast<uint64_t>(h.table_ents) * kPkgEntrySize;
  if (table_end > bytes.size()) {
    error = "PKG entry table extends past end of file";
    return false;
  }
  out.entries.reserve(h.table_ents);
  for (uint32_t i = 0; i < h.table_ents; ++i) {
    const uint8_t* q = p + h.table_offset + static_cast<uint64_t>(i) * kPkgEntrySize;
    PkgEntry e;
    e.id = read_be32(q);
    e.raw.assign(q, q + kPkgEntrySize);
    out.entries.push_back(std::move(e));
  }
  return true;
}

const PkgEntry* PkgFile::find_entry(uint32_t id) const {
  for (const auto& e : entries) {
    if (e.id == id) return &e;
  }
  return nullptr;
}

std::string dump_pkg(const PkgFile& pkg) {
  std::ostringstream ss;
  const PkgHeader& h = pkg.header;
  ss << "PKG (magic 0x7F434E54)\n";
  ss << "  revision: 0x" << std::hex << h.revision << ", type: 0x" << h.type << std::dec
     << "\n";
  ss << "  content_id: " << h.content_id << "\n";
  ss << "  files: " << h.file_count << ", table entries: " << h.table_ents << "\n";
  ss << "  table_offset: 0x" << std::hex << h.table_offset
     << ", body_offset: 0x" << h.body_offset << ", body_size: 0x" << h.body_size
     << std::dec << "\n";
  for (size_t i = 0; i < pkg.entries.size(); ++i) {
    ss << "  ENTRY[" << i << "] id=0x" << std::hex << pkg.entries[i].id << std::dec
       << " (" << pkg_entry_name(pkg.entries[i].id) << ")\n";
  }
  return ss.str();
}

}  // namespace ps5emu::storage
