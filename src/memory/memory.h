// Guest memory: a page-based virtual address space.
//
// Orbis uses 16 KiB pages (confirmed in public PS5 research: PAGE_SIZE
// 0x4000). Each page has permissions (read/write/execute), and every
// access is bounds- and permission-checked — a fault returns false instead
// of crashing the host. The CPU, GPU, and loader all go through this.
//
// Guest address-space layout (model, not hardware truth): user code and
// data live in the low canonical range; the exact Orbis layout
// (executable base, stack, heap, shared memory regions) is still being
// documented and will be refined as the loader matures.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ps5emu {

constexpr uint64_t kPageSize = 0x4000;  // 16 KiB — Orbis page size
constexpr uint64_t kPageMask = kPageSize - 1;

enum class Perm : uint8_t {
  kNone = 0,
  kRead = 1 << 0,
  kWrite = 1 << 1,
  kExec = 1 << 2,
  kReadWrite = kRead | kWrite,
  kReadExec = kRead | kExec,
  kAll = kRead | kWrite | kExec,
};

inline Perm operator|(Perm a, Perm b) {
  return static_cast<Perm>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}
inline bool has_perm(Perm p, Perm want) {
  return (static_cast<uint8_t>(p) & static_cast<uint8_t>(want)) ==
         static_cast<uint8_t>(want);
}

class Memory {
 public:
  // Map a page-aligned region. Fails if unaligned, overlapping, or empty.
  bool map(uint64_t addr, uint64_t size, Perm perm, std::string& error);
  bool unmap(uint64_t addr, uint64_t size);
  bool is_mapped(uint64_t addr, uint64_t size) const;

  // Change permissions on an already-mapped, page-aligned region.
  // Loaders use this: map writable, copy segment data, then protect to
  // the segment's real permissions (RX for code, etc.).
  bool protect(uint64_t addr, uint64_t size, Perm perm, std::string& error);

  // Checked access. Returns false on any fault (unmapped / no permission).
  bool read(uint64_t addr, void* dst, size_t size) const;
  bool write(uint64_t addr, const void* src, size_t size);
  uint8_t read8(uint64_t addr, bool& ok) const;
  uint16_t read16(uint64_t addr, bool& ok) const;
  uint32_t read32(uint64_t addr, bool& ok) const;
  uint64_t read64(uint64_t addr, bool& ok) const;
  bool write64(uint64_t addr, uint64_t value);

  // Copy a host buffer into guest memory (loader use). Pages must already
  // be mapped writable.
  bool load_bytes(uint64_t addr, const uint8_t* data, size_t size);

  // Fast path: pointer to `size` contiguous guest bytes at `addr` when
  // the range lies in a single mapped page with the wanted permission.
  // Returns nullptr otherwise (unmapped, wrong permission, or crossing
  // a page boundary). The pointer is only valid until the next map /
  // unmap / protect call. The CPU instruction fetcher uses this so the
  // common case (one instruction, one page) is a single lookup instead
  // of one per byte — see docs/performance.md for measured numbers.
  const uint8_t* data_ptr(uint64_t addr, size_t size, Perm want) const;

  size_t mapped_bytes() const { return pages_.size() * kPageSize; }
  size_t page_count() const { return pages_.size(); }

  // Coalesced view of the mapped address space: contiguous runs of
  // mapped pages, each with a copy of its bytes. Used by save states.
  struct RegionInfo {
    uint64_t base = 0;
    std::vector<uint8_t> data;
  };
  std::vector<RegionInfo> regions() const;

 private:
  struct Page {
    std::array<uint8_t, kPageSize> data{};
    Perm perm = Perm::kNone;
  };

  // Direct-mapped page cache: the hot paths (CPU fetch, stack access)
  // touch the same few pages over and over, and an unordered_map lookup
  // per access is the single biggest cost in the interpreter loop.
  // 256 entries, indexed by page number; cleared on any mapping change
  // (map/unmap/protect), which is rare next to accesses.
  static constexpr size_t kPageCacheSize = 256;
  struct CacheEntry {
    uint64_t base = UINT64_MAX;  // UINT64_MAX = empty slot
    Page* page = nullptr;
  };
  mutable std::array<CacheEntry, kPageCacheSize> cache_{};

  // Look up one page, consulting the cache first. Returns nullptr when
  // the page is not mapped. `want` is only checked by the caller.
  const Page* find_page(uint64_t base) const;
  Page* find_page(uint64_t base);
  void invalidate_cache() {
    for (auto& e : cache_) {
      e.base = UINT64_MAX;
      e.page = nullptr;
    }
  }

  std::unordered_map<uint64_t, Page> pages_;  // key: page base address
};

}  // namespace ps5emu
