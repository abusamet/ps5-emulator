#include "gpu/capabilities.h"
#include "test_harness.h"

#include <algorithm>
#include <string>

using namespace ps5emu::gpu;
using namespace ps5emu_test;

namespace {

std::vector<std::string> full_set() {
  return {
      "VK_KHR_swapchain",
      "VK_KHR_acceleration_structure",
      "VK_KHR_ray_tracing_pipeline",
      "VK_KHR_ray_query",
      "VK_KHR_deferred_host_operations",
      "VK_KHR_dynamic_rendering",
      "VK_EXT_mesh_shader",
      "VK_KHR_synchronization2",
      "VK_EXT_descriptor_indexing",
  };
}

}  // namespace

int main() {
  // Version string decoding (VK_MAKE_VERSION layout).
  {
    CHECK(vk_version_string((1u << 22) | (3u << 12) | 275u) == "1.3.275");
    CHECK(vk_version_string((1u << 22) | (4u << 12)) == "1.4.0");
  }

  // A device with the full extension set meets every requirement.
  {
    auto caps = GpuCapabilities::from_extension_list(
        "NVIDIA GeForce RTX 5090", kVendorNvidia, (1u << 22) | (4u << 12),
        full_set());
    CHECK(caps.meets_requirements());
    CHECK(caps.ray_tracing());
    CHECK(caps.mesh_shaders());
    CHECK(caps.dynamic_rendering());
    CHECK(caps.missing_required().empty());
    CHECK(std::string(caps.vendor_name()) == "NVIDIA");
    CHECK(!caps.summary().empty());
  }

  // Missing one ray-tracing extension: ray tracing off, and the
  // missing list names exactly that extension.
  {
    auto exts = full_set();
    exts.erase(std::remove(exts.begin(), exts.end(),
                           std::string("VK_KHR_ray_query")),
               exts.end());
    auto caps = GpuCapabilities::from_extension_list(
        "AMD Radeon RX 9070 XT", kVendorAmd, (1u << 22) | (3u << 12), exts);
    CHECK(!caps.ray_tracing());
    CHECK(!caps.meets_requirements());
    auto missing = caps.missing_required();
    CHECK_EQ(missing.size(), 1u);
    CHECK_EQ(missing[0], std::string("VK_KHR_ray_query"));
    CHECK(std::string(caps.vendor_name()) == "AMD");
  }

  // A device with no extensions meets nothing.
  {
    auto caps = GpuCapabilities::from_extension_list("Software renderer", 0,
                                                      0, {});
    CHECK(!caps.ray_tracing());
    CHECK(!caps.mesh_shaders());
    CHECK_EQ(caps.missing_required().size(),
             GpuCapabilities::required_extensions().size());
  }

  // Live loader probe: must not crash and must be self-consistent,
  // whether or not Vulkan is installed on this machine.
  {
    auto caps = GpuCapabilities::probe_loader();
    if (caps.loader_present) {
      CHECK(caps.api_version != 0);
    } else {
      CHECK(caps.api_version == 0);
    }
    CHECK(!caps.summary().empty());
  }

  return finish("test_capabilities");
}
