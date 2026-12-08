// Trophy system.
//
// PlayStation trophies: Bronze / Silver / Gold / Platinum. A game's
// trophy set is defined by the game (trophy data lives in the game's
// files); this manager tracks unlock state per title and persists it to
// disk. The Platinum rule is real: unlocking every non-Platinum trophy
// unlocks the Platinum automatically. shadPS4 v0.21.0 fixed a platinum
// trophy bug — the same rule is implemented here, with a test.
//
// Storage: <user_dir>/trophies/<title_id>.txt, one line per trophy:
//   <id>\t<grade>\t<0|1>\t<unix timestamp or 0>
// Trophy names/descriptions come from the game at runtime; this file
// only stores state, so it stays valid even without game metadata.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::kernel {

enum class TrophyGrade { kBronze, kSilver, kGold, kPlatinum };

struct Trophy {
  std::string id;
  std::string name;
  TrophyGrade grade = TrophyGrade::kBronze;
  bool unlocked = false;
  int64_t unlocked_at = 0;  // unix timestamp, 0 = never
};

class TrophyManager {
 public:
  TrophyManager(std::string user_dir, std::string title_id)
      : user_dir_(std::move(user_dir)), title_id_(std::move(title_id)) {}

  void add_trophy(Trophy t);
  // Unlock by id. Returns false when the id is unknown. Unlocking the
  // last non-Platinum trophy auto-unlocks the Platinum.
  bool unlock(const std::string& id, int64_t now_unix);
  bool is_unlocked(const std::string& id) const;
  size_t unlocked_count() const;
  size_t total_count() const { return trophies_.size(); }

  bool save(std::string& error) const;
  bool load(std::string& error);

  const std::vector<Trophy>& trophies() const { return trophies_; }

 private:
  const Trophy* find(const std::string& id) const;
  Trophy* find(const std::string& id);
  void maybe_unlock_platinum(int64_t now_unix);

  std::string user_dir_;
  std::string title_id_;
  std::vector<Trophy> trophies_;
};

const char* trophy_grade_name(TrophyGrade g);
bool trophy_grade_from_string(const std::string& s, TrophyGrade& out);

}  // namespace ps5emu::kernel
