// NVIDIA DLSS backend — feature matrix (real) + runtime stub (honest).
#include "gpu/dlss.h"

namespace ps5emu::gpu {

bool DlssBackend::feature_supported(DlssFeature feature, GpuTier tier) {
  // NVIDIA's published DLSS support matrix (DLSS 4 + DLSS 5, Dec 2026):
  //   Super Resolution / Ray Reconstruction / DLAA: every RTX generation.
  //   Frame Generation: RTX 40 and 50 only.
  //   Multi Frame Generation and DLSS 5 neural rendering: RTX 50 only.
  //   Non-RTX hardware: nothing. DLSS runs on Tensor cores.
  switch (feature) {
    case DlssFeature::kSuperResolution:
    case DlssFeature::kRayReconstruction:
    case DlssFeature::kDlaa:
      return tier == GpuTier::kRtx20 || tier == GpuTier::kRtx30 ||
             tier == GpuTier::kRtx40 || tier == GpuTier::kRtx50;
    case DlssFeature::kFrameGeneration:
      return tier == GpuTier::kRtx40 || tier == GpuTier::kRtx50;
    case DlssFeature::kMultiFrameGeneration:
    case DlssFeature::kNeuralRendering:
      return tier == GpuTier::kRtx50;
  }
  return false;
}

const char* DlssBackend::feature_name(DlssFeature feature) {
  switch (feature) {
    case DlssFeature::kSuperResolution: return "Super Resolution";
    case DlssFeature::kFrameGeneration: return "Frame Generation";
    case DlssFeature::kMultiFrameGeneration: return "Multi Frame Generation";
    case DlssFeature::kRayReconstruction: return "Ray Reconstruction";
    case DlssFeature::kDlaa: return "DLAA";
    case DlssFeature::kNeuralRendering: return "DLSS 5 Neural Rendering";
  }
  return "unknown";
}

const char* DlssBackend::tier_name(GpuTier tier) {
  switch (tier) {
    case GpuTier::kUnknown: return "unknown";
    case GpuTier::kNonRtx: return "non-RTX";
    case GpuTier::kRtx20: return "RTX 20 (Turing)";
    case GpuTier::kRtx30: return "RTX 30 (Ampere)";
    case GpuTier::kRtx40: return "RTX 40 (Ada Lovelace)";
    case GpuTier::kRtx50: return "RTX 50 (Blackwell)";
  }
  return "unknown";
}

bool DlssBackend::validate(const DlssConfig& config, std::string& error) {
  for (DlssFeature f : config.features) {
    if (!feature_supported(f, config.tier)) {
      error = std::string(feature_name(f)) + " is not supported on " +
              tier_name(config.tier);
      return false;
    }
  }
  if (config.frame_multiplier < 1 || config.frame_multiplier > 3) {
    error = "frame_multiplier must be 1-3 (1 = Frame Generation, 2-3 = Multi Frame Generation)";
    return false;
  }
  if (config.frame_multiplier > 1 &&
      !feature_supported(DlssFeature::kMultiFrameGeneration, config.tier)) {
    error = "Multi Frame Generation (multiplier > 1) needs an RTX 50 GPU";
    return false;
  }
  if (config.sr_quality < 0 || config.sr_quality > 4) {
    error = "sr_quality must be 0-4 (Performance..Ultra Performance, DLAA)";
    return false;
  }
  return true;
}

bool DlssBackend::sdk_linked() {
#ifdef PS5EMU_USE_DLSS
  return true;
#else
  return false;
#endif
}

bool DlssBackend::initialize(std::string& error) {
  if (!sdk_linked()) {
    status_ = DlssStatus::kUnavailable;
    error =
        "DLSS is not available in this build: the DLSS SDK is proprietary "
        "and is not bundled. Build with -DUSE_DLSS=ON "
        "-DDLSS_SDK_DIR=<path to the DLSS SDK> on a machine with an RTX "
        "GPU. See docs/dlss.md.";
    return false;
  }
  // SDK build: the SdkDlssDriver skeleton is where NVSDK_NGX_Init runs.
  // Until it is wired, an SDK build still reports unavailable rather
  // than pretending to work.
  status_ = DlssStatus::kUnavailable;
  error = "DLSS SDK driver skeleton is not wired yet — see SdkDlssDriver "
          "in src/gpu/dlss.h and docs/dlss.md.";
  return false;
}

bool DlssBackend::evaluate(DlssFeature /*feature*/, const void* /*frame*/,
                           std::string& error) {
  if (!initialized_) {
    status_ = DlssStatus::kNotInitialized;
    error = "DLSS backend is not initialized";
    return false;
  }
  error = "DLSS evaluate is not available without a wired SDK driver";
  return false;
}

#ifdef PS5EMU_USE_DLSS
bool SdkDlssDriver::init(std::string& error) {
  // Integration point: NVSDK_NGX_Init() goes here (one-time NGX init).
  error = "SdkDlssDriver::init is a skeleton — wire NVSDK_NGX_Init here";
  return false;
}

bool SdkDlssDriver::create_feature(DlssFeature /*feature*/, std::string& error) {
  // Integration point: NVSDK_NGX_D3D12_CreateFeature() (or the Vulkan
  // equivalent in the DLSS SDK) goes here, one handle per feature.
  error = "SdkDlssDriver::create_feature is a skeleton";
  return false;
}

bool SdkDlssDriver::evaluate_feature(DlssFeature /*feature*/, const void* /*frame*/,
                                     std::string& error) {
  // Integration point: NVSDK_NGX_D3D12_EvaluateFeature() goes here,
  // fed with the colour buffer, motion vectors, depth and exposure.
  error = "SdkDlssDriver::evaluate_feature is a skeleton";
  return false;
}

void SdkDlssDriver::shutdown() {
  // Integration point: NVSDK_NGX_D3D12_ReleaseFeature() per handle,
  // then NVSDK_NGX_Shutdown().
}
#endif  // PS5EMU_USE_DLSS

}  // namespace ps5emu::gpu
