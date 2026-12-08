// Shader translation: RDNA 2 (PS5) shaders -> SPIR-V for Vulkan.
//
// PS5 games write shaders in PSSL (PlayStation Shader Language,
// HLSL-compatible) and ship them compiled for the RDNA 2 GPU. A PS5
// emulator must translate those shaders to something a PC GPU runs —
// SPIR-V for Vulkan. shadPS4 does this for GCN shaders with a recompiler
// modelled on yuzu's Hades compiler.
//
// This module is the scaffolding for that work (see
// docs/gpu-translation.md):
//   - ShaderBinary: a parsed shader (stage, bytecode, hash).
//   - ShaderTranslator::translate(): STUB — returns NotImplemented.
//     Real translation needs an RDNA 2 instruction decoder plus a SPIR-V
//     emitter; that is a multi-month project on its own.
//   - ShaderCompileQueue: a REAL async compilation queue on the thread
//     pool. Jobs run on worker threads and report their status, so the
//     frontend can compile shaders without stalling the frame — the
//     mechanism shadPS4/RPCS3 use to avoid shader-compilation stutter.
//     Today every job completes as NotImplemented; the queue mechanics,
//     caching by hash, and status reporting are all real and tested.
#pragma once

#include <cstdint>
#include <future>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/threadpool.h"

namespace ps5emu::gpu {

enum class ShaderStage { kVertex, kPixel, kCompute, kUnknown };

enum class TranslateStatus { kOk, kNotImplemented, kInvalidInput };

struct ShaderBinary {
  ShaderStage stage = ShaderStage::kUnknown;
  std::vector<uint8_t> code;  // RDNA 2 shader bytecode
  uint64_t hash = 0;          // FNV-1a hash of `code`, for the cache

  static uint64_t fnv1a(const uint8_t* data, size_t size);
  void compute_hash();
};

struct TranslationResult {
  TranslateStatus status = TranslateStatus::kNotImplemented;
  std::vector<uint32_t> spirv;  // SPIR-V words, when translation works
  std::string message;
};

class ShaderTranslator {
 public:
  TranslationResult translate(const ShaderBinary& shader);
  // Decompile to readable GLSL-like text. Stub: returns a comment.
  TranslationResult decompile(const ShaderBinary& shader);
};

struct ShaderJob {
  ShaderBinary shader;
  // shared_future: the same in-flight job may be handed out to several
  // callers (hash dedup), which std::future cannot do.
  std::shared_future<TranslationResult> future;
};

class ShaderCompileQueue {
 public:
  explicit ShaderCompileQueue(size_t threads = 2) : pool_(threads) {}

  // Submit a shader for background translation. Returns a job handle;
  // the result is ready when future.wait() returns. Identical shaders
  // (same hash) share one in-flight job. The rvalue overload moves
  // the bytecode instead of copying it (the queue is a hot path when
  // a game submits thousands of shaders at load).
  ShaderJob submit(const ShaderBinary& shader);
  ShaderJob submit(ShaderBinary&& shader);

  size_t in_flight() const;
  size_t cache_hits() const { return cache_hits_; }

 private:
  ThreadPool pool_;
  ShaderTranslator translator_;
  std::unordered_map<uint64_t, std::shared_future<TranslationResult>> inflight_;
  mutable std::mutex mutex_;
  size_t cache_hits_ = 0;
};

}  // namespace ps5emu::gpu
