#include "memory/memory.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;

int main() {
  Memory mem;
  std::string error;

  // Unmapped reads fault.
  uint8_t buf[8];
  CHECK(!mem.read(0x1000, buf, 8));
  CHECK(!mem.is_mapped(0x4000, 8));

  // Map one page read/write, write and read back.
  CHECK(mem.map(0x4000, kPageSize, Perm::kReadWrite, error));
  CHECK(mem.is_mapped(0x4000, kPageSize));
  CHECK(mem.write64(0x4000, 0xDEADBEEFCAFEBABEULL));
  bool ok = false;
  CHECK_EQ(mem.read64(0x4000, ok), 0xDEADBEEFCAFEBABEULL);
  CHECK(ok);

  // Write across a page boundary works when both pages are mapped.
  CHECK(mem.map(0x8000, kPageSize, Perm::kReadWrite, error));
  uint8_t data[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
  CHECK(mem.write(0x4000 + kPageSize - 8, data, 16));
  uint8_t back[16] = {};
  CHECK(mem.read(0x4000 + kPageSize - 8, back, 16));
  CHECK(std::memcmp(data, back, 16) == 0);

  // Execute-only pages reject reads/writes.
  CHECK(mem.map(0xC000, kPageSize, Perm::kExec, error));
  CHECK(!mem.read(0xC000, buf, 1));
  CHECK(!mem.write(0xC000, data, 1));

  // Overlapping map is rejected; unaligned map is rejected.
  CHECK(!mem.map(0x4000, kPageSize, Perm::kReadWrite, error));
  CHECK(!mem.map(0x1001, kPageSize, Perm::kReadWrite, error));
  CHECK(!mem.map(0x10000, 0x100, Perm::kReadWrite, error));

  // load_bytes + regions(): the three adjacent pages coalesce into one
  // region of 3 pages.
  CHECK(mem.load_bytes(0x4000, data, 16));
  auto regions = mem.regions();
  CHECK_EQ(regions.size(), 1u);
  CHECK_EQ(regions[0].base, 0x4000u);
  CHECK_EQ(regions[0].data.size(), 3 * kPageSize);

  // Unmap works.
  CHECK(mem.unmap(0xC000, kPageSize));
  CHECK(!mem.is_mapped(0xC000, 1));

  return finish("test_memory");
}
