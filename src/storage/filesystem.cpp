#include "storage/filesystem.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace ps5emu::storage {
namespace {

// Normalise a guest path: collapse "." and ".." lexically, keep it
// absolute. Returns false if ".." would escape the root.
bool normalise(const std::string& path, std::string& out) {
  std::vector<std::string> parts;
  std::string cur;
  std::string p = path;
  for (size_t i = 0; i <= p.size(); ++i) {
    if (i == p.size() || p[i] == '/') {
      if (cur == "..") {
        if (parts.empty()) return false;
        parts.pop_back();
      } else if (!cur.empty() && cur != ".") {
        parts.push_back(cur);
      }
      cur.clear();
    } else {
      cur += p[i];
    }
  }
  out = "/";
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i) out += "/";
    out += parts[i];
  }
  return true;
}

}  // namespace

void VirtualFileSystem::mount(std::string guest_prefix, std::string host_dir) {
  if (guest_prefix.empty() || guest_prefix[0] != '/') guest_prefix = "/" + guest_prefix;
  while (guest_prefix.size() > 1 && guest_prefix.back() == '/') guest_prefix.pop_back();
  for (auto& m : mounts_) {
    if (m.guest_prefix == guest_prefix) {
      m.host_dir = host_dir;
      return;
    }
  }
  mounts_.push_back(Mount{guest_prefix, host_dir});
}

bool VirtualFileSystem::unmount(const std::string& guest_prefix) {
  for (auto it = mounts_.begin(); it != mounts_.end(); ++it) {
    if (it->guest_prefix == guest_prefix) {
      mounts_.erase(it);
      return true;
    }
  }
  return false;
}

bool VirtualFileSystem::resolve(const std::string& guest_path, std::string& host_path) const {
  std::string norm;
  if (!normalise(guest_path, norm)) return false;
  // Longest-prefix match so /app0/dlc beats /app0.
  const Mount* best = nullptr;
  for (const auto& m : mounts_) {
    if (norm == m.guest_prefix ||
        norm.rfind(m.guest_prefix + "/", 0) == 0) {
      if (best == nullptr || m.guest_prefix.size() > best->guest_prefix.size()) best = &m;
    }
  }
  if (best == nullptr) return false;
  std::string rest = norm.substr(best->guest_prefix.size());
  host_path = (fs::path(best->host_dir) / fs::path(rest.substr(rest.find_first_not_of('/'))))
                  .string();
  return true;
}

bool VirtualFileSystem::read_file(const std::string& guest_path,
                                  std::vector<uint8_t>& data, std::string& error) const {
  std::string host;
  if (!resolve(guest_path, host)) {
    error = "path not under any mount (or escapes it): " + guest_path;
    return false;
  }
  std::ifstream in(host, std::ios::binary | std::ios::ate);
  if (!in) {
    error = "cannot open file: " + guest_path;
    return false;
  }
  std::streamsize size = in.tellg();
  data.resize(static_cast<size_t>(size < 0 ? 0 : size));
  in.seekg(0, std::ios::beg);
  if (size > 0 && !in.read(reinterpret_cast<char*>(data.data()), size)) {
    error = "cannot read file: " + guest_path;
    return false;
  }
  return true;
}

bool VirtualFileSystem::file_exists(const std::string& guest_path) const {
  std::string host;
  if (!resolve(guest_path, host)) return false;
  return fs::exists(host);
}

}  // namespace ps5emu::storage
