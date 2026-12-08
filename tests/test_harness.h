// Minimal test harness: CHECK macros + helpers to build synthetic
// ELF/SELF bytes in-process (no fixture files needed).
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace ps5emu_test {

inline int& failures() {
  static int n = 0;
  return n;
}

inline void report(const char* file, int line, const std::string& what) {
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, what.c_str());
  ++failures();
}

inline int finish(const char* name) {
  if (failures() == 0) {
    std::printf("PASS %s\n", name);
    return 0;
  }
  std::fprintf(stderr, "%s: %d failure(s)\n", name, failures());
  return 1;
}

}  // namespace ps5emu_test

#define CHECK(cond)                                                                            \
  do {                                                                                         \
    if (!(cond)) {                                                                             \
      ::ps5emu_test::report(__FILE__, __LINE__, "CHECK(" #cond ")");                           \
    }                                                                                          \
  } while (0)

#define CHECK_EQ(a, b)                                                                         \
  do {                                                                                         \
    auto _a = (a);                                                                             \
    auto _b = (b);                                                                             \
    if (!(_a == _b)) {                                                                         \
      std::ostringstream _ss;                                                                  \
      _ss << "CHECK_EQ(" #a ", " #b ") got " << _a << " vs " << _b;                           \
      ::ps5emu_test::report(__FILE__, __LINE__, _ss.str());                                    \
    }                                                                                          \
  } while (0)

namespace ps5emu_test {

// Build a minimal ET_SCE_DYNEXEC ELF64 with one PT_LOAD segment holding
// `code` at vaddr 0x1000. Same layout as tools/make_test_elf.py.
inline std::vector<uint8_t> make_elf(const std::vector<uint8_t>& code) {
  std::vector<uint8_t> out;
  auto put16 = [&](uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  };
  auto put32 = [&](uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
  };
  auto put64 = [&](uint64_t v) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
  };
  uint16_t ehsize = 64, phentsize = 56, phnum = 1;
  uint64_t phoff = ehsize;
  uint64_t code_off = phoff + phentsize * phnum;
  uint8_t ident[16] = {0x7F, 'E', 'L', 'F', 2, 1, 1, 9};
  out.insert(out.end(), ident, ident + 16);
  put16(0xFE10);  // ET_SCE_DYNEXEC
  put16(62);      // x86-64
  put32(1);       // version
  put64(0x1000);  // entry
  put64(phoff);
  put64(0);       // shoff
  put32(0);       // flags
  put16(ehsize);
  put16(phentsize);
  put16(phnum);
  put16(0);
  put16(0);
  put16(0);
  // Program header: PT_LOAD, R+X, vaddr 0x1000.
  put32(1);
  put32(5);
  put64(code_off);
  put64(0x1000);
  put64(0x1000);
  put64(code.size());
  put64(code.size());
  put64(0x1000);
  out.insert(out.end(), code.begin(), code.end());
  return out;
}

// The tiny program used by the CPU tests:
//   mov rax, 0x1234 ; add rax, 0x10 ; ret
inline std::vector<uint8_t> tiny_program() {
  return {0x48, 0xB8, 0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0x83,
          0xC0, 0x10, 0xC3};
}

// Wrap ELF bytes in a minimal SELF container (PS5 magic).
inline std::vector<uint8_t> make_self(const std::vector<uint8_t>& elf) {
  std::vector<uint8_t> out;
  auto put16 = [&](uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  };
  auto put32 = [&](uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
  };
  auto put64 = [&](uint64_t v) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
  };
  uint16_t header_size = 0x40;
  put32(0xEEF51454);  // PS5 SELF magic
  out.push_back(1);   // version
  out.push_back(0);   // mode
  out.push_back(1);   // endian
  out.push_back(0);   // attrs
  put32(0);           // key_type
  put16(header_size);
  put16(0);  // meta_size
  put64(elf.size() + header_size);
  put16(1);  // num_entries
  put16(0);  // flags
  put32(0);  // reserved (header is 0x20 bytes total)
  put64(0x1);  // entry flags: ordered
  put64(header_size);
  put64(elf.size());
  put64(elf.size());
  out.insert(out.end(), elf.begin(), elf.end());
  return out;
}

}  // namespace ps5emu_test
