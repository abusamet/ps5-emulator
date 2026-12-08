#include "loader/self.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::loader;

int main() {
  std::vector<uint8_t> elf = make_elf(tiny_program());
  std::vector<uint8_t> self_bytes = make_self(elf);

  CHECK(is_self(self_bytes));
  CHECK(!is_self(elf));

  SelfFile self;
  std::string error;
  CHECK(parse_self(self_bytes, self, error));
  CHECK(self.is_ps5());
  CHECK(!self.is_ps4());
  CHECK_EQ(self.header.magic, 0xEEF51454u);
  CHECK_EQ(self.entries.size(), 1u);
  CHECK(self.entries[0].is_ordered());
  CHECK(!self.entries[0].is_encrypted());
  CHECK_EQ(self.embedded_elf_offset(), 0x40u);
  std::string dump = dump_self(self);
  CHECK(dump.find("SELF") != std::string::npos);

  // The embedded ELF parses at the reported offset.
  std::vector<uint8_t> embedded(self_bytes.begin() + self.embedded_elf_offset(),
                                self_bytes.end());
  CHECK(embedded == elf);

  // Bad magic rejected.
  std::vector<uint8_t> garbage(64, 0x00);
  CHECK(!is_self(garbage));
  SelfFile bad;
  CHECK(!parse_self(garbage, bad, error));

  // Truncated header rejected.
  std::vector<uint8_t> short_bytes(self_bytes.begin(), self_bytes.begin() + 10);
  CHECK(!parse_self(short_bytes, bad, error));

  return finish("test_self");
}
