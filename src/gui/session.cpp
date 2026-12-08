#include "gui/session.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "common/log.h"
#include "loader/elf.h"
#include "loader/self.h"
#include "perf/savestate.h"

namespace ps5emu::gui {
namespace {

namespace fs = std::filesystem;

uint64_t min_load_vaddr(const loader::ElfFile& elf) {
  uint64_t min_vaddr = UINT64_MAX;
  for (const auto& ph : elf.programs) {
    if (ph.type == 0x01 && ph.memsz > 0) min_vaddr = std::min(min_vaddr, ph.vaddr);
  }
  return min_vaddr == UINT64_MAX ? 0 : min_vaddr;
}

}  // namespace

void EmuSession::reset_subsystems() {
  mem_ = std::make_unique<Memory>();
  modules_ = std::make_unique<kernel::ModuleManager>(*mem_);
  cpu_ = std::make_unique<cpu::Cpu>(*mem_);
}

std::string EmuSession::slot_path(const std::string& user_dir,
                                  const std::string& title_id, int slot) {
  return (fs::path(user_dir) / ("savestate_" + title_id + "_" + std::to_string(slot) +
                                ".bin"))
      .string();
}

bool EmuSession::load_elf(const std::string& path, std::string& error) {
  unload();
  std::vector<uint8_t> bytes;
  if (!loader::load_file(path, bytes, error)) return false;

  std::vector<uint8_t> elf_bytes = bytes;
  if (loader::is_self(bytes)) {
    loader::SelfFile self;
    if (!loader::parse_self(bytes, self, error)) return false;
    uint64_t off = self.embedded_elf_offset();
    if (off >= bytes.size()) {
      error = "SELF header claims an ELF offset past the end of the file";
      return false;
    }
    elf_bytes.assign(bytes.begin() + off, bytes.end());
  }

  loader::ElfFile elf;
  if (!loader::parse_elf(elf_bytes, elf, error)) return false;

  kernel::Module module;
  if (!modules_->load_bytes(elf_bytes, path, 0, module, error)) return false;
  uint64_t entry = module.base_address + (elf.header.entry - min_load_vaddr(elf));

  constexpr uint64_t kStackBase = 0x00007F0000000000ULL;
  constexpr uint64_t kStackSize = 0x40000;
  if (!mem_->map(kStackBase, kStackSize, Perm::kReadWrite, error)) return false;

  cpu_->reset(entry, kStackBase + kStackSize - 8);
  path_ = path;
  // Title id comes from the game directory (param.sfo); the session
  // itself only knows the file, so use the file stem as a fallback id.
  title_id_ = fs::path(path).stem().string();
  total_steps_ = 0;
  loaded_ = true;
  PS5EMU_LOG(Info, "gui", "loaded " + path + " at 0x" +
                               std::to_string(module.base_address));
  return true;
}

SliceResult EmuSession::run_slice(uint64_t max_steps) {
  SliceResult out;
  if (!loaded_) {
    out.outcome = SliceOutcome::kFaulted;
    out.error = "no program loaded";
    return out;
  }
  cpu::StepResult outcome = cpu::StepResult::kOk;
  std::string error;
  uint64_t steps = cpu_->run(max_steps, outcome, error);
  total_steps_ += steps;
  out.steps = steps;
  out.error = error;
  switch (outcome) {
    case cpu::StepResult::kOk:
      out.outcome = SliceOutcome::kRan;
      break;
    case cpu::StepResult::kHalted:
    case cpu::StepResult::kReturned:
      out.outcome = SliceOutcome::kHalted;
      break;
    case cpu::StepResult::kFault:
      out.outcome = SliceOutcome::kFaulted;
      break;
  }
  return out;
}

bool EmuSession::save_state(int slot, const std::string& user_dir, std::string& error) {
  if (!loaded_) {
    error = "no program loaded";
    return false;
  }
  if (slot < 0 || slot >= 4) {
    error = "save slot out of range (0-3)";
    return false;
  }
  std::error_code ec;
  fs::create_directories(user_dir, ec);
  auto state = perf::SaveStateManager::capture(title_id_, *cpu_, *mem_);
  return perf::SaveStateManager::save(slot_path(user_dir, title_id_, slot), state, error);
}

bool EmuSession::load_state(int slot, const std::string& user_dir, std::string& error) {
  if (!loaded_) {
    error = "no program loaded";
    return false;
  }
  if (slot < 0 || slot >= 4) {
    error = "save slot out of range (0-3)";
    return false;
  }
  perf::SaveState state;
  if (!perf::SaveStateManager::load(slot_path(user_dir, title_id_, slot), state, error)) {
    return false;
  }
  if (!perf::SaveStateManager::restore(state, *cpu_, *mem_, error)) return false;
  return true;
}

void EmuSession::unload() {
  // Fresh subsystems: Cpu and ModuleManager hold a Memory& and are not
  // assignable, so rebuild all three (see reset_subsystems()).
  reset_subsystems();
  loaded_ = false;
  path_.clear();
  title_id_.clear();
  total_steps_ = 0;
}

}  // namespace ps5emu::gui
