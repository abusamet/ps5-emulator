#include "gpu/upscale.h"

#include <algorithm>
#include <cmath>

namespace ps5emu::gpu {

const char* Upscaler::method_name(UpscaleMethod m) {
  switch (m) {
    case UpscaleMethod::kNone: return "none";
    case UpscaleMethod::kNearest: return "nearest";
    case UpscaleMethod::kBilinear: return "bilinear";
    case UpscaleMethod::kFsr1: return "fsr1";
    case UpscaleMethod::kDlss: return "dlss";
  }
  return "?";
}

bool Upscaler::upscale(const ImageRgba8& src, ImageRgba8& dst, std::string& error) const {
  if (!src.valid()) {
    error = "invalid source image";
    return false;
  }
  if (method_ == UpscaleMethod::kFsr1) {
    error = "FSR1 upscaling is not implemented (needs the FidelityFX SDK + a Vulkan renderer)";
    return false;
  }
  if (method_ == UpscaleMethod::kDlss) {
    error = "DLSS upscaling is not available in this build (needs the DLSS SDK + an RTX GPU — see DlssBackend in src/gpu/dlss.h and docs/dlss.md)";
    return false;
  }
  uint32_t scale = (method_ == UpscaleMethod::kNone) ? 1 : scale_;
  dst.width = src.width * scale;
  dst.height = src.height * scale;
  dst.pixels.resize(static_cast<size_t>(dst.width) * dst.height * 4);

  auto px = [&](const ImageRgba8& img, uint32_t x, uint32_t y, uint32_t c) -> uint8_t {
    return img.pixels[(static_cast<size_t>(y) * img.width + x) * 4 + c];
  };

  for (uint32_t y = 0; y < dst.height; ++y) {
    for (uint32_t x = 0; x < dst.width; ++x) {
      for (uint32_t c = 0; c < 4; ++c) {
        uint8_t v;
        if (method_ == UpscaleMethod::kNone || method_ == UpscaleMethod::kNearest) {
          v = px(src, x / scale, y / scale, c);
        } else {
          // Bilinear: sample at the centre of the source texel area.
          float sx = (static_cast<float>(x) + 0.5f) / scale - 0.5f;
          float sy = (static_cast<float>(y) + 0.5f) / scale - 0.5f;
          int x0 = std::max(0, static_cast<int>(std::floor(sx)));
          int y0 = std::max(0, static_cast<int>(std::floor(sy)));
          int x1 = std::min<int>(x0 + 1, static_cast<int>(src.width) - 1);
          int y1 = std::min<int>(y0 + 1, static_cast<int>(src.height) - 1);
          float fx = std::min(1.0f, std::max(0.0f, sx - x0));
          float fy = std::min(1.0f, std::max(0.0f, sy - y0));
          float top = px(src, x0, y0, c) * (1 - fx) + px(src, x1, y0, c) * fx;
          float bot = px(src, x0, y1, c) * (1 - fx) + px(src, x1, y1, c) * fx;
          v = static_cast<uint8_t>(std::round(top * (1 - fy) + bot * fy));
        }
        dst.pixels[(static_cast<size_t>(y) * dst.width + x) * 4 + c] = v;
      }
    }
  }
  return true;
}

}  // namespace ps5emu::gpu
