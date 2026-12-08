// SSD / I/O model.
//
// The PS5's storage is not a plain disk: a custom 12-channel PCIe 4.0
// SSD (5.5 GB/s raw, 8-9 GB/s compressed) with a hardware Kraken
// decompressor, custom I/O coprocessors, DMA, and cache scrubbers. Games
// stream assets assuming that throughput; an emulator that reads from a
// host HDD at 100 MB/s would stall constantly.
//
// This module models the I/O path, not the hardware:
//   - a bandwidth model (5.5 GB/s raw by default, configurable),
//   - an async read queue on a worker thread (requests complete in
//     submission order, like a real submission queue),
//   - a simulated-latency function so the scheduler can plan around
//     reads without sleeping (tests use this).
// Real Kraken decompression and PFS reads are future work.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

namespace ps5emu::storage {

using ReadCallback = std::function<void(bool ok, const std::string& data)>;

struct ReadRequest {
  std::string path;      // host path to read from
  uint64_t offset = 0;
  uint64_t size = 0;
  ReadCallback callback;
};

class SsdModel {
 public:
  // bandwidth_bytes_per_sec: default 5.5 GB/s (the PS5's raw figure).
  // time_scale: multiply simulated time by this (1.0 = real time;
  // tests use a tiny value so the queue still orders correctly).
  explicit SsdModel(uint64_t bandwidth_bytes_per_sec = 5500000000ULL,
                    double time_scale = 1.0);
  ~SsdModel();

  SsdModel(const SsdModel&) = delete;
  SsdModel& operator=(const SsdModel&) = delete;

  // Simulated latency for a read of `size` bytes, in milliseconds.
  double simulated_latency_ms(uint64_t size) const;

  void enqueue(ReadRequest req);
  size_t queued() const;
  void wait_idle();

 private:
  void worker_main();

  uint64_t bandwidth_;
  double time_scale_;
  std::queue<ReadRequest> queue_;
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::condition_variable idle_cv_;
  std::thread worker_;
  bool stop_ = false;
  size_t in_flight_ = 0;
};

}  // namespace ps5emu::storage
