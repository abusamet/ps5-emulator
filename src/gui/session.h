// Emulation session.
//
// One loaded program, run in slices so the GUI stays responsive: the
// GUI calls run_slice(N) once per frame and the interpreter executes at
// most N steps, instead of blocking on cpu::Cpu::run() until the program
// halts (which is what the CLI does). Save states go through
// perf::SaveStateManager; GPU/audio/kernel sections are recorded as
// "not captured" there, so loading a state for a game that used them
// fails loudly instead of silently resuming a broken machine.
//
// This mirrors the load sequence in src/main.cpp (SELF unwrap, ELF
// parse, module load, stack map, cpu.reset) so the GUI and the CLI run
// exactly the same code path.
//
// Subsystems are held behind unique_ptr because Cpu and ModuleManager
// both hold a Memory& and are therefore not assignable; unload()
// rebuilds them fresh.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "cpu/cpu.h"
#include "kernel/modules.h"
#include "memory/memory.h"

namespace ps5emu::gui {

enum class SliceOutcome {
  kRan,       // slice completed, program still running
  kHalted,    // program halted or returned
  kFaulted,   // guest fault (bad opcode, unmapped access, ...)
};

struct SliceResult {
  SliceOutcome outcome = SliceOutcome::kRan;
  uint64_t steps = 0;
  std::string error;
};

class EmuSession {
 public:
  EmuSession() { reset_subsystems(); }

  // Load an ELF or SELF file and prepare to run it. Returns false with
  // `error` set on any failure (bad file, bad ELF, module load failure).
  bool load_elf(const std::string& path, std::string& error);
  bool loaded() const { return loaded_; }

  // Execute at most `max_steps` interpreter steps. Returns how many ran
  // and whether the program halted, faulted, or is still going.
  SliceResult run_slice(uint64_t max_steps);

  // Save/load a save-state slot under `user_dir` (one file per
  // title id + slot). Returns false with `error` set on failure.
  bool save_state(int slot, const std::string& user_dir, std::string& error);
  bool load_state(int slot, const std::string& user_dir, std::string& error);
  static std::string slot_path(const std::string& user_dir,
                               const std::string& title_id, int slot);

  const std::string& path() const { return path_; }
  const std::string& title_id() const { return title_id_; }
  uint64_t total_steps() const { return total_steps_; }
  const cpu::Registers& regs() const { return cpu_->regs(); }

  // Reset the session back to "nothing loaded".
  void unload();

 private:
  void reset_subsystems();

  std::unique_ptr<Memory> mem_;
  std::unique_ptr<kernel::ModuleManager> modules_;
  std::unique_ptr<cpu::Cpu> cpu_;
  bool loaded_ = false;
  std::string path_;
  std::string title_id_;
  uint64_t total_steps_ = 0;
};

}  // namespace ps5emu::gui
