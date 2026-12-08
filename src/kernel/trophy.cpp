#include "kernel/trophy.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace ps5emu::kernel {

const char* trophy_grade_name(TrophyGrade g) {
  switch (g) {
    case TrophyGrade::kBronze: return "Bronze";
    case TrophyGrade::kSilver: return "Silver";
    case TrophyGrade::kGold: return "Gold";
    case TrophyGrade::kPlatinum: return "Platinum";
  }
  return "?";
}

bool trophy_grade_from_string(const std::string& s, TrophyGrade& out) {
  if (s == "Bronze") { out = TrophyGrade::kBronze; return true; }
  if (s == "Silver") { out = TrophyGrade::kSilver; return true; }
  if (s == "Gold") { out = TrophyGrade::kGold; return true; }
  if (s == "Platinum") { out = TrophyGrade::kPlatinum; return true; }
  return false;
}

void TrophyManager::add_trophy(Trophy t) {
  if (find(t.id) != nullptr) return;  // no duplicates
  trophies_.push_back(std::move(t));
}

const Trophy* TrophyManager::find(const std::string& id) const {
  for (const auto& t : trophies_) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

Trophy* TrophyManager::find(const std::string& id) {
  for (auto& t : trophies_) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

void TrophyManager::maybe_unlock_platinum(int64_t now_unix) {
  Trophy* plat = nullptr;
  for (auto& t : trophies_) {
    if (t.grade == TrophyGrade::kPlatinum) plat = &t;
  }
  if (plat == nullptr || plat->unlocked) return;
  for (const auto& t : trophies_) {
    if (t.grade != TrophyGrade::kPlatinum && !t.unlocked) return;
  }
  plat->unlocked = true;
  plat->unlocked_at = now_unix;
}

bool TrophyManager::unlock(const std::string& id, int64_t now_unix) {
  Trophy* t = find(id);
  if (t == nullptr) return false;
  if (t->unlocked) return true;  // idempotent
  t->unlocked = true;
  t->unlocked_at = now_unix;
  maybe_unlock_platinum(now_unix);
  return true;
}

bool TrophyManager::is_unlocked(const std::string& id) const {
  const Trophy* t = find(id);
  return t != nullptr && t->unlocked;
}

size_t TrophyManager::unlocked_count() const {
  size_t n = 0;
  for (const auto& t : trophies_) {
    if (t.unlocked) ++n;
  }
  return n;
}

bool TrophyManager::save(std::string& error) const {
  std::error_code ec;
  fs::path dir = fs::path(user_dir_) / "trophies";
  fs::create_directories(dir, ec);
  if (ec) {
    error = "cannot create trophy directory: " + ec.message();
    return false;
  }
  std::ofstream out(dir / (title_id_ + ".txt"));
  if (!out) {
    error = "cannot open trophy file for writing";
    return false;
  }
  for (const auto& t : trophies_) {
    out << t.id << '\t' << trophy_grade_name(t.grade) << '\t' << (t.unlocked ? 1 : 0)
        << '\t' << t.unlocked_at << '\n';
  }
  return out.good();
}

bool TrophyManager::load(std::string& error) {
  std::ifstream in(fs::path(user_dir_) / "trophies" / (title_id_ + ".txt"));
  if (!in) return true;  // no file yet: nothing unlocked
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream ss(line);
    std::string id, grade_s, unlocked_s, at_s;
    if (!std::getline(ss, id, '\t')) continue;
    if (!std::getline(ss, grade_s, '\t')) continue;
    if (!std::getline(ss, unlocked_s, '\t')) continue;
    if (!std::getline(ss, at_s, '\t')) continue;
    Trophy* t = find(id);
    if (t == nullptr) {
      TrophyGrade g;
      if (!trophy_grade_from_string(grade_s, g)) continue;
      trophies_.push_back(Trophy{id, "", g, false, 0});
      t = &trophies_.back();
    }
    t->unlocked = (unlocked_s == "1");
    t->unlocked_at = std::stoll(at_s);
  }
  return true;
}

}  // namespace ps5emu::kernel
