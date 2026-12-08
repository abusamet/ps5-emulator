#include <filesystem>
#include <fstream>

#include "cpu/cpu.h"
#include "perf/savestate.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::cpu;
using namespace ps5emu::perf;

int main() {
  namespace fs = std::filesystem;
  fs::path path = fs::temp_directory_path() / "ps5emu_test_state.bin";
  std::error_code ec;
  fs::remove(path, ec);

  Memory mem;
  std::string error;
  CHECK(mem.map(0x4000, kPageSize, Perm::kReadWrite, error));
  CHECK(mem.map(0x8000, kPageSize, Perm::kReadWrite, error));
  CHECK(mem.write64(0x4000, 0xCAFEBABEULL));
  Cpu cpu(mem);
  cpu.reset(0x4000, 0x80000000ULL + kPageSize);
  cpu.regs().rax() = 0x1234;

  SaveState state = SaveStateManager::capture("CUSA12345", cpu, mem);
  CHECK(state.title_id == "CUSA12345");
  CHECK_EQ(state.cpu.rax(), 0x1234u);
  CHECK(!state.ram.empty());

  CHECK(SaveStateManager::save(path.string(), state, error));

  // Mutate the live machine, then restore from disk.
  cpu.regs().rax() = 0;
  CHECK(mem.write64(0x4000, 0ULL));
  SaveState loaded;
  CHECK(SaveStateManager::load(path.string(), loaded, error));
  CHECK(loaded.title_id == "CUSA12345");
  CHECK_EQ(loaded.cpu.rax(), 0x1234u);
  CHECK(SaveStateManager::restore(loaded, cpu, mem, error));
  CHECK_EQ(cpu.regs().rax(), 0x1234u);
  bool ok = false;
  CHECK_EQ(mem.read64(0x4000, ok), 0xCAFEBABEu);
  CHECK(ok);

  // Corrupting a byte must fail the checksum.
  {
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                               std::istreambuf_iterator<char>());
    bytes[20] ^= 0xFF;
    fs::path corrupt = fs::temp_directory_path() / "ps5emu_test_state_corrupt.bin";
    std::ofstream out(corrupt, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.close();
    SaveState bad;
    CHECK(!SaveStateManager::load(corrupt.string(), bad, error));
    fs::remove(corrupt, ec);
  }

  // CRC-32 is stable and non-trivial.
  CHECK_EQ(crc32(reinterpret_cast<const uint8_t*>("123456789"), 9), 0xCBF43926u);

  fs::remove(path, ec);
  return finish("test_savestate");
}
