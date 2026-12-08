#include "kernel/profile.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace ps5emu::kernel {

std::string ProfileManager::profile_path(const std::string& user_id) const {
  return (fs::path(user_dir_) / "profiles" / (user_id + ".ini")).string();
}

bool ProfileManager::create(const UserProfile& profile, std::string& error) {
  for (const auto& p : profiles_) {
    if (p.user_id == profile.user_id) {
      error = "profile already exists: " + profile.user_id;
      return false;
    }
  }
  if (!save(profile, error)) return false;
  profiles_.push_back(profile);
  return true;
}

bool ProfileManager::save(const UserProfile& profile, std::string& error) const {
  std::error_code ec;
  fs::create_directories(fs::path(user_dir_) / "profiles", ec);
  if (ec) {
    error = "cannot create profiles directory: " + ec.message();
    return false;
  }
  std::ofstream out(profile_path(profile.user_id));
  if (!out) {
    error = "cannot open profile file for writing";
    return false;
  }
  out << "user_id=" << profile.user_id << "\n";
  out << "display_name=" << profile.display_name << "\n";
  out << "language=" << profile.language << "\n";
  return out.good();
}

bool ProfileManager::load_all(std::string& error) {
  profiles_.clear();
  std::error_code ec;
  fs::path dir = fs::path(user_dir_) / "profiles";
  if (!fs::exists(dir, ec)) return true;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    if (!e.is_regular_file()) continue;
    std::ifstream in(e.path());
    UserProfile p;
    std::string line;
    while (std::getline(in, line)) {
      size_t eq = line.find('=');
      if (eq == std::string::npos) continue;
      std::string key = line.substr(0, eq);
      std::string value = line.substr(eq + 1);
      if (key == "user_id") p.user_id = value;
      if (key == "display_name") p.display_name = value;
      if (key == "language") p.language = value;
    }
    if (!p.user_id.empty()) profiles_.push_back(p);
  }
  return true;
}

bool ProfileManager::set_active(const std::string& user_id) {
  for (const auto& p : profiles_) {
    if (p.user_id == user_id) {
      active_id_ = user_id;
      return true;
    }
  }
  return false;
}

const UserProfile* ProfileManager::active() const {
  for (const auto& p : profiles_) {
    if (p.user_id == active_id_) return &p;
  }
  return nullptr;
}

}  // namespace ps5emu::kernel
