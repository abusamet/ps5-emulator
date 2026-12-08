// ps5emu CLI entry point.
//
// Modes:
//   --list-games --game <dir>   scan a directory and print the game list
//   --elf <file> --dump         parse an ELF/SELF and print its structure
//   --elf <file> --run          load the module and run the interpreter
//   --elf <file> --debug        load the module and open the debugger REPL
//
// Everything here is a thin shell over the subsystems; the real work lives
// in src/. No game can run yet — see README.md for the honest status.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

#include "common/config.h"
#include "common/log.h"
#include "cpu/cpu.h"
#include "debugger/debugger.h"
#include "frontend/gamelist.h"
#include "kernel/modules.h"
#include "loader/elf.h"
#include "loader/self.h"
#include "memory/memory.h"

namespace {

using namespace ps5emu;

uint64_t min_load_vaddr(const loader::ElfFile& elf) {
  uint64_t min_vaddr = UINT64_MAX;
  for (const auto& ph : elf.programs) {
    if (ph.type == 0x01 && ph.memsz > 0) min_vaddr = std::min(min_vaddr, ph.vaddr);
  }
  return min_vaddr == UINT64_MAX ? 0 : min_vaddr;
}

int list_games(const Config& cfg) {
  frontend::GameList list;
  list.scan(cfg.game_dir);
  if (list.games().empty()) {
    std::cout << "no games found in " << cfg.game_dir << "\n";
    return 0;
  }
  std::cout << list.games().size() << " game(s) in " << cfg.game_dir << ":\n";
  for (const auto& g : list.games()) {
    std::cout << "  " << (g.title_id.empty() ? "(no id)" : g.title_id) << "  " << g.title
              << "  v" << g.version << "  " << (g.size_bytes / (1024 * 1024)) << " MiB"
              << "  " << g.path << "\n";
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  using namespace ps5emu;
  Config cfg;
  std::string error;
  if (!parse_args(argc, argv, cfg, error)) {
    std::cerr << "ps5emu: " << error << "\n";
    print_usage(argv[0]);
    return 1;
  }
  if (!load_ini(cfg.config_path, cfg, error)) {
    std::cerr << "ps5emu: " << error << "\n";
    return 1;
  }
  set_log_level(cfg.log_level);
  if (!cfg.log_file.empty()) set_log_file(cfg.log_file);

  if (cfg.list_games) {
    if (cfg.game_dir.empty()) {
      std::cerr << "ps5emu: --list-games needs --game <dir>\n";
      return 1;
    }
    return list_games(cfg);
  }

  if (cfg.elf_path.empty()) {
    print_usage(argv[0]);
    return 0;
  }

  std::vector<uint8_t> bytes;
  if (!loader::load_file(cfg.elf_path, bytes, error)) {
    std::cerr << "ps5emu: " << error << "\n";
    return 1;
  }

  // SELF container? Parse the header, then parse the embedded ELF.
  std::vector<uint8_t> elf_bytes = bytes;
  if (loader::is_self(bytes)) {
    loader::SelfFile self;
    if (!loader::parse_self(bytes, self, error)) {
      std::cerr << "ps5emu: " << error << "\n";
      return 1;
    }
    if (cfg.dump) std::cout << loader::dump_self(self);
    uint64_t off = self.embedded_elf_offset();
    if (off >= bytes.size()) {
      std::cerr << "ps5emu: SELF header claims an ELF offset past the end of the file\n";
      return 1;
    }
    elf_bytes.assign(bytes.begin() + off, bytes.end());
  }

  loader::ElfFile elf;
  if (!loader::parse_elf(elf_bytes, elf, error)) {
    std::cerr << "ps5emu: " << error << "\n";
    return 1;
  }
  if (cfg.dump) {
    std::cout << loader::dump_elf(elf);
    if (!cfg.run && !cfg.debug) return 0;
  }

  Memory mem;
  kernel::ModuleManager modules(mem);
  kernel::Module module;
  if (!modules.load_bytes(elf_bytes, cfg.elf_path, 0, module, error)) {
    std::cerr << "ps5emu: " << error << "\n";
    return 1;
  }
  uint64_t entry = module.base_address + (elf.header.entry - min_load_vaddr(elf));
  std::cout << "loaded " << cfg.elf_path << " at 0x" << std::hex << module.base_address
            << ", entry 0x" << entry << std::dec << "\n";

  // Map a stack (256 KiB, read/write) near the top of the address space.
  constexpr uint64_t kStackBase = 0x00007F0000000000ULL;
  constexpr uint64_t kStackSize = 0x40000;
  if (!mem.map(kStackBase, kStackSize, Perm::kReadWrite, error)) {
    std::cerr << "ps5emu: cannot map stack: " << error << "\n";
    return 1;
  }

  cpu::Cpu cpu(mem);
  // rsp must point at mapped memory: the top of the stack page, minus
  // one 8-byte slot (x86 stacks grow down; RET pops from [rsp]).
  cpu.reset(entry, kStackBase + kStackSize - 8);

  if (cfg.debug) {
    debugger::Debugger dbg(cpu, mem);
    debugger::run_repl(dbg);
    return 0;
  }

  if (cfg.run) {
    cpu::StepResult outcome;
    uint64_t steps = cpu.run(cfg.max_steps, outcome, error);
    std::cout << "ran " << steps << " steps, outcome " << static_cast<int>(outcome)
              << (error.empty() ? "" : (" (" + error + ")")) << "\n";
    std::cout << cpu.dump_registers() << "\n";
    return outcome == cpu::StepResult::kFault ? 1 : 0;
  }

  std::cout << "loaded. Use --run to execute or --debug for the debugger.\n";
  return 0;
}
