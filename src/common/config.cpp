#include "common/config.h"

#include <fstream>
#include <iostream>
#include <sstream>

#include "common/log.h"

namespace ps5emu {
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

}  // namespace

void print_usage(const char* prog) {
  std::cout
      << "ps5emu — PlayStation 5 emulator (research build " << "0.1.0" << ")\n"
      << "Usage: " << prog << " [options]\n"
      << "  --elf <path>        Load an ELF or SELF file\n"
      << "  --game <dir>        Game directory (for --list-games)\n"
      << "  --dump              Print ELF/SELF info and exit\n"
      << "  --run               Execute from the entry point (interpreter)\n"
      << "  --debug             Interactive debugger REPL after loading\n"
      << "  --list-games        Scan --game dir and list found games\n"
      << "  --steps <n>         Max CPU steps for --run (default 1000000)\n"
      << "  --log-level <lvl>   trace|debug|info|warn|error (default info)\n"
      << "  --log-file <path>   Also write the log to a file\n"
      << "  --config <path>     Config file (default ps5emu.ini)\n"
      << "  --resolution <n>    Resolution scale 1-4 (stub until GPU lands)\n"
      << "  --fps-unlock        Remove the frame-rate cap\n"
      << "  --user-dir <dir>    User data dir (default user/)\n"
      << "  --help              Show this help\n";
}

bool load_ini(const std::string& path, Config& out, std::string& error) {
  std::ifstream in(path);
  if (!in) return true;  // missing config file is fine (defaults apply)
  std::string line;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
    size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string key = trim(line.substr(0, eq));
    std::string value = trim(line.substr(eq + 1));
    if (key == "log_level") {
      LogLevel lvl;
      if (log_level_from_string(value, lvl)) out.log_level = lvl;
    } else if (key == "log_file") {
      out.log_file = value;
    } else if (key == "max_steps") {
      out.max_steps = std::stoull(value);
    } else if (key == "resolution_scale") {
      out.resolution_scale = std::stoi(value);
    } else if (key == "fps_unlock") {
      parse_bool(value, out.fps_unlock);
    } else if (key == "async_shaders") {
      parse_bool(value, out.async_shaders);
    } else if (key == "user_dir") {
      out.user_dir = value;
    }
    // Unknown keys are ignored so old configs keep working.
  }
  return true;
}

bool parse_args(int argc, char** argv, Config& out, std::string& error) {
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    auto need_value = [&](std::string& dst) -> bool {
      if (i + 1 >= argc) {
        error = "missing value for " + arg;
        return false;
      }
      dst = argv[++i];
      return true;
    };
    if (arg == "--help" || arg == "-h") {
      print_usage(argv[0]);
      std::exit(0);
    } else if (arg == "--elf") {
      if (!need_value(out.elf_path)) return false;
    } else if (arg == "--game") {
      if (!need_value(out.game_dir)) return false;
    } else if (arg == "--dump") {
      out.dump = true;
    } else if (arg == "--run") {
      out.run = true;
    } else if (arg == "--debug") {
      out.debug = true;
    } else if (arg == "--list-games") {
      out.list_games = true;
    } else if (arg == "--steps") {
      std::string v;
      if (!need_value(v)) return false;
      out.max_steps = std::stoull(v);
    } else if (arg == "--log-level") {
      std::string v;
      if (!need_value(v)) return false;
      if (!log_level_from_string(v, out.log_level)) {
        error = "unknown log level: " + v;
        return false;
      }
    } else if (arg == "--log-file") {
      if (!need_value(out.log_file)) return false;
    } else if (arg == "--config") {
      if (!need_value(out.config_path)) return false;
    } else if (arg == "--resolution") {
      std::string v;
      if (!need_value(v)) return false;
      out.resolution_scale = std::stoi(v);
    } else if (arg == "--fps-unlock") {
      out.fps_unlock = true;
    } else if (arg == "--user-dir") {
      if (!need_value(out.user_dir)) return false;
    } else {
      error = "unknown option: " + arg;
      return false;
    }
  }
  return true;
}

}  // namespace ps5emu
