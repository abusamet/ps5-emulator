// ps5emu-gui entry point.
//
//   ps5emu-gui [--game <dir>] [--elf <file>] [--config <path>]
//              [--smoke-test] [--frames <n>]
//
// --smoke-test runs the interface headlessly under Xvfb: it scans the
// game directory, launches the first game found, renders N frames
// (default 90), prints "SMOKE OK ..." and exits 0. It exists so CI and
// this repo's CTest can prove the interface starts, lists games, and
// can launch the synthetic ELF end to end without a human or a GPU.
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "common/config.h"
#include "common/log.h"
#include "gui/gui.h"

namespace {
namespace fs = std::filesystem;

void print_usage(const char* prog) {
  std::cout << "ps5emu-gui — graphical frontend for the ps5emu PS5 emulator\n"
            << "Usage: " << prog << " [options]\n"
            << "  --game <dir>      Game directory to scan (default: from config)\n"
            << "  --elf <file>      Launch this ELF/SELF directly\n"
            << "  --config <path>   Config file (default ps5emu.ini)\n"
            << "  --user-dir <dir>  User data dir (default user/)\n"
            << "  --smoke-test      Headless run: launch first game, render N "
               "frames, exit\n"
            << "  --frames <n>      Frames for --smoke-test (default 90)\n"
            << "  --help            Show this help\n";
}

}  // namespace

int main(int argc, char** argv) {
  using namespace ps5emu;
  using namespace ps5emu::gui;
  Config cfg;
  std::string error;

  // GUI-only flags are stripped before the core arg parser sees them
  // (it rejects unknown options).
  bool smoke_test = false;
  int smoke_frames = 90;
  std::vector<std::string> filtered;
  filtered.push_back(argv[0]);
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--smoke-test") {
      smoke_test = true;
    } else if (arg == "--frames") {
      if (i + 1 >= argc) {
        std::cerr << "ps5emu-gui: missing value for --frames\n";
        return 1;
      }
      smoke_frames = std::stoi(argv[++i]);
    } else if (arg == "--help" || arg == "-h") {
      ::print_usage(argv[0]);
      return 0;
    } else {
      filtered.push_back(arg);
    }
  }
  std::vector<char*> fargv;
  for (auto& s : filtered) fargv.push_back(s.data());
  int fargc = static_cast<int>(fargv.size());
  if (!parse_args(fargc, fargv.data(), cfg, error)) {
    std::cerr << "ps5emu-gui: " << error << "\n";
    return 1;
  }
  if (!load_ini(cfg.config_path, cfg, error)) {
    std::cerr << "ps5emu-gui: " << error << "\n";
    return 1;
  }

  std::error_code ec;
  fs::create_directories(cfg.user_dir, ec);
  std::string gui_ini = (fs::path(cfg.user_dir) / "gui.ini").string();
  GuiSettings file_settings;
  file_settings.defaults();
  if (!file_settings.load(gui_ini, error)) {
    std::cerr << "ps5emu-gui: " << error << "\n";
    return 1;
  }
  // CLI flags win over the file for the game directory.
  if (!cfg.game_dir.empty()) file_settings.game_dir = cfg.game_dir;
  if (!cfg.user_dir.empty() && cfg.user_dir != "user") {
    file_settings.user_dir = cfg.user_dir;
  }
  file_settings.apply_to(cfg);

  set_log_level(cfg.log_level);
  if (!cfg.log_file.empty()) set_log_file(cfg.log_file);

  gui::Gui app(cfg, file_settings, smoke_test ? smoke_frames : 0);
  if (!app.init(error)) {
    std::cerr << "ps5emu-gui: " << error << "\n";
    return 1;
  }

  if (!cfg.elf_path.empty()) {
    if (!app.launch_file(cfg.elf_path)) return 1;
  } else if (smoke_test) {
    // Prove the whole path: scan -> select -> load -> step -> render.
    if (!app.smoke_launch_first()) {
      std::cerr << "ps5emu-gui: smoke test found no game to launch in "
                << file_settings.game_dir << "\n";
      app.shutdown();
      return 1;
    }
  }

  int code = app.run();
  app.shutdown();
  return code;
}
