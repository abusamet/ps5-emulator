#include "perf/framepacing.h"

#include <algorithm>
#include <cmath>

namespace ps5emu::perf {

FramePacer::FramePacer(double target_fps, size_t window)
    : target_fps_(target_fps), window_(window) {}

double FramePacer::frame_presented() {
  auto now = std::chrono::steady_clock::now();
  double dt = 0.0;
  if (!first_) {
    dt = std::chrono::duration<double, std::milli>(now - last_).count();
    intervals_.push_back(dt);
    while (intervals_.size() > window_) intervals_.pop_front();
  }
  first_ = false;
  last_ = now;
  ++frame_count_;
  return dt;
}

double FramePacer::wait_ms() const {
  if (target_fps_ <= 0) return 0.0;
  double target = 1000.0 / target_fps_;
  if (first_ || intervals_.empty()) return target;
  // Time since the last frame; wait the remainder of one interval.
  auto now = std::chrono::steady_clock::now();
  double elapsed = std::chrono::duration<double, std::milli>(now - last_).count();
  return std::max(0.0, target - elapsed);
}

double FramePacer::average_fps() const {
  if (intervals_.empty()) return 0.0;
  double sum = 0;
  for (double d : intervals_) sum += d;
  double mean = sum / static_cast<double>(intervals_.size());
  return mean > 0 ? 1000.0 / mean : 0.0;
}

double FramePacer::jitter_ms() const {
  if (intervals_.empty() || target_fps_ <= 0) return 0.0;
  double target = 1000.0 / target_fps_;
  double sum = 0;
  for (double d : intervals_) sum += std::abs(d - target);
  return sum / static_cast<double>(intervals_.size());
}

}  // namespace ps5emu::perf
