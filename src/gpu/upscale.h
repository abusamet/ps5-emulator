// Resolution upscaling.
//
// What users actually ask for from emulators: render above the console's
// native resolution, or render low and upscale (FSR/DLSS-style). shadPS4
// exposes internal-resolution settings plus FSR upscaling; RPCS3 exposes
// resolution scaling.
//
// This module implements the part that needs no GPU: CPU-side image
// scaling on RGBA8 buffers (nearest-neighbour and bilinear — real,
// tested). FSR 1 (AMD FidelityFX Super Resolution) is a well-known
// open-source algorithm, but it is NOT vendored here; integrating it
// means adding AMD's FidelityFX SDK as a dependency later, and it only
// makes sense once there is a real Vulkan renderer to feed it. See
// docs/gpu-translation.md.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::gpu {

enum class UpscaleMethod {
  kNone,      // no scaling (1:1)
  kNearest,   // nearest neighbour — fast, blocky
  kBilinear,  // bilinear filtering — smooth, cheap
  kFsr1,      // AMD FidelityFX Super Resolution 1 — NOT IMPLEMENTED (see docs)
  kDlss,      // NVIDIA DLSS — NOT IMPLEMENTED without the SDK (see docs/dlss.md)
};

struct ImageRgba8 {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> pixels;  // width * height * 4, RGBA

  bool valid() const {
    return width > 0 && height > 0 &&
           pixels.size() == static_cast<size_t>(width) * height * 4;
  }
};

class Upscaler {
 public:
  void set_method(UpscaleMethod m) { method_ = m; }
  void set_scale(uint32_t s) { scale_ = s < 1 ? 1 : (s > 4 ? 4 : s); }
  UpscaleMethod method() const { return method_; }
  uint32_t scale() const { return scale_; }

  // Scale `src` by the configured factor. Returns false (and leaves `dst`
  // untouched) when the method is FSR1 or the input is invalid.
  bool upscale(const ImageRgba8& src, ImageRgba8& dst, std::string& error) const;

  static const char* method_name(UpscaleMethod m);

 private:
  UpscaleMethod method_ = UpscaleMethod::kBilinear;
  uint32_t scale_ = 1;
};

}  // namespace ps5emu::gpu
