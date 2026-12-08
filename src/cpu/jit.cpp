#include "cpu/jit.h"

#include "common/bytes.h"
#include "common/log.h"

namespace ps5emu::cpu {
namespace {

// Decode one instruction at `bytes` into IR. Returns the instruction
// length, or 0 if it cannot be lifted.
size_t lift_one(const uint8_t* bytes, size_t size, uint64_t addr, IrInstr& out) {
  if (size == 0) return 0;
  size_t pos = 0;
  uint8_t b0 = bytes[0];
  bool rex_b = false;
  if (b0 >= 0x40 && b0 <= 0x4F) {
    rex_b = (b0 & 0x01) != 0;
    if (size < 2) return 0;
    b0 = bytes[1];
    pos = 1;
  }
  out = IrInstr{};
  out.guest_addr = addr;
  auto reg = [&](int r) { return static_cast<uint8_t>(r + (rex_b ? 8 : 0)); };

  switch (b0) {
    case 0x90:
      out.op = IrOp::kNop;
      out.size = static_cast<uint8_t>(pos + 1);
      return out.size;
    case 0xF4:
      out.op = IrOp::kHalt;
      out.size = static_cast<uint8_t>(pos + 1);
      return out.size;
    case 0xC3:
      out.op = IrOp::kRet;
      out.size = static_cast<uint8_t>(pos + 1);
      return out.size;
    case 0xE8:
      if (size < pos + 5) return 0;
      out.op = IrOp::kCall;
      out.imm = addr + pos + 5 +
                static_cast<int32_t>(read_le32(bytes + pos + 1));
      out.size = static_cast<uint8_t>(pos + 5);
      return out.size;
    case 0xE9:
      if (size < pos + 5) return 0;
      out.op = IrOp::kJmp;
      out.imm = addr + pos + 5 +
                static_cast<int32_t>(read_le32(bytes + pos + 1));
      out.size = static_cast<uint8_t>(pos + 5);
      return out.size;
    case 0xEB:
      if (size < pos + 2) return 0;
      out.op = IrOp::kJmp;
      out.imm = addr + pos + 2 + static_cast<int8_t>(bytes[pos + 1]);
      out.size = static_cast<uint8_t>(pos + 2);
      return out.size;
    default:
      break;
  }
  if (b0 >= 0x50 && b0 <= 0x57) {
    out.op = IrOp::kPush;
    out.src = reg(b0 - 0x50);
    out.size = static_cast<uint8_t>(pos + 1);
    return out.size;
  }
  if (b0 >= 0x58 && b0 <= 0x5F) {
    out.op = IrOp::kPop;
    out.dst = reg(b0 - 0x58);
    out.size = static_cast<uint8_t>(pos + 1);
    return out.size;
  }
  if (b0 >= 0xB8 && b0 <= 0xBF) {
    if (size < pos + 9) return 0;
    out.op = IrOp::kMovImm;
    out.dst = reg(b0 - 0xB8);
    out.imm = read_le64(bytes + pos + 1);
    out.size = static_cast<uint8_t>(pos + 9);
    return out.size;
  }
  if (b0 == 0x05 || b0 == 0x2D || b0 == 0x3D) {
    if (size < pos + 5) return 0;
    out.op = (b0 == 0x05) ? IrOp::kAddImm : (b0 == 0x2D ? IrOp::kSubImm : IrOp::kCmpImm);
    out.dst = 0;  // RAX
    out.imm = static_cast<uint64_t>(
        static_cast<int64_t>(static_cast<int32_t>(read_le32(bytes + pos + 1))));
    out.size = static_cast<uint8_t>(pos + 5);
    return out.size;
  }
  if (b0 == 0x31 || b0 == 0x89 || b0 == 0x8B) {
    if (size < pos + 2) return 0;
    uint8_t modrm = bytes[pos + 1];
    if ((modrm >> 6) != 3) return 0;
    int r = ((modrm >> 3) & 7);
    int rm = (modrm & 7) + (rex_b ? 8 : 0);
    if (b0 == 0x31) {
      out.op = IrOp::kXorReg;
      out.dst = static_cast<uint8_t>(rm);
      out.src = static_cast<uint8_t>(r);
    } else if (b0 == 0x89) {
      out.op = IrOp::kMovReg;
      out.dst = static_cast<uint8_t>(rm);
      out.src = static_cast<uint8_t>(r);
    } else {
      out.op = IrOp::kMovReg;
      out.dst = static_cast<uint8_t>(r);
      out.src = static_cast<uint8_t>(rm);
    }
    out.size = static_cast<uint8_t>(pos + 2);
    return out.size;
  }
  return 0;  // not liftable
}

}  // namespace

std::vector<IrInstr> Jit::lift(const uint8_t* bytes, size_t size, uint64_t base_addr) {
  std::vector<IrInstr> out;
  size_t off = 0;
  while (off < size) {
    IrInstr instr;
    size_t len = lift_one(bytes + off, size - off, base_addr + off, instr);
    if (len == 0) {
      instr.op = IrOp::kUnknown;
      instr.guest_addr = base_addr + off;
      instr.size = 1;
      out.push_back(instr);
      ++off;
      continue;
    }
    out.push_back(instr);
    off += len;
    if (instr.op == IrOp::kJmp || instr.op == IrOp::kCall || instr.op == IrOp::kRet ||
        instr.op == IrOp::kHalt) {
      break;  // end of basic block
    }
  }
  return out;
}

JitStatus Jit::compile(uint64_t guest_addr, const uint8_t* bytes, size_t size) {
  JitBlock block;
  block.guest_addr = guest_addr;
  block.ir = lift(bytes, size, guest_addr);
  block.compiled = false;  // no native code generator yet
  blocks_[guest_addr] = std::move(block);
  PS5EMU_LOG(Debug, "jit",
             "lifted block at 0x" + std::to_string(guest_addr) +
                 " (native codegen not implemented)");
  return JitStatus::kNotImplemented;
}

const JitBlock* Jit::lookup(uint64_t guest_addr) const {
  auto it = blocks_.find(guest_addr);
  return it == blocks_.end() ? nullptr : &it->second;
}

void Jit::invalidate(uint64_t guest_addr) { blocks_.erase(guest_addr); }
void Jit::invalidate_all() { blocks_.clear(); }

}  // namespace ps5emu::cpu
