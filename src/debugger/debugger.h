// Debugger.
//
// A CPU debugger for the interpreter: breakpoints on guest RIP, single
// step, register/memory inspection. The same tooling real emulators use
// to bring up a game (shadPS4 and RPCS3 both have debuggers; this one is
// intentionally small). It works because the interpreter executes one
// instruction at a time — the JIT/native path will need its own hooks
// later (see docs/frontend.md).
#pragma once

#include <cstdint>
#include <set>
#include <string>

#include "cpu/cpu.h"
#include "memory/memory.h"

namespace ps5emu::debugger {

class Debugger {
 public:
  Debugger(cpu::Cpu& cpu, Memory& memory) : cpu_(cpu), mem_(memory) {}

  void add_breakpoint(uint64_t addr) { breakpoints_.insert(addr); }
  bool remove_breakpoint(uint64_t addr) { return breakpoints_.erase(addr) > 0; }
  bool has_breakpoint(uint64_t addr) const { return breakpoints_.count(addr) != 0; }
  const std::set<uint64_t>& breakpoints() const { return breakpoints_; }

  // Execute one instruction.
  cpu::StepResult step(std::string& error) { return cpu_.step(error); }

  // Run until a breakpoint is hit, the CPU halts/returns/faults, or
  // max_steps is reached. Returns true when a breakpoint stopped us.
  bool continue_until_breakpoint(uint64_t max_steps, cpu::StepResult& outcome,
                                 std::string& error);

  std::string dump_registers() const { return cpu_.dump_registers(); }

  // Hex dump of guest memory: 16 bytes per line with ASCII.
  std::string dump_memory(uint64_t addr, size_t size) const;

 private:
  cpu::Cpu& cpu_;
  Memory& mem_;
  std::set<uint64_t> breakpoints_;
};

// Simple interactive REPL (stdin/stdout): step, continue, break <addr>,
// regs, mem <addr> <size>, quit. Used by --debug in main.cpp.
void run_repl(Debugger& dbg);

}  // namespace ps5emu::debugger
