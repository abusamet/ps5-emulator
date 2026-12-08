#include "memory/memory.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "common/log.h"

namespace ps5emu {

bool Memory::map(uint64_t addr, uint64_t size, Perm perm, std::string& error) {
  if (size == 0) {
    error = "cannot map zero bytes";
    return false;
  }
  if ((addr & kPageMask) != 0 || (size & kPageMask) != 0) {
    error = "map address/size must be 16 KiB aligned";
    return false;
  }
  for (uint64_t off = 0; off < size; off += kPageSize) {
    if (pages_.count(addr + off) != 0) {
      error = "map overlaps an existing mapping";
      return false;
    }
  }
  for (uint64_t off = 0; off < size; off += kPageSize) {
    Page page;
    page.perm = perm;
    pages_.emplace(addr + off, std::move(page));
  }
  invalidate_cache();
  return true;
}

bool Memory::unmap(uint64_t addr, uint64_t size) {
  if ((addr & kPageMask) != 0 || (size & kPageMask) != 0) return false;
  for (uint64_t off = 0; off < size; off += kPageSize) {
    pages_.erase(addr + off);
  }
  invalidate_cache();
  return true;
}

bool Memory::protect(uint64_t addr, uint64_t size, Perm perm, std::string& error) {
  if (size == 0) {
    error = "cannot protect zero bytes";
    return false;
  }
  if ((addr & kPageMask) != 0 || (size & kPageMask) != 0) {
    error = "protect address/size must be 16 KiB aligned";
    return false;
  }
  for (uint64_t off = 0; off < size; off += kPageSize) {
    auto it = pages_.find(addr + off);
    if (it == pages_.end()) {
      error = "protect on unmapped page";
      return false;
    }
    it->second.perm = perm;
  }
  invalidate_cache();  // permissions changed: cached entries are stale
  return true;
}

bool Memory::is_mapped(uint64_t addr, uint64_t size) const {
  if (size == 0) return true;
  uint64_t first = addr & ~kPageMask;
  uint64_t last = (addr + size - 1) & ~kPageMask;
  for (uint64_t p = first;; p += kPageSize) {
    if (find_page(p) == nullptr) return false;
    if (p == last) break;
  }
  return true;
}

const Memory::Page* Memory::find_page(uint64_t base) const {
  size_t slot = (base >> 14) & (kPageCacheSize - 1);
  const CacheEntry& entry = cache_[slot];
  if (entry.base == base && entry.page != nullptr) return entry.page;
  auto it = pages_.find(base);
  if (it == pages_.end()) return nullptr;
  // Cache it. The pointer stays valid until the page is unmapped
  // (which clears the cache) — unordered_map never moves elements.
  cache_[slot] = CacheEntry{base, const_cast<Page*>(&it->second)};
  return &it->second;
}

Memory::Page* Memory::find_page(uint64_t base) {
  return const_cast<Page*>(static_cast<const Memory*>(this)->find_page(base));
}

const uint8_t* Memory::data_ptr(uint64_t addr, size_t size, Perm want) const {
  if (size == 0) return nullptr;
  uint64_t base = addr & ~kPageMask;
  size_t off = static_cast<size_t>(addr & kPageMask);
  if (off + size > kPageSize) return nullptr;  // crosses a page boundary
  const Page* page = find_page(base);
  if (page == nullptr || !has_perm(page->perm, want)) return nullptr;
  return page->data.data() + off;
}

bool Memory::read(uint64_t addr, void* dst, size_t size) const {
  if (size == 0) return true;
  uint8_t* out = static_cast<uint8_t*>(dst);
  size_t done = 0;
  while (done < size) {
    uint64_t cur = addr + done;
    uint64_t base = cur & ~kPageMask;
    const Page* page = find_page(base);
    if (page == nullptr || !has_perm(page->perm, Perm::kRead)) return false;
    size_t off = static_cast<size_t>(cur & kPageMask);
    size_t chunk = std::min<size_t>(size - done, kPageSize - off);
    std::memcpy(out + done, page->data.data() + off, chunk);
    done += chunk;
  }
  return true;
}

bool Memory::write(uint64_t addr, const void* src, size_t size) {
  if (size == 0) return true;
  const uint8_t* in = static_cast<const uint8_t*>(src);
  size_t done = 0;
  while (done < size) {
    uint64_t cur = addr + done;
    uint64_t base = cur & ~kPageMask;
    Page* page = find_page(base);
    if (page == nullptr || !has_perm(page->perm, Perm::kWrite)) return false;
    size_t off = static_cast<size_t>(cur & kPageMask);
    size_t chunk = std::min<size_t>(size - done, kPageSize - off);
    std::memcpy(page->data.data() + off, in + done, chunk);
    done += chunk;
  }
  return true;
}

uint8_t Memory::read8(uint64_t addr, bool& ok) const {
  uint8_t v = 0;
  ok = read(addr, &v, 1);
  return v;
}
uint16_t Memory::read16(uint64_t addr, bool& ok) const {
  uint8_t b[2];
  ok = read(addr, b, 2);
  return ok ? static_cast<uint16_t>(b[0] | (b[1] << 8)) : 0;
}
uint32_t Memory::read32(uint64_t addr, bool& ok) const {
  uint8_t b[4];
  ok = read(addr, b, 4);
  return ok ? (static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) |
               (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24))
            : 0;
}
uint64_t Memory::read64(uint64_t addr, bool& ok) const {
  uint8_t b[8];
  ok = read(addr, b, 8);
  if (!ok) return 0;
  uint64_t v = 0;
  for (int i = 7; i >= 0; --i) v = (v << 8) | b[i];
  return v;
}
bool Memory::write64(uint64_t addr, uint64_t value) {
  uint8_t b[8];
  for (int i = 0; i < 8; ++i) b[i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
  return write(addr, b, 8);
}

bool Memory::load_bytes(uint64_t addr, const uint8_t* data, size_t size) {
  return write(addr, data, size);
}

std::vector<Memory::RegionInfo> Memory::regions() const {
  std::vector<uint64_t> bases;
  bases.reserve(pages_.size());
  for (const auto& [base, page] : pages_) bases.push_back(base);
  std::sort(bases.begin(), bases.end());
  std::vector<RegionInfo> out;
  for (uint64_t base : bases) {
    const Page& page = pages_.at(base);
    if (!out.empty() && out.back().base + out.back().data.size() == base) {
      // Contiguous with the previous region: extend it.
      out.back().data.insert(out.back().data.end(), page.data.begin(), page.data.end());
    } else {
      RegionInfo r;
      r.base = base;
      r.data.assign(page.data.begin(), page.data.end());
      out.push_back(std::move(r));
    }
  }
  return out;
}

}  // namespace ps5emu
