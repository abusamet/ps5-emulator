#include "perf/savestate.h"

#include <algorithm>
#include <cstring>
#include <fstream>

#include "common/bytes.h"

namespace ps5emu::perf {
namespace {

// CRC-32 (IEEE 802.3) table, built lazily.
const uint32_t* crc_table() {
  static uint32_t table[256];
  static bool built = false;
  if (!built) {
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      table[i] = c;
    }
    built = true;
  }
  return table;
}

void append_u32(std::vector<uint8_t>& out, uint32_t v) {
  uint8_t b[4];
  write_le32(b, v);
  out.insert(out.end(), b, b + 4);
}
void append_u64(std::vector<uint8_t>& out, uint64_t v) {
  uint8_t b[8];
  write_le64(b, v);
  out.insert(out.end(), b, b + 8);
}

class Reader {
 public:
  Reader(const uint8_t* p, size_t n) : p_(p), n_(n) {}
  bool u32(uint32_t& v) {
    if (pos_ + 4 > n_) return false;
    v = read_le32(p_ + pos_);
    pos_ += 4;
    return true;
  }
  bool u64(uint64_t& v) {
    if (pos_ + 8 > n_) return false;
    v = read_le64(p_ + pos_);
    pos_ += 8;
    return true;
  }
  bool bytes(uint8_t* dst, size_t count) {
    if (pos_ + count > n_) return false;
    std::memcpy(dst, p_ + pos_, count);
    pos_ += count;
    return true;
  }
  bool str(std::string& s, size_t count) {
    if (pos_ + count > n_) return false;
    s.assign(reinterpret_cast<const char*>(p_ + pos_), count);
    pos_ += count;
    return true;
  }
  size_t pos() const { return pos_; }

 private:
  const uint8_t* p_;
  size_t n_;
  size_t pos_ = 0;
};

}  // namespace

uint32_t crc32(const uint8_t* data, size_t size) {
  const uint32_t* table = crc_table();
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

SaveState SaveStateManager::capture(const std::string& title_id, const cpu::Cpu& cpu,
                                    const Memory& mem) {
  SaveState state;
  state.title_id = title_id;
  state.cpu = cpu.regs();
  for (const auto& region : mem.regions()) {
    SaveState::RamRegion r;
    r.base = region.base;
    r.data = region.data;  // copy of the whole region
    state.ram.push_back(std::move(r));
  }
  return state;
}

bool SaveStateManager::save(const std::string& path, const SaveState& state,
                            std::string& error) {
  // Format: magic u32, version u32, title_id_len u32, title_id bytes,
  // cpu registers (17 x u64), region_count u32, then per region:
  // base u64, size u64, data bytes. Finally a u32 CRC over everything
  // before it.
  std::vector<uint8_t> buf;
  append_u32(buf, kSaveStateMagic);
  append_u32(buf, kSaveStateVersion);
  append_u32(buf, static_cast<uint32_t>(state.title_id.size()));
  buf.insert(buf.end(), state.title_id.begin(), state.title_id.end());
  const uint64_t* regs = reinterpret_cast<const uint64_t*>(&state.cpu);
  for (int i = 0; i < 17; ++i) append_u64(buf, regs[i]);
  append_u32(buf, static_cast<uint32_t>(state.ram.size()));
  for (const auto& r : state.ram) {
    append_u64(buf, r.base);
    append_u64(buf, r.data.size());
    buf.insert(buf.end(), r.data.begin(), r.data.end());
  }
  append_u32(buf, crc32(buf.data(), buf.size()));
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    error = "cannot open save state for writing";
    return false;
  }
  out.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
  return out.good();
}

bool SaveStateManager::load(const std::string& path, SaveState& out, std::string& error) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) {
    error = "cannot open save state file";
    return false;
  }
  std::streamsize size = in.tellg();
  if (size < 4) {
    error = "save state too small";
    return false;
  }
  std::vector<uint8_t> buf(static_cast<size_t>(size));
  in.seekg(0, std::ios::beg);
  if (!in.read(reinterpret_cast<char*>(buf.data()), size)) {
    error = "cannot read save state file";
    return false;
  }
  uint32_t stored_crc = read_le32(buf.data() + buf.size() - 4);
  if (crc32(buf.data(), buf.size() - 4) != stored_crc) {
    error = "save state checksum mismatch (file corrupt or truncated)";
    return false;
  }
  Reader r(buf.data(), buf.size() - 4);
  uint32_t magic = 0, version = 0;
  if (!r.u32(magic) || magic != kSaveStateMagic) {
    error = "not a ps5emu save state";
    return false;
  }
  if (!r.u32(version) || version != kSaveStateVersion) {
    error = "unsupported save state version";
    return false;
  }
  uint32_t id_len = 0;
  if (!r.u32(id_len) || id_len > 64) {
    error = "bad title id length in save state";
    return false;
  }
  out = SaveState{};
  if (!r.str(out.title_id, id_len)) {
    error = "truncated save state (title id)";
    return false;
  }
  uint64_t* regs = reinterpret_cast<uint64_t*>(&out.cpu);
  for (int i = 0; i < 17; ++i) {
    if (!r.u64(regs[i])) {
      error = "truncated save state (registers)";
      return false;
    }
  }
  uint32_t region_count = 0;
  if (!r.u32(region_count) || region_count > 4096) {
    error = "bad region count in save state";
    return false;
  }
  for (uint32_t i = 0; i < region_count; ++i) {
    SaveState::RamRegion region;
    uint64_t sz = 0;
    if (!r.u64(region.base) || !r.u64(sz) || sz > (1ull << 34)) {
      error = "truncated save state (region header)";
      return false;
    }
    region.data.resize(static_cast<size_t>(sz));
    if (!r.bytes(region.data.data(), static_cast<size_t>(sz))) {
      error = "truncated save state (region data)";
      return false;
    }
    out.ram.push_back(std::move(region));
  }
  return true;
}

bool SaveStateManager::restore(const SaveState& state, cpu::Cpu& cpu, Memory& mem,
                               std::string& error) {
  for (const auto& r : state.ram) {
    if (!mem.is_mapped(r.base, r.data.size())) {
      error = "save state region 0x" + std::to_string(r.base) + " is not mapped";
      return false;
    }
    if (!mem.write(r.base, r.data.data(), r.data.size())) {
      error = "cannot restore RAM region";
      return false;
    }
  }
  cpu.regs() = state.cpu;
  return true;
}

}  // namespace ps5emu::perf
