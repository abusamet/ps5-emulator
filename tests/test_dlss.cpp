#include "gpu/dlss.h"
#include "test_harness.h"

using namespace ps5emu::gpu;
using namespace ps5emu_test;

int main() {
  // NVIDIA's published matrix, per tier.
  {
    // Super Resolution / Ray Reconstruction / DLAA: every RTX gen.
    for (GpuTier t : {GpuTier::kRtx20, GpuTier::kRtx30, GpuTier::kRtx40,
                      GpuTier::kRtx50}) {
      CHECK(DlssBackend::feature_supported(DlssFeature::kSuperResolution, t));
      CHECK(DlssBackend::feature_supported(DlssFeature::kRayReconstruction, t));
      CHECK(DlssBackend::feature_supported(DlssFeature::kDlaa, t));
    }
    // Frame Generation: RTX 40+ only.
    CHECK(!DlssBackend::feature_supported(DlssFeature::kFrameGeneration,
                                          GpuTier::kRtx30));
    CHECK(DlssBackend::feature_supported(DlssFeature::kFrameGeneration,
                                         GpuTier::kRtx40));
    CHECK(DlssBackend::feature_supported(DlssFeature::kFrameGeneration,
                                         GpuTier::kRtx50));
    // Multi Frame Generation + DLSS 5 neural rendering: RTX 50 only.
    for (GpuTier t : {GpuTier::kRtx20, GpuTier::kRtx30, GpuTier::kRtx40}) {
      CHECK(!DlssBackend::feature_supported(DlssFeature::kMultiFrameGeneration, t));
      CHECK(!DlssBackend::feature_supported(DlssFeature::kNeuralRendering, t));
    }
    CHECK(DlssBackend::feature_supported(DlssFeature::kMultiFrameGeneration,
                                         GpuTier::kRtx50));
    CHECK(DlssBackend::feature_supported(DlssFeature::kNeuralRendering,
                                         GpuTier::kRtx50));
    // Non-RTX and unknown: nothing.
    for (GpuTier t : {GpuTier::kNonRtx, GpuTier::kUnknown}) {
      CHECK(!DlssBackend::feature_supported(DlssFeature::kSuperResolution, t));
      CHECK(!DlssBackend::feature_supported(DlssFeature::kNeuralRendering, t));
    }
  }

  // Config validation.
  {
    DlssConfig ok;
    ok.tier = GpuTier::kRtx50;
    ok.features = {DlssFeature::kSuperResolution, DlssFeature::kNeuralRendering,
                   DlssFeature::kMultiFrameGeneration};
    ok.frame_multiplier = 3;
    std::string error;
    CHECK(DlssBackend::validate(ok, error));

    DlssConfig bad;
    bad.tier = GpuTier::kRtx40;
    bad.features = {DlssFeature::kNeuralRendering};
    CHECK(!DlssBackend::validate(bad, error));
    CHECK(!error.empty());

    DlssConfig bad_mult;
    bad_mult.tier = GpuTier::kRtx50;
    bad_mult.features = {DlssFeature::kSuperResolution};
    bad_mult.frame_multiplier = 4;
    CHECK(!DlssBackend::validate(bad_mult, error));

    DlssConfig mfg_on_40;
    mfg_on_40.tier = GpuTier::kRtx40;
    mfg_on_40.features = {DlssFeature::kFrameGeneration};
    mfg_on_40.frame_multiplier = 2;
    CHECK(!DlssBackend::validate(mfg_on_40, error));
  }

  // Names are stable (used in error messages and the UI).
  {
    CHECK(std::string(DlssBackend::feature_name(DlssFeature::kDlaa)) == "DLAA");
    CHECK(std::string(DlssBackend::tier_name(GpuTier::kRtx50)) ==
          "RTX 50 (Blackwell)");
  }

  // The backend is honestly unavailable in both build modes:
  // without the SDK it is not linked; with the SDK the driver
  // skeleton is not wired yet (see docs/dlss.md). Either way it
  // must say so instead of pretending to work.
  {
    DlssBackend backend(GpuTier::kRtx50);
    std::string error;
    CHECK(!backend.initialize(error));
    CHECK(!error.empty());
    CHECK(!backend.initialized());
    CHECK(!backend.evaluate(DlssFeature::kSuperResolution, nullptr, error));
  }

  return finish("test_dlss");
}
