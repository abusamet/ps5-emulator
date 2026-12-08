// NVIDIA DLSS backend (optional, proprietary).
//
// What DLSS is — and what it is not for this project (see docs/dlss.md):
//   - DLSS is a family of NVIDIA neural-rendering technologies:
//     Super Resolution, Frame Generation, Multi Frame Generation, Ray
//     Reconstruction, DLAA, and (DLSS 5) 3D-Guided Neural Rendering.
//   - It is proprietary: it needs NVIDIA's DLSS SDK (NGX) and an RTX
//     GPU, and the SDK cannot be bundled in this repo. Nothing here
//     calls the SDK.
//   - PS5 games natively use PSSR/FSR-style upscaling, not DLSS. DLSS
//     here is a PC-side enhancement: once the Vulkan renderer produces
//     frames, an RTX GPU can upscale them and generate extra frames.
//
// This module is the integration layer, split in two:
//   - The feature matrix (`feature_supported`, `validate`) is pure
//     logic from NVIDIA's published DLSS support table. It is real and
//     tested: it answers "can this GPU run this feature?" for any tier.
//   - The runtime backend (`DlssBackend::initialize` / `evaluate`) is
//     a stub by design: without the SDK it reports unavailable with a
//     clear message. With `-DUSE_DLSS=ON` and a DLSS SDK path, the
//     `SdkDlssDriver` skeleton below is where the NGX calls go — the
//     integration points are named, not faked.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::gpu {

// DLSS features (NVIDIA's published feature set, DLSS 4 + DLSS 5).
enum class DlssFeature {
  kSuperResolution,       // neural upscaling — RTX 20+
  kFrameGeneration,       // 1 generated frame per rendered frame — RTX 40+
  kMultiFrameGeneration,  // up to 3 generated frames per rendered — RTX 50 only
  kRayReconstruction,     // neural denoising for ray tracing — RTX 20+
  kDlaa,                  // DLSS at native resolution (anti-aliasing) — RTX 20+
  kNeuralRendering,       // DLSS 5 3D-Guided Neural Rendering — RTX 50 only
};

// Host GPU tier, from the user's hardware (see docs/hardware-support.md).
enum class GpuTier {
  kUnknown,   // could not be identified
  kNonRtx,    // AMD / Intel / anything without Tensor cores
  kRtx20,     // Turing (RTX 20 series)
  kRtx30,     // Ampere (RTX 30 series)
  kRtx40,     // Ada Lovelace (RTX 40 series)
  kRtx50,     // Blackwell (RTX 50 series)
};

enum class DlssStatus {
  kOk,
  kUnavailable,         // no SDK linked, or no RTX GPU
  kFeatureUnsupported,   // requested feature not in this tier's matrix
  kNotInitialized,
};

struct DlssConfig {
  GpuTier tier = GpuTier::kUnknown;
  std::vector<DlssFeature> features;  // requested features
  // Super Resolution quality: 0 = Performance, 1 = Balanced, 2 = Quality,
  // 3 = Ultra Performance, 4 = DLAA (native resolution).
  int sr_quality = 2;
  // Frame Generation multiplier: 1 = FG (1 extra frame), 2-3 = MFG.
  int frame_multiplier = 1;
};

class DlssBackend {
 public:
  // NVIDIA's published support matrix. Pure logic — no hardware needed.
  static bool feature_supported(DlssFeature feature, GpuTier tier);
  static const char* feature_name(DlssFeature feature);
  static const char* tier_name(GpuTier tier);

  // Validate a requested config against the tier's matrix. Returns
  // false with `error` naming the first unsupported feature.
  static bool validate(const DlssConfig& config, std::string& error);

  explicit DlssBackend(GpuTier tier) : tier_(tier) {}

  // Initialise the backend. Without the DLSS SDK this returns false and
  // `error` explains how to enable it (USE_DLSS + SDK + RTX GPU).
  // With the SDK linked, this is where NVSDK_NGX_Init runs.
  bool initialize(std::string& error);
  bool initialized() const { return initialized_; }
  DlssStatus status() const { return status_; }
  GpuTier tier() const { return tier_; }

  // Run one DLSS stage on a rendered frame. Stub: returns false with
  // "not available" unless the SDK driver is wired (see below).
  // `frame` is an opaque handle in the stub; the real driver takes the
  // Vulkan image + motion vectors + depth. Never fakes an output image.
  bool evaluate(DlssFeature feature, const void* frame, std::string& error);

  // True only when this binary was built with the DLSS SDK.
  static bool sdk_linked();

 private:
  GpuTier tier_;
  bool initialized_ = false;
  DlssStatus status_ = DlssStatus::kNotInitialized;
};

#ifdef PS5EMU_USE_DLSS
// SDK driver skeleton — compiled only with -DUSE_DLSS=ON and a DLSS SDK
// path (see CMakeLists.txt). This is the exact place the NGX calls go;
// the method bodies currently return kUnavailable so the build stays
// honest until someone wires them against a real SDK:
//
//   init:     NVSDK_NGX_Init() — one-time NGX initialisation.
//   create:   NVSDK_NGX_D3D12_CreateFeature() (or the Vulkan equivalent
//             in the DLSS SDK's NGX Vulkan helpers) — one feature handle
//             per DlssFeature, with its creation parameters.
//   evaluate: NVSDK_NGX_D3D12_EvaluateFeature() — per frame, with the
//             colour buffer, motion vectors, depth and exposure.
//   release:  NVSDK_NGX_D3D12_ReleaseFeature() + NVSDK_NGX_Shutdown().
//
// Do not call any of these without the SDK headers on the include path;
// the CMake option refuses to configure without DLSS_SDK_DIR for
// exactly this reason.
class SdkDlssDriver {
 public:
  bool init(std::string& error);
  bool create_feature(DlssFeature feature, std::string& error);
  bool evaluate_feature(DlssFeature feature, const void* frame,
                        std::string& error);
  void shutdown();
};
#endif  // PS5EMU_USE_DLSS

}  // namespace ps5emu::gpu
