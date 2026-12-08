# GPU: RDNA 2 / GNM-GNMX to Vulkan translation

## Hardware recap

- Custom AMD RDNA 2 "Oberon": 36 CUs, 2304 shaders, up to 2.23 GHz,
  10.28 TFLOPS, hardware ray tracing, primitive shaders, double-rate
  FP16. PS5 Pro "Viola": 60 CU RDNA 3, 16.7 TFLOPS.
- Unified memory: the GPU reads the same 16 GiB GDDR6 pool as the CPU
  ("garlic" fast pool / "onion" pool — placement policy, not separate
  chips). Wave64 execution, ACE async compute queues.

## How games talk to the GPU

- **GNM** (low-level, Vulkan-like) and **GNMX** (higher-level,
  D3D11-like). Games write PM4 packets (AMD's hardware command format)
  into command buffers and submit them to the GPU.
- Shaders are written in **PSSL** (PlayStation Shader Language,
  HLSL-compatible) and shipped compiled for RDNA 2.
- PM4 type-3 packets: bits 31:30 = 3, bits 29:16 = count, bits 15:8 =
  opcode; a packet occupies count+2 dwords. Known opcodes: NOP 0x10,
  SET_BASE 0x11, CLEAR_STATE 0x12, DISPATCH_DIRECT 0x15, DRAW_INDIRECT
  0x24, DRAW_INDEX_AUTO 0x2D, DRAW_INDEX_2 0x2E, INDIRECT_BUFFER 0x3F
  (AMD public PM4 definitions, as used by Mesa/RADV).

## What exists today

- `src/gpu/gpu.{h,cpp}`: a strict PM4 packet decoder. It validates
  packet structure and counts draws/dispatches/indirect buffers. It
  does not render anything (no Vulkan here yet).
- `src/gpu/shader.{h,cpp}`: `ShaderTranslator::translate()` is a stub
  (NotImplemented). `ShaderCompileQueue` is a real async queue on the
  thread pool with hash dedup and status reporting — the mechanism
  shadPS4/RPCS3 use to avoid shader-compilation stutter.
- `src/gpu/upscale.{h,cpp}`: CPU-side nearest + bilinear scaling on
  RGBA8 buffers (real, tested). FSR1 is NotImplemented — the FidelityFX
  SDK is not vendored; it only makes sense once a Vulkan renderer exists.

## The translation pipeline (to build)

1. **PM4 execution**: walk command buffers; for each draw/dispatch,
   resolve the bound shader, buffers, textures and render targets from
   guest memory (they are GNM objects — `Gnm::ShaderBinary/Buffer/
   Texture/RenderTarget/DrawCommandBuffer`).
2. **Shader decompilation**: decode RDNA 2 shader bytecode into an IR,
   then emit SPIR-V. shadPS4's GCN→SPIR-V recompiler (modelled on yuzu's
   Hades compiler) is the blueprint. This is a multi-month project on
   its own — shader ISA, register allocation, control flow, texture
   sampling, and the GNM shader-binary header format all need research.
3. **Vulkan renderer**: create VkDevice/VkQueue, translate GNM render
   targets to VkImage/VkFramebuffer, submit draws. Vulkan 1.3 +
   VK_KHR_swapchain + VK_KHR_push_descriptor (the shadPS4 baseline).
4. **Async compilation**: shaders compile on worker threads while the
   game runs; the first run of a new area stutters, later runs hit the
   on-disk shader cache (keyed by the FNV-1a hash in `ShaderBinary`).
5. **Resolution scaling**: render at a higher internal resolution
   (the `resolution_scale` setting), then upscale. FSR1 via the
   FidelityFX SDK once the renderer exists.
6. **FPS unlock**: a 30 FPS cap is usually a game-side wait or a
   vsync-locked frame counter. Unlocking it is a per-game patch (see
   docs/compatibility.md), not a GPU feature — the GPU side just has to
   present faster than 30 Hz when asked.

## Open research questions

- Exact GNM shader-binary header layout (how to find the code, inputs
  and constants in a `Gnm::ShaderBinary`).
- RDNA 2 instruction encoding details beyond the public ISA docs.
- How the PS5's primitive shaders / mesh shaders map to Vulkan.
- Ray tracing: the PS5 has hardware RT; Vulkan ray tracing is the
  target, but no emulator has shipped it yet. The CPU-side model for
  it now exists: `src/gpu/raytracing.{h,cpp}` (BVH + software ray
  query) and docs/raytracing.md; the GPU pipeline is still a stub.
- Upscaling backends: DLSS (proprietary SDK, RTX only — see
  docs/dlss.md) and FSR 1 (open, planned). The upscaler interface is
  in `src/gpu/upscale.{h,cpp}`; DLSS has its own backend in
  `src/gpu/dlss.{h,cpp}`.
