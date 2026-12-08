// Audio: Tempest 3D AudioTech model.
//
// The PS5's Tempest Engine is a re-engineered AMD compute unit that
// renders hundreds of sound sources into spatial (HRTF-based) 3D audio
// for headphones and TV, without loading the CPU. An emulator cannot
// reuse that hardware; it must reproduce the effect in software.
//
// What is real here:
//   - AudioMixer: mixes any number of float sample channels into a
//     stereo 48 kHz buffer (the PS5's native rate), with per-channel
//     gain. Tested.
//   - write_wav(): writes the mixed buffer as a 16-bit PCM WAV file, so
//     output can be verified by ear or by inspection. Tested.
//   - Spatializer: positions a mono source in 3D space and returns
//     stereo gains. The model is simple amplitude panning + distance
//     attenuation — a placeholder for real HRTF convolution, which needs
//     measured head-related transfer functions (the real Tempest ships
//     with 5 HRTF presets; modelling them is future work).
//   - AudioBackend: the interface a real output backend (SDL/OpenAL,
//     like shadPS4's OpenAL backend) will implement. No audio device is
//     opened today.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::audio {

constexpr uint32_t kSampleRate = 48000;
constexpr uint32_t kChannels = 2;

struct Vec3 {
  float x = 0, y = 0, z = 0;
};

// Simple 3D panning + distance attenuation. NOT a real HRTF — see the
// header comment. Returns {left_gain, right_gain} in [0, 1].
struct StereoGains {
  float left = 0, right = 0;
};

class Spatializer {
 public:
  void set_listener(const Vec3& pos, float yaw_radians);
  StereoGains spatialize(const Vec3& source_pos) const;

 private:
  Vec3 listener_{0, 0, 0};
  float yaw_ = 0.0f;  // rotation around Y, radians
};

class AudioMixer {
 public:
  // Mix `channels` (each a mono float buffer) into one interleaved
  // stereo buffer. Channels are summed with per-channel gains.
  static std::vector<float> mix_stereo(
      const std::vector<std::vector<float>>& channels,
      const std::vector<float>& gains);

  // Same mix, but into a caller-owned buffer: `out` is resized as
  // needed and reused across calls, so a real-time mixer loop does
  // not allocate per buffer. Prefer this on hot paths.
  static void mix_stereo_into(const std::vector<std::vector<float>>& channels,
                               const std::vector<float>& gains,
                               std::vector<float>& out);

  // Generate a sine tone (test signal) at `freq_hz` for `seconds`.
  static std::vector<float> sine_tone(float freq_hz, float seconds,
                                       float amplitude = 0.5f);
};

// Write interleaved stereo float samples as 16-bit PCM WAV.
bool write_wav(const std::string& path, const std::vector<float>& stereo_samples,
               uint32_t sample_rate, std::string& error);

class AudioBackend {
 public:
  virtual ~AudioBackend() = default;
  virtual bool open(uint32_t sample_rate, std::string& error) = 0;
  virtual bool submit(const std::vector<float>& stereo_samples) = 0;
  virtual void close() = 0;
  virtual const char* name() const = 0;
};

// Null backend: accepts samples and drops them. Useful for headless runs
// and tests; a real backend (SDL/OpenAL) plugs in here later.
class NullBackend : public AudioBackend {
 public:
  bool open(uint32_t sample_rate, std::string& error) override;
  bool submit(const std::vector<float>& stereo_samples) override;
  void close() override {}
  const char* name() const override { return "null"; }
  size_t submitted_frames() const { return frames_; }

 private:
  size_t frames_ = 0;
};

}  // namespace ps5emu::audio
