// GUI settings.
//
// Global settings live in <user_dir>/gui.ini; per-game overrides live
// in <user_dir>/per-game/<title_id>.ini (frontend::PerGameConfig).
// Graphics settings mirror the fields in common::Config (resolution
// scale, FPS unlock, async shaders) plus the GUI-only ones (upscaler,
// vsync, volume, audio backend). Controller bindings are stored as
// SDL key names ("Space", "Up", "Return", ...) so the file stays
// human-readable and portable; gui.cpp converts them with
// SDL_GetScancodeFromName().
#pragma once

#include <map>
#include <string>

#include "common/config.h"
#include "gpu/upscale.h"

namespace ps5emu::gui {

// DualSense actions the user can bind. Sticks are always WASD/arrows in
// this version; the binding table covers buttons only.
inline const char* kBindableActions[] = {
    "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2",
    "Share", "Options", "L3", "R3", "PS", "Touchpad",
    "DPad Up", "DPad Down", "DPad Left", "DPad Right",
};
inline constexpr size_t kBindableActionCount = 18;

struct GuiSettings {
  // Graphics
  int resolution_scale = 1;  // 1-4
  gpu::UpscaleMethod upscaler = gpu::UpscaleMethod::kBilinear;
  bool vsync = true;
  bool fps_unlock = false;
  bool async_shaders = true;

  // Audio
  int volume = 80;                    // 0-100
  std::string audio_backend = "SDL";  // "SDL" or "none"

  // Paths
  std::string game_dir;
  std::string user_dir = "user";

  // Controls: DualSense action -> SDL key name.
  std::map<std::string, std::string> bindings;

  void defaults();
  // Validate + clamp (resolution 1-4, volume 0-100, unknown upscaler
  // names rejected). Returns false with `error` on an invalid value
  // that cannot be clamped (bad upscaler name, bad binding action).
  bool validate(std::string& error);

  bool save(const std::string& path, std::string& error) const;
  bool load(const std::string& path, std::string& error);

  // Push the graphics fields into the core Config struct.
  void apply_to(Config& cfg) const;
};

}  // namespace ps5emu::gui
