// Orbis OS syscall HLE.
//
// Orbis OS is a FreeBSD derivative, and its syscall layer starts from
// FreeBSD's numbers. The table below is the small set of base FreeBSD
// numbers this project recognises (public FreeBSD ABI); Orbis adds its
// own syscalls in higher ranges (sceKernel* services), which are largely
// undocumented publicly and are a research task — see docs/system.md.
//
// HLE means: instead of running Sony's kernel, the emulator implements
// each syscall itself. dispatch() currently returns "not implemented"
// for everything — the table and the plumbing are real, the
// implementations come one syscall at a time.
#pragma once

#include <cstdint>
#include <string>

namespace ps5emu::kernel {

// Base FreeBSD syscall numbers (public FreeBSD ABI).
constexpr uint64_t kSysExit = 1;
constexpr uint64_t kSysRead = 3;
constexpr uint64_t kSysWrite = 4;
constexpr uint64_t kSysOpen = 5;
constexpr uint64_t kSysClose = 6;
constexpr uint64_t kSysGetpid = 20;
constexpr uint64_t kSysIoctl = 54;
constexpr uint64_t kSysMmap = 477;

struct SyscallResult {
  int64_t value = 0;       // return value on success
  bool implemented = false;
  std::string message;     // set when not implemented
};

class SyscallTable {
 public:
  static const char* name(uint64_t num);
  static bool is_known(uint64_t num);

  // Dispatch a syscall with six arguments (System V / FreeBSD style).
  // Today every call returns implemented=false; real handlers land here
  // one at a time (start with write/exit, which homebrew needs first).
  SyscallResult dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3,
                         uint64_t a4, uint64_t a5, uint64_t a6);
};

}  // namespace ps5emu::kernel
