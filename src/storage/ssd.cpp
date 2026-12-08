#include "storage/ssd.h"

#include <chrono>
#include <fstream>

namespace ps5emu::storage {

SsdModel::SsdModel(uint64_t bandwidth_bytes_per_sec, double time_scale)
    : bandwidth_(bandwidth_bytes_per_sec), time_scale_(time_scale) {
  worker_ = std::thread([this] { worker_main(); });
}

SsdModel::~SsdModel() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stop_ = true;
  }
  cv_.notify_all();
  if (worker_.joinable()) worker_.join();
}

double SsdModel::simulated_latency_ms(uint64_t size) const {
  if (bandwidth_ == 0) return 0.0;
  // +0.1 ms seek/queue overhead, then transfer time.
  return 0.1 + (static_cast<double>(size) / static_cast<double>(bandwidth_)) * 1000.0;
}

void SsdModel::enqueue(ReadRequest req) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.push(std::move(req));
  }
  cv_.notify_one();
}

size_t SsdModel::queued() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return queue_.size() + in_flight_;
}

void SsdModel::wait_idle() {
  std::unique_lock<std::mutex> lock(mutex_);
  idle_cv_.wait(lock, [this] { return queue_.empty() && in_flight_ == 0; });
}

void SsdModel::worker_main() {
  for (;;) {
    ReadRequest req;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
      if (stop_ && queue_.empty()) return;
      req = std::move(queue_.front());
      queue_.pop();
      ++in_flight_;
    }
    // Simulate the transfer time (scaled so tests stay fast).
    double ms = simulated_latency_ms(req.size) * time_scale_;
    if (ms > 0) {
      std::this_thread::sleep_for(
          std::chrono::duration<double, std::milli>(ms));
    }
    std::string data;
    bool ok = false;
    {
      std::ifstream in(req.path, std::ios::binary);
      if (in) {
        in.seekg(static_cast<std::streamoff>(req.offset), std::ios::beg);
        data.resize(static_cast<size_t>(req.size));
        if (req.size == 0 || in.read(data.data(), static_cast<std::streamsize>(req.size))) {
          ok = true;
          data.resize(static_cast<size_t>(in.gcount()));
        }
      }
    }
    if (req.callback) req.callback(ok, data);
    {
      std::lock_guard<std::mutex> lock(mutex_);
      --in_flight_;
    }
    idle_cv_.notify_all();
  }
}

}  // namespace ps5emu::storage
