# Hardware support: current CPUs and GPUs (Dec 2026)

What this emulator needs from the host machine, what the current
hardware provides, and how the code adapts. All hardware facts below
are from the vendors' published specifications (see Sources at the
end). Prices are launch prices, not street prices.

## CPUs

The PS5 CPU is an 8-core Zen 2. The host CPU's job is running the
interpreter now and the JIT later; the wider its vector units, the
faster the SIMD-heavy paths (audio mixing, upscaling, shader work)
can go. The emulator never assumes an instruction set — it detects
it at runtime (`src/cpu/features.{h,cpp}`) and picks the widest
usable path (AVX-512 > AVX2 > scalar).

### AMD Ryzen 9000 series (Zen 5, AM5, TSMC 4nm)

| Model | Cores/Threads | Boost | Cache (L2+L3) | TDP |
| --- | --- | --- | --- | --- |
| Ryzen 9 9950X | 16 / 32 | 5.7 GHz | 80 MB | 170 W |
| Ryzen 9 9900X | 12 / 24 | 5.6 GHz | 76 MB | 120 W |
| Ryzen 7 9700X | 8 / 16 | 5.5 GHz | 40 MB | 65 W |
| Ryzen 5 9600X | 6 / 12 | 5.4 GHz | 38 MB | 65 W |

What matters for the emulator: **native full-width 512-bit
AVX-512** (Zen 4 double-pumped 256-bit ops for AVX-512; Zen 5 has a
real 512-bit datapath), +16% IPC over Zen 4, DDR5-5600, AM5 socket
supported until 2027+. A 9950X is the best host CPU for this project
today: 16 cores for the thread pool (shader compilation, SSD reads,
audio) plus the widest vector path.

### Intel Core Ultra 200 series (Arrow Lake, LGA1851)

| Family | Cores | Notes |
| --- | --- | --- |
| Core Ultra 200S (desktop) | Up to 8P + 16E (24 cores / 24 threads) | Lion Cove P-cores + Skymont E-cores, DDR5-only, no Hyper-Threading |
| Core Ultra 200HX (laptop) | Up to 8P + 16E (24 cores) | 5.5 GHz P-core boost, 13 TOPS NPU |
| Core Ultra 200H / 200U (laptop) | Lower core counts | Thin-and-light parts |

What matters for the emulator — and the trap: **"Arrow Lake" is not
one ISA.** Intel's own documentation lists AVX2 for the family, and
explicitly cautions that AVX and AVX2 may not be available on every
SKU. AVX-512 is **not** in Intel's published spec for the desktop
Core Ultra 9 285K — do not buy Arrow Lake expecting it, and do not
assume it from the family name. Mobile parts differ again. The
emulator handles this by detecting per-SKU at runtime; an Arrow
Lake desktop runs the AVX2 path, a Ryzen 9000 runs the AVX-512 path,
and both are correct.

### Minimum / recommended host CPU

| | CPU | Why |
| --- | --- | --- |
| Minimum | Any x86-64 with SSE4.2 (2011+) | Baseline interpreter path |
| Recommended | 8+ cores with AVX2 | Thread pool + AVX2 code path |
| Best today | Ryzen 9 9950X (Zen 5, AVX-512) | Widest vector path, most cores |

## GPUs

The GPU path is Vulkan. The emulator needs a Vulkan 1.3+ device
with the extensions in `GpuCapabilities::required_extensions()` —
the full list is in `src/gpu/capabilities.{h,cpp}`. The table below
is what the current hardware provides.

### NVIDIA GeForce RTX 50 series (Blackwell, TSMC 4N)

| Model | CUDA cores | Memory | Power | Launch price |
| --- | --- | --- | --- | --- |
| RTX 5090 | 21,760 | 32 GB GDDR7 | 575 W | $1,999 |
| RTX 5080 | 10,752 | 16 GB GDDR7 | 360 W | $999 |
| RTX 5070 Ti | 8,960 | 16 GB GDDR7 | 300 W | $749 |
| RTX 5070 | 6,144 | 12 GB GDDR7 | 250 W | $549 |

5th-gen Tensor cores, 4th-gen RT cores, Vulkan 1.4, PCIe 5.0,
DisplayPort 2.1b. The only GPUs that run DLSS Multi Frame
Generation and DLSS 5 (see docs/dlss.md). Best ray tracing in
2026, best upscaling (DLSS). The 5090 is the best host GPU for
this project if money is no object; the 5070 Ti is the sensible
high-end pick.

### AMD Radeon RX 9000 series (RDNA 4, TSMC 4nm)

| Model | Compute units | Memory | Power | Launch price |
| --- | --- | --- | --- | --- |
| RX 9070 XT | 64 | 16 GB GDDR6 | 304 W | $599 |
| RX 9070 | 56 | 16 GB GDDR6 | 220 W | $549 |

3rd-gen ray-tracing accelerators, 2nd-gen AI accelerators, FSR 4
(RDNA 4 only) plus FSR Redstone ML frame generation. Closest to
the PS5's own RDNA lineage, which makes it the most interesting
card for shader-translation testing. Best performance per dollar in
2026; ray tracing still trails NVIDIA (notably path tracing).

### Intel Arc B-series (Battlemage, Xe2)

| Model | Memory | Launch price |
| --- | --- | --- |
| Arc B580 | 12 GB | $249 |
| Arc B570 | 12 GB | $219 |

Xe2 hardware with ray tracing, XMX AI engines, XeSS 2 upscaling
and frame generation. Best budget card for 1080p/1440p. Driver
maturity still trails NVIDIA/AMD, and Intel has reportedly
stepped back from discrete GPUs beyond Battlemage (Arc Celestial
dGPU cancelled, focus moved to integrated Xe3) — buy it for what
it is today, not for a roadmap.

## What the emulator needs from the GPU (Vulkan)

| Requirement | Why | Who has it |
| --- | --- | --- |
| Vulkan 1.3+ | Baseline API | All three vendors (RTX 50: 1.4) |
| `VK_KHR_swapchain` | Presenting frames | All |
| `VK_KHR_acceleration_structure` + `VK_KHR_ray_tracing_pipeline` + `VK_KHR_ray_query` + `VK_KHR_deferred_host_operations` | Ray tracing (see docs/raytracing.md) | RTX 20+, RX 6000+ (RDNA 2+), Arc A/B |
| `VK_EXT_mesh_shader` | Mesh shaders (future renderer work) | RTX 30+, RX 7000+, Arc A/B |
| `VK_KHR_dynamic_rendering` | Render passes without framebuffers | All current GPUs |
| `VK_KHR_synchronization2` | Modern sync primitives | All current GPUs |
| `VK_EXT_descriptor_indexing` | Bindless resources | All current GPUs |

`GpuCapabilities` (`src/gpu/capabilities.{h,cpp}`) detects all of
this at runtime: `meets_requirements()` gates the GPU path, and
`ray_tracing()` / `mesh_shaders()` gate the optional features.
Without a Vulkan loader installed it reports "not available" and
the emulator falls back cleanly — it never crashes on a machine
without a GPU.

## Support matrix (host hardware -> emulator features)

| Host hardware | CPU path | GPU path | DLSS | Ray tracing |
| --- | --- | --- | --- | --- |
| Ryzen 9000 + RTX 5090 | AVX-512 | Full | All (incl. DLSS 5 + MFG) | Full |
| Ryzen 9000 + RX 9070 XT | AVX-512 | Full | None (FSR instead) | Full (Vulkan RT) |
| Core Ultra 200S + RTX 5080 | AVX2 | Full | All except DLSS 5 + MFG* | Full |
| Core Ultra 200S + Arc B580 | AVX2 | Full | None (XeSS instead) | Full (Vulkan RT) |
| Any SSE4.2 CPU + any Vulkan 1.3 GPU | Scalar | Full | None | If extensions present |
| No GPU / no Vulkan loader | Scalar | CPU fallback only | None | CPU fallback (slow) |

\* RTX 40 runs Frame Generation but not Multi Frame Generation or
DLSS 5; RTX 50 runs everything. See docs/dlss.md for the matrix.

## Sources

- AMD Ryzen 9000 specs: AMD launch materials via Guru3D / Tom's
  Hardware (9950X 16C/32T 5.7 GHz, Zen 5 native AVX-512).
- Intel Core Ultra 200: Intel product documentation via
  cloudspress / pcnmobile (200S/200H/200U families, AVX2
  documented, AVX-512 not in the 285K spec, per-SKU variance).
- NVIDIA RTX 50: NVIDIA CES 2025 announcement via Wikipedia /
  GSMArena / PC Gamer (Blackwell, 5090 21,760 CUDA, GDDR7,
  DLSS 4, Vulkan 1.4).
- AMD RX 9000 / Intel Arc B: AMD launch announcement 28 Feb 2025
  (9070 XT 64 CU, 16 GB, $599; RDNA 4 3rd-gen RT accelerators,
  FSR 4); Intel Arc B-Series announcement 3 Dec 2024 (B580 $249,
  B570 $219, Xe2, XeSS 2).
- DLSS 5: NVIDIA DLSS feature matrix via macmyths (Sep 2026).
