// Virtual filesystem.
//
// Games expect the Orbis layout: /app0 (the game itself), /savedata,
// /system, /user, /hostapp... The emulator maps each guest path prefix
// to a host directory. Reads/writes go through this mapping so a game
// can never touch host files outside its mounts — path traversal (".."
// escaping a mount) is rejected.
//
// This is the same idea as shadPS4's virtual file system, which maps
// the game folder into the PS4 directory layout and layers updates on
// top. Update layering (base game + patch PKG overlaid) is future work.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::storage {

struct Mount {
  std::string guest_prefix;  // e.g. "/app0"
  std::string host_dir;      // e.g. "/home/user/games/CUSA12345"
};

class VirtualFileSystem {
 public:
  void mount(std::string guest_prefix, std::string host_dir);
  bool unmount(const std::string& guest_prefix);

  // Resolve a guest absolute path to a host path. Returns false when
  // the path is not under any mount or tries to escape it.
  bool resolve(const std::string& guest_path, std::string& host_path) const;

  bool read_file(const std::string& guest_path, std::vector<uint8_t>& data,
                 std::string& error) const;
  bool file_exists(const std::string& guest_path) const;
  const std::vector<Mount>& mounts() const { return mounts_; }

 private:
  std::vector<Mount> mounts_;
};

}  // namespace ps5emu::storage
