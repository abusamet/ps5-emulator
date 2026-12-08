# Roadmap

Phased, with exit criteria per phase. Times are honest guesses based on
the PS4 precedent (shadPS4 took 3+ years to reach partial 3D
compatibility on the easier PS4); the PS5 is harder.

## Phase 0 — Scaffold (done, Dec 2026)

- ELF/SELF parser, CPU interpreter skeleton, page-based memory,
  PM4 parser, kernel HLE scaffolding, storage/audio/input/frontend/
  compat/perf modules, 11 passing unit tests, clean-build verified.
- Windows 11 build (MinGW-w64 cross-compile, Dec 2026):
  `ps5emu.exe` + `ps5emu_bench.exe`, statically linked, PE-verified
  (imports only KERNEL32.dll/msvcrt.dll). Run on a real Windows 11
  machine still untested — see docs/windows-build.md.
- Firmware architecture research (Dec 2026): boot chain, Orbis OS,
  PUP packages, security model, and module loading from public
  sources — see docs/firmware-architecture.md.
- PUP format research + decoder tool (Dec 2026): the 14.23 update PUP
  parsed end-to-end (SLB2 wrapper, inner fragment, entry table) with
  the decode pipeline and the honest blocker documented — no public
  key decrypts the container — see docs/pup-format.md and
  `tools/pup-decrypt/` (`ps5emu-pup`: list/info/extract/decrypt, keys
  only from a file outside the repo, refuses without them).
- Graphical interface (Dec 2026): Dear ImGui + SDL2 frontend
  (`ps5emu-gui`) with library, launch, settings, controls,
  compatibility and log views, plus the GTA VI blocker profile — see
  docs/gui.md and docs/gta-vi-compatibility.md.
- Exit criterion: `cmake --build` + `ctest` green from a clean checkout.

## Phase 1 — Loader + interpreter bring-up

- Full x86-64 interpreter coverage (all common opcodes, ModR/M memory
  operands, full REX decoding, flags, SIMD/SSE/AVX).
- PT_SCE_DYNLIBDATA parsing, PT_SCE_RELA relocations, TLS setup.
- Syscall HLE: write, exit, mmap, open/close/read first.
- Exit criterion: a synthetic homebrew ELF (built from scratch) runs to
  completion and prints output through HLE `write`.

## Phase 2 — JIT recompiler

- IR lifter over full Zen 2 coverage, native codegen for hot blocks,
  block cache with invalidation. See docs/cpu-jit.md.
- Exit criterion: the homebrew test suite runs 10x faster than the
  interpreter with identical results.

## Phase 3 — GPU translation

- RDNA 2 shader decoder + SPIR-V emitter, Vulkan renderer,
  PM4 execution (draws, dispatches, render targets).
- Exit criterion: a homebrew triangle renders; then a homebrew 2D demo.

## Phase 4 — First games

- PKG/PFS loading, save data, trophies, DualSense via SDL/hidapi,
  Tempest audio via OpenAL/SDL.
- Exit criterion: a simple 2D commercial game boots to its title screen.

## Phase 5 — Compatibility work (years)

- Per-game patches, compatibility database growth, performance
  (multithreading, async shaders, upscaling), debugger maturity.
- Exit criterion: the compatibility tracker shows the first games rated
  "playable" with evidence, not optimism.

## Phase 6 — PC enhancements (parallel to Phase 5, after the renderer)

- DLSS backend wired against a real SDK on an RTX machine (the
  skeleton + matrix are done; the NGX calls are not).
- Ray tracing on the GPU (Vulkan ray tracing pipeline fed by the
  CPU BVH's scene data; the CPU fallback is done).
- FSR 4 / XeSS upscaling backends next to DLSS.
- Exit criterion: a game renders with DLSS Super Resolution on an
  RTX 50 card and with Vulkan ray tracing on any RT-capable GPU,
  with the CPU fallback producing identical pixels (slower).

## Feature status (every feature, honestly)

| Feature | Status | Notes |
| --- | --- | --- |
| CPU interpreter | Done (skeleton) | ~15 opcodes; full Zen 2 coverage is Phase 1 |
| CPU JIT/recompiler | Stub | IR lifter + block cache real; no native codegen |
| Host CPU detection | Done | CPUID: AVX2/AVX-512 + OS state, best-path selection |
| GPU PM4 parsing | Done | Decodes packets, counts draws/dispatches |
| GPU shader translation | Stub | Queue real; RDNA 2 → SPIR-V not implemented |
| Async shader compilation | Done | Thread-pool queue with hash dedup |
| Resolution upscaling | Done (CPU) | Nearest + bilinear real; FSR1 not vendored |
| DLSS | Done (matrix) / Stub (runtime) | Matrix + validation tested; SDK + RTX needed to run |
| Ray tracing | Done (CPU) / Stub (GPU) | BVH + ray query real; Vulkan pipeline needs renderer |
| Vulkan capability detection | Done | Extension model + loader probe, graceful fallback |
| FPS unlock | Planned | Patch-based; needs per-game patches first |
| Unified GDDR6 model | Done | Garlic/onion pools, bump allocator + free list |
| Page tables / shared memory | Done (model) | 16 KiB pages, perms, `Memory::protect` |
| PKG loading | Done (metadata) | Header + entry table; PFS is a research task |
| Virtual filesystem | Done | Mounts, traversal protection |
| SSD model | Done | Bandwidth model + async read queue |
| Tempest 3D audio | Stub | Mixer + WAV + simple spatializer real; HRTF planned |
| DualSense input | Done (parser) | USB report decode real; HID transport planned |
| Adaptive triggers / haptics | Stub | Effect model real; wire bytes for non-Off modes TBD |
| Orbis syscall HLE | Stub | Table + dispatch real; handlers not implemented |
| SPRX module loading | Done (basic) | PT_LOAD mapping real; DYNLIBDATA/reloc/TLS TBD |
| Save data | Done | File I/O with checksums |
| Trophies | Done | Real Platinum rule |
| User profiles | Done | File-based profiles |
| Game list / frontend | Done | Scan + param.sfo + save/load |
| Graphical interface (ps5emu-gui) | Done | ImGui + SDL2: library, launch, settings, controls, compat, log, save states, OSD — no video output yet |
| GTA VI compatibility profile | Done (groundwork) | 7 blockers documented with sources; game is `nothing` in ps5emu, "Logo" best public |
| Settings / per-game config | Done | Global INI + per-game overrides |
| Debugger | Done | Breakpoints, step, regs/mem dump, REPL (interpreter) |
| Logging | Done | Leveled, subsystem-tagged, optional file |
| Compatibility database | Done | TSV format, load/save/summary |
| Patches / hacks | Done | Parse + verify + apply with safety check |
| Multithreading | Done (infra) | Thread pool; per-subsystem locking as it lands |
| Frame pacing | Done | Pacer with jitter measurement |
| Save states | Done (CPU+RAM) | CRC-checked; GPU/audio/kernel state TBD |
| Windows 11 build | Done (cross-compiled) | MinGW-w64, static runtime; PE-verified, run on real Windows 11 untested |
