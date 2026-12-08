// GPU: PM4 command-buffer parsing.
//
// On the PS5, games submit work to the RDNA 2 GPU by writing PM4 packets
// (AMD's hardware command format) into command buffers. shadPS4's design
// — the model for this project — is: parse the PM4 packets, recompile the
// GCN/RDNA shaders to SPIR-V, and submit to the host GPU through Vulkan.
//
// This module is the first step: a strict PM4 packet decoder. It does not
// render anything yet (no Vulkan here); it validates packet structure and
// counts draws/dispatches so the rest of the pipeline has something real
// to build on. See docs/gpu-translation.md.
//
// PM4 packet format (AMD public documentation, as used by Mesa/RADV):
//   bits 31:30  packet type (2 = NOP packet, 3 = type-3 packet)
//   type 3: bits 29:16 = count, bits 15:8 = opcode, bits 7:0 = predicate
//   a type-3 packet occupies count+2 dwords in total (header + body).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::gpu {

// PM4 opcodes (AMD public PM4 definitions, as published in Mesa/RADV).
constexpr uint8_t kPm4Nop = 0x10;
constexpr uint8_t kPm4SetBase = 0x11;
constexpr uint8_t kPm4ClearState = 0x12;
constexpr uint8_t kPm4DispatchDirect = 0x15;
constexpr uint8_t kPm4DrawIndirect = 0x24;
constexpr uint8_t kPm4DrawIndexAuto = 0x2D;
constexpr uint8_t kPm4DrawIndex2 = 0x2E;
constexpr uint8_t kPm4IndirectBuffer = 0x3F;

struct Pm4Packet {
  uint32_t header = 0;
  uint8_t type = 0;
  uint16_t count = 0;
  uint8_t opcode = 0;
  std::vector<uint32_t> body;  // count+1 dwords
};

struct GpuStats {
  uint64_t packets = 0;
  uint64_t draws = 0;
  uint64_t dispatches = 0;
  uint64_t indirect_buffers = 0;
  uint64_t unknown_opcodes = 0;
};

class Gpu {
 public:
  // Parse one PM4 command buffer (array of dwords). Returns false and
  // fills `error` on a malformed buffer (truncated packet, bad type).
  // Unknown opcodes are counted, not rejected — games use opcodes this
  // parser does not know yet.
  bool submit(const uint32_t* dwords, size_t count, std::string& error);
  bool submit(const std::vector<uint32_t>& buffer, std::string& error) {
    return submit(buffer.data(), buffer.size(), error);
  }

  const GpuStats& stats() const { return stats_; }
  void reset_stats() { stats_ = GpuStats{}; }

  static const char* opcode_name(uint8_t opcode);
  static bool decode_header(uint32_t header, Pm4Packet& out);

 private:
  GpuStats stats_;
};

}  // namespace ps5emu::gpu
