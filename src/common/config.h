// Configuration: CLI flags plus an optional INI-style config file.
// Global settings live here; per-game overrides live in frontend/pergame.h.
#pragma once

#include <cstdint>
#include <string>

#include "common/log.h"

namespace ps5emu {

struct Config {
  std::string elf_path;       // --elf <path> (ELF or SELF file to load)
  std::string game_dir;       // --game <dir> (scan/list a game directory)
  std::string config_path = "ps5emu.ini";
  bool dump = false;          // --dump: print ELF/SELF info and exit
  bool run = false;           // --run: execute from the entry point
  bool debug = false;         // --debug: interactive debugger REPL
  bool list_games = false;    // --list-games: scan a directory and exit
  uint64_t max_steps = 1000000;
  LogLevel log_level = LogLevel::Info;
  std::string log_file;

  // Graphics / performance (see docs/gpu-translation.md, docs/performance.md)
  int resolution_scale = 1;   // 1 = native, 2 = 2x, ... (stub until GPU lands)
  bool fps_unlock = false;    // remove the frame-rate cap (patch-based)
  bool async_shaders = true;  // compile shaders on worker threads

  // Paths
  std::string user_dir = "user";  // saves, trophies, profiles, compat db
};

bool parse_args(int argc, char** argv, Config& out, std::string& error);
bool load_ini(const std::string& path, Config& out, std::string& error);
void print_usage(const char* prog);

}  // namespace ps5emu
