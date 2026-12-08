// Host CPU feature detection — CPUID implementation.
//
// CPUID bit positions (Intel SDM Vol. 2A, CPUID; AMD APM Vol. 3):
//   Leaf 1, ECX: bit 12 FMA, bit 19 SSE4.1, bit 20 SSE4.2, bit 23 POPCNT,
//     bit 25 AESNI, bit 26 XSAVE, bit 27 OSXSAVE, bit 28 AVX.
//   Leaf 7 subleaf 0, EBX: bit 3 BMI1, bit 5 AVX2, bit 8 BMI2,
//     bit 16 AVX512F, bit 17 AVX512DQ, bit 28 AVX512CD, bit 29 SHA,
//     bit 30 AVX512BW, bit 31 AVX512VL.
//   Leaf 7 subleaf 0, ECX: bit 11 AVX512_VNNI.
//   Leaf 0x80000001, ECX: bit 5 LZCNT (ABM).
// XCR0 bits (XGETBV): 1 = XMM, 2 = YMM, 5 = opmask, 6 = ZMM_Hi256,
// 7 = Hi16_ZMM.
#include "cpu/features.h"

#include <sstream>
#include <thread>

#if defined(__x86_64__) || defined(_M_X64)
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#include <immintrin.h>
#endif
#endif

namespace ps5emu::cpu {
namespace {

#if defined(__x86_64__) || defined(_M_X64)
// Portable CPUID wrapper: leaf/subleaf -> eax, ebx, ecx, edx.
void cpuid(uint32_t leaf, uint32_t subleaf, uint32_t& eax, uint32_t& ebx,
           uint32_t& ecx, uint32_t& edx) {
#if defined(_MSC_VER)
  int regs[4];
  __cpuidex(regs, static_cast<int>(leaf), static_cast<int>(subleaf));
  eax = static_cast<uint32_t>(regs[0]);
  ebx = static_cast<uint32_t>(regs[1]);
  ecx = static_cast<uint32_t>(regs[2]);
  edx = static_cast<uint32_t>(regs[3]);
#else
  __cpuid_count(leaf, subleaf, eax, ebx, ecx, edx);
#endif
}

uint64_t read_xcr0() {
#if defined(_MSC_VER)
  return _xgetbv(0);
#else
  // Inline assembly, not the <immintrin.h> intrinsic: _xgetbv() needs
  // the TU compiled with -mxsave, which we do not want to force on
  // the whole library. Only called when CPUID says XSAVE+OSXSAVE are
  // present, so the instruction cannot fault (#UD) here.
  uint32_t eax = 0, edx = 0;
  __asm__ volatile("xgetbv" : "=a"(eax), "=d"(edx) : "c"(0));
  return (static_cast<uint64_t>(edx) << 32) | eax;
#endif
}
#endif  // x86-64

}  // namespace

CpuFeatures CpuFeatures::detect() {
  CpuFeatures f;
  f.logical_cores =
      static_cast<int>(std::thread::hardware_concurrency());
  if (f.logical_cores <= 0) f.logical_cores = 1;

#if defined(__x86_64__) || defined(_M_X64)
  uint32_t eax = 0, ebx = 0, ecx = 0, edx = 0;
  cpuid(0, 0, eax, ebx, ecx, edx);
  uint32_t max_leaf = eax;
  char vendor[13];
  *reinterpret_cast<uint32_t*>(vendor + 0) = ebx;
  *reinterpret_cast<uint32_t*>(vendor + 4) = edx;
  *reinterpret_cast<uint32_t*>(vendor + 8) = ecx;
  vendor[12] = '\0';
  f.vendor = vendor;

  // Brand string (leaves 0x80000002-0x80000004).
  cpuid(0x80000000, 0, eax, ebx, ecx, edx);
  if (eax >= 0x80000004) {
    char brand[49];
    for (uint32_t i = 0; i < 3; ++i) {
      cpuid(0x80000002 + i, 0, eax, ebx, ecx, edx);
      *reinterpret_cast<uint32_t*>(brand + i * 16 + 0) = eax;
      *reinterpret_cast<uint32_t*>(brand + i * 16 + 4) = ebx;
      *reinterpret_cast<uint32_t*>(brand + i * 16 + 8) = ecx;
      *reinterpret_cast<uint32_t*>(brand + i * 16 + 12) = edx;
    }
    brand[48] = '\0';
    f.brand = brand;
    // Trim trailing spaces.
    while (!f.brand.empty() && f.brand.back() == ' ') f.brand.pop_back();
  }

  if (max_leaf >= 1) {
    cpuid(1, 0, eax, ebx, ecx, edx);
    f.fma = (ecx & (1u << 12)) != 0;
    f.sse42 = (ecx & (1u << 20)) != 0;
    f.popcnt = (ecx & (1u << 23)) != 0;
    f.aes = (ecx & (1u << 25)) != 0;
    bool xsave = (ecx & (1u << 26)) != 0;
    bool osxsave = (ecx & (1u << 27)) != 0;
    f.avx = (ecx & (1u << 28)) != 0;
    if (xsave && osxsave) {
      uint64_t xcr0 = read_xcr0();
      f.os_avx = (xcr0 & 0x6) == 0x6;        // XMM + YMM
      f.os_avx512 = (xcr0 & 0xE6) == 0xE6;   // opmask + ZMM_Hi256 + Hi16_ZMM
    }
  }

  if (max_leaf >= 7) {
    cpuid(7, 0, eax, ebx, ecx, edx);
    f.bmi1 = (ebx & (1u << 3)) != 0;
    f.avx2 = (ebx & (1u << 5)) != 0;
    f.bmi2 = (ebx & (1u << 8)) != 0;
    f.avx512f = (ebx & (1u << 16)) != 0;
    f.avx512dq = (ebx & (1u << 17)) != 0;
    f.avx512cd = (ebx & (1u << 28)) != 0;
    f.sha = (ebx & (1u << 29)) != 0;
    f.avx512bw = (ebx & (1u << 30)) != 0;
    f.avx512vl = (ebx & (1u << 31)) != 0;
    f.avx512vnni = (ecx & (1u << 11)) != 0;
  }

  {
    uint32_t max_ext = 0;
    cpuid(0x80000000, 0, max_ext, ebx, ecx, edx);
    if (max_ext >= 0x80000001) {
      cpuid(0x80000001, 0, eax, ebx, ecx, edx);
      f.lzcnt = (ecx & (1u << 5)) != 0;
    }
  }
#else
  f.vendor = "unknown";
#endif  // x86-64

  return f;
}

const char* CpuFeatures::code_path_name(CodePath path) {
  switch (path) {
    case CodePath::kScalar: return "scalar";
    case CodePath::kAvx2: return "AVX2";
    case CodePath::kAvx512: return "AVX-512";
  }
  return "unknown";
}

std::string CpuFeatures::summary() const {
  std::ostringstream ss;
  ss << (brand.empty() ? vendor : brand) << " (" << logical_cores
     << " logical cores) — best code path: " << code_path_name(best_code_path())
     << " [";
  bool first = true;
  auto add = [&](bool on, const char* name) {
    if (!on) return;
    if (!first) ss << ", ";
    ss << name;
    first = false;
  };
  add(sse42, "SSE4.2");
  add(avx2_usable(), "AVX2");
  add(fma, "FMA");
  add(bmi1, "BMI1");
  add(bmi2, "BMI2");
  add(avx512_usable(), "AVX-512");
  add(aes, "AES");
  add(sha, "SHA");
  add(lzcnt, "LZCNT");
  ss << "]";
  return ss.str();
}

}  // namespace ps5emu::cpu
