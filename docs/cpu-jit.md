# CPU: interpreter + JIT/recompiler design

## Why the CPU is the easy part (relatively)

The PS5 CPU is an AMD Zen 2 x86-64 chip — the same ISA as the host PC.
Unlike PS3 (Cell) or older consoles, guest code does not need cross-ISA
translation. The long-term plan is native execution / JIT recompilation;
the interpreter exists for bring-up, testing, and the debugger.

## Interpreter (done, skeleton)

`src/cpu/cpu.{h,cpp}`: a dispatch loop executing one instruction at a
time from guest memory, with flags, stack, calls and conditional jumps.

Implemented: NOP, HLT, RET, PUSH/POP r64, MOV r64,imm64, MOV r64,r64,
ADD/SUB (imm32 and imm8), XOR r64,r64, CMP, INC/DEC, JMP/CALL
(rel8/rel32), JE/JNE. REX.W/B are honoured; REX.R is a known TODO.
ModR/M memory operands fault with a clear error.

Known bug fixed during bring-up (Dec 2026): the `need()` helper
fetched operand bytes starting at the opcode instead of after it, so
every immediate was shifted by one byte. Fixed by fetching after the
opcode; covered by test_cpu.

## Full Zen 2 coverage plan

Phase 1 (interpreter completeness), in order of what games actually use:

1. **Full ModR/M + SIB decoding** — memory operands (`[rax+rbx*4+disp]`),
   all addressing modes. This is the single biggest gap today.
2. **Full REX decoding** — REX.R for reg extension, REX.X for SIB index.
3. **Integer ALU complete** — AND/OR/NOT/NEG/SHL/SHR/SAR/ROL/ROR, TEST,
   LEA, MOVZX/MOVSX, XCHG, CMOVcc, SETcc.
4. **SSE/SSE2** — MOVAPS/MOVUPS, ADDPS/MULPS, CVT*, PADD*/PSHUFB,
   SSE2 integer ops. Games use these heavily; the interpreter needs
   128-bit XMM registers.
5. **AVX/AVX2** — VEX-encoded ops, 256-bit YMM registers. Needed for
   modern game code.
6. **x87/SSE floating point + flags** — precise flag semantics (CF/OF
   on overflow, PF, AF) matter for game logic.
7. **System instructions** — CPUID (report a Zen 2), RDTSC (timer),
   SYSCALL/SYSRET (the kernel entry — intercepted by HLE), FS-based TLS.
8. **Exceptions/faults** — page faults, invalid opcodes, division by
   zero must reach the HLE kernel as signals, not host crashes.

## JIT / recompiler (stub)

`src/cpu/jit.{h,cpp}`: `Jit::lift()` converts a guest basic block into
an intermediate representation; a block cache stores lifted blocks keyed
by guest address. `compile()` returns NotImplemented — there is no
native codegen yet.

Design for the real recompiler (RPCS3's LLVM approach is the model):

1. **Lift** guest instructions to IR (one IR op per guest op, with
   explicit flag computation).
2. **Optimise** — constant folding, dead-flag elimination, register
   allocation across the block.
3. **Emit** native x86-64 code (guest ISA == host ISA, so most ops map
   1:1; the win is removing the dispatch loop and folding flag work).
4. **Cache** compiled blocks; invalidate on self-modifying code
   (watch the pages a block was compiled from — `Memory::protect` can
   mark them and trap writes).
5. **Fallback**: any block the JIT cannot handle runs in the interpreter.

Exit criterion: the homebrew test suite runs 10x faster than the
interpreter with identical results.
