#include "gui/settings.h"

#include <fstream>
#include <sstream>

namespace ps5emu::gui {
namespace {

std::string trim(const std::string& s) {
  const char* ws = " \t\r\n";
  size_t b = s.find_first_not_of(ws);
  if (b == std::string::npos) return "";
  size_t e = s.find_last_not_of(ws);
  return s.substr(b, e - b + 1);
}

bool parse_bool(const std::string& s, bool& out) {
  if (s == "true" || s == "1" || s == "yes") { out = true; return true; }
  if (s == "false" || s == "0" || s == "no") { out = false; return true; }
  return false;
}

const char* kDefaultBindings[][2] = {
    {"Cross", "Z"},     {"Circle", "X"},    {"Square", "C"},  {"Triangle", "V"},
    {"L1", "Q"},        {"R1", "E"},        {"L2", "1"},      {"R2", "3"},
    {"Share", "Tab"},   {"Options", "Return"}, {"L3", "F"},   {"R3", "G"},
    {"PS", "Escape"},   {"Touchpad", "T"},
    {"DPad Up", "Up"},  {"DPad Down", "Down"}, {"DPad Left", "Left"}, {"DPad Right", "Right"},
};

}  // namespace

void GuiSettings::defaults() {
  resolution_scale = 1;
  upscaler = gpu::UpscaleMethod::kBilinear;
  vsync = true;
  fps_unlock = false;
  async_shaders = true;
  volume = 80;
  audio_backend = "SDL";
  game_dir.clear();
  user_dir = "user";
  bindings.clear();
  for (const auto& kv : kDefaultBindings) bindings[kv[0]] = kv[1];
}

bool GuiSettings::validate(std::string& error) {
  if (resolution_scale < 1) resolution_scale = 1;
  if (resolution_scale > 4) resolution_scale = 4;
  if (volume < 0) volume = 0;
  if (volume > 100) volume = 100;
  if (audio_backend != "SDL" && audio_backend != "none") {
    error = "unknown audio backend: " + audio_backend + " (want SDL or none)";
    return false;
  }
  for (const auto& kv : bindings) {
    bool known = false;
    for (size_t i = 0; i < kBindableActionCount; ++i) {
      if (kv.first == kBindableActions[i]) { known = true; break; }
    }
    if (!known) {
      error = "unknown bindable action: " + kv.first;
      return false;
    }
    if (kv.second.empty()) {
      error = "empty key binding for action: " + kv.first;
      return false;
    }
  }
  return true;
}

bool GuiSettings::save(const std::string& path, std::string& error) const {
  std::ofstream out(path);
  if (!out) {
    error = "cannot open settings file for writing: " + path;
    return false;
  }
  out << "# ps5emu-gui settings (written by the GUI; safe to edit by hand)\n";
  out << "[graphics]\n";
  out << "resolution_scale=" << resolution_scale << "\n";
  out << "upscaler=" << gpu::Upscaler::method_name(upscaler) << "\n";
  out << "vsync=" << (vsync ? "true" : "false") << "\n";
  out << "fps_unlock=" << (fps_unlock ? "true" : "false") << "\n";
  out << "async_shaders=" << (async_shaders ? "true" : "false") << "\n";
  out << "[audio]\n";
  out << "volume=" << volume << "\n";
  out << "audio_backend=" << audio_backend << "\n";
  out << "[paths]\n";
  out << "game_dir=" << game_dir << "\n";
  out << "user_dir=" << user_dir << "\n";
  out << "[controls]\n";
  for (const auto& kv : bindings) out << kv.first << "=" << kv.second << "\n";
  return out.good();
}

bool GuiSettings::load(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) return true;  // missing file: defaults apply
  std::string section;
  std::string line;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = line.substr(1, line.size() - 2);
      continue;
    }
    size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string key = trim(line.substr(0, eq));
    std::string value = trim(line.substr(eq + 1));
    try {
      if (section == "graphics") {
        if (key == "resolution_scale") resolution_scale = std::stoi(value);
        else if (key == "upscaler") {
          bool ok = false;
          for (auto m : {gpu::UpscaleMethod::kNone, gpu::UpscaleMethod::kNearest,
                         gpu::UpscaleMethod::kBilinear, gpu::UpscaleMethod::kFsr1,
                         gpu::UpscaleMethod::kDlss}) {
            if (value == gpu::Upscaler::method_name(m)) { upscaler = m; ok = true; }
          }
          if (!ok) { error = "unknown upscaler in settings: " + value; return false; }
        }
        else if (key == "vsync") parse_bool(value, vsync);
        else if (key == "fps_unlock") parse_bool(value, fps_unlock);
        else if (key == "async_shaders") parse_bool(value, async_shaders);
      } else if (section == "audio") {
        if (key == "volume") volume = std::stoi(value);
        else if (key == "audio_backend") audio_backend = value;
      } else if (section == "paths") {
        if (key == "game_dir") game_dir = value;
        else if (key == "user_dir") user_dir = value;
      } else if (section == "controls") {
        bindings[key] = value;
      }
    } catch (const std::exception&) {
      error = "bad value in settings file: " + key + "=" + value;
      return false;
    }
  }
  return validate(error);
}

void GuiSettings::apply_to(Config& cfg) const {
  cfg.resolution_scale = resolution_scale;
  cfg.fps_unlock = fps_unlock;
  cfg.async_shaders = async_shaders;
  cfg.game_dir = game_dir;
  cfg.user_dir = user_dir;
}

}  // namespace ps5emu::gui
