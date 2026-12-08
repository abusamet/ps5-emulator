# Good first issues

New here? These are real tasks, each small enough for a first pull
request. Every task lists the files involved and what "done" looks
like. If you get stuck, ask in the issue — a maintainer will help.
Before you start, read CONTRIBUTING.md (especially the hard rules)
and claim the task in an issue so two people do not do the same work.

## How to use this list

- Pick one task. Open an issue titled with the task name (or comment
  on the existing one) saying you want it.
- Follow the "Done" criteria exactly: the PR is reviewed against them.
- If a task turns out to be bigger than it looks, say so in the PR —
  a partial PR with a clear note is better than a silent stall.

## The tasks

### 1. CPU: add ADD / SUB r/m64, r64 (opcodes 0x01 / 0x29)

- **Files:** `src/cpu/cpu.cpp`, `tests/test_cpu.cpp`
- **Background:** the interpreter handles ADD/SUB only as
  `ADD RAX, imm32` (0x05) and the 0x83 /0 /5 forms. The ModR/M
  register-direct forms (0x01, 0x29) are the versions compilers
  emit most.
- **Done:** both opcodes execute with correct flags (CF/ZF/SF/OF),
  `INC`/`DEC`-style flag behaviour is not needed here, and a test
  runs a small program using them and checks the registers.

### 2. CPU: add CMP r/m64, imm8 (opcode 0x83 /7)

- **Files:** `src/cpu/cpu.cpp`, `tests/test_cpu.cpp`
- **Background:** 0x83 already handles /0 (ADD) and /5 (SUB). /7 is
  CMP — same shape, it only sets flags.
- **Done:** `cmp rax, 5` sets ZF/SF/CF correctly (test both the
  equal and the less-than case), and a following JE/JNE behaves.

### 3. CPU: add XOR r64, r/m64 (opcode 0x33) and TEST r/m64, r64 (0x85)

- **Files:** `src/cpu/cpu.cpp`, `tests/test_cpu.cpp`
- **Background:** 0x31 (XOR r/m64, r64) exists; 0x33 is the same
  operation with the operands the other way round. 0x85 (TEST) is
  an AND that only sets flags — compilers emit it for `if (x)`.
- **Done:** both opcodes work register-direct, flags are correct
  (TEST clears CF/OF, sets ZF/SF), tests cover both.

### 4. CPU: honour REX.R in ModR/M decoding

- **Files:** `src/cpu/cpu.cpp`, `tests/test_cpu.cpp`
- **Background:** the code has a comment admitting it only honours
  REX.B, not REX.R — so `mov r8, rax` (which needs REX.R) decodes
  the wrong register. REX.R is bit 2 of the REX byte (0x44).
- **Done:** the `reg` field in ModR/M decoding uses REX.R, the
  comment is removed, and a test runs an instruction with REX.R
  set and checks the right register changes.

### 5. PM4: name more opcodes

- **Files:** `src/gpu/gpu.h`, `src/gpu/gpu.cpp`, `tests/test_gpu.cpp`
- **Background:** `Gpu::opcode_name()` knows 8 opcodes. AMD's PM4
  definitions (as published in Mesa/RADV) define many more
  (e.g. `DRAW_INDEX_INDIRECT`, `SET_PREDICATION`, `WRITE_DATA`).
- **Done:** at least 8 new opcode names added, each with its opcode
  value cited from Mesa's PM4 definitions, and a test checks
  `opcode_name()` returns the new names (and still returns
  `"UNKNOWN"` for 0xFF).

### 6. Loader: better errors for truncated SELF files

- **Files:** `src/loader/self.cpp`, `tests/test_self.cpp`
- **Background:** a truncated SELF currently fails with a generic
  message. When a header field is missing, the error should name
  the field (e.g. "SELF truncated: missing segment entry 2 of 5").
- **Done:** at least three distinct truncated inputs produce
  distinct, named errors; tests cover each.

### 7. CLI: add `--caps` (print host CPU + GPU capabilities)

- **Files:** `src/main.cpp`, `docs/` (README usage section)
- **Background:** `CpuFeatures::detect()` and
  `GpuCapabilities::probe_loader()` already exist and are tested,
  but no CLI command exposes them. Users filing bug reports need
  this output.
- **Done:** `./build/ps5emu --caps` prints the CPU summary line
  (brand, cores, best code path) and the GPU summary line (loader
  present?, Vulkan version, ray tracing yes/no, missing
  extensions). README documents the flag.

### 8. Debugger: add a `help` command to the REPL

- **Files:** `src/debugger/debugger.cpp`, `docs/frontend.md`
- **Background:** the debugger REPL has breakpoints, step, and
  register/memory dumps, but a new user has no way to discover
  them. Read the REPL loop first, then add `help`.
- **Done:** typing `help` lists every command with one line each;
  unknown commands suggest `help`; the doc lists the commands too.

### 9. Audio: test `mix_stereo_into` (the allocation-free mixer)

- **Files:** `tests/test_audio.cpp`
- **Background:** `mix_stereo_into()` was added for the real-time
  mixer loop but has no test of its own. `mix_stereo()` is tested;
  the new function must produce identical output.
- **Done:** a test mixes the same channels through both functions
  and checks the outputs are bit-identical, including the case
  where the output buffer is reused across two calls with different
  lengths.

### 10. Upscaler: test the DLSS rejection path

- **Files:** `tests/test_gpu.cpp` (or a new `tests/test_upscale.cpp`)
- **Background:** `Upscaler` with method `kDlss` must fail with a
  clear message (no SDK in this build). There is no test proving it.
- **Done:** a test sets method `kDlss`, calls `upscale()` on a
  valid image, and checks it returns false with a message
  mentioning the SDK; `method_name(kDlss)` returns `"dlss"`.

### 11. Ray tracing: add an any-hit query (`intersect_any`)

- **Files:** `src/gpu/raytracing.{h,cpp}`, `tests/test_raytracing.cpp`
- **Background:** `Bvh::intersect()` finds the closest hit. Shadow
  rays only need to know *whether* anything was hit — they can stop
  at the first hit, which is faster.
- **Done:** `Bvh::intersect_any(ray)` returns true/false, stops at
  the first hit (no closest-hit bookkeeping), and a test checks a
  hit, a miss, and that it agrees with `intersect()` on a scene.

### 12. DLSS: detect the GPU tier from a Vulkan device name

- **Files:** `src/gpu/dlss.{h,cpp}`, `tests/test_dlss.cpp`
- **Background:** the DLSS matrix is keyed on `GpuTier`, but
  nothing maps a real device name (e.g. `"NVIDIA GeForce RTX 5090"`)
  to a tier yet. The mapping is string matching: "RTX 50" -> `kRtx50`,
  "RTX 40" -> `kRtx40`, and so on; anything else -> `kNonRtx`.
- **Done:** `DlssBackend::tier_from_device_name()` handles RTX
  20/30/40/50, laptop variants ("RTX 5080 Laptop GPU"), and unknown
  names; tests cover each.

### 13. Compat DB: add CSV export

- **Files:** `src/compat/compatdb.{h,cpp}`, `tests/test_compat.cpp`
- **Background:** the compatibility database loads/saves TSV. A CSV
  export lets contributors open it in a spreadsheet to triage.
- **Done:** `CompatDb::save_csv(path)` writes the same entries as
  CSV with a header row; a test round-trips a small database through
  TSV load -> CSV save and checks the CSV parses back to the same
  entries.

### 14. Bench: add a `--quick` mode

- **Files:** `bench/bench.cpp`, `docs/performance.md`
- **Background:** the benchmark takes the median of 3 runs per
  benchmark, which is slow on shared machines. A `--quick` flag
  should run each benchmark once.
- **Done:** `./build/ps5emu_bench --quick` prints the same five
  lines with one run each; the doc mentions the flag.

### 15. Docs: document the SELF segment entries

- **Files:** `docs/file-formats.md`
- **Background:** the SELF parser handles segment entries, but the
  doc does not describe the entry layout (flags, offset, size)
  yet. The parser source (`src/loader/self.cpp`) is the starting
  point; the upstream PS4/PS5 SELF format documentation is the
  source to cite.
- **Done:** the doc describes each segment-entry field, what the
  flags mean, and links the sources; nothing in the doc contradicts
  the parser.

## Bigger work (not first issues, but wanted)

These need discussion in an issue first — say you want one and a
maintainer will scope it with you:

- **Vulkan renderer** — the biggest single piece: device setup,
  swapchain, PM4 execution, SPIR-V submission. See
  docs/gpu-translation.md.
- **JIT native codegen** — the IR lifter exists; the backend that
  emits machine code does not. See docs/cpu-jit.md.
- **Orbis syscall HLE** — implement handlers one syscall at a time
  (`write`, `exit`, `mmap` first). See docs/system.md.
- **FSR 1 upscaling** — vendor the FidelityFX algorithm (open
  source) behind the `kFsr1` method. See docs/gpu-translation.md.
- **HRTF audio** — replace the simple spatializer with real
  HRTF convolution. See docs/audio.md.
