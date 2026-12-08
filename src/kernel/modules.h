// SPRX / dynamic module loading.
//
// A PS5 game is not one file: eboot.bin plus a set of SPRX shared
// libraries (each a SELF-wrapped ELF with ET_SCE_DYNAMIC). The loader
// maps each module's PT_LOAD segments into guest memory, assigns it a
// base address, and resolves its imports against the NID registry and
// other loaded modules.
//
// What works today: load an ELF (or raw ELF bytes), map its PT_LOAD
// segments into guest Memory with the right permissions, record its
// entry point and base address. What does NOT work yet:
//   - PT_SCE_DYNLIBDATA parsing (the segment that lists needed
//     libraries and import/export NIDs) — the layout is a research task,
//     so `needed_libraries()` is empty until that lands.
//   - Relocations (PT_SCE_RELA) — needed before any real module runs.
//   - TLS setup (PT_TLS) — the fs-based thread-local block.
//   - Export registration into the NID registry.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "loader/elf.h"
#include "memory/memory.h"

namespace ps5emu::kernel {

struct Module {
  std::string name;
  std::string path;
  loader::ElfFile elf;
  uint64_t base_address = 0;
  std::vector<std::string> needed_libraries;  // from PT_SCE_DYNLIBDATA (TODO)
};

class ModuleManager {
 public:
  explicit ModuleManager(Memory& memory) : mem_(memory) {}

  // Load an ELF file as a module: parse, map PT_LOAD segments, record it.
  // Returns false with `error` on any failure. `base_hint` is the guest
  // address to map at (0 = pick the next free region above 0x100000000).
  bool load(const std::string& path, uint64_t base_hint, Module& out, std::string& error);
  bool load_bytes(const std::vector<uint8_t>& bytes, const std::string& name,
                  uint64_t base_hint, Module& out, std::string& error);

  const Module* find(const std::string& name) const;
  size_t count() const { return modules_.size(); }

 private:
  Memory& mem_;
  std::vector<Module> modules_;
  uint64_t next_base_ = 0x100000000ULL;
};

}  // namespace ps5emu::kernel
