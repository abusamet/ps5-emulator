// Compatibility database.
//
// Games are rated by how far they get: Nothing, Loads, Intro, Ingame,
// Playable (this is the scheme shadPS4's compatibility tracker uses).
// The database is a plain TSV file (one row per title) so it can be
// versioned in git and reviewed in pull requests:
//
//   CUSA12345<TAB>Game Title<TAB>playable<TAB>1.0<TAB>runs at 60fps after patch #3
#pragma once

#include <string>
#include <vector>

namespace ps5emu::compat {

enum class CompatStatus {
  kNothing,    // does not boot
  kLoads,      // boots to a menu or black screen
  kIntro,      // reaches intro video / title screen
  kIngame,     // reaches gameplay, major issues
  kPlayable,   // playable start to finish (or near enough)
};

const char* status_name(CompatStatus s);
bool status_from_name(const std::string& name, CompatStatus& out);

struct CompatEntry {
  std::string title_id;
  std::string title;
  CompatStatus status = CompatStatus::kNothing;
  std::string version;  // game version the rating applies to
  std::string notes;
};

class CompatDb {
 public:
  bool load(const std::string& path, std::string& error);
  bool save(const std::string& path, std::string& error) const;

  const CompatEntry* find(const std::string& title_id) const;
  void upsert(CompatEntry entry);
  size_t size() const { return entries_.size(); }
  const std::vector<CompatEntry>& entries() const { return entries_; }

  // Counts per status, e.g. {"playable": 3, "ingame": 12, ...}.
  std::vector<std::pair<std::string, size_t>> summary() const;

 private:
  std::vector<CompatEntry> entries_;
};

}  // namespace ps5emu::compat
