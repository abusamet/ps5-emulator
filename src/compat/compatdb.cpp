#include "compat/compatdb.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace ps5emu::compat {

const char* status_name(CompatStatus s) {
  switch (s) {
    case CompatStatus::kNothing: return "nothing";
    case CompatStatus::kLoads: return "loads";
    case CompatStatus::kIntro: return "intro";
    case CompatStatus::kIngame: return "ingame";
    case CompatStatus::kPlayable: return "playable";
  }
  return "nothing";
}

bool status_from_name(const std::string& name, CompatStatus& out) {
  if (name == "nothing") out = CompatStatus::kNothing;
  else if (name == "loads") out = CompatStatus::kLoads;
  else if (name == "intro") out = CompatStatus::kIntro;
  else if (name == "ingame") out = CompatStatus::kIngame;
  else if (name == "playable") out = CompatStatus::kPlayable;
  else return false;
  return true;
}

bool CompatDb::load(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) return true;  // no database yet
  entries_.clear();
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ss(line);
    CompatEntry e;
    std::string status;
    if (!std::getline(ss, e.title_id, '\t')) continue;
    if (!std::getline(ss, e.title, '\t')) continue;
    if (!std::getline(ss, status, '\t')) continue;
    if (!std::getline(ss, e.version, '\t')) continue;
    std::getline(ss, e.notes);  // notes may contain anything
    if (!status_from_name(status, e.status)) continue;
    entries_.push_back(std::move(e));
  }
  return true;
}

bool CompatDb::save(const std::string& path, std::string& error) const {
  std::ofstream out(path);
  if (!out) {
    error = "cannot open compatibility database for writing";
    return false;
  }
  out << "# title_id\ttitle\tstatus\tversion\tnotes\n";
  for (const auto& e : entries_) {
    out << e.title_id << '\t' << e.title << '\t' << status_name(e.status) << '\t'
        << e.version << '\t' << e.notes << '\n';
  }
  return out.good();
}

const CompatEntry* CompatDb::find(const std::string& title_id) const {
  for (const auto& e : entries_) {
    if (e.title_id == title_id) return &e;
  }
  return nullptr;
}

void CompatDb::upsert(CompatEntry entry) {
  for (auto& e : entries_) {
    if (e.title_id == entry.title_id) {
      e = std::move(entry);
      return;
    }
  }
  entries_.push_back(std::move(entry));
}

std::vector<std::pair<std::string, size_t>> CompatDb::summary() const {
  std::vector<std::pair<std::string, size_t>> out;
  for (auto s : {CompatStatus::kNothing, CompatStatus::kLoads, CompatStatus::kIntro,
                 CompatStatus::kIngame, CompatStatus::kPlayable}) {
    size_t n = 0;
    for (const auto& e : entries_) {
      if (e.status == s) ++n;
    }
    out.emplace_back(status_name(s), n);
  }
  return out;
}

}  // namespace ps5emu::compat
