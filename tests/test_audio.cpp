#include <filesystem>
#include <fstream>

#include "audio/audio.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::audio;

int main() {
  // Sine tone: 440 Hz for 0.1 s at 48 kHz = 4800 samples.
  auto tone = AudioMixer::sine_tone(440.0f, 0.1f);
  CHECK_EQ(tone.size(), 4800u);
  CHECK(tone[0] == 0.0f);  // sin(0) = 0

  // Mixing two channels sums them with gains, clamped to [-1, 1].
  std::vector<float> ch1(4, 0.5f), ch2(4, 0.5f);
  auto mixed = AudioMixer::mix_stereo({ch1, ch2}, {1.0f, 1.0f});
  CHECK_EQ(mixed.size(), 8u);  // 4 frames x stereo
  CHECK(mixed[0] == 1.0f);     // 0.5 + 0.5, clamped at 1.0
  auto mixed_half = AudioMixer::mix_stereo({ch1, ch2}, {0.5f, 0.5f});
  CHECK(mixed_half[0] == 0.5f);

  // Spatializer: a source directly to the right is right-only; directly
  // ahead is equal in both ears; distance attenuates.
  Spatializer sp;
  sp.set_listener({0, 0, 0}, 0.0f);
  auto right = sp.spatialize({1, 0, 0});
  CHECK(right.right > 0.9f);
  CHECK(right.left < 0.1f);
  auto left = sp.spatialize({-1, 0, 0});
  CHECK(left.left > 0.9f);
  CHECK(left.right < 0.1f);
  auto ahead = sp.spatialize({0, 0, 1});
  CHECK(std::abs(ahead.left - ahead.right) < 0.01f);
  auto far = sp.spatialize({0, 0, 10});
  CHECK(far.left < ahead.left);  // distance attenuation

  // WAV writing produces a valid RIFF header.
  namespace fs = std::filesystem;
  fs::path path = fs::temp_directory_path() / "ps5emu_test.wav";
  std::string error;
  auto stereo = AudioMixer::mix_stereo({tone}, {1.0f});
  CHECK(write_wav(path.string(), stereo, kSampleRate, error));
  std::ifstream in(path, std::ios::binary);
  char riff[4] = {};
  in.read(riff, 4);
  CHECK(std::string(riff, 4) == "RIFF");
  std::error_code ec;
  CHECK(fs::file_size(path, ec) == 44 + stereo.size() * 2);
  fs::remove(path, ec);

  // Null backend accepts samples.
  NullBackend backend;
  CHECK(backend.open(kSampleRate, error));
  CHECK(backend.submit(stereo));
  CHECK(backend.submitted_frames() == stereo.size() / 2);

  return finish("test_audio");
}
