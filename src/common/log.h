// Simple leveled logger: subsystem-tagged lines to stderr, optionally to a
// file. Used by every subsystem; keep it dependency-free.
//
// A sink hook lets the GUI log viewer (src/gui) receive every line without
// polling a file: set_log_sink() installs a callback that is invoked with
// the same (level, subsystem, message) triple. The sink runs on the
// caller's thread, so a GUI sink must only touch GUI-owned state from
// the GUI thread (the emulator runs its slices on the GUI thread).
#pragma once

#include <functional>
#include <string>

namespace ps5emu {

enum class LogLevel { Trace = 0, Debug, Info, Warn, Error };

void set_log_level(LogLevel level);
LogLevel log_level();
void set_log_file(const std::string& path);
bool log_level_from_string(const std::string& name, LogLevel& out);
const char* log_level_name(LogLevel level);

// Optional sink: called for every logged line (after the level filter).
using LogSink = std::function<void(LogLevel, const std::string&, const std::string&)>;
void set_log_sink(LogSink sink);

// Core entry point. Prefer the PS5EMU_LOG macro below.
void log(LogLevel level, const std::string& subsystem, const std::string& message);

}  // namespace ps5emu

#define PS5EMU_LOG(level, subsystem, message) \
  ::ps5emu::log(::ps5emu::LogLevel::level, subsystem, (message))
