#include "audio/audio.h"

#include <algorithm>
#include <cmath>
#include <fstream>

#include "common/bytes.h"
#include "common/log.h"

namespace ps5emu::audio {

void Spatializer::set_listener(const Vec3& pos, float yaw_radians) {
  listener_ = pos;
  yaw_ = yaw_radians;
}

StereoGains Spatializer::spatialize(const Vec3& source_pos) const {
  // Vector from listener to source, rotated by -yaw into listener space.
  float dx = source_pos.x - listener_.x;
  float dz = source_pos.z - listener_.z;
  float cos_y = std::cos(-yaw_);
  float sin_y = std::sin(-yaw_);
  float rx = dx * cos_y - dz * sin_y;
  float rz = dx * sin_y + dz * cos_y;
  float dist = std::sqrt(rx * rx + rz * rz +
                         (source_pos.y - listener_.y) * (source_pos.y - listener_.y));
  // Distance attenuation: full volume within 1 m, then 1/d.
  float att = dist <= 1.0f ? 1.0f : 1.0f / dist;
  // Pan: -1 (hard left) .. +1 (hard right) from the x component.
  float pan = dist > 0.001f ? std::clamp(rx / dist, -1.0f, 1.0f) : 0.0f;
  StereoGains g;
  g.left = att * (1.0f - std::max(0.0f, pan));
  g.right = att * (1.0f - std::max(0.0f, -pan));
  return g;
}

std::vector<float> AudioMixer::mix_stereo(
    const std::vector<std::vector<float>>& channels, const std::vector<float>& gains) {
  std::vector<float> out;
  mix_stereo_into(channels, gains, out);
  return out;
}

void AudioMixer::mix_stereo_into(const std::vector<std::vector<float>>& channels,
                                 const std::vector<float>& gains,
                                 std::vector<float>& out) {
  size_t frames = 0;
  for (const auto& ch : channels) frames = std::max(frames, ch.size());
  out.assign(frames * kChannels, 0.0f);
  for (size_t c = 0; c < channels.size(); ++c) {
    float gain = c < gains.size() ? gains[c] : 1.0f;
    for (size_t i = 0; i < channels[c].size(); ++i) {
      out[i * 2] += channels[c][i] * gain;
      out[i * 2 + 1] += channels[c][i] * gain;
    }
  }
  for (auto& s : out) s = std::clamp(s, -1.0f, 1.0f);
}

std::vector<float> AudioMixer::sine_tone(float freq_hz, float seconds, float amplitude) {
  size_t frames = static_cast<size_t>(kSampleRate * seconds);
  std::vector<float> out(frames);
  for (size_t i = 0; i < frames; ++i) {
    out[i] = amplitude *
             std::sin(2.0f * 3.14159265358979f * freq_hz *
                      static_cast<float>(i) / static_cast<float>(kSampleRate));
  }
  return out;
}

bool write_wav(const std::string& path, const std::vector<float>& stereo_samples,
               uint32_t sample_rate, std::string& error) {
  if (stereo_samples.size() % 2 != 0) {
    error = "stereo samples must be interleaved L/R pairs";
    return false;
  }
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    error = "cannot open WAV file for writing";
    return false;
  }
  uint32_t data_bytes = static_cast<uint32_t>(stereo_samples.size() * 2);
  auto put32 = [&](uint32_t v) {
    uint8_t b[4];
    write_le32(b, v);
    out.write(reinterpret_cast<char*>(b), 4);
  };
  auto put16 = [&](uint16_t v) {
    uint8_t b[2];
    write_le16(b, v);
    out.write(reinterpret_cast<char*>(b), 2);
  };
  out.write("RIFF", 4);
  put32(36 + data_bytes);
  out.write("WAVE", 4);
  out.write("fmt ", 4);
  put32(16);       // PCM chunk size
  put16(1);        // PCM format
  put16(2);        // stereo
  put32(sample_rate);
  put32(sample_rate * 2 * 2);  // byte rate
  put16(4);                    // block align
  put16(16);                   // bits per sample
  out.write("data", 4);
  put32(data_bytes);
  for (float s : stereo_samples) {
    int16_t v = static_cast<int16_t>(std::clamp(s, -1.0f, 1.0f) * 32767.0f);
    put16(static_cast<uint16_t>(v));
  }
  return out.good();
}

bool NullBackend::open(uint32_t sample_rate, std::string& error) {
  if (sample_rate == 0) {
    error = "invalid sample rate";
    return false;
  }
  frames_ = 0;
  PS5EMU_LOG(Debug, "audio", "null backend opened");
  return true;
}

bool NullBackend::submit(const std::vector<float>& stereo_samples) {
  frames_ += stereo_samples.size() / 2;
  return true;
}

}  // namespace ps5emu::audio
