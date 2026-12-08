#include "memory/pools.h"

#include <algorithm>

namespace ps5emu {

UnifiedMemory::UnifiedMemory(Memory& memory, uint64_t base, uint64_t total_bytes)
    : mem_(memory), base_(base), total_(total_bytes), bump_(base) {}

bool UnifiedMemory::ensure_mapped(uint64_t addr, uint64_t size, std::string& error) {
  uint64_t first = addr & ~kPageMask;
  uint64_t last = (addr + size - 1) & ~kPageMask;
  for (uint64_t p = first;; p += kPageSize) {
    if (!mem_.is_mapped(p, kPageSize)) {
      if (!mem_.map(p, kPageSize, Perm::kAll, error)) return false;
    }
    if (p == last) break;
  }
  return true;
}

uint64_t UnifiedMemory::allocate(uint64_t size, GpuPool pool, uint64_t align,
                                 std::string& error) {
  if (size == 0) {
    error = "cannot allocate zero bytes";
    return 0;
  }
  if (align == 0) align = 16;
  // Reuse a freed block that fits (best-fit).
  size_t best = blocks_.size();
  for (size_t i = 0; i < blocks_.size(); ++i) {
    Block& b = blocks_[i];
    if (b.used || b.size < size) continue;
    uint64_t aligned = (b.addr + align - 1) & ~(align - 1);
    if (aligned + size > b.addr + b.size) continue;
    if (best == blocks_.size() || b.size < blocks_[best].size) best = i;
  }
  if (best != blocks_.size()) {
    Block& b = blocks_[best];
    uint64_t aligned = (b.addr + align - 1) & ~(align - 1);
    uint64_t used_size = (aligned - b.addr) + size;
    if (used_size < b.size) {
      // Split off the tail as a new free block.
      Block tail{b.addr + used_size, b.size - used_size, false, b.pool};
      b.size = used_size;
      blocks_.insert(blocks_.begin() + static_cast<long>(best) + 1, tail);
    }
    b.used = true;
    b.pool = pool;
    if (!ensure_mapped(aligned, size, error)) return 0;
    return aligned;
  }
  // Bump allocation from the end of the pool.
  uint64_t aligned = (bump_ + align - 1) & ~(align - 1);
  if (aligned + size > base_ + total_) {
    error = "unified memory pool exhausted";
    return 0;
  }
  if (!ensure_mapped(aligned, size, error)) return 0;
  blocks_.push_back(Block{aligned, size, true, pool});
  bump_ = aligned + size;
  return aligned;
}

bool UnifiedMemory::free(uint64_t addr) {
  for (auto& b : blocks_) {
    if (b.addr == addr && b.used) {
      b.used = false;
      return true;
    }
  }
  return false;
}

PoolStats UnifiedMemory::stats(GpuPool pool) const {
  PoolStats s;
  s.total = total_;
  for (const auto& b : blocks_) {
    if (b.pool != pool) continue;
    if (b.used) {
      s.used += b.size;
      ++s.allocations;
    }
  }
  return s;
}

}  // namespace ps5emu
