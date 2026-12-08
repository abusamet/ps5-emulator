#include "gpu/gpu.h"

#include <sstream>

#include "common/log.h"

namespace ps5emu::gpu {

const char* Gpu::opcode_name(uint8_t opcode) {
  switch (opcode) {
    case kPm4Nop: return "NOP";
    case kPm4SetBase: return "SET_BASE";
    case kPm4ClearState: return "CLEAR_STATE";
    case kPm4DispatchDirect: return "DISPATCH_DIRECT";
    case kPm4DrawIndirect: return "DRAW_INDIRECT";
    case kPm4DrawIndexAuto: return "DRAW_INDEX_AUTO";
    case kPm4DrawIndex2: return "DRAW_INDEX_2";
    case kPm4IndirectBuffer: return "INDIRECT_BUFFER";
    default: return "UNKNOWN";
  }
}

bool Gpu::decode_header(uint32_t header, Pm4Packet& out) {
  out = Pm4Packet{};
  out.header = header;
  out.type = static_cast<uint8_t>((header >> 30) & 0x3);
  if (out.type == 3) {
    out.count = static_cast<uint16_t>((header >> 16) & 0x3FFF);
    out.opcode = static_cast<uint8_t>((header >> 8) & 0xFF);
    return true;
  }
  if (out.type == 2) {
    // Type-2 packets are single-dword NOPs.
    out.opcode = kPm4Nop;
    return true;
  }
  return false;  // types 0/1 are not used by modern PM4
}

bool Gpu::submit(const uint32_t* dwords, size_t count, std::string& error) {
  size_t i = 0;
  while (i < count) {
    Pm4Packet pkt;
    if (!decode_header(dwords[i], pkt)) {
      std::ostringstream ss;
      ss << "invalid PM4 packet type at dword " << i << " (header 0x" << std::hex
         << dwords[i] << ")";
      error = ss.str();
      return false;
    }
    if (pkt.type == 2) {
      ++stats_.packets;
      ++i;
      continue;
    }
    // Type 3: packet is count+2 dwords (header + count+1 body dwords).
    // NOTE: the packet body is NOT copied into Pm4Packet here. The old
    // code did `pkt.body.assign(...)` per packet — a heap allocation
    // per packet on the hottest path in the GPU — but nothing in
    // submit() reads the body: only the opcode matters for counting.
    // (decode_header() still fills Pm4Packet for callers that need it.)
    size_t total = static_cast<size_t>(pkt.count) + 2;
    if (i + total > count) {
      std::ostringstream ss;
      ss << "truncated PM4 packet at dword " << i << " (opcode 0x" << std::hex
         << static_cast<int>(pkt.opcode) << ", needs " << std::dec << total
         << " dwords, " << (count - i) << " left)";
      error = ss.str();
      return false;
    }
    ++stats_.packets;
    switch (pkt.opcode) {
      case kPm4DrawIndexAuto:
      case kPm4DrawIndex2:
      case kPm4DrawIndirect:
        ++stats_.draws;
        break;
      case kPm4DispatchDirect:
        ++stats_.dispatches;
        break;
      case kPm4IndirectBuffer:
        ++stats_.indirect_buffers;
        // The indirect buffer's contents are another command buffer;
        // executing it recursively is future work (see docs/gpu-translation.md).
        PS5EMU_LOG(Debug, "gpu", "INDIRECT_BUFFER packet (not executed yet)");
        break;
      case kPm4Nop:
      case kPm4SetBase:
      case kPm4ClearState:
        break;
      default:
        ++stats_.unknown_opcodes;
        // The message string is only built when debug logging is on:
        // this is the hot path and the concatenation + log call cost
        // real time on every unknown packet otherwise.
        if (log_level() <= LogLevel::Debug) {
          PS5EMU_LOG(Debug, "gpu",
                     std::string("unknown PM4 opcode 0x") +
                         std::to_string(static_cast<int>(pkt.opcode)));
        }
        break;
    }
    i += total;
  }
  return true;
}

}  // namespace ps5emu::gpu
