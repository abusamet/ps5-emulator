#include "gpu/shader.h"

#include <utility>

#include "common/log.h"

namespace ps5emu::gpu {

uint64_t ShaderBinary::fnv1a(const uint8_t* data, size_t size) {
  uint64_t h = 1469598103934665603ULL;  // FNV offset basis (64-bit)
  for (size_t i = 0; i < size; ++i) {
    h ^= data[i];
    h *= 1099511628211ULL;  // FNV prime
  }
  return h;
}

void ShaderBinary::compute_hash() { hash = fnv1a(code.data(), code.size()); }

TranslationResult ShaderTranslator::translate(const ShaderBinary& shader) {
  TranslationResult r;
  if (shader.code.empty()) {
    r.status = TranslateStatus::kInvalidInput;
    r.message = "empty shader bytecode";
    return r;
  }
  // Real RDNA 2 -> SPIR-V translation is not implemented yet.
  // See docs/gpu-translation.md for the design (instruction decoder,
  // IR, SPIR-V emitter, and how shadPS4's Hades-based recompiler works).
  r.status = TranslateStatus::kNotImplemented;
  r.message = "RDNA 2 -> SPIR-V translation not implemented yet";
  PS5EMU_LOG(Debug, "shader", r.message);
  return r;
}

TranslationResult ShaderTranslator::decompile(const ShaderBinary& shader) {
  TranslationResult r;
  if (shader.code.empty()) {
    r.status = TranslateStatus::kInvalidInput;
    r.message = "empty shader bytecode";
    return r;
  }
  r.status = TranslateStatus::kNotImplemented;
  r.message = "// shader decompilation not implemented yet\n";
  return r;
}

ShaderJob ShaderCompileQueue::submit(const ShaderBinary& shader) {
  ShaderBinary copy = shader;
  return submit(std::move(copy));
}

ShaderJob ShaderCompileQueue::submit(ShaderBinary&& shader) {
  if (shader.hash == 0) shader.compute_hash();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = inflight_.find(shader.hash);
    if (it != inflight_.end()) {
      ++cache_hits_;
      ShaderJob job;
      job.shader = shader;  // caller-visible copy; the worker gets its own
      job.future = it->second;
      return job;
    }
  }
  ShaderJob job;
  job.shader = shader;  // one copy for the caller; the worker moves
  ShaderBinary owned = std::move(shader);
  auto fut =
      pool_.enqueue([this, owned = std::move(owned)] { return translator_.translate(owned); });
  std::shared_future<TranslationResult> shared = fut.share();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    inflight_[job.shader.hash] = shared;
  }
  job.future = shared;
  return job;
}

size_t ShaderCompileQueue::in_flight() const {
  std::lock_guard<std::mutex> lock(mutex_);
  size_t n = 0;
  for (const auto& kv : inflight_) {
    if (kv.second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) ++n;
  }
  return n;
}

}  // namespace ps5emu::gpu
