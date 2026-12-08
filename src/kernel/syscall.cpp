#include "kernel/syscall.h"

#include "common/log.h"

namespace ps5emu::kernel {

const char* SyscallTable::name(uint64_t num) {
  switch (num) {
    case kSysExit: return "exit";
    case kSysRead: return "read";
    case kSysWrite: return "write";
    case kSysOpen: return "open";
    case kSysClose: return "close";
    case kSysGetpid: return "getpid";
    case kSysIoctl: return "ioctl";
    case kSysMmap: return "mmap";
    default: return "unknown";
  }
}

bool SyscallTable::is_known(uint64_t num) {
  switch (num) {
    case kSysExit:
    case kSysRead:
    case kSysWrite:
    case kSysOpen:
    case kSysClose:
    case kSysGetpid:
    case kSysIoctl:
    case kSysMmap:
      return true;
    default:
      return false;
  }
}

SyscallResult SyscallTable::dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3,
                                     uint64_t a4, uint64_t a5, uint64_t a6) {
  (void)a1; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
  SyscallResult r;
  if (!is_known(num)) {
    r.message = std::string("unknown syscall ") + std::to_string(num);
    PS5EMU_LOG(Debug, "syscall", r.message);
    return r;
  }
  // Known number, no handler yet.
  r.message = std::string("syscall ") + name(num) + " (" + std::to_string(num) +
              ") not implemented yet";
  PS5EMU_LOG(Debug, "syscall", r.message);
  return r;
}

}  // namespace ps5emu::kernel
