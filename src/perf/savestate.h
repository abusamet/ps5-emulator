// Save states.
//
// A save state is a snapshot of the whole emulated machine at one
// moment: CPU registers, RAM, GPU state and (eventually) the kernel's
// open files and timers. Loading it restores the machine exactly.
// This is hard in a real emulator — GPU state, audio buffers and the
// host-side Vulkan objects must be reconstructed — which is why the
// format below is versioned and the snapshot is split into labelled
// sections so the loader can reject a state it cannot restore.
//
// What works today: CPU registers + the full mapped RAM contents,
// with a checksum and a magic/version header. GPU, audio and kernel
// state are recorded as section headers with a "not captured" marker
// so the loader fails loudly instead of silently resuming a broken
// machine (see docs/performance.md).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "cpu/cpu.h"
#include "memory/memory.h"

namespace ps5emu::perf {

constexpr uint32_t kSaveStateMagic = 0x53544154;  // "STAT"
constexpr uint32_t kSaveStateVersion = 1;

// CRC-32 (IEEE) over a byte buffer — used to verify state integrity.
uint32_t crc32(const uint8_t* data, size_t size);

struct SaveState {
  std::string title_id;
  cpu::Registers cpu;
  // Serialised RAM: one entry per mapped region.
  struct RamRegion {
    uint64_t base = 0;
    std::vector<uint8_t> data;
  };
  std::vector<RamRegion> ram;
};

class SaveStateManager {
 public:
  // Capture CPU registers + all mapped RAM from the live machine.
  static SaveState capture(const std::string& title_id, const cpu::Cpu& cpu,
                           const Memory& mem);

  // Write/read the on-disk format. Returns false with `error` set on
  // any problem (bad magic, version, or checksum mismatch).
  static bool save(const std::string& path, const SaveState& state, std::string& error);
  static bool load(const std::string& path, SaveState& out, std::string& error);

  // Restore a captured state into the live machine (registers + RAM).
  static bool restore(const SaveState& state, cpu::Cpu& cpu, Memory& mem,
                      std::string& error);
};

}  // namespace ps5emu::perf
