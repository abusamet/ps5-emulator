// Unified GDDR6 memory model.
//
// The PS5 has one 16 GiB GDDR6 pool shared by CPU and GPU (448 GB/s,
// 256-bit bus). Games allocate from two logical pools, documented in
// public GNM material:
//   - "garlic" — the fast, GPU-preferred pool (most graphics resources),
//   - "onion" — the slower pool, preferred for CPU-heavy data.
// Both are the same physical memory; the split is about placement policy,
// not separate chips. (A third split is sometimes quoted: ~5.5 GiB fast
// vs ~3.5 GiB slower within the pool available to games; the exact
// carve-outs are firmware-defined and not public, so this model keeps the
// pool sizes configurable.)
//
// This is a *model* for the emulator's allocator: a bump allocator with a
// free list over guest pages. It does not simulate GDDR6 timing.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "memory/memory.h"

namespace ps5emu {

enum class GpuPool { kGarlic, kOnion };

struct PoolStats {
  uint64_t total = 0;
  uint64_t used = 0;
  uint64_t allocations = 0;
};

class UnifiedMemory {
 public:
  // total_bytes: size of the emulated pool (default 16 GiB like the real
  // console, but tests use much less). base: guest address of the pool.
  UnifiedMemory(Memory& memory, uint64_t base, uint64_t total_bytes);

  // Allocate `size` bytes from a pool, aligned to `align`. Returns the
  // guest address, or 0 on failure.
  uint64_t allocate(uint64_t size, GpuPool pool, uint64_t align, std::string& error);
  bool free(uint64_t addr);

  PoolStats stats(GpuPool pool) const;
  uint64_t base() const { return base_; }
  uint64_t total() const { return total_; }

 private:
  struct Block {
    uint64_t addr = 0;
    uint64_t size = 0;
    bool used = false;
    GpuPool pool = GpuPool::kOnion;
  };
  bool ensure_mapped(uint64_t addr, uint64_t size, std::string& error);

  Memory& mem_;
  uint64_t base_;
  uint64_t total_;
  std::vector<Block> blocks_;
  uint64_t bump_ = 0;
};

}  // namespace ps5emu
