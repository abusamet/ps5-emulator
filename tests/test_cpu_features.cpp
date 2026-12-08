#include "cpu/features.h"
#include "test_harness.h"

using namespace ps5emu::cpu;
using namespace ps5emu_test;

int main() {
  // best_code_path() logic on synthetic flag sets (deterministic on
  // any host — this is what the JIT and SIMD helpers will rely on).
  {
    CpuFeatures f;
    CHECK(f.best_code_path() == CodePath::kScalar);
    f.avx2 = true;
    f.os_avx = true;
    CHECK(f.best_code_path() == CodePath::kAvx2);
    // AVX2 bit without OS state is unusable: falls back to scalar.
    f.os_avx = false;
    CHECK(f.best_code_path() == CodePath::kScalar);
    f.os_avx = true;
    f.avx512f = true;
    f.os_avx512 = true;
    CHECK(f.best_code_path() == CodePath::kAvx512);
    // AVX-512 bit without OS ZMM state is unusable: falls back to AVX2.
    f.os_avx512 = false;
    CHECK(f.best_code_path() == CodePath::kAvx2);
  }

  // Code path names.
  {
    CHECK(std::string(CpuFeatures::code_path_name(CodePath::kScalar)) == "scalar");
    CHECK(std::string(CpuFeatures::code_path_name(CodePath::kAvx2)) == "AVX2");
    CHECK(std::string(CpuFeatures::code_path_name(CodePath::kAvx512)) == "AVX-512");
  }

  // Live detection on this host: self-consistent, never crashes.
  {
    CpuFeatures f = CpuFeatures::detect();
    CHECK(f.logical_cores > 0);
    CHECK(!f.vendor.empty());
    // Usable flags imply their prerequisites.
    if (f.avx2_usable()) CHECK(f.avx_usable());
    if (f.avx512_usable()) CHECK(f.avx2_usable());
    if (f.avx512_usable()) CHECK(f.os_avx512);
    if (f.avx2_usable()) CHECK(f.os_avx);
    CHECK(f.best_code_path() ==
          (f.avx512_usable()   ? CodePath::kAvx512
           : f.avx2_usable() ? CodePath::kAvx2
                             : CodePath::kScalar));
    CHECK(!f.summary().empty());
  }

  return finish("test_cpu_features");
}
