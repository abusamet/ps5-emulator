// Host CPU feature detection (CPUID).
//
// The emulator must never assume the host CPU's instruction set: a
// binary built on one machine runs on another, and "Arrow Lake" alone
// does not guarantee AVX-512 (desktop Core Ultra 200S parts document
// AVX2; mobile parts differ again — see docs/hardware-support.md). So
// every accelerated code path is gated on runtime detection here, with
// a graceful fallback to the baseline interpreter path.
//
// Detection rules (x86-64 only; other architectures report "unknown"
// with every feature false):
//   - Vendor / brand strings from CPUID leaves 0 and 0x80000002-4.
//   - SSE4.2, AVX, FMA, AES, POPCNT, XSAVE/OSXSAVE from leaf 1.
//   - AVX2, BMI1/BMI2, SHA, AVX-512F/BW/DQ/VL/CD/VNNI from leaf 7.
//   - LZCNT from leaf 0x80000001.
//   - OS support from XCR0 (via XGETBV): YMM state for AVX/AVX2,
//     ZMM + opmask state for AVX-512. A CPU that has the feature bit
//     but an OS that does not save the state is reported as unusable —
//     using the registers anyway would crash on the first context
//     switch.
//   - `best_code_path()` picks the widest usable vector path:
//     AVX-512 > AVX2 > scalar. The JIT (when it lands) and any SIMD
//     helpers must ask this, never a compile-time macro.
#pragma once

#include <cstdint>
#include <string>

namespace ps5emu::cpu {

// Widest vector code path the host can actually run right now.
enum class CodePath { kScalar, kAvx2, kAvx512 };

struct CpuFeatures {
  std::string vendor;  // CPUID vendor string, e.g. "AuthenticAMD"
  std::string brand;   // CPUID brand string, e.g. "AMD Ryzen 9 9950X ..."
  int logical_cores = 0;

  // Individual feature bits (CPU capability, regardless of OS state).
  bool sse42 = false;
  bool avx = false;
  bool avx2 = false;
  bool fma = false;
  bool bmi1 = false;
  bool bmi2 = false;
  bool lzcnt = false;
  bool popcnt = false;
  bool aes = false;
  bool sha = false;
  bool avx512f = false;
  bool avx512bw = false;
  bool avx512dq = false;
  bool avx512vl = false;
  bool avx512cd = false;
  bool avx512vnni = false;

  // OS state support (XCR0): the OS must save/restore the registers
  // or the feature is unusable even when the CPU has it.
  bool os_avx = false;    // XMM + YMM state saved
  bool os_avx512 = false; // opmask + ZMM_Hi256 + Hi16_ZMM state saved

  // Usable = CPU has it AND the OS saves the state.
  bool avx_usable() const { return avx && os_avx; }
  bool avx2_usable() const { return avx2 && os_avx; }
  bool avx512_usable() const { return avx512f && os_avx512; }

  CodePath best_code_path() const {
    if (avx512_usable()) return CodePath::kAvx512;
    if (avx2_usable()) return CodePath::kAvx2;
    return CodePath::kScalar;
  }

  // Detect the host CPU. Safe to call on any platform; non-x86-64
  // returns an empty feature set with vendor "unknown".
  static CpuFeatures detect();

  static const char* code_path_name(CodePath path);
  std::string summary() const;
};

}  // namespace ps5emu::cpu
