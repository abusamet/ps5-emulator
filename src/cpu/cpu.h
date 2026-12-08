// x86-64 CPU interpreter skeleton.
//
// The PS5 CPU is an AMD Zen 2 x86-64 chip — the same ISA as the host PC.
// That is the single biggest advantage PS5 emulation has over PS3 (Cell):
// guest code does not need cross-ISA translation. The long-term plan is
// native execution / JIT recompilation (see cpu/jit.h and docs/cpu-jit.md).
// This interpreter is the starting point: a correct, slow, debuggable
// execution path used for bring-up, testing, and the debugger.
//
// Implemented so far: NOP, HLT, RET, PUSH/POP r64, MOV r64,imm64,
// MOV r64,r64, ADD/SUB (imm32 and imm8), XOR r64,r64, CMP, INC/DEC,
// JMP/CALL (rel8/rel32), JE/JNE. Unknown opcodes fault with a clear error.
#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "memory/memory.h"

namespace ps5emu::cpu {

// rflags bits we track.
constexpr uint64_t kFlagCf = 1ULL << 0;
constexpr uint64_t kFlagZf = 1ULL << 6;
constexpr uint64_t kFlagSf = 1ULL << 7;
constexpr uint64_t kFlagOf = 1ULL << 11;

struct Registers {
  std::array<uint64_t, 16> gpr{};  // rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8-r15
  uint64_t rip = 0;
  uint64_t rflags = 0;

  uint64_t& rax() { return gpr[0]; }
  uint64_t& rcx() { return gpr[1]; }
  uint64_t& rdx() { return gpr[2]; }
  uint64_t& rbx() { return gpr[3]; }
  uint64_t& rsp() { return gpr[4]; }
  uint64_t& rbp() { return gpr[5]; }
  uint64_t& rsi() { return gpr[6]; }
  uint64_t& rdi() { return gpr[7]; }
  uint64_t rax() const { return gpr[0]; }
  uint64_t rsp() const { return gpr[4]; }
};

enum class StepResult { kOk, kHalted, kReturned, kFault };

class Cpu {
 public:
  explicit Cpu(Memory& memory) : mem_(memory) {}

  void reset(uint64_t entry, uint64_t stack_top);
  StepResult step(std::string& error);
  // Run until halt/return/fault or max_steps. Returns steps executed.
  uint64_t run(uint64_t max_steps, StepResult& outcome, std::string& error);

  const Registers& regs() const { return regs_; }
  Registers& regs() { return regs_; }
  uint64_t steps() const { return steps_; }

  std::string dump_registers() const;

 private:
  bool fetch(uint64_t addr, uint8_t* dst, size_t size, std::string& error);
  bool push64(uint64_t value, std::string& error);
  bool pop64(uint64_t& value, std::string& error);
  void set_flags_add(uint64_t a, uint64_t b, uint64_t result);
  void set_flags_sub(uint64_t a, uint64_t b, uint64_t result);
  void set_flags_logic(uint64_t result);
  bool get_zf() const { return (regs_.rflags & kFlagZf) != 0; }

  Memory& mem_;
  Registers regs_;
  uint64_t steps_ = 0;
};

}  // namespace ps5emu::cpu
