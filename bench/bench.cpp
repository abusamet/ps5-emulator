// Micro-benchmarks for the emulator's hot paths.
//
// This is a measurement tool, not a test: it reports throughput so
// optimisations can be judged with numbers instead of vibes. Run it
// before and after a change (same machine, same build type, 3 runs,
// take the median — this VM's CPU is shared, so single runs are noisy).
//
//   cmake --build build --target ps5emu_bench
//   ./build/ps5emu_bench            (median of 3 runs per benchmark)
//
// What it measures:
//   interpreter  — Msteps/sec of the CPU interpreter on a tight loop
//                  (mov rax,0; add/cmp/jne loop; ret).
//   memory       — MB/s of Memory::read64/write64 on a mapped region.
//   pm4          — Mpackets/sec of Gpu::submit on a synthetic buffer.
//   audio-mix    — Msamples/sec of AudioMixer::mix_stereo.
//   shader-queue — jobs/sec of ShaderCompileQueue::submit (dedup path).
//
// Honest limits: these are host-side micro-benchmarks of scaffolding
// code. They say nothing about how fast a real game would run —
// there is no game running yet.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "audio/audio.h"
#include "cpu/cpu.h"
#include "gpu/gpu.h"
#include "gpu/shader.h"
#include "memory/memory.h"

using namespace ps5emu;
using namespace ps5emu::cpu;
using namespace ps5emu::gpu;
using namespace ps5emu::audio;

namespace {

using Clock = std::chrono::steady_clock;

double median3(double a, double b, double c) {
  double v[3] = {a, b, c};
  std::sort(v, v + 3);
  return v[1];
}

// Loop program: mov rax,0 ; loop: add rax,1 ; cmp rax,N ; jne loop ; ret
std::vector<uint8_t> loop_program(uint32_t n) {
  std::vector<uint8_t> code = {
      0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,  // mov rax, 0
      0x05, 0x01, 0x00, 0x00, 0x00,          // add rax, 1
      0x3D, 0, 0, 0, 0,                      // cmp rax, N
      0x75, 0xF4,                            // jne loop (-12)
      0xC3};                                 // ret
  code[16] = static_cast<uint8_t>(n & 0xFF);
  code[17] = static_cast<uint8_t>((n >> 8) & 0xFF);
  code[18] = static_cast<uint8_t>((n >> 16) & 0xFF);
  code[19] = static_cast<uint8_t>((n >> 24) & 0xFF);
  return code;
}

double bench_interpreter() {
  constexpr uint32_t kIterations = 2000000;
  double runs[3];
  for (int r = 0; r < 3; ++r) {
    Memory mem;
    std::string error;
    mem.map(0x4000, kPageSize, Perm::kReadExec | Perm::kWrite, error);
    auto code = loop_program(kIterations);
    mem.load_bytes(0x4000, code.data(), code.size());
    mem.map(0x80000000ULL, kPageSize, Perm::kReadWrite, error);
    Cpu cpu(mem);
    cpu.reset(0x4000, 0x80000000ULL + kPageSize - 8);
    StepResult outcome;
    auto t0 = Clock::now();
    uint64_t steps = cpu.run(100000000ULL, outcome, error);
    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    if (outcome != StepResult::kReturned || cpu.regs().rax() != kIterations) {
      std::fprintf(stderr, "bench: interpreter run failed (%s)\n", error.c_str());
      return 0.0;
    }
    runs[r] = static_cast<double>(steps) / secs / 1e6;
  }
  return median3(runs[0], runs[1], runs[2]);
}

double bench_memory() {
  double runs[3];
  for (int r = 0; r < 3; ++r) {
    Memory mem;
    std::string error;
    mem.map(0x4000, kPageSize * 16, Perm::kReadWrite, error);
    constexpr int kOps = 2000000;
    auto t0 = Clock::now();
    uint64_t sink = 0;
    for (int i = 0; i < kOps; ++i) {
      uint64_t addr = 0x4000 + (static_cast<uint64_t>(i % 1024) * 8);
      mem.write64(addr, static_cast<uint64_t>(i));
      bool ok = false;
      sink += mem.read64(addr, ok);
    }
    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    (void)sink;
    // 16 bytes moved per op (8 write + 8 read).
    runs[r] = static_cast<double>(kOps) * 16.0 / secs / 1e6;
  }
  return median3(runs[0], runs[1], runs[2]);
}

double bench_pm4() {
  // 1M packets: alternating DRAW_INDEX_2 (6 dwords) and NOP (2 dwords).
  std::vector<uint32_t> buf;
  buf.reserve(4000000);
  auto type3 = [](uint16_t count, uint8_t opcode) {
    return (3u << 30) | (static_cast<uint32_t>(count) << 16) |
           (static_cast<uint32_t>(opcode) << 8);
  };
  for (int i = 0; i < 500000; ++i) {
    buf.push_back(type3(4, kPm4DrawIndex2));
    buf.push_back(0);
    buf.push_back(0);
    buf.push_back(0);
    buf.push_back(0);
    buf.push_back(0);
    buf.push_back(type3(0, kPm4Nop));
    buf.push_back(0);
  }
  double runs[3];
  for (int r = 0; r < 3; ++r) {
    Gpu gpu;
    std::string error;
    auto t0 = Clock::now();
    if (!gpu.submit(buf, error)) {
      std::fprintf(stderr, "bench: pm4 submit failed (%s)\n", error.c_str());
      return 0.0;
    }
    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    runs[r] = static_cast<double>(gpu.stats().packets) / secs / 1e6;
  }
  return median3(runs[0], runs[1], runs[2]);
}

double bench_audio() {
  std::vector<std::vector<float>> channels(64, std::vector<float>(48000, 0.25f));
  std::vector<float> gains(64, 1.0f);
  double runs[3];
  for (int r = 0; r < 3; ++r) {
    auto t0 = Clock::now();
    auto out = AudioMixer::mix_stereo(channels, gains);
    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    (void)out;
    runs[r] = static_cast<double>(64 * 48000) / secs / 1e6;
  }
  return median3(runs[0], runs[1], runs[2]);
}

double bench_audio_reuse() {
  // Same mix, but into a reused buffer (mix_stereo_into): the
  // allocation-free path a real-time mixer loop should use.
  std::vector<std::vector<float>> channels(64, std::vector<float>(48000, 0.25f));
  std::vector<float> gains(64, 1.0f);
  std::vector<float> out;
  double runs[3];
  for (int r = 0; r < 3; ++r) {
    auto t0 = Clock::now();
    AudioMixer::mix_stereo_into(channels, gains, out);
    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    runs[r] = static_cast<double>(64 * 48000) / secs / 1e6;
  }
  return median3(runs[0], runs[1], runs[2]);
}

double bench_shader_queue() {
  double runs[3];
  for (int r = 0; r < 3; ++r) {
    ShaderCompileQueue queue(2);
    auto t0 = Clock::now();
    std::vector<ShaderJob> jobs;
    for (int i = 0; i < 2000; ++i) {
      ShaderBinary shader;
      shader.stage = ShaderStage::kCompute;
      shader.code = {static_cast<uint8_t>(i), static_cast<uint8_t>(i >> 8), 0xAA, 0xBB};
      jobs.push_back(queue.submit(shader));
    }
    for (auto& job : jobs) job.future.wait();
    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    runs[r] = 2000.0 / secs;
  }
  return median3(runs[0], runs[1], runs[2]);
}

}  // namespace

int main() {
  std::printf("ps5emu benchmarks (median of 3 runs)\n");
  std::printf("  interpreter : %8.2f Msteps/s\n", bench_interpreter());
  std::printf("  memory      : %8.2f MB/s (read64+write64)\n", bench_memory());
  std::printf("  pm4         : %8.2f Mpackets/s\n", bench_pm4());
  std::printf("  audio-mix   : %8.2f Msamples/s\n", bench_audio());
  std::printf("  audio-reuse : %8.2f Msamples/s (mix_stereo_into, reused buffer)\n",
              bench_audio_reuse());
  std::printf("  shader-queue: %8.0f jobs/s\n", bench_shader_queue());
  return 0;
}
