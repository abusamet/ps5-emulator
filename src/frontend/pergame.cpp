#include "frontend/pergame.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace ps5emu::frontend {
namespace {

std::string trim(const std::string& s) {
  const char* ws = " \t\r\n";
  size_t b = s.find_first_not_of(ws);
  if (b == std::string::npos) return "";
  size_t e = s.find_last_not_of(ws);
  return s.substr(b, e - b + 1);
}

}  // namespace

std::string PerGameConfig::path_for(const std::string& title_id) const {
  return (fs::path(user_dir_) / "per-game" / (title_id + ".ini")).string();
}

bool PerGameConfig::load(const std::string& title_id, PerGameSettings& out,
                         std::string& error) {
  out = PerGameSettings{};
  std::ifstream in(path_for(title_id));
  if (!in) return true;  // no overrides for this game
  std::string line;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty() || line[0] == '#') continue;
    size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string key = trim(line.substr(0, eq));
    std::string value = trim(line.substr(eq + 1));
    if (key == "resolution_scale") out.resolution_scale = std::stoi(value);
    if (key == "fps_unlock") {
      out.fps_unlock = (value == "true" || value == "1");
      out.fps_unlock_set = true;
    }
    if (key == "patches_enabled") out.patches_enabled = (value != "false" && value != "0");
    if (key == "log_level") out.log_level = value;
  }
  return true;
}

bool PerGameConfig::save(const std::string& title_id, const PerGameSettings& settings,
                         std::string& error) {
  std::error_code ec;
  fs::create_directories(fs::path(user_dir_) / "per-game", ec);
  if (ec) {
    error = "cannot create per-game directory: " + ec.message();
    return false;
  }
  std::ofstream out(path_for(title_id));
  if (!out) {
    error = "cannot open per-game config for writing";
    return false;
  }
  if (settings.resolution_scale >= 0)
    out << "resolution_scale=" << settings.resolution_scale << "\n";
  if (settings.fps_unlock_set)
    out << "fps_unlock=" << (settings.fps_unlock ? "true" : "false") << "\n";
  out << "patches_enabled=" << (settings.patches_enabled ? "true" : "false") << "\n";
  if (!settings.log_level.empty()) out << "log_level=" << settings.log_level << "\n";
  return out.good();
}

}  // namespace ps5emu::frontend
