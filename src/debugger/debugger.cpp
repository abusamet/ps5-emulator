#include "debugger/debugger.h"

#include <cctype>
#include <iostream>
#include <sstream>

namespace ps5emu::debugger {

bool Debugger::continue_until_breakpoint(uint64_t max_steps, cpu::StepResult& outcome,
                                         std::string& error) {
  for (uint64_t i = 0; i < max_steps; ++i) {
    if (has_breakpoint(cpu_.regs().rip)) return true;
    outcome = cpu_.step(error);
    if (outcome != cpu::StepResult::kOk) return false;
  }
  outcome = cpu::StepResult::kFault;
  error = "step limit reached while running to breakpoint";
  return false;
}

std::string Debugger::dump_memory(uint64_t addr, size_t size) const {
  std::ostringstream ss;
  std::vector<uint8_t> buf(size);
  if (size > 0 && !mem_.read(addr, buf.data(), size)) {
    ss << "cannot read guest memory at 0x" << std::hex << addr;
    return ss.str();
  }
  ss << std::hex;
  for (size_t i = 0; i < size; i += 16) {
    ss << "0x" << (addr + i) << ": ";
    for (size_t j = 0; j < 16 && i + j < size; ++j) {
      ss << (buf[i + j] < 0x10 ? "0" : "") << static_cast<int>(buf[i + j]) << " ";
    }
    ss << " |";
    for (size_t j = 0; j < 16 && i + j < size; ++j) {
      char c = static_cast<char>(buf[i + j]);
      ss << (std::isprint(static_cast<unsigned char>(c)) ? c : '.');
    }
    ss << "|\n";
  }
  return ss.str();
}

namespace {

bool parse_u64(const std::string& s, uint64_t& out) {
  try {
    size_t used = 0;
    out = std::stoull(s, &used, 0);  // 0x prefix = hex
    return used == s.size();
  } catch (...) {
    return false;
  }
}

}  // namespace

void run_repl(Debugger& dbg) {
  std::cout << "ps5emu debugger — commands: step, continue, break <addr>, "
               "regs, mem <addr> <size>, quit\n";
  std::string line;
  while (true) {
    std::cout << "(ps5emu) " << std::flush;
    if (!std::getline(std::cin, line)) break;
    std::istringstream ss(line);
    std::string cmd;
    ss >> cmd;
    if (cmd == "quit" || cmd == "q" || cmd == "exit") break;
    if (cmd == "step" || cmd == "s") {
      std::string err;
      auto r = dbg.step(err);
      std::cout << "step -> " << static_cast<int>(r)
                << (err.empty() ? "" : (" (" + err + ")")) << "\n";
      std::cout << dbg.dump_registers() << "\n";
    } else if (cmd == "continue" || cmd == "c") {
      std::string err;
      cpu::StepResult outcome;
      bool hit = dbg.continue_until_breakpoint(1000000, outcome, err);
      std::cout << (hit ? "breakpoint hit" : "stopped")
                << " (outcome " << static_cast<int>(outcome) << ")"
                << (err.empty() ? "" : (" (" + err + ")")) << "\n";
      std::cout << dbg.dump_registers() << "\n";
    } else if (cmd == "break" || cmd == "b") {
      std::string arg;
      ss >> arg;
      uint64_t addr;
      if (parse_u64(arg, addr)) {
        dbg.add_breakpoint(addr);
        std::cout << "breakpoint set at 0x" << std::hex << addr << std::dec << "\n";
      } else {
        std::cout << "usage: break <address>\n";
      }
    } else if (cmd == "regs" || cmd == "r") {
      std::cout << dbg.dump_registers() << "\n";
    } else if (cmd == "mem" || cmd == "m") {
      std::string a, s;
      ss >> a >> s;
      uint64_t addr = 0;
      size_t size = 64;
      if (parse_u64(a, addr)) {
        uint64_t n = 0;
        if (!s.empty() && parse_u64(s, n)) size = static_cast<size_t>(n);
        std::cout << dbg.dump_memory(addr, size);
      } else {
        std::cout << "usage: mem <address> [size]\n";
      }
    } else if (!cmd.empty()) {
      std::cout << "unknown command: " << cmd << "\n";
    }
  }
}

}  // namespace ps5emu::debugger
