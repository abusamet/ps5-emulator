#include "storage/pkg.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::storage;

static void put_be16(std::vector<uint8_t>& out, uint16_t v) {
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>(v & 0xFF));
}
static void put_be32(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 3; i >= 0; --i) out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}

static std::vector<uint8_t> make_pkg() {
  std::vector<uint8_t> out;
  put_be32(out, 0x7F434E54);  // magic
  put_be16(out, 1);           // revision
  put_be16(out, 1);           // type
  put_be32(out, 0);           // reserved @0x08
  put_be32(out, 2);           // file_count
  put_be32(out, 2);           // table_ents
  put_be16(out, 0);           // sys_ents
  put_be16(out, 0);           // reserved
  put_be32(out, 0x80);        // table_offset
  put_be32(out, 0);           // ent_data_size
  put_be32(out, 0);           // reserved @0x20
  put_be32(out, 0x200);       // body_offset
  put_be32(out, 0);           // reserved @0x28
  put_be32(out, 0);           // body_size
  put_be32(out, 0);           // reserved @0x30
  put_be32(out, 0);           // reserved @0x34
  put_be32(out, 0);           // reserved @0x38
  put_be32(out, 0);           // reserved @0x3C
  std::string cid = "UP9000-CUSA12345_00-0000000000000000";
  out.insert(out.end(), cid.begin(), cid.end());
  out.push_back(0);  // NUL terminator (36 bytes total at 0x40)
  while (out.size() < 0x80) out.push_back(0);
  // Two 32-byte entries: SFO and ICON0.
  for (uint32_t id : {kPkgEntrySfo, kPkgEntryIcon0}) {
    put_be32(out, id);
    for (int i = 0; i < 28; ++i) out.push_back(0);
  }
  return out;
}

int main() {
  std::vector<uint8_t> bytes = make_pkg();
  CHECK(is_pkg(bytes));
  PkgFile pkg;
  std::string error;
  CHECK(parse_pkg(bytes, pkg, error));
  CHECK_EQ(pkg.header.revision, 1u);
  CHECK_EQ(pkg.header.file_count, 2u);
  CHECK_EQ(pkg.header.table_ents, 2u);
  CHECK_EQ(pkg.header.table_offset, 0x80u);
  CHECK_EQ(pkg.header.body_offset, 0x200u);
  CHECK(pkg.header.content_id == "UP9000-CUSA12345_00-0000000000000000");
  CHECK_EQ(pkg.entries.size(), 2u);
  CHECK(pkg.find_entry(kPkgEntrySfo) != nullptr);
  CHECK(pkg.find_entry(kPkgEntryIcon0) != nullptr);
  CHECK(pkg.find_entry(0x9999) == nullptr);
  CHECK(std::string(pkg_entry_name(kPkgEntrySfo)) == "param.sfo");
  std::string dump = dump_pkg(pkg);
  CHECK(dump.find("UP9000-CUSA12345") != std::string::npos);

  // Bad magic / too small rejected.
  std::vector<uint8_t> garbage(0x80, 0);
  CHECK(!is_pkg(garbage));
  PkgFile bad;
  CHECK(!parse_pkg(garbage, bad, error));
  std::vector<uint8_t> tiny(10, 0);
  CHECK(!parse_pkg(tiny, bad, error));

  return finish("test_pkg");
}
