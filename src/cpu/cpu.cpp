#include "cpu/cpu.h"

#include <cstring>
#include <sstream>

#include "common/bytes.h"
#include "common/log.h"

namespace ps5emu::cpu {
namespace {

// Register index order: rax rcx rdx rbx rsp rbp rsi rdi r8..r15.
const char* kRegNames[16] = {"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
                             "r8",  "r9",  "r10", "r11", "r12", "r13", "r14", "r15"};

}  // namespace

void Cpu::reset(uint64_t entry, uint64_t stack_top) {
  regs_ = Registers{};
  regs_.rip = entry;
  regs_.rsp() = stack_top;
  steps_ = 0;
}

bool Cpu::fetch(uint64_t addr, uint8_t* dst, size_t size, std::string& error) {
  if (!mem_.read(addr, dst, size)) {
    std::ostringstream ss;
    ss << "instruction fetch fault at 0x" << std::hex << addr;
    error = ss.str();
    return false;
  }
  return true;
}

bool Cpu::push64(uint64_t value, std::string& error) {
  regs_.rsp() -= 8;
  uint8_t buf[8];
  write_le64(buf, value);
  if (!mem_.write(regs_.rsp(), buf, 8)) {
    error = "stack push fault";
    return false;
  }
  return true;
}

bool Cpu::pop64(uint64_t& value, std::string& error) {
  uint8_t buf[8];
  if (!mem_.read(regs_.rsp(), buf, 8)) {
    error = "stack pop fault";
    return false;
  }
  value = read_le64(buf);
  regs_.rsp() += 8;
  return true;
}

void Cpu::set_flags_add(uint64_t a, uint64_t b, uint64_t result) {
  regs_.rflags &= ~(kFlagCf | kFlagZf | kFlagSf | kFlagOf);
  if (result == 0) regs_.rflags |= kFlagZf;
  if (result >> 63) regs_.rflags |= kFlagSf;
  if (result < a) regs_.rflags |= kFlagCf;  // unsigned overflow
  // Signed overflow: same-sign operands, different-sign result.
  if (((a ^ result) & (b ^ result)) >> 63) regs_.rflags |= kFlagOf;
}

void Cpu::set_flags_sub(uint64_t a, uint64_t b, uint64_t result) {
  regs_.rflags &= ~(kFlagCf | kFlagZf | kFlagSf | kFlagOf);
  if (result == 0) regs_.rflags |= kFlagZf;
  if (result >> 63) regs_.rflags |= kFlagSf;
  if (a < b) regs_.rflags |= kFlagCf;  // borrow
  if (((a ^ b) & (a ^ result)) >> 63) regs_.rflags |= kFlagOf;
}

void Cpu::set_flags_logic(uint64_t result) {
  regs_.rflags &= ~(kFlagCf | kFlagZf | kFlagSf | kFlagOf);
  if (result == 0) regs_.rflags |= kFlagZf;
  if (result >> 63) regs_.rflags |= kFlagSf;
}

std::string Cpu::dump_registers() const {
  std::ostringstream ss;
  ss << std::hex;
  for (int i = 0; i < 16; ++i) {
    ss << kRegNames[i] << "=0x" << regs_.gpr[i] << " ";
    if (i == 7) ss << "\n";
  }
  ss << "\nrip=0x" << regs_.rip << " rflags=0x" << regs_.rflags << " steps=" << std::dec
     << steps_;
  return ss.str();
}

StepResult Cpu::step(std::string& error) {
  // Fetch the whole instruction window in ONE memory access: the
  // longest x86-64 instruction is 15 bytes, and almost every
  // instruction sits inside a single page. The old code fetched byte
  // by byte (one page-table lookup per byte). When the window does
  // not fit in one page, fall back to the slow path below — the
  // `need()` lambda fetches the missing bytes one at a time, exactly
  // as before, so fault behaviour at page boundaries is unchanged.
  uint8_t buf[16];
  uint64_t pc = regs_.rip;
  size_t fetched = 0;
  if (const uint8_t* window = mem_.data_ptr(pc, 15, Perm::kRead)) {
    std::memcpy(buf, window, 15);
    fetched = 15;
  } else if (!fetch(pc, buf, 1, error)) {
    return StepResult::kFault;
  } else {
    fetched = 1;
  }

  uint8_t b0 = buf[0];
  // REX prefix: 0x40-0x4F. We honour W (64-bit operand) and B (reg ext).
  bool rex = false, rex_w = false, rex_b = false;
  size_t pos = 0;
  if (b0 >= 0x40 && b0 <= 0x4F) {
    rex = true;
    rex_w = (b0 & 0x08) != 0;
    rex_b = (b0 & 0x01) != 0;
    if (fetched < 2 && !fetch(pc + 1, buf + 1, 1, error)) {
      return StepResult::kFault;
    }
    if (fetched < 2) fetched = 2;
    b0 = buf[1];
    pos = 1;
  }
  (void)rex;
  (void)rex_w;

  // Fetch the next `n` bytes AFTER the opcode (buf[pos] is the opcode).
  // Fast path: they are already in the window.
  auto need = [&](size_t n) -> bool {
    if (pos + 1 + n <= fetched) return true;
    if (!fetch(pc + pos + 1, buf + pos + 1, n, error)) return false;
    fetched = pos + 1 + n;
    return true;
  };

  // Single-byte opcodes (no REX needed).
  switch (b0) {
    case 0x90:  // NOP
      regs_.rip = pc + pos + 1;
      ++steps_;
      return StepResult::kOk;
    case 0xF4:  // HLT
      regs_.rip = pc + pos + 1;
      ++steps_;
      return StepResult::kHalted;
    case 0xC3: {  // RET
      uint64_t target;
      if (!pop64(target, error)) return StepResult::kFault;
      regs_.rip = target;
      ++steps_;
      return StepResult::kReturned;
    }
    case 0xE8: {  // CALL rel32
      if (!need(4)) return StepResult::kFault;
      int32_t rel = static_cast<int32_t>(read_le32(buf + pos + 1));
      uint64_t next = pc + pos + 1 + 4;
      if (!push64(next, error)) return StepResult::kFault;
      regs_.rip = next + rel;
      ++steps_;
      return StepResult::kOk;
    }
    case 0xE9: {  // JMP rel32
      if (!need(4)) return StepResult::kFault;
      int32_t rel = static_cast<int32_t>(read_le32(buf + pos + 1));
      regs_.rip = pc + pos + 1 + 4 + rel;
      ++steps_;
      return StepResult::kOk;
    }
    case 0xEB: {  // JMP rel8
      if (!need(1)) return StepResult::kFault;
      int8_t rel = static_cast<int8_t>(buf[pos + 1]);
      regs_.rip = pc + pos + 1 + 1 + rel;
      ++steps_;
      return StepResult::kOk;
    }
    case 0x74: {  // JE rel8
      if (!need(1)) return StepResult::kFault;
      int8_t rel = static_cast<int8_t>(buf[pos + 1]);
      regs_.rip = pc + pos + 1 + 1 + (get_zf() ? rel : 0);
      ++steps_;
      return StepResult::kOk;
    }
    case 0x75: {  // JNE rel8
      if (!need(1)) return StepResult::kFault;
      int8_t rel = static_cast<int8_t>(buf[pos + 1]);
      regs_.rip = pc + pos + 1 + 1 + (get_zf() ? 0 : rel);
      ++steps_;
      return StepResult::kOk;
    }
    default:
      break;
  }

  // PUSH r64 (0x50+r) / POP r64 (0x58+r).
  if (b0 >= 0x50 && b0 <= 0x57) {
    int reg = (b0 - 0x50) + (rex_b ? 8 : 0);
    if (!push64(regs_.gpr[reg], error)) return StepResult::kFault;
    regs_.rip = pc + pos + 1;
    ++steps_;
    return StepResult::kOk;
  }
  if (b0 >= 0x58 && b0 <= 0x5F) {
    int reg = (b0 - 0x58) + (rex_b ? 8 : 0);
    if (!pop64(regs_.gpr[reg], error)) return StepResult::kFault;
    regs_.rip = pc + pos + 1;
    ++steps_;
    return StepResult::kOk;
  }

  // MOV r64, imm64 (0xB8+r).
  if (b0 >= 0xB8 && b0 <= 0xBF) {
    int reg = (b0 - 0xB8) + (rex_b ? 8 : 0);
    if (!need(8)) return StepResult::kFault;
    regs_.gpr[reg] = read_le64(buf + pos + 1);
    regs_.rip = pc + pos + 1 + 8;
    ++steps_;
    return StepResult::kOk;
  }

  // ADD RAX, imm32 (0x05), SUB RAX, imm32 (0x2D), CMP RAX, imm32 (0x3D).
  if (b0 == 0x05 || b0 == 0x2D || b0 == 0x3D) {
    if (!need(4)) return StepResult::kFault;
    int32_t imm = static_cast<int32_t>(read_le32(buf + pos + 1));
    uint64_t a = regs_.rax();
    uint64_t result;
    if (b0 == 0x05) {
      result = a + static_cast<uint64_t>(imm);
      set_flags_add(a, static_cast<uint64_t>(imm), result);
      regs_.rax() = result;
    } else if (b0 == 0x2D) {
      result = a - static_cast<uint64_t>(imm);
      set_flags_sub(a, static_cast<uint64_t>(imm), result);
      regs_.rax() = result;
    } else {
      result = a - static_cast<uint64_t>(imm);
      set_flags_sub(a, static_cast<uint64_t>(imm), result);
    }
    regs_.rip = pc + pos + 1 + 4;
    ++steps_;
    return StepResult::kOk;
  }

  // ModR/M byte opcodes (register-direct only, mod == 3).
  if (b0 == 0x31 || b0 == 0x89 || b0 == 0x8B || b0 == 0x39 || b0 == 0x83 || b0 == 0xFF) {
    if (!need(1)) return StepResult::kFault;
    uint8_t modrm = buf[pos + 1];
    if ((modrm >> 6) != 3) {
      std::ostringstream ss;
      ss << "unsupported ModR/M (memory operand) for opcode 0x" << std::hex
         << static_cast<int>(b0) << " at 0x" << pc;
      error = ss.str();
      return StepResult::kFault;
    }
    int reg = ((modrm >> 3) & 7) + (rex_b ? 8 : 0);
    int rm = (modrm & 7) + (rex_b ? 8 : 0);
    // Note: REX.R would extend `reg`; we only honour REX.B here. The
    // interpreter is a starting point — full REX decoding is a TODO.
    switch (b0) {
      case 0x31: {  // XOR r/m64, r64
        uint64_t result = regs_.gpr[rm] ^ regs_.gpr[reg];
        regs_.gpr[rm] = result;
        set_flags_logic(result);
        break;
      }
      case 0x89:  // MOV r/m64, r64
        regs_.gpr[rm] = regs_.gpr[reg];
        break;
      case 0x8B:  // MOV r64, r/m64
        regs_.gpr[reg] = regs_.gpr[rm];
        break;
      case 0x39: {  // CMP r/m64, r64
        uint64_t result = regs_.gpr[rm] - regs_.gpr[reg];
        set_flags_sub(regs_.gpr[rm], regs_.gpr[reg], result);
        break;
      }
      case 0x83: {  // ADD/SUB r/m64, imm8  (/0 = ADD, /5 = SUB)
        if (!need(2)) return StepResult::kFault;
        int8_t imm = static_cast<int8_t>(buf[pos + 2]);
        int op = (modrm >> 3) & 7;
        if (op == 0) {
          uint64_t result = regs_.gpr[rm] + static_cast<uint64_t>(imm);
          set_flags_add(regs_.gpr[rm], static_cast<uint64_t>(imm), result);
          regs_.gpr[rm] = result;
        } else if (op == 5) {
          uint64_t result = regs_.gpr[rm] - static_cast<uint64_t>(imm);
          set_flags_sub(regs_.gpr[rm], static_cast<uint64_t>(imm), result);
          regs_.gpr[rm] = result;
        } else {
          error = "unsupported 0x83 /" + std::to_string(op);
          return StepResult::kFault;
        }
        regs_.rip = pc + pos + 1 + 2;
        ++steps_;
        return StepResult::kOk;
      }
      case 0xFF: {  // INC /0, DEC /1 (register-direct)
        int op = (modrm >> 3) & 7;
        if (op == 0) {
          uint64_t result = regs_.gpr[rm] + 1;
          uint64_t saved_cf = regs_.rflags & kFlagCf;
          set_flags_add(regs_.gpr[rm], 1, result);
          regs_.rflags = (regs_.rflags & ~kFlagCf) | saved_cf;  // INC keeps CF
          regs_.gpr[rm] = result;
        } else if (op == 1) {
          uint64_t result = regs_.gpr[rm] - 1;
          uint64_t saved_cf = regs_.rflags & kFlagCf;
          set_flags_sub(regs_.gpr[rm], 1, result);
          regs_.rflags = (regs_.rflags & ~kFlagCf) | saved_cf;  // DEC keeps CF
          regs_.gpr[rm] = result;
        } else {
          error = "unsupported 0xFF /" + std::to_string(op);
          return StepResult::kFault;
        }
        break;
      }
    }
    regs_.rip = pc + pos + 1 + 1;
    ++steps_;
    return StepResult::kOk;
  }

  std::ostringstream ss;
  ss << "unimplemented opcode 0x" << std::hex << static_cast<int>(b0) << " at 0x" << pc;
  error = ss.str();
  PS5EMU_LOG(Error, "cpu", error);
  return StepResult::kFault;
}

uint64_t Cpu::run(uint64_t max_steps, StepResult& outcome, std::string& error) {
  uint64_t start = steps_;
  for (;;) {
    if (steps_ - start >= max_steps) {
      outcome = StepResult::kFault;
      error = "step limit reached (possible infinite loop)";
      return steps_ - start;
    }
    StepResult r = step(error);
    if (r != StepResult::kOk) {
      outcome = r;
      return steps_ - start;
    }
  }
}

}  // namespace ps5emu::cpu
