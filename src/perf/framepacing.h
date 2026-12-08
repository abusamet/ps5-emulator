// Frame pacing.
//
// A game that renders at 60 FPS presents one frame every 16.667 ms.
// If frames arrive unevenly the game stutters even at a high average
// rate. The FramePacer measures inter-frame times (using a steady
// clock), tracks jitter, and tells the presentation layer how long to
// wait before the next present so output stays on a steady cadence.
// FPS unlock (a game running above its 30 FPS cap) is handled by the
// patch system; the pacer then paces at the unlocked rate.
#pragma once

#include <chrono>
#include <cstddef>
#include <deque>

namespace ps5emu::perf {

class FramePacer {
 public:
  explicit FramePacer(double target_fps = 60.0, size_t window = 120);

  void set_target_fps(double fps) { target_fps_ = fps; }
  double target_fps() const { return target_fps_; }

  // Call once per presented frame. Returns the measured interval in ms.
  double frame_presented();

  // How long the presenter should wait before the next present, in ms,
  // to hold the target cadence (0 if already late).
  double wait_ms() const;

  double average_fps() const;  // over the measured window
  double jitter_ms() const;    // mean |interval - target interval|

  size_t frames() const { return frame_count_; }

 private:
  double target_fps_;
  size_t window_;
  std::deque<double> intervals_;
  std::chrono::steady_clock::time_point last_;
  bool first_ = true;
  size_t frame_count_ = 0;
};

}  // namespace ps5emu::perf
