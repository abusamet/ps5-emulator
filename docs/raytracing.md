# Ray tracing: PS5 hardware -> Vulkan

## How the PS5 does ray tracing

The PS5 GPU is AMD RDNA 2 (Oberon, 36 compute units). Every RDNA 2
compute unit contains a **Ray Accelerator**: fixed-function hardware
for BVH traversal that does **4 ray-box tests or 1 ray-triangle
test per clock**. Games do not talk to it directly — they use Sony's
GNM graphics API, which exposes ray dispatch as part of the normal
command-buffer flow. Ray tracing on PS5 is selective (shadows and
reflections in specific scenes, denoised with temporal accumulation)
because the hardware is modest next to a desktop RTX card; it is not
a blanket scene-wide path tracer.

Sources: AMD's public RDNA 2 documentation (ray accelerator per CU,
4 box / 1 tri per clock); the PS5's GNM API as described in public
emulation research (see docs/state-of-ps5-emulation.md).

## How it maps to Vulkan

The Vulkan ray-tracing extensions are the direct equivalent:

| PS5 concept | Vulkan equivalent |
| --- | --- |
| BVH (game-built acceleration structure) | `VK_KHR_acceleration_structure` (BLAS/TLAS) |
| Ray dispatch from a shader | `VK_KHR_ray_tracing_pipeline` (raygen/closest-hit/miss shaders) |
| Inline ray query from a compute shader | `VK_KHR_ray_query` |
| Building acceleration structures on the host | `VK_KHR_deferred_host_operations` |
| Newer maintenance features | `VK_KHR_ray_tracing_maintenance1` |

A PS5 ray dispatch therefore becomes: build the acceleration
structure from the game's geometry, then run a ray query (or a ray
tracing pipeline) against it. The scene data is the same; only the
API changes.

## What is implemented here

`src/gpu/raytracing.{h,cpp}` — all CPU-side, all tested:

- **`Bvh`** — a real BVH builder (median split on the longest
  centroid axis) and an iterative slab-test traverser returning the
  closest hit. This is the software model of what the Ray
  Accelerator does in hardware: same traversal shape, same
  closest-hit semantics, ~1000x slower. Used for correctness
  testing and as the fallback path.
- **`RayQuery`** — a software ray query with the same call shape as
  `VK_KHR_ray_query` (`initialize` / `proceed` / `hit` /
  `intersection_t`). Game code written against it ports to the
  Vulkan path unchanged. CPU fallback for machines without RT
  hardware.
- **`ray_hits_aabb` / `ray_hits_triangle`** — the slab test and the
  Möller–Trumbore triangle test. Backface culling is OFF (the PS5
  accelerator reports both faces; double-sided geometry is common).

## What is a stub (and why)

- **`RayTracingPipeline::build_acceleration_structure()`** — returns
  a clear error. Building a GPU-side acceleration structure needs
  the Vulkan renderer, which does not exist yet. It never returns
  fake data.
- **Shader-side ray tracing** — a real pipeline needs raygen /
  closest-hit / miss shaders translated from RDNA 2 bytecode. That
  is part of the shader-translation work (docs/gpu-translation.md).

## What needs real hardware to verify

- That the CPU BVH's closest-hit results match the GPU's for the
  same scene (needs a Vulkan device with
  `VK_KHR_ray_tracing_pipeline`).
- Performance: the CPU fallback is a correctness tool, not a
  performance path. Real-time ray tracing needs RT hardware — see
  docs/hardware-support.md for which GPUs have it.
- Denoising: PS5 games denoise with temporal accumulation. Our
  ray query returns raw hits; a denoiser (or DLSS Ray
  Reconstruction on RTX — see docs/dlss.md) is future work.

## Related

- `src/gpu/capabilities.{h,cpp}` — detects whether the host GPU
  actually exposes the ray-tracing extensions
  (`GpuCapabilities::ray_tracing()`).
- `docs/hardware-support.md` — which current GPUs have RT hardware.
