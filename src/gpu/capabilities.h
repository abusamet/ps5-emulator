// Vulkan capability detection (no Vulkan SDK required).
//
// The renderer will need Vulkan, but this repo has zero third-party
// dependencies and no Vulkan SDK on the build machine — so capability
// detection is split in two, and both halves are honest:
//
//   - `GpuCapabilities::from_extension_list()` is a pure data model:
//     given a device name, vendor id, API version and the extension
//     list a Vulkan implementation reports, it answers "can this GPU
//     do ray tracing / mesh shaders / the things the renderer needs?"
//     It is fully testable with synthetic extension lists.
//   - `probe_loader()` is the only live probe: it dlopens the Vulkan
//     loader library (libvulkan.so.1 / vulkan-1.dll) and calls
//     vkEnumerateInstanceVersion through a hand-rolled function
//     pointer — the one Vulkan entry point the loader always exports.
//     No loader, no Vulkan headers, no GPU: it reports "not
//     available" and the emulator falls back cleanly. It never claims
//     a capability it has not seen.
//
// Required extensions (see docs/hardware-support.md for what each is
// for): swapchain for presentation, the ray-tracing trio
// (acceleration_structure / ray_tracing_pipeline / ray_query) plus
// deferred_host_operations, dynamic rendering, mesh shaders, and
// synchronization2. The renderer checks these at startup and refuses
// to start the GPU path — with a clear message — instead of crashing
// halfway through a frame.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::gpu {

// The Vulkan extensions the renderer will require (all Khronos
// extension names, as reported by vkEnumerateDeviceExtensionProperties).
inline const char* kExtSwapchain = "VK_KHR_swapchain";
inline const char* kExtAccelStructure = "VK_KHR_acceleration_structure";
inline const char* kExtRayTracingPipeline = "VK_KHR_ray_tracing_pipeline";
inline const char* kExtRayQuery = "VK_KHR_ray_query";
inline const char* kExtDeferredHostOps = "VK_KHR_deferred_host_operations";
inline const char* kExtDynamicRendering = "VK_KHR_dynamic_rendering";
inline const char* kExtMeshShader = "VK_EXT_mesh_shader";
inline const char* kExtSync2 = "VK_KHR_synchronization2";
inline const char* kExtDescriptorIndexing = "VK_EXT_descriptor_indexing";

// Well-known Vulkan vendor ids (Khronos vendor registry).
constexpr uint32_t kVendorNvidia = 0x10DE;
constexpr uint32_t kVendorAmd = 0x1002;
constexpr uint32_t kVendorIntel = 0x8086;

// Decode a Vulkan API version (VK_MAKE_VERSION) into "major.minor.patch".
std::string vk_version_string(uint32_t version);

struct GpuCapabilities {
  std::string device_name;   // e.g. "NVIDIA GeForce RTX 5090"
  uint32_t vendor_id = 0;
  uint32_t api_version = 0;  // VK_MAKE_VERSION value, 0 = unknown
  bool loader_present = false;
  std::vector<std::string> extensions;  // device extensions reported

  // Build from a known extension list (tests, or a real enumeration).
  static GpuCapabilities from_extension_list(
      const std::string& device_name, uint32_t vendor_id,
      uint32_t api_version, const std::vector<std::string>& extensions);

  // Live probe: is a Vulkan loader installed, and what instance
  // version does it report? Never throws, never crashes when Vulkan
  // is absent — loader_present is simply false.
  static GpuCapabilities probe_loader();

  bool has_extension(const std::string& name) const;

  // The extensions the renderer requires (see required_extensions()).
  static std::vector<std::string> required_extensions();
  // Extensions from the required list that this device lacks.
  std::vector<std::string> missing_required() const;
  bool meets_requirements() const { return missing_required().empty(); }

  // Feature groups, derived from the extension list only.
  bool ray_tracing() const;   // accel structure + pipeline + query + deferred ops
  bool mesh_shaders() const;  // VK_EXT_mesh_shader
  bool dynamic_rendering() const;

  const char* vendor_name() const;
  std::string summary() const;
};

}  // namespace ps5emu::gpu
