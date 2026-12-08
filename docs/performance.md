# Performance: multithreading, frame pacing, save states

## Multithreading

The emulator is threaded from the start, because the work splits
naturally:

- **Main thread**: CPU execution + frontend.
- **Worker threads** (`ThreadPool`, `src/common/threadpool.h`):
  shader compilation (`ShaderCompileQueue`), SSD reads (`SsdModel`).
- **GPU submission thread** (planned): owns the Vulkan queue when the
  renderer lands, so the CPU never blocks on the GPU.
- Shared state is guarded by mutexes at module boundaries. The rule:
  a module owns its data; cross-module access goes through its public
  methods, which lock internally.

## Frame pacing (`src/perf/framepacing.{h,cpp}`)

A game that renders at 60 FPS presents one frame every 16.667 ms. If
frames arrive unevenly the game stutters even at a high average rate.
`FramePacer` measures inter-frame times on a steady clock, tracks
jitter (mean |interval − target|), and tells the presentation layer how
long to wait before the next present so output stays on a steady
cadence. FPS unlock (a game running above its 30 FPS cap) is handled by
the patch system; the pacer then paces at the unlocked rate.

## Hot-path optimisation (Dec 2026)

Measured with `bench/bench.cpp` (median of 3 runs per benchmark, same
machine, Release build). The machine is a shared VM, so treat the
absolute numbers as approximate and the ratios as the signal.

### What was slow, and what changed

| Hot path | Before | What changed | After |
| --- | --- | --- | --- |
| CPU interpreter dispatch | 33 Msteps/s | The old `step()` fetched every instruction byte with its own `Memory::read()` call — one unordered_map lookup per byte. Now it fetches the whole 15-byte instruction window in one `Memory::data_ptr()` call (single-page fast path), falling back to per-byte fetches only when an instruction crosses a page boundary (same fault behaviour). | ~108 Msteps/s (3.2x) |
| Memory read/write | 784 MB/s | Every access did an `unordered_map` lookup. Added a 256-entry direct-mapped page cache (`Memory::find_page`), cleared on map/unmap/protect. Pointers into the map stay valid (node-based container; only erasure invalidates, and that clears the cache). | ~4,900 MB/s (6.2x) |
| PM4 parsing | 35 Mpackets/s | `submit()` copied every packet body into a `std::vector` (`pkt.body.assign`) that nothing read — one heap allocation per packet. Removed; only the opcode is used. Unknown-opcode log strings are now only built when debug logging is on. | ~170 Mpackets/s (4.8x) |
| Shader queue | ~635k jobs/s | `submit()` copied the shader bytecode twice (entry copy + lambda capture copy). Added an rvalue overload that moves it into the worker; one copy remains (the caller-visible job). No measurable change on 4-byte test shaders; the win shows on real (multi-KB) shaders. | ~650k jobs/s (flat, as expected) |
| Audio mixer | ~1,800 Msamples/s | Added `mix_stereo_into()` — same mix into a caller-owned, reused buffer, so a real-time loop allocates nothing per buffer. The mix math itself is unchanged (and already vectorised at -O3). | ~1,900–2,300 Msamples/s with reuse (noisy; ~10–25%) |

### What was deliberately NOT done

- No computed-goto in the interpreter: with ~15 opcodes the switch
  is not the bottleneck — the memory lookups were. Revisit when the
  opcode count grows.
- No `-march=native` by default: it makes the binary unportable.
  It is an opt-in CMake option (`-DPS5EMU_MARCH_NATIVE=ON`).
- No micro-optimisation that did not measure faster. The audio
  clamp pass, for example, stays a separate pass because the clamp
  must apply after all channels are summed.

### Build optimisation

- **LTO**: `PS5EMU_ENABLE_LTO` (default ON for Release builds,
  via `CheckIPOSupported`; verified `-flto=auto` in the flags).
  Turn it off with `-DPS5EMU_ENABLE_LTO=OFF` if link times hurt.
- **Build times** (same throttled VM, clean build, Release, `-j4`):
  92 files / pre-optimisation tree: ~53 s. Current tree (100 files,
  incl. bench + LTO): ~61 s. The +8 s is the new files plus LTO's
  link step; incremental builds are seconds.
- **Headers**: kept lean — new modules include only what they use;
  no new third-party dependencies (Vulkan detection uses dlopen,
  DLSS is an opt-in SDK path, nothing vendored).

### How to re-measure

```bash
cmake --build build --target ps5emu_bench
./build/ps5emu_bench   # median of 3 runs per benchmark
```

## Save states (`src/perf/savestate.{h,cpp}`)

A save state is a snapshot of the whole emulated machine at one moment.
Loading it restores the machine exactly. This is hard in a real
emulator — GPU state, audio buffers and host-side Vulkan objects must be
reconstructed — which is why the format is versioned and the snapshot is
split into labelled sections so the loader can reject a state it cannot
restore.

What works today: CPU registers + the full mapped RAM contents, with a
CRC-32 checksum and a magic/version header. `SaveStateManager::capture`
/ `save` / `load` / `restore` are all real and tested, including the
checksum-mismatch rejection.

What is NOT captured yet (and why the loader fails loudly instead of
silently resuming a broken machine):

- **GPU state** — command-buffer position, render targets, shader cache
  state, Vulkan objects. Needs the renderer first.
- **Audio state** — mixer buffers, voice positions.
- **Kernel state** — open files, timers, thread states.
- **Input state** — controller state at the moment of the snapshot.

Each of those becomes a section in the format as it lands; the version
number increments when the format changes, and old states are rejected
rather than mis-restored.
