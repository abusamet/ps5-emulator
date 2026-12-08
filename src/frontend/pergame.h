// Per-game configuration.
//
// Global settings (config.h) are the defaults; a game can override them
// by title id. shadPS4 does the same thing (per-game settings in the
// Qt launcher). Stored as one INI-style file per title id under
// <user_dir>/per-game/<title_id>.ini:
//
//   resolution_scale=2
//   fps_unlock=true
//   patches_enabled=true
//   log_level=debug
#pragma once

#include <string>

namespace ps5emu::frontend {

struct PerGameSettings {
  int resolution_scale = -1;  // -1 = use global
  bool fps_unlock = false;
  bool fps_unlock_set = false;
  bool patches_enabled = true;
  std::string log_level;  // empty = use global
};

class PerGameConfig {
 public:
  explicit PerGameConfig(std::string user_dir) : user_dir_(std::move(user_dir)) {}

  bool load(const std::string& title_id, PerGameSettings& out, std::string& error);
  bool save(const std::string& title_id, const PerGameSettings& settings,
            std::string& error);

 private:
  std::string path_for(const std::string& title_id) const;
  std::string user_dir_;
};

}  // namespace ps5emu::frontend
