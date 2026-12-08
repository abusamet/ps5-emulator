// User profiles.
//
// The console supports multiple local users; games read the active
// user's id, display name, and language. This is a plain data model with
// file persistence — no PSN, no online services. Network/PSN emulation
// (shadPS4's shadNet, local multiplayer) is a separate, much larger
// project; see docs/system.md.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::kernel {

struct UserProfile {
  std::string user_id = "1";  // matches shadPS4's default user folder "1"
  std::string display_name = "Player";
  std::string language = "en";
};

class ProfileManager {
 public:
  explicit ProfileManager(std::string user_dir) : user_dir_(std::move(user_dir)) {}

  bool create(const UserProfile& profile, std::string& error);
  bool load_all(std::string& error);
  bool save(const UserProfile& profile, std::string& error) const;

  bool set_active(const std::string& user_id);
  const UserProfile* active() const;
  const std::vector<UserProfile>& all() const { return profiles_; }

 private:
  std::string profile_path(const std::string& user_id) const;

  std::string user_dir_;
  std::vector<UserProfile> profiles_;
  std::string active_id_ = "1";
};

}  // namespace ps5emu::kernel
