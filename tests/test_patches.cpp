#include "compat/patches.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::compat;

int main() {
  Memory mem;
  std::string error;
  CHECK(mem.map(0x4000, kPageSize, Perm::kReadWrite, error));
  // The byte at 0x4010 is 0x74 (JE); the patch turns it into 0xEB (JMP).
  uint8_t original = 0x74;
  CHECK(mem.write(0x4010, &original, 1));

  const char* text =
      "# CUSA12345 Test Game\n"
      "[patch]\n"
      "title=Skip check\n"
      "author=test\n"
      "type=byte\n"
      "address=0x4010\n"
      "original=0x74\n"
      "patched=0xEB\n";
  PatchFile file;
  CHECK(parse_patch_file(text, file, error));
  CHECK(file.title_id == "CUSA12345");
  CHECK_EQ(file.patches.size(), 1u);
  CHECK(file.patches[0].title == "Skip check");
  CHECK_EQ(file.patches[0].address, 0x4010u);

  CHECK(check_patch(mem, file.patches[0], error));
  CHECK(apply_patch(mem, file.patches[0], error));
  bool ok = false;
  CHECK_EQ(mem.read8(0x4010, ok), 0xEB);
  CHECK(ok);

  // Applying again now fails: the original bytes are gone.
  CHECK(!check_patch(mem, file.patches[0], error));
  CHECK(!apply_patch(mem, file.patches[0], error));

  // Malformed patch text is rejected.
  PatchFile bad;
  CHECK(!parse_patch_file("[patch]\ntitle=X\naddress=0x4010\n", bad, error));

  // A dword patch writes 4 bytes little-endian.
  uint32_t v = 0x11223344;
  CHECK(mem.write(0x4020, &v, 4));
  const char* dword_text =
      "[patch]\n"
      "title=Dword\n"
      "type=dword\n"
      "address=0x4020\n"
      "original=0x11223344\n"
      "patched=0xAABBCCDD\n";
  PatchFile file2;
  CHECK(parse_patch_file(dword_text, file2, error));
  CHECK(apply_patch(mem, file2.patches[0], error));
  CHECK_EQ(mem.read32(0x4020, ok), 0xAABBCCDDu);
  CHECK(ok);

  return finish("test_patches");
}
