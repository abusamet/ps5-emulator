# ps5emu — a PlayStation 5 emulator research project

An open-source, from-scratch attempt to run PlayStation 5 games on PC.
Written in C++20. MIT licensed.

> **Honest status: this does not run games.** As of December 2026, no PS5
> emulator in the world runs commercial PS5 games broadly — see
> [docs/state-of-ps5-emulation.md](docs/state-of-ps5-emulation.md). This
> repository is a clean, documented starting point: a real ELF/SELF loader,
> a working CPU interpreter skeleton, a page-based memory subsystem, a PM4
> command-buffer parser, and the HLE kernel scaffolding that a real
> emulator would grow into. Everything here is original code. It contains
> no Sony code, no firmware, no keys, and no game files, and it never will.

## Why C++?

Every serious console emulator in this space is C++: RPCS3, shadPS4,
KytyPS5. The reasons are practical, not tribal:

- The PS5 CPU is x86-64 — the same ISA as a PC — so the long-term goal is
  to execute guest code natively, with an interpreter only as a
  fallback/debug path. That needs low-level control over memory, threads,
  and calling conventions.
- The GPU path is Vulkan (via a future PM4 → SPIR-V translation layer),
  and the Vulkan headers and tooling are C-first.
- Deterministic performance matters: no garbage-collection pauses in the
  middle of a frame.

The project uses C++20, CMake, and zero third-party dependencies today.
Vulkan headers will become a system dependency (not vendored) when the GPU
work starts.

## What it can do today

The full feature list lives in [docs/features.md](docs/features.md).
Summary — **Done** means real, tested code; **Stub** means the module
exists with a documented design but the core work is not implemented;
**Planned** means not started.

| Area | Status |
| --- | --- |
| ELF64 parsing | Done — headers, program headers, sections, `ET_SCE_*` types |
| SELF container parsing | Done — PS4 (`0x1D3D154F`) and PS5 (`0xEEF51454`) magics, segment entries |
| CPU interpreter | Done (skeleton) — dispatch loop, ~15 x86-64 opcodes, flags, stack, calls |
| CPU JIT/recompiler | Stub — IR lifter + block cache real; no native codegen |
| Host CPU detection | Done — CPUID: AVX2/AVX-512 + OS state, picks the widest usable path |
| Memory | Done — 16 KiB pages (Orbis page size), permissions, fault detection, `protect()` |
| Unified GDDR6 model | Done — garlic/onion pools, bump allocator + free list |
| GPU (PM4 parser) | Done — decodes PM4 packet headers, counts draws/dispatches |
| Shader translation (RDNA 2 → SPIR-V) | Stub — queue real; translation not implemented |
| Async shader compilation | Done — thread-pool queue, hash dedup, status reporting |
| Resolution upscaling | Done (CPU) — nearest + bilinear real; FSR1 not vendored |
| DLSS | Done (matrix) / Stub (runtime) — support matrix + validation tested; needs the proprietary SDK + an RTX GPU to run |
| Ray tracing | Done (CPU) / Stub (GPU) — BVH + software ray query real; Vulkan pipeline needs the renderer |
| Vulkan capability detection | Done — extension model + loader probe, graceful fallback when Vulkan is absent |
| FPS unlock | Planned — patch-based, needs per-game patches first |
| PKG loading | Done (metadata) — header + entry table; PFS is a research task |
| Virtual filesystem | Done — mounts, traversal protection |
| SSD model | Done — 5.5 GB/s bandwidth model + async read queue |
| Tempest 3D audio | Stub — mixer + WAV + simple spatializer real; HRTF planned |
| DualSense input | Done (parser) — USB report decode; HID transport planned |
| Adaptive triggers / haptics | Stub — effect model real; wire bytes for non-Off modes TBD |
| Kernel HLE (syscalls) | Stub — table + dispatch real; handlers not implemented |
| SPRX module loading | Done (basic) — PT_LOAD mapping; DYNLIBDATA/reloc/TLS TBD |
| Save data / trophies / profiles | Done — file I/O, real Platinum rule |
| Game list / settings / per-game config | Done |
| Debugger | Done — breakpoints, step, regs/mem dump, REPL (interpreter only) |
| Logging | Done — leveled, subsystem-tagged |
| Compatibility database | Done — TSV format, load/save/summary |
| Patches / hacks | Done — parse, verify-then-apply with safety check |
| Multithreading | Done (infra) — thread pool, shader + SSD queues |
| Frame pacing | Done — pacer with jitter measurement |
| Save states | Done (CPU+RAM) — CRC-checked; GPU/audio/kernel state TBD |
| Hot-path optimisation | Done — page cache, single-fetch interpreter, PM4 + shader-queue + audio fixes; measured in `bench/bench.cpp` (see docs/performance.md) |
| Running a game | **No. Not close.** See the roadmap. |

## Supported hardware

Current CPUs and GPUs, what the emulator needs from them, and what
it does on each — see [docs/hardware-support.md](docs/hardware-support.md).

- **CPUs**: Ryzen 9000 (Zen 5, native AVX-512) and Core Ultra 200
  (Arrow Lake, AVX2 — AVX-512 is *not* in Intel's desktop spec, so
  the emulator detects per-SKU at runtime and never assumes it).
- **GPUs**: RTX 50 (Blackwell), RX 9000 (RDNA 4), Arc B
  (Battlemage) — all through Vulkan 1.3+ with the extensions in
  `GpuCapabilities::required_extensions()`. DLSS needs an RTX GPU
  and the proprietary SDK (see docs/dlss.md); ray tracing needs
  the Vulkan ray-tracing extensions (see docs/raytracing.md).
- **Minimum**: any x86-64 CPU with SSE4.2 and any Vulkan 1.3 GPU.
  Without a GPU the emulator runs its CPU fallback paths.

## Build

Requires CMake 3.20+ and a C++20 compiler (GCC 13+, Clang 16+).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

This builds the `ps5emu` CLI and runs the unit tests.

### Windows 11

Prebuilt Windows zips are attached to GitHub releases when published.
To build `ps5emu.exe` yourself, cross-compile from Linux with
MinGW-w64 (verified) or build natively with MSVC — full instructions
in [docs/windows-build.md](docs/windows-build.md):

```bash
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-x86_64.cmake \
  -DBUILD_TESTING=OFF
cmake --build build-win -j
# → build-win/ps5emu.exe, build-win/ps5emu_bench.exe (statically linked)
```

The Windows exe is cross-compiled and PE-verified, but it has not
been run on a real Windows 11 machine yet — that step is still open.

## Usage

```bash
# Inspect a (synthetic or dumped) ELF file
./build/ps5emu --elf build/test-data/test.elf --dump

# Generate a synthetic test ELF (no real game file needed)
python3 tools/make_test_elf.py --out /tmp/test.elf
./build/ps5emu --elf /tmp/test.elf --dump --run

# Wrap it in a SELF container and inspect that
python3 tools/make_test_elf.py --self --out /tmp/test.self
./build/ps5emu --elf /tmp/test.self --dump

# List games in a directory
./build/ps5emu --game /path/to/games --list-games

# Open the debugger REPL after loading
./build/ps5emu --elf /tmp/test.elf --debug
```

A `--elf` file must be a file you are legally entitled to use. PS5 game
files are encrypted and signed; this loader reads headers only and cannot
decrypt anything.

## Graphical interface

```bash
./build/ps5emu-gui --game /path/to/games
```

`ps5emu-gui` is a Dear ImGui + SDL2 frontend (see
[docs/gui.md](docs/gui.md)): game library with search and favourites,
launch flow, settings (graphics/audio/paths/per-game), DualSense
button mapping, compatibility view, and a live log viewer. The
emulator runs in per-frame slices so the interface stays responsive;
pause, save/load state slots, and an FPS/steps OSD are in the
Emulation view. There is no video output yet — the GPU renderer does
not exist — so the viewport is a placeholder and the register dump is
the only "picture".

## Grand Theft Auto VI

No PS5 emulator in the world can play GTA VI. The furthest emulator
(KytyPS5) stops at the logo; see
[docs/gta-vi-compatibility.md](docs/gta-vi-compatibility.md) for the
blockers and sources. This repo has a playable *interface* and the
compatibility groundwork — it does not make GTA VI playable, and
nothing here claims otherwise. Every "GTA 6 PC download" is fake;
several distribute an infostealer.

## Architecture

See [docs/architecture.md](docs/architecture.md). The short version:

```
game file (ELF/SELF/PKG)
      │
      ▼
  loader          ── ELF64 + SELF parsing, ET_SCE_*/PT_SCE_* support, PKG headers
      │
      ▼
  memory          ── 16 KiB pages, guest address space, permissions,
      │              unified GDDR6 pools (garlic/onion)
      ▼
  cpu             ── interpreter now; native execution / recompiler later
      │
      ├── kernel  ── HLE syscalls, NID-based module registry, SPRX loading,
      │              save data, trophies, profiles
      │
      ├── gpu     ── PM4 packets → (future) Vulkan + SPIR-V shaders,
      │              async shader queue, upscaling, frame pacing
      │
      ├── audio   ── mixer + Tempest 3D model
      │
      ├── input   ── DualSense reports (haptics, adaptive triggers, touchpad, motion)
      │
      └── storage ── PKG, virtual filesystem, SSD model

  frontend        ── game list, settings, per-game config, debugger, logging
  gui             ── Dear ImGui + SDL2 interface: library, launch, settings,
      │              controls, compatibility, log viewer, save states, OSD
      ▼
  compat          ── compatibility database, patches/hacks, GTA VI profile
  perf            ── frame pacing, save states, multithreading
```

## Roadmap

Phased, with exit criteria per phase — see
[docs/roadmap.md](docs/roadmap.md). Roughly: loader → CPU → kernel HLE →
GPU translation → first homebrew boot → first 2D game → years of
compatibility work. shadPS4 took 3+ years to reach partial 3D
compatibility on the *easier* PS4; the PS5 is harder.

## File formats

[docs/file-formats.md](docs/file-formats.md) documents the ELF/SELF
structures this loader understands, with sources.

## Firmware architecture

[docs/firmware-architecture.md](docs/firmware-architecture.md)
researches the PS5 firmware from public sources: boot chain and
SAMU, Orbis OS, PUP update packages, the security model and what
public jailbreak research has shown, SELF/SPRX/NID loading, and
storage — plus what is *not* publicly known, and which parts of it
this emulator models and which are deliberately out of scope.

## PUP decoder

[docs/pup-format.md](docs/pup-format.md) documents the PS5 update
package format from a real 14.23 PUP: the SLB2 outer wrapper, the
inner fragment, the entry table, and the full decode pipeline — and
the honest blocker (no public key decrypts the PUP container; see
the doc). The `ps5emu-pup` tool ([tools/pup-decrypt/](tools/pup-decrypt/))
lists entries, extracts components, and can AES-decrypt a range with
keys supplied only from a file outside the repo. It refuses to
decrypt without keys, and no key is ever embedded in it.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The hard rules: no copyrighted
code or binaries, no firmware dumps, no keys, no game files, no
copy-pasted code from other emulators. Research, document, and write
original code.

**Looking for contributors.** This is a big project and the most
useful work is well-defined. Start here:

- **New here?** Read [docs/good-first-issues.md](docs/good-first-issues.md)
  — 15 beginner-friendly tasks, each with the files involved and
  what "done" looks like.
- **Pick a task**: open an issue (or comment on an existing one)
  saying you want it, so two people do not do the same work.
- **How it works**: fork, branch, small focused PRs (one subsystem
  each), tests included, `ctest` green. Maintainers review every PR;
  the process is in CONTRIBUTING.md.
- **Where help matters most right now**: CPU opcode coverage,
  PM4 packet decoding, Orbis syscall research, documentation with
  sources, and the Vulkan renderer (the biggest single piece).

## License

MIT — see [LICENSE](LICENSE).
