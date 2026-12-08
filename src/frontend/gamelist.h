// Game list / library.
//
// The frontend scans game directories and builds a library: title id
// (CUSAxxxxx), title, version, size, last played, favourite. shadPS4's
// QtLauncher shows the same columns (icon, name, serial, region,
// firmware, size, version, play time, path, favourite) with search.
//
// Title metadata comes from param.sfo when present (TITLE_ID, TITLE).
// SFO is a simple documented format: magic "\0PSF" (0x00505346),
// header (key/data table offsets, entry count), entries (key offset,
// data format, lengths, data offset). Only string values are read here.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::frontend {

struct GameEntry {
  std::string title_id;   // e.g. CUSA12345
  std::string title;
  std::string version = "01.00";
  std::string path;       // directory containing eboot.bin / param.sfo
  uint64_t size_bytes = 0;
  uint64_t play_time_seconds = 0;
  bool favourite = false;
};

// Read TITLE_ID / TITLE from a param.sfo file. Returns false when the
// file is not a valid SFO or the keys are absent.
bool read_param_sfo(const std::string& path, std::string& title_id, std::string& title);

class GameList {
 public:
  // Scan `dir` (non-recursive, one level): each subdirectory that
  // contains eboot.bin or param.sfo becomes a game entry.
  void scan(const std::string& dir);
  void clear() { games_.clear(); }

  const std::vector<GameEntry>& games() const { return games_; }
  const GameEntry* find(const std::string& title_id) const;
  bool set_favourite(const std::string& title_id, bool fav);
  bool add_play_time(const std::string& title_id, uint64_t seconds);

  bool save(const std::string& path, std::string& error) const;
  bool load(const std::string& path, std::string& error);

 private:
  std::vector<GameEntry> games_;
};

}  // namespace ps5emu::frontend
