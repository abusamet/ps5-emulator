#include "compat/patches.h"

#include <sstream>

#include "common/log.h"

namespace ps5emu::compat {
namespace {

std::string trim(const std::string& s) {
  const char* ws = " \t\r\n";
  size_t b = s.find_first_not_of(ws);
  if (b == std::string::npos) return "";
  size_t e = s.find_last_not_of(ws);
  return s.substr(b, e - b + 1);
}

bool parse_hex_u64(const std::string& s, uint64_t& out) {
  try {
    size_t used = 0;
    out = std::stoull(s, &used, 0);
    return used == s.size();
  } catch (...) {
    return false;
  }
}

bool parse_hex_bytes(const std::string& s, std::vector<uint8_t>& out) {
  std::string hex;
  for (char c : s) {
    if (c != ' ' && c != '\t') hex += c;
  }
  if (hex.size() % 2 != 0) return false;
  if (hex.rfind("0x", 0) == 0 || hex.rfind("0X", 0) == 0) hex = hex.substr(2);
  if (hex.size() % 2 != 0) return false;
  out.clear();
  for (size_t i = 0; i < hex.size(); i += 2) {
    try {
      out.push_back(static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    } catch (...) {
      return false;
    }
  }
  return true;
}

std::vector<uint8_t> to_le_bytes(uint64_t v, size_t n) {
  std::vector<uint8_t> out(n);
  for (size_t i = 0; i < n; ++i) out[i] = static_cast<uint8_t>(v >> (8 * i));
  return out;
}

}  // namespace

bool parse_patch_file(const std::string& text, PatchFile& out, std::string& error) {
  out = PatchFile{};
  std::istringstream in(text);
  std::string line;
  Patch cur;
  bool in_patch = false;
  auto finish = [&]() -> bool {
    if (!in_patch) return true;
    if (cur.original.empty() || cur.patched.empty()) {
      error = "patch '" + cur.title + "' is missing original/patched bytes";
      return false;
    }
    if (cur.original.size() != cur.patched.size()) {
      error = "patch '" + cur.title + "': original and patched lengths differ";
      return false;
    }
    out.patches.push_back(std::move(cur));
    cur = Patch{};
    in_patch = false;
    return true;
  };
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty()) continue;
    if (line[0] == '#') {
      // "# CUSA12345 Game Title" header
      std::string rest = trim(line.substr(1));
      size_t sp = rest.find(' ');
      if (sp != std::string::npos && out.title_id.empty()) {
        out.title_id = rest.substr(0, sp);
        out.game_title = trim(rest.substr(sp + 1));
      }
      continue;
    }
    if (line == "[patch]") {
      if (!finish()) return false;
      in_patch = true;
      continue;
    }
    if (!in_patch) continue;
    size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string key = trim(line.substr(0, eq));
    std::string value = trim(line.substr(eq + 1));
    if (key == "title") cur.title = value;
    else if (key == "author") cur.author = value;
    else if (key == "address") {
      if (!parse_hex_u64(value, cur.address)) {
        error = "bad address: " + value;
        return false;
      }
    } else if (key == "type") {
      if (value == "byte") cur.type = PatchType::kByte;
      else if (value == "word") cur.type = PatchType::kWord;
      else if (value == "dword") cur.type = PatchType::kDword;
      else if (value == "qword") cur.type = PatchType::kQword;
      else if (value == "bytes") cur.type = PatchType::kBytes;
      else {
        error = "unknown patch type: " + value;
        return false;
      }
    } else if (key == "original" || key == "patched") {
      uint64_t v = 0;
      std::vector<uint8_t>* dst = key == "original" ? &cur.original : &cur.patched;
      // A plain integer is interpreted as a fixed-width value per the
      // patch type; a byte list (with spaces / "0x.." prefix) is taken
      // verbatim. Note: this is decided by the caller storing the type
      // first — for `bytes` type, hex lists are expected.
      if (value.find(' ') != std::string::npos || value.size() > 18) {
        if (!parse_hex_bytes(value, *dst)) {
          error = "bad " + key + " bytes: " + value;
          return false;
        }
      } else if (parse_hex_u64(value, v)) {
        size_t n = 1;
        switch (cur.type) {
          case PatchType::kByte: n = 1; break;
          case PatchType::kWord: n = 2; break;
          case PatchType::kDword: n = 4; break;
          case PatchType::kQword: n = 8; break;
          case PatchType::kBytes: n = 0; break;
        }
        if (n == 0) {
          error = "bytes-type patch needs a hex byte list for " + key;
          return false;
        }
        *dst = to_le_bytes(v, n);
      } else {
        error = "bad " + key + " value: " + value;
        return false;
      }
    }
  }
  return finish();
}

bool check_patch(const Memory& mem, const Patch& patch, std::string& error) {
  std::vector<uint8_t> cur(patch.original.size());
  if (cur.empty()) {
    error = "patch has no original bytes";
    return false;
  }
  if (!mem.read(patch.address, cur.data(), cur.size())) {
    error = "patch address not mapped";
    return false;
  }
  if (cur != patch.original) {
    error = "original bytes do not match (wrong game version?)";
    return false;
  }
  return true;
}

bool apply_patch(Memory& mem, const Patch& patch, std::string& error) {
  if (!check_patch(mem, patch, error)) return false;
  if (!mem.write(patch.address, patch.patched.data(), patch.patched.size())) {
    error = "cannot write patched bytes";
    return false;
  }
  std::ostringstream msg;
  msg << "applied patch '" << patch.title << "' at 0x" << std::hex << patch.address;
  PS5EMU_LOG(Info, "patch", msg.str());
  return true;
}

}  // namespace ps5emu::compat
