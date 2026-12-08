# Architecture

## Big picture

```
game file (ELF/SELF/PKG)
      │
      ▼
  loader          ── ELF64 + SELF parsing (ET_SCE_*/PT_SCE_*), PKG headers
      │
      ▼
  memory          ── 16 KiB pages, guest address space, permissions,
      │              unified GDDR6 pools (garlic/onion)
      ▼
  cpu             ── interpreter now; JIT recompiler later (docs/cpu-jit.md)
      │
      ├── kernel  ── HLE syscalls, NID registry, SPRX module loading,
      │              save data, trophies, profiles
      │
      ├── gpu     ── PM4 packets → (future) Vulkan + SPIR-V shaders,
      │              upscaling, frame pacing
      │
      ├── audio   ── mixer + Tempest 3D model (docs/audio.md)
      │
      ├── input   ── DualSense reports (docs/input.md)
      │
      └── storage ── PKG, virtual filesystem, SSD model (docs/storage.md)

  frontend        ── game list, settings, per-game config, debugger, logging
  compat          ── compatibility database, patches/hacks
  perf            ── frame pacing, save states, multithreading
```

## Design principles

1. **HLE first.** The PS5 CPU is x86-64, the same ISA as the host, so
   the hard problem is the OS/API layer, not opcode translation — the
   same lesson shadPS4 and RPCS3 teach. We reimplement Orbis services
   (syscalls, system libraries) instead of running Sony's kernel.
2. **Everything through Memory.** CPU, GPU, loader and kernel all access
   guest memory through the page-checked `Memory` class. A fault returns
   `false`; it never crashes the host.
3. **Honest stubs.** Where full implementation is not feasible yet, the
   module exists as a header + stub + this kind of doc explaining exactly
   what is needed. Nothing claims to work when it does not.
4. **Zero third-party dependencies today.** C++20 + CMake + stdlib.
   Vulkan headers become a system dependency (not vendored) when the GPU
   work starts; SDL/OpenAL the same way for input/audio.
5. **No Sony code, no firmware, no keys, no game files.** The loader
   reads headers only; encrypted segments are never decrypted.

## Module map

| Directory | Contents | Status |
| --- | --- | --- |
| `src/common` | logging, config, byte helpers, thread pool | Done |
| `src/loader` | ELF64 + SELF parsing | Done |
| `src/cpu` | interpreter + JIT scaffolding | Interpreter skeleton done; JIT stub |
| `src/memory` | pages, unified pools | Done |
| `src/gpu` | PM4 parser, shader queue, upscaler | Parser + queue done; translation stub |
| `src/kernel` | syscalls, NIDs, modules, savedata, trophies, profiles | Scaffolding done; handlers stub |
| `src/storage` | PKG, virtual FS, SSD model | Done (metadata/queue); PFS stub |
| `src/audio` | mixer, WAV writer, spatializer, backends | Mixer done; HRTF stub |
| `src/input` | DualSense reports | Parser done; HID transport stub |
| `src/frontend` | game list, per-game config | Done |
| `src/debugger` | breakpoints, REPL | Done (interpreter only) |
| `src/compat` | compatibility DB, patches | Done |
| `src/perf` | frame pacing, save states | Done (CPU+RAM states) |

## Threading model

- Main thread: CPU execution + frontend.
- Worker threads (`ThreadPool`): shader compilation, SSD reads.
- GPU work will get its own submission thread when Vulkan lands.
- Shared state is guarded by mutexes at module boundaries; the design
  doc for each subsystem names its locks (see docs/performance.md).
