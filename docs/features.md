# Feature list

Every feature a PS5 emulator needs, with its status in this repo and
where the design lives. Nothing is silently skipped; anything not
working is marked Stub or Planned and the doc says what is missing.

## CPU

- Interpreter — Done (skeleton, ~15 opcodes). `src/cpu/cpu.{h,cpp}`.
- JIT/recompiler design — Stub (IR lifter + block cache real, no native
  codegen). `src/cpu/jit.{h,cpp}`, design: docs/cpu-jit.md.
- Full Zen 2 coverage plan — docs/cpu-jit.md (opcode groups, SIMD,
  flags, exceptions).
- Host CPU feature detection — Done (CPUID: SSE4.2, AVX/AVX2, FMA,
  BMI1/BMI2, AVX-512 incl. OS XCR0 state check, SHA, LZCNT; picks the
  widest usable code path AVX-512 > AVX2 > scalar with fallback).
  `src/cpu/features.{h,cpp}`, docs/hardware-support.md.
  Tested: tests/test_cpu_features.cpp.

## GPU

- RDNA 2 / GNM-GNMX to Vulkan translation — Stub (PM4 parser done,
  translation not implemented). `src/gpu/gpu.{h,cpp}`,
  design: docs/gpu-translation.md.
- Shader decompiler — Stub (`ShaderTranslator::decompile` returns a
  comment). Design: docs/gpu-translation.md.
- Async shader compilation — Done (thread-pool queue, hash dedup,
  status reporting). `src/gpu/shader.{h,cpp}`.
- Resolution upscaling — Done on CPU (nearest + bilinear, tested);
  FSR1 Planned (needs the FidelityFX SDK + a Vulkan renderer);
  DLSS is a separate optional backend (see below).
  `src/gpu/upscale.{h,cpp}`.
- DLSS — Done (support matrix + validation, tested); runtime backend
  is a Stub by design: proprietary SDK + RTX GPU required, neither
  bundled nor present here. Build with `-DUSE_DLSS=ON
  -DDLSS_SDK_DIR=...` to enable the SDK skeleton.
  `src/gpu/dlss.{h,cpp}`, docs/dlss.md. Tested: tests/test_dlss.cpp.
- Ray tracing — Done on CPU (BVH builder + traversal + software ray
  query mirroring VK_KHR_ray_query, tested); GPU pipeline is a Stub
  (needs the Vulkan renderer + `VK_KHR_acceleration_structure`).
  `src/gpu/raytracing.{h,cpp}`, docs/raytracing.md.
  Tested: tests/test_raytracing.cpp.
- Vulkan capability detection — Done (extension-list model +
  live loader probe via dlopen, no Vulkan SDK needed; required
  extensions, ray-tracing/mesh-shader gates, graceful fallback).
  `src/gpu/capabilities.{h,cpp}`, docs/hardware-support.md.
  Tested: tests/test_capabilities.cpp.
- FPS unlock — Planned (patch-based; see docs/compatibility.md).

## Memory

- Unified GDDR6 model — Done (16 GiB pool, garlic/onion placement).
  `src/memory/pools.{h,cpp}`.
- Page tables — Done (16 KiB pages, permissions, `protect()`).
  `src/memory/memory.{h,cpp}`.
- Shared memory — Done at the model level (one pool shared by CPU/GPU);
  Orbis shared-memory syscalls are part of the kernel HLE work.

## Storage

- PKG loading — Done for metadata (header + entry table); PFS layer
  is a research task. `src/storage/pkg.{h,cpp}`, docs/storage.md.
- File system — Done (virtual FS with mounts + traversal protection).
  `src/storage/filesystem.{h,cpp}`.
- SSD model — Done (5.5 GB/s bandwidth model + async read queue).
  `src/storage/ssd.{h,cpp}`.

## Audio

- Tempest 3D audio — Stub for the spatial part: mixer, WAV writer and
  simple pan/attenuation spatializer are real and tested; true HRTF
  convolution is Planned. `src/audio/audio.{h,cpp}`, docs/audio.md.

## Input

- DualSense — Done for the USB report parser (sticks, buttons, gyro,
  accel, touchpad, battery); HID transport Planned (hidapi/SDL).
  Adaptive-trigger effects: Off is encoded, other modes are a Stub
  with the design in docs/input.md. `src/input/dualsense.{h,cpp}`.

## System

- Orbis OS syscall HLE — Stub (table + dispatch real; handlers TBD).
  `src/kernel/syscall.{h,cpp}`, docs/system.md.
- SPRX module loading — Done for PT_LOAD mapping; DYNLIBDATA parsing,
  relocations and TLS are TBD. `src/kernel/modules.{h,cpp}`.
- Save data — Done. `src/kernel/savedata.{h,cpp}`.
- Trophies — Done (real Platinum rule). `src/kernel/trophy.{h,cpp}`.
- User profiles — Done. `src/kernel/profile.{h,cpp}`.

## Frontend / UI

- Game list — Done (scan + param.sfo + persistence).
  `src/frontend/gamelist.{h,cpp}`.
- Settings — Done (global INI + per-game overrides).
  `src/common/config.{h,cpp}`, `src/frontend/pergame.{h,cpp}`.
- Debugger — Done for the interpreter (breakpoints, step, regs/mem
  dump, REPL). `src/debugger/debugger.{h,cpp}`, docs/frontend.md.
- Logging — Done (leveled, subsystem-tagged). `src/common/log.{h,cpp}`.
- A graphical UI (Qt/ImGui, like shadPS4's QtLauncher) is Planned;
  the CLI is the frontend today.

## Compatibility

- Compatibility database — Done (TSV format). `src/compat/compatdb.{h,cpp}`,
  docs/compatibility.md.
- Game patches/hacks — Done (parse, verify-then-apply).
  `src/compat/patches.{h,cpp}`.

## Performance

- Multithreading — Done at the infrastructure level (thread pool,
  shader queue, SSD queue). Per-subsystem locking as each lands.
- Frame pacing — Done. `src/perf/framepacing.{h,cpp}`.
- Save states — Done for CPU + RAM (CRC-checked); GPU/audio/kernel
  state is Planned. `src/perf/savestate.{h,cpp}`, docs/performance.md.
- Hot-path optimisation — Done for the current code (page cache +
  single-fetch interpreter, PM4 body-copy removal, shader-queue
  move overload, allocation-free audio mix). Benchmarks:
  `bench/bench.cpp`, numbers in docs/performance.md.
- Build optimisation — Done (LTO option for Release, `-march=native`
  opt-in, build times in docs/performance.md).

## Hardware support

- Current CPUs (Ryzen 9000 / Zen 5, Core Ultra 200 / Arrow Lake) —
  documented with what the emulator needs from each; runtime
  detection in `src/cpu/features.{h,cpp}`. docs/hardware-support.md.
- Current GPUs (RTX 50 / Blackwell, RX 9000 / RDNA 4, Arc B /
  Battlemage) — documented with Vulkan requirements; runtime
  detection in `src/gpu/capabilities.{h,cpp}`.
  docs/hardware-support.md.
