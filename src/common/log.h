// Simple leveled logger: subsystem-tagged lines to stderr, optionally to a
// file. Used by every subsystem; keep it dependency-free.
#pragma once

#include <string>

namespace ps5emu {

enum class LogLevel { Trace = 0, Debug, Info, Warn, Error };

void set_log_level(LogLevel level);
LogLevel log_level();
void set_log_file(const std::string& path);
bool log_level_from_string(const std::string& name, LogLevel& out);
const char* log_level_name(LogLevel level);

// Core entry point. Prefer the PS5EMU_LOG macro below.
void log(LogLevel level, const std::string& subsystem, const std::string& message);

}  // namespace ps5emu

#define PS5EMU_LOG(level, subsystem, message) \
  ::ps5emu::log(::ps5emu::LogLevel::level, subsystem, (message))
