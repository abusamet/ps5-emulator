# DLSS support (NVIDIA, proprietary, optional)

## What DLSS is

DLSS (Deep Learning Super Sampling) is NVIDIA's family of neural
rendering technologies. Each member solves a different problem, and
each has different hardware requirements — "supports DLSS" is not one
claim. Sources: NVIDIA's DLSS technology pages and feature matrix,
as summarised in Dec 2026.

| Feature | What it does | Needs |
| --- | --- | --- |
| Super Resolution | Reconstructs a higher-resolution image from a lower-resolution render + temporal history | Any RTX (20/30/40/50) |
| Frame Generation | Inserts one AI-generated frame between rendered frames | RTX 40 / 50 |
| Multi Frame Generation | Inserts up to 3 generated frames per rendered frame | RTX 50 only |
| Ray Reconstruction | Neural model replaces the conventional denoiser for ray-traced lighting | Any RTX (20/30/40/50) |
| DLAA | DLSS at native resolution — anti-aliasing with no upscaling | Any RTX (20/30/40/50) |
| DLSS 5 Neural Rendering | 3D-Guided Neural Rendering: an extra stage that enhances lighting/material behaviour (subsurface scattering, hair/foliage light transmission, contact shadows, micro-reflections) from the engine's own scene data | RTX 50 only |

DLSS 5 debuted in NBA 2K27 (3 Sep 2026). It is an optional stage on
top of the others, not a replacement for them, and a game must
integrate each feature explicitly — installing an RTX 50 card does
not add DLSS 5 to an unsupported game.

## What DLSS is NOT for this project

PS5 games do not use DLSS. On the console they use PSSR
(PlayStation Spectral Super Resolution, PS5 Pro) or FSR-style
upscaling. DLSS in this repo is a **PC-side enhancement**: once the
Vulkan renderer produces frames, an RTX GPU can upscale them
(Super Resolution), generate extra frames (Frame Generation), and
denoise ray tracing (Ray Reconstruction). It is an output-stage
feature, not part of the emulation itself.

## The proprietary limit (read this first)

DLSS is NVIDIA proprietary software:

- It needs the **DLSS SDK** (NGX) — headers and the runtime library
  (`nvngx_dlss.dll` on Windows, `libnvidia-ngx` on Linux). The SDK
  cannot be bundled in this repo: it is NVIDIA's property, under
  NVIDIA's licence, and it is not in the tree.
- It needs an **RTX GPU** at runtime. DLSS runs on Tensor cores;
  AMD and Intel GPUs cannot run it, full stop.
- It **cannot be tested here**: this environment has no RTX GPU and
  no SDK. Every DLSS claim in this repo is either pure logic (the
  support matrix, tested) or an explicitly-marked stub.

## How the integration works

`src/gpu/dlss.{h,cpp}`:

- `DlssBackend::feature_supported(feature, tier)` — the support
  matrix above as pure logic. Real, tested (tests/test_dlss.cpp).
- `DlssBackend::validate(config, error)` — rejects a config the
  tier cannot run (e.g. Multi Frame Generation on an RTX 40) with a
  named error.
- `DlssBackend::initialize()` / `evaluate()` — stubs. Without the
  SDK they return false with a message explaining how to enable it.
  They never fake an output image.
- `SdkDlssDriver` (compiled only with `-DUSE_DLSS=ON`) — the
  skeleton where the NGX calls go, with the integration points
  named: `NVSDK_NGX_Init()`, `NVSDK_NGX_D3D12_CreateFeature()`,
  `NVSDK_NGX_D3D12_EvaluateFeature()`,
  `NVSDK_NGX_D3D12_ReleaseFeature()`, `NVSDK_NGX_Shutdown()`.
  (Vulkan integrations use the NGX Vulkan helpers in the same SDK.)

## Enabling it (for a user with an RTX GPU)

```bash
# 1. Get the DLSS SDK from NVIDIA's developer site (free, account needed).
# 2. Build with the SDK path:
cmake -S . -B build -DUSE_DLSS=ON -DDLSS_SDK_DIR=/path/to/dlss-sdk
cmake --build build -j
```

Without `DLSS_SDK_DIR`, configure fails with a clear message
instead of a missing-header error. Without an RTX GPU, the backend
still reports unavailable at runtime.

## What is still missing

- Wiring `SdkDlssDriver` against a real SDK (needs an RTX machine
  + the SDK — nobody on this project has both yet).
- Feeding it real inputs: colour buffer, motion vectors, depth,
  exposure. Those come from the Vulkan renderer, which does not
  exist yet.
- A per-game DLSS settings UI (which features, which quality preset).

## Alternatives (open)

- **FSR 1** (AMD FidelityFX): open source, any GPU, CPU-side
  implementation already planned in `src/gpu/upscale.{h,cpp}`.
- **FSR 4** (AMD, RDNA 4 only) and **XeSS** (Intel): vendor-locked
  like DLSS, same SDK problem, lower priority.
- The CPU upscaler (nearest/bilinear) works everywhere today.
