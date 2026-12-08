#include "loader/elf.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::loader;

int main() {
  // Valid synthetic ELF.
  std::vector<uint8_t> bytes = make_elf(tiny_program());
  ElfFile elf;
  std::string error;
  CHECK(parse_elf(bytes, elf, error));
  CHECK_EQ(elf.header.type, 0xFE10);
  CHECK(elf.is_sce());
  CHECK_EQ(elf.header.machine, 62);
  CHECK_EQ(elf.header.osabi, 0x09);
  CHECK_EQ(elf.header.entry, 0x1000);
  CHECK_EQ(elf.programs.size(), 1u);
  CHECK_EQ(elf.programs[0].type, 1u);  // PT_LOAD
  CHECK_EQ(elf.programs[0].vaddr, 0x1000);
  CHECK_EQ(elf.programs[0].filesz, tiny_program().size());
  CHECK_EQ(elf.type_name(), "ET_SCE_DYNEXEC");
  std::string dump = dump_elf(elf);
  CHECK(dump.find("ET_SCE_DYNEXEC") != std::string::npos);
  CHECK(dump.find("PT_LOAD") != std::string::npos);

  // Truncated file is rejected.
  std::vector<uint8_t> short_bytes(bytes.begin(), bytes.begin() + 20);
  ElfFile bad;
  CHECK(!parse_elf(short_bytes, bad, error));
  CHECK(!error.empty());

  // Wrong magic is rejected.
  std::vector<uint8_t> garbage(64, 0xAA);
  CHECK(!parse_elf(garbage, bad, error));

  // Wrong class (32-bit) is rejected.
  std::vector<uint8_t> wrong_class = bytes;
  wrong_class[4] = 1;
  CHECK(!parse_elf(wrong_class, bad, error));

  return finish("test_elf");
}
