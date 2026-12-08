#include "kernel/savedata.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace ps5emu::kernel {

std::string SaveData::slot_path(const std::string& slot) const {
  return (fs::path(user_dir_) / "savedata" / user_id_ / title_id_ / slot).string();
}

bool SaveData::save(const std::string& slot, const std::string& name,
                    const std::vector<uint8_t>& data, std::string& error) {
  std::error_code ec;
  fs::path dir = slot_path(slot);
  fs::create_directories(dir, ec);
  if (ec) {
    error = "cannot create save directory: " + ec.message();
    return false;
  }
  std::ofstream out(dir / name, std::ios::binary);
  if (!out) {
    error = "cannot open save file for writing";
    return false;
  }
  if (!data.empty())
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
  return out.good();
}

bool SaveData::load(const std::string& slot, const std::string& name,
                    std::vector<uint8_t>& data, std::string& error) const {
  std::ifstream in(fs::path(slot_path(slot)) / name, std::ios::binary | std::ios::ate);
  if (!in) {
    error = "save file not found";
    return false;
  }
  std::streamsize size = in.tellg();
  data.resize(static_cast<size_t>(size < 0 ? 0 : size));
  in.seekg(0, std::ios::beg);
  if (size > 0 && !in.read(reinterpret_cast<char*>(data.data()), size)) {
    error = "cannot read save file";
    return false;
  }
  return true;
}

bool SaveData::exists(const std::string& slot, const std::string& name) const {
  return fs::exists(fs::path(slot_path(slot)) / name);
}

bool SaveData::remove_slot(const std::string& slot, std::string& error) {
  std::error_code ec;
  fs::remove_all(slot_path(slot), ec);
  if (ec) {
    error = "cannot remove save slot: " + ec.message();
    return false;
  }
  return true;
}

std::vector<std::string> SaveData::list_slots() const {
  std::vector<std::string> out;
  fs::path base = fs::path(user_dir_) / "savedata" / user_id_ / title_id_;
  std::error_code ec;
  if (!fs::exists(base, ec)) return out;
  for (const auto& e : fs::directory_iterator(base, ec)) {
    if (e.is_directory()) out.push_back(e.path().filename().string());
  }
  return out;
}

std::vector<std::string> SaveData::list_files(const std::string& slot) const {
  std::vector<std::string> out;
  std::error_code ec;
  fs::path dir = slot_path(slot);
  if (!fs::exists(dir, ec)) return out;
  for (const auto& e : fs::directory_iterator(dir, ec)) {
    if (e.is_regular_file()) out.push_back(e.path().filename().string());
  }
  return out;
}

}  // namespace ps5emu::kernel
