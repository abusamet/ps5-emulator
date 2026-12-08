// JIT / native-execution design (see docs/cpu-jit.md for the full design).
//
// Why this matters: the PS5 CPU is x86-64, the same ISA as a PC. In
// principle guest code can run directly on the host CPU — no cross-ISA
// lifting like PS3's Cell. shadPS4 exploits exactly this: its CPU is "not
// emulated", guest code runs natively, and the emulator's real work is the
// OS/API layer and the GPU.
//
// This module is the honest starting point:
//   - a tiny IR (intermediate representation) the interpreter's decoder
//     can lift guest instructions into (`lift()` — working, tested),
//   - a block cache with lookup/invalidate (working data structures),
//   - a `compile()` entry point that is a stub: real native code
//     generation is a large, separate project (register allocation,
//     syscall trampolines, memory-access patching, exception handling).
// Nothing here claims to execute guest code natively yet.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ps5emu::cpu {

// Minimal IR: one lifted guest instruction.
enum class IrOp {
  kNop,
  kMovImm,    // dst = imm64
  kMovReg,    // dst = src
  kAddImm,    // dst += imm (sign-extended)
  kSubImm,    // dst -= imm
  kXorReg,    // dst ^= src
  kCmpImm,    // compare dst with imm (sets flags)
  kPush,      // push src
  kPop,       // pop -> dst
  kJmp,       // unconditional jump to absolute guest address
  kCall,      // call absolute guest address
  kRet,       // return
  kHalt,      // stop execution
  kUnknown,   // could not lift (falls back to the interpreter)
};

struct IrInstr {
  IrOp op = IrOp::kUnknown;
  uint8_t dst = 0;   // destination register index (0-15)
  uint8_t src = 0;   // source register index (0-15)
  uint64_t imm = 0;  // immediate / absolute target
  uint64_t guest_addr = 0;
  uint8_t size = 0;  // guest instruction length in bytes
};

struct JitBlock {
  uint64_t guest_addr = 0;
  std::vector<IrInstr> ir;
  bool compiled = false;  // false until a real code generator exists
};

enum class JitStatus { kOk, kNotImplemented, kLiftFailed };

class Jit {
 public:
  // Lift a byte range of guest code into IR. Only the opcodes the
  // interpreter supports can be lifted; anything else becomes kUnknown
  // and the block falls back to interpretation.
  static std::vector<IrInstr> lift(const uint8_t* bytes, size_t size, uint64_t base_addr);

  // "Compile" a block: today this only lifts and caches the IR. Native
  // code generation is not implemented (see docs/cpu-jit.md).
  JitStatus compile(uint64_t guest_addr, const uint8_t* bytes, size_t size);

  const JitBlock* lookup(uint64_t guest_addr) const;
  void invalidate(uint64_t guest_addr);
  void invalidate_all();
  size_t block_count() const { return blocks_.size(); }

 private:
  std::unordered_map<uint64_t, JitBlock> blocks_;
};

}  // namespace ps5emu::cpu
