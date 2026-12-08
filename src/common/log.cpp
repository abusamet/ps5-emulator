#include "common/log.h"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>

namespace ps5emu {
namespace {

LogLevel g_level = LogLevel::Info;
std::ofstream g_file;
std::mutex g_mutex;
LogSink g_sink;

}  // namespace

void set_log_level(LogLevel level) { g_level = level; }
LogLevel log_level() { return g_level; }

void set_log_sink(LogSink sink) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_sink = std::move(sink);
}

void set_log_file(const std::string& path) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_file.open(path, std::ios::app);
}

bool log_level_from_string(const std::string& name, LogLevel& out) {
  if (name == "trace") { out = LogLevel::Trace; return true; }
  if (name == "debug") { out = LogLevel::Debug; return true; }
  if (name == "info") { out = LogLevel::Info; return true; }
  if (name == "warn") { out = LogLevel::Warn; return true; }
  if (name == "error") { out = LogLevel::Error; return true; }
  return false;
}

const char* log_level_name(LogLevel level) {
  switch (level) {
    case LogLevel::Trace: return "TRACE";
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info: return "INFO";
    case LogLevel::Warn: return "WARN";
    case LogLevel::Error: return "ERROR";
  }
  return "?";
}

void log(LogLevel level, const std::string& subsystem, const std::string& message) {
  if (level < g_level) return;
  auto now = std::chrono::system_clock::now();
  std::time_t t = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  std::ostringstream line;
  line << std::put_time(&tm, "%H:%M:%S") << " [" << log_level_name(level) << "] "
       << subsystem << ": " << message << "\n";
  std::lock_guard<std::mutex> lock(g_mutex);
  std::cerr << line.str();
  if (g_file.is_open()) g_file << line.str();
  if (g_sink) g_sink(level, subsystem, message);
}

}  // namespace ps5emu
