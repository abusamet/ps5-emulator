#include "kernel/modules.h"

#include <algorithm>

#include "common/log.h"

namespace ps5emu::kernel {
namespace {

constexpr uint64_t kModuleAlign = 0x10000;  // 64 KiB module alignment

uint64_t align_up(uint64_t v, uint64_t a) { return (v + a - 1) & ~(a - 1); }

}  // namespace

bool ModuleManager::load(const std::string& path, uint64_t base_hint, Module& out,
                         std::string& error) {
  std::vector<uint8_t> bytes;
  if (!loader::load_file(path, bytes, error)) return false;
  return load_bytes(bytes, path, base_hint, out, error);
}

bool ModuleManager::load_bytes(const std::vector<uint8_t>& bytes, const std::string& name,
                               uint64_t base_hint, Module& out, std::string& error) {
  loader::ElfFile elf;
  if (!loader::parse_elf(bytes, elf, error)) return false;
  if (!elf.is_sce() && elf.header.type != 0x02 && elf.header.type != 0x03) {
    error = "not a loadable module (unexpected e_type)";
    return false;
  }

  uint64_t base = base_hint != 0 ? base_hint : next_base_;
  // Map all PT_LOAD segments at base + (vaddr - min_vaddr).
  uint64_t min_vaddr = UINT64_MAX;
  for (const auto& ph : elf.programs) {
    if (ph.type == 0x01 && ph.memsz > 0) min_vaddr = std::min(min_vaddr, ph.vaddr);
  }
  if (min_vaddr == UINT64_MAX) min_vaddr = 0;

  for (const auto& ph : elf.programs) {
    if (ph.type != 0x01 /* PT_LOAD */ || ph.memsz == 0) continue;
    uint64_t guest = base + (ph.vaddr - min_vaddr);
    uint64_t map_size = align_up(ph.memsz, kPageSize);
    Perm perm = Perm::kNone;
    if (ph.flags & 4) perm = perm | Perm::kRead;
    if (ph.flags & 2) perm = perm | Perm::kWrite;
    if (ph.flags & 1) perm = perm | Perm::kExec;
    // Map writable first so the segment bytes can be copied in, then
    // tighten to the segment's real permissions (real loaders do the
    // same via mprotect). Without this, copying into an RX code segment
    // fails the permission check.
    if (!mem_.map(guest, map_size, perm | Perm::kWrite, error)) return false;
    if (ph.filesz > 0) {
      if (!mem_.load_bytes(guest, bytes.data() + ph.offset, ph.filesz)) {
        error = "failed to copy segment into guest memory";
        return false;
      }
    }
    if (!mem_.protect(guest, map_size, perm, error)) return false;
  }

  out = Module{};
  out.name = name;
  out.path = name;
  out.elf = std::move(elf);
  out.base_address = base;
  // TODO: parse PT_SCE_DYNLIBDATA for needed libraries + NIDs.
  // TODO: apply PT_SCE_RELA relocations. TODO: PT_TLS setup.
  modules_.push_back(out);
  next_base_ = align_up(base + 0x1000000, kModuleAlign);
  PS5EMU_LOG(Info, "modules",
             "loaded " + name + " at 0x" + std::to_string(base));
  return true;
}

const Module* ModuleManager::find(const std::string& name) const {
  for (const auto& m : modules_) {
    if (m.name == name) return &m;
  }
  return nullptr;
}

}  // namespace ps5emu::kernel
