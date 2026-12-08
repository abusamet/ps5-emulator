// Save data.
//
// Games store progress under a per-title directory. shadPS4 keeps saves
// per game serial under user/savedata/<user>/<CUSA...>/; this project
// follows the same layout so saves stay portable and human-readable.
//
// Layout: <user_dir>/savedata/<user_id>/<title_id>/<slot>/...
// A slot is a directory; files inside it are the game's save files,
// stored verbatim. The manager only does file I/O — it does not parse
// save formats (those are per-game).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::kernel {

class SaveData {
 public:
  SaveData(std::string user_dir, std::string user_id, std::string title_id)
      : user_dir_(std::move(user_dir)),
        user_id_(std::move(user_id)),
        title_id_(std::move(title_id)) {}

  // Write `data` as file `name` inside `slot`. Creates dirs as needed.
  bool save(const std::string& slot, const std::string& name,
            const std::vector<uint8_t>& data, std::string& error);
  bool load(const std::string& slot, const std::string& name,
            std::vector<uint8_t>& data, std::string& error) const;
  bool exists(const std::string& slot, const std::string& name) const;
  bool remove_slot(const std::string& slot, std::string& error);
  std::vector<std::string> list_slots() const;
  std::vector<std::string> list_files(const std::string& slot) const;

  std::string slot_path(const std::string& slot) const;

 private:
  std::string user_dir_;
  std::string user_id_;
  std::string title_id_;
};

}  // namespace ps5emu::kernel
