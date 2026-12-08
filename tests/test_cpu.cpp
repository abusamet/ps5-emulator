#include "cpu/cpu.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::cpu;

static void load_program(Memory& mem, uint64_t base, const std::vector<uint8_t>& code) {
  std::string error;
  // RX + W so the test can copy the code in (the module loader does
  // map-copy-protect instead; see kernel/modules.cpp).
  CHECK(mem.map(base, kPageSize, Perm::kReadExec | Perm::kWrite, error));
  CHECK(mem.load_bytes(base, code.data(), code.size()));
  CHECK(mem.map(0x80000000ULL, kPageSize, Perm::kReadWrite, error));  // stack
}

// Initial rsp: top of the stack page minus one slot (RET pops from [rsp]).
constexpr uint64_t kStackTop = 0x80000000ULL + kPageSize - 8;

int main() {
  // mov rax, 0x1234 ; add rax, 0x10 ; ret  -> rax = 0x1244
  {
    Memory mem;
    load_program(mem, 0x4000, tiny_program());
    Cpu cpu(mem);
    cpu.reset(0x4000, kStackTop);
    std::string error;
    StepResult outcome;
    uint64_t steps = cpu.run(1000, outcome, error);
    CHECK_EQ(steps, 3u);
    CHECK(outcome == StepResult::kReturned);
    CHECK_EQ(cpu.regs().rax(), 0x1244u);
    CHECK(cpu.dump_registers().find("rax=0x1244") != std::string::npos);
  }

  // Step-by-step: after the mov, rax is set but the add has not run.
  {
    Memory mem;
    load_program(mem, 0x4000, tiny_program());
    Cpu cpu(mem);
    cpu.reset(0x4000, kStackTop);
    std::string error;
    CHECK(cpu.step(error) == StepResult::kOk);
    CHECK_EQ(cpu.regs().rax(), 0x1234u);
    CHECK(cpu.step(error) == StepResult::kOk);
    CHECK_EQ(cpu.regs().rax(), 0x1244u);
    CHECK(cpu.step(error) == StepResult::kReturned);
  }

  // HLT halts.
  {
    Memory mem;
    load_program(mem, 0x4000, {0x90, 0xF4});  // nop ; hlt
    Cpu cpu(mem);
    cpu.reset(0x4000, kStackTop);
    std::string error;
    StepResult outcome;
    uint64_t steps = cpu.run(1000, outcome, error);
    CHECK_EQ(steps, 2u);
    CHECK(outcome == StepResult::kHalted);
  }

  // Unknown opcode faults with a message.
  {
    Memory mem;
    load_program(mem, 0x4000, {0x0F, 0x0B});  // UD2
    Cpu cpu(mem);
    cpu.reset(0x4000, kStackTop);
    std::string error;
    StepResult outcome;
    cpu.run(1000, outcome, error);
    CHECK(outcome == StepResult::kFault);
    CHECK(!error.empty());
  }

  // Fetch from unmapped memory faults.
  {
    Memory mem;
    Cpu cpu(mem);
    cpu.reset(0x4000, kStackTop);
    std::string error;
    CHECK(cpu.step(error) == StepResult::kFault);
  }

  // JE is taken when ZF is set (cmp rax, rax -> ZF=1).
  {
    Memory mem;
    // cmp rax, rax (48 39 C0) ; je +11 (74 0B) ; mov rax,1 ; ret
    // ; mov rax,2 ; ret   — JE skips mov rax,1 AND its ret, landing on mov rax,2
    std::vector<uint8_t> code = {0x48, 0x39, 0xC0, 0x74, 0x0B, 0x48, 0xB8, 0x01,
                                 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC3,
                                 0x48, 0xB8, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
                                 0x00, 0x00, 0xC3};
    load_program(mem, 0x4000, code);
    Cpu cpu(mem);
    cpu.reset(0x4000, kStackTop);
    std::string error;
    StepResult outcome;
    cpu.run(1000, outcome, error);
    CHECK_EQ(cpu.regs().rax(), 2u);  // JE taken -> skips the mov rax,1
  }

  return finish("test_cpu");
}
