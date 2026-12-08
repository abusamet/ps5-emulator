#include "frontend/gamelist.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "common/bytes.h"

namespace fs = std::filesystem;

namespace ps5emu::frontend {
namespace {

uint64_t dir_size(const fs::path& dir) {
  uint64_t total = 0;
  std::error_code ec;
  for (const auto& e : fs::recursive_directory_iterator(dir, ec)) {
    if (e.is_regular_file(ec)) total += e.file_size(ec);
  }
  return total;
}

}  // namespace

bool read_param_sfo(const std::string& path, std::string& title_id, std::string& title) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return false;
  std::streamsize size = in.tellg();
  if (size < 20) return false;
  std::vector<uint8_t> bytes(static_cast<size_t>(size));
  in.seekg(0, std::ios::beg);
  if (!in.read(reinterpret_cast<char*>(bytes.data()), size)) return false;
  if (read_le32(bytes.data()) != 0x00505346u) return false;  // "\0PSF"
  uint32_t key_off = read_le32(bytes.data() + 8);
  uint32_t data_off = read_le32(bytes.data() + 12);
  uint32_t count = read_le32(bytes.data() + 16);
  if (key_off >= bytes.size() || data_off >= bytes.size() || count > 1024) return false;
  bool got_id = false, got_title = false;
  for (uint32_t i = 0; i < count; ++i) {
    size_t e = 20 + static_cast<size_t>(i) * 16;
    if (e + 16 > bytes.size()) break;
    uint16_t key_rel = read_le16(bytes.data() + e);
    uint16_t fmt = read_le16(bytes.data() + e + 2);
    uint32_t len = read_le32(bytes.data() + e + 4);
    uint32_t data_rel = read_le32(bytes.data() + e + 12);
    if (fmt != 0x0402) continue;  // UTF-8 string
    size_t key_pos = key_off + key_rel;
    size_t data_pos = data_off + data_rel;
    if (key_pos >= bytes.size() || data_pos + len > bytes.size()) continue;
    std::string key(reinterpret_cast<const char*>(bytes.data() + key_pos));
    std::string value(reinterpret_cast<const char*>(bytes.data() + data_pos),
                      len == 0 ? 0 : len - 1);  // strip trailing NUL
    if (key == "TITLE_ID") {
      title_id = value;
      got_id = true;
    } else if (key == "TITLE") {
      title = value;
      got_title = true;
    }
  }
  return got_id || got_title;
}

void GameList::scan(const std::string& dir) {
  games_.clear();
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    if (!e.is_directory(ec)) continue;
    fs::path d = e.path();
    bool has_eboot = fs::exists(d / "eboot.bin", ec);
    bool has_sfo = fs::exists(d / "param.sfo", ec);
    if (!has_eboot && !has_sfo) continue;
    GameEntry g;
    g.path = d.string();
    g.title = d.filename().string();
    if (has_sfo) {
      read_param_sfo((d / "param.sfo").string(), g.title_id, g.title);
    }
    if (g.title_id.empty()) {
      // Fall back to the directory name when it looks like a title id.
      std::string name = d.filename().string();
      if (name.size() >= 9 && name.rfind("CUSA", 0) == 0) g.title_id = name.substr(0, 9);
    }
    g.size_bytes = dir_size(d);
    games_.push_back(std::move(g));
  }
}

const GameEntry* GameList::find(const std::string& title_id) const {
  for (const auto& g : games_) {
    if (g.title_id == title_id) return &g;
  }
  return nullptr;
}

bool GameList::set_favourite(const std::string& title_id, bool fav) {
  for (auto& g : games_) {
    if (g.title_id == title_id) {
      g.favourite = fav;
      return true;
    }
  }
  return false;
}

bool GameList::add_play_time(const std::string& title_id, uint64_t seconds) {
  for (auto& g : games_) {
    if (g.title_id == title_id) {
      g.play_time_seconds += seconds;
      return true;
    }
  }
  return false;
}

bool GameList::save(const std::string& path, std::string& error) const {
  std::ofstream out(path);
  if (!out) {
    error = "cannot open game list for writing";
    return false;
  }
  for (const auto& g : games_) {
    out << g.title_id << '\t' << g.title << '\t' << g.version << '\t' << g.path << '\t'
        << g.size_bytes << '\t' << g.play_time_seconds << '\t' << (g.favourite ? 1 : 0)
        << '\n';
  }
  return out.good();
}

bool GameList::load(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) return true;  // no file yet
  games_.clear();
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream ss(line);
    GameEntry g;
    std::string size_s, time_s, fav_s;
    if (!std::getline(ss, g.title_id, '\t')) continue;
    if (!std::getline(ss, g.title, '\t')) continue;
    if (!std::getline(ss, g.version, '\t')) continue;
    if (!std::getline(ss, g.path, '\t')) continue;
    if (!std::getline(ss, size_s, '\t')) continue;
    if (!std::getline(ss, time_s, '\t')) continue;
    if (!std::getline(ss, fav_s, '\t')) continue;
    g.size_bytes = std::stoull(size_s);
    g.play_time_seconds = std::stoull(time_s);
    g.favourite = (fav_s == "1");
    games_.push_back(std::move(g));
  }
  return true;
}

}  // namespace ps5emu::frontend
