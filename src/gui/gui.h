// Graphical frontend — Dear ImGui + SDL2 + OpenGL 3.3.
//
// Why this stack (see docs/gui.md): SDL2 is the dependency the
// environment already has, ImGui is MIT and vendored under
// third_party/imgui (the standard choice for emulator debug UIs), and
// the whole thing builds with the same CMake as the core. Qt would
// have been the shadPS4-style choice, but no Qt dev packages exist in
// this environment. If OpenGL context creation fails (headless or
// driver-less machine), the GUI falls back to SDL_Renderer.
//
// The GUI runs the emulator on its own thread — the GUI thread — in
// slices (EmuSession::run_slice), so the interface stays responsive
// while a game runs. There is no worker thread and no locking.
#pragma once

#include <string>
#include <vector>

#include <SDL.h>

#include "common/config.h"
#include "compat/compatdb.h"
#include "frontend/gamelist.h"
#include "frontend/pergame.h"
#include "gui/session.h"
#include "gui/settings.h"
#include "gui/state.h"

namespace ps5emu::gui {

class Gui {
 public:
  // max_frames: 0 = run until the user quits; > 0 = exit after that
  // many frames (used by --smoke-test under Xvfb).
  Gui(Config cfg, GuiSettings settings, int max_frames = 0);

  bool init(std::string& error);
  // Runs the main loop. Returns the process exit code (0 = clean quit
  // or smoke test passed). Prints "SMOKE OK ..." on stdout in smoke
  // mode.
  int run();
  void shutdown();

  GuiState& state() { return state_; }
  const GuiState& state() const { return state_; }

  // Scan the game directory into the library (also done at startup).
  void rescan_library();

  // Launch the selected game: load its eboot.bin into the session and
  // start it. Returns false (and logs the reason) on failure.
  bool launch_selected();

  // Launch an arbitrary ELF/SELF file (used by --elf). The session's
  // title id becomes the file stem.
  bool launch_file(const std::string& path);

  // Smoke test helper: select the first game in the library and launch
  // it. Returns false when the library is empty or the launch fails.
  bool smoke_launch_first();

 private:
  void draw_menu_bar();
  void draw_library();
  void draw_emulation();
  void draw_settings();
  void draw_controls();
  void draw_compat();
  void draw_log();
  void draw_pause_menu();
  void draw_osd();

  void step_session();  // one frame of guest execution + OSD update
  void poll_controller();  // refresh the connected-controller display
  void handle_key_for_capture(const SDL_KeyboardEvent& key);

  Config cfg_;
  GuiSettings settings_;
  GuiState state_;
  EmuSession session_;
  frontend::GameList library_;
  compat::CompatDb compat_;
  frontend::PerGameConfig pergame_;
  frontend::PerGameSettings pergame_settings_;
  bool pergame_loaded_ = false;

  SDL_Window* window_ = nullptr;
  SDL_GLContext gl_context_ = nullptr;
  SDL_Renderer* renderer_ = nullptr;  // fallback when GL is unavailable
  bool use_gl_ = true;
  bool running_ = false;
  int max_frames_ = 0;
  int frame_count_ = 0;
  double frame_dt_ = 0.0;

  std::string controller_name_;
  uint32_t controller_buttons_ = 0;  // live SDL game-controller buttons
  std::string launch_error_;
  char search_buf_[128] = {};
};

}  // namespace ps5emu::gui
