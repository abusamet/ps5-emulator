// Vulkan capability detection — data model (real) + loader probe.
#include "gpu/capabilities.h"

#include <algorithm>
#include <sstream>

#if defined(__linux__)
#include <dlfcn.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

namespace ps5emu::gpu {

std::string vk_version_string(uint32_t version) {
  uint32_t major = version >> 22;
  uint32_t minor = (version >> 12) & 0x3FF;
  uint32_t patch = version & 0xFFF;
  std::ostringstream ss;
  ss << major << "." << minor << "." << patch;
  return ss.str();
}

GpuCapabilities GpuCapabilities::from_extension_list(
    const std::string& device_name, uint32_t vendor_id, uint32_t api_version,
    const std::vector<std::string>& extensions) {
  GpuCapabilities caps;
  caps.device_name = device_name;
  caps.vendor_id = vendor_id;
  caps.api_version = api_version;
  caps.loader_present = true;  // a real list means a real implementation
  caps.extensions = extensions;
  return caps;
}

GpuCapabilities GpuCapabilities::probe_loader() {
  GpuCapabilities caps;
  caps.device_name = "unknown (no Vulkan loader found)";
#if defined(__linux__)
  // The loader is the only Vulkan entry point we may assume exists.
  // vkEnumerateInstanceVersion is exported by every Vulkan loader
  // since 1.1; calling it through dlsym needs no Vulkan headers.
  using PFN_vkEnumerateInstanceVersion = int32_t (*)(uint32_t*);
  void* lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
  if (!lib) return caps;
  auto enumerate = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
      dlsym(lib, "vkEnumerateInstanceVersion"));
  if (!enumerate) {
    dlclose(lib);
    return caps;
  }
  uint32_t version = 0;
  if (enumerate(&version) == 0 && version != 0) {
    caps.loader_present = true;
    caps.api_version = version;
    caps.device_name = "Vulkan loader present (no device enumerated yet)";
  }
  dlclose(lib);
  return caps;
#elif defined(_WIN32)
  using PFN_vkEnumerateInstanceVersion = int32_t (*)(uint32_t*);
  HMODULE lib = LoadLibraryA("vulkan-1.dll");
  if (!lib) return caps;
  auto enumerate = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
      GetProcAddress(lib, "vkEnumerateInstanceVersion"));
  if (!enumerate) {
    FreeLibrary(lib);
    return caps;
  }
  uint32_t version = 0;
  if (enumerate(&version) == 0 && version != 0) {
    caps.loader_present = true;
    caps.api_version = version;
    caps.device_name = "Vulkan loader present (no device enumerated yet)";
  }
  FreeLibrary(lib);
  return caps;
#else
  return caps;  // unknown platform: no probe, report unavailable
#endif
}

bool GpuCapabilities::has_extension(const std::string& name) const {
  return std::find(extensions.begin(), extensions.end(), name) !=
         extensions.end();
}

std::vector<std::string> GpuCapabilities::required_extensions() {
  return {
      kExtSwapchain,
      kExtAccelStructure,
      kExtRayTracingPipeline,
      kExtRayQuery,
      kExtDeferredHostOps,
      kExtDynamicRendering,
      kExtMeshShader,
      kExtSync2,
      kExtDescriptorIndexing,
  };
}

std::vector<std::string> GpuCapabilities::missing_required() const {
  std::vector<std::string> missing;
  for (const std::string& ext : required_extensions()) {
    if (!has_extension(ext)) missing.push_back(ext);
  }
  return missing;
}

bool GpuCapabilities::ray_tracing() const {
  return has_extension(kExtAccelStructure) &&
         has_extension(kExtRayTracingPipeline) &&
         has_extension(kExtRayQuery) && has_extension(kExtDeferredHostOps);
}

bool GpuCapabilities::mesh_shaders() const {
  return has_extension(kExtMeshShader);
}

bool GpuCapabilities::dynamic_rendering() const {
  return has_extension(kExtDynamicRendering);
}

const char* GpuCapabilities::vendor_name() const {
  switch (vendor_id) {
    case kVendorNvidia: return "NVIDIA";
    case kVendorAmd: return "AMD";
    case kVendorIntel: return "Intel";
    default: return "unknown";
  }
}

std::string GpuCapabilities::summary() const {
  std::ostringstream ss;
  ss << device_name << " (" << vendor_name() << ")";
  if (api_version != 0) ss << " — Vulkan " << vk_version_string(api_version);
  ss << " — ray tracing: " << (ray_tracing() ? "yes" : "no")
     << ", mesh shaders: " << (mesh_shaders() ? "yes" : "no")
     << ", meets requirements: " << (meets_requirements() ? "yes" : "no");
  if (!meets_requirements()) {
    ss << " (missing: ";
    auto missing = missing_required();
    for (size_t i = 0; i < missing.size(); ++i) {
      if (i) ss << ", ";
      ss << missing[i];
    }
    ss << ")";
  }
  return ss.str();
}

}  // namespace ps5emu::gpu
