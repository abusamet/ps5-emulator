#include "gpu/gpu.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::gpu;

static uint32_t type3(uint16_t count, uint8_t opcode) {
  return (3u << 30) | (static_cast<uint32_t>(count) << 16) |
         (static_cast<uint32_t>(opcode) << 8);
}

int main() {
  // Packet decoding.
  {
    Pm4Packet pkt;
    CHECK(Gpu::decode_header(type3(2, kPm4DrawIndex2), pkt));
    CHECK_EQ(pkt.type, 3u);
    CHECK_EQ(pkt.opcode, kPm4DrawIndex2);
    CHECK_EQ(pkt.count, 2u);
    CHECK(std::string(Gpu::opcode_name(kPm4DrawIndex2)) == "DRAW_INDEX_2");
    CHECK(std::string(Gpu::opcode_name(0xFF)) == "UNKNOWN");
  }

  // A buffer with NOP, a draw, a dispatch and an indirect buffer.
  {
    Gpu gpu;
    std::string error;
    std::vector<uint32_t> buf = {
        type3(0, kPm4Nop), 0,  // count-0 type-3 packet: header + 1 body dword
        type3(4, kPm4DrawIndex2), 0, 0, 0, 0, 0,  // header + 5 body dwords
        type3(2, kPm4DispatchDirect), 0, 0, 0,
        type3(2, kPm4IndirectBuffer), 0, 0, 0,
    };
    CHECK(gpu.submit(buf, error));
    CHECK_EQ(gpu.stats().packets, 4u);
    CHECK_EQ(gpu.stats().draws, 1u);
    CHECK_EQ(gpu.stats().dispatches, 1u);
    CHECK_EQ(gpu.stats().indirect_buffers, 1u);
    CHECK_EQ(gpu.stats().unknown_opcodes, 0u);
  }

  // Unknown opcode is counted, not rejected.
  {
    Gpu gpu;
    std::string error;
    std::vector<uint32_t> buf = {type3(0, 0x99), 0};
    CHECK(gpu.submit(buf, error));
    CHECK_EQ(gpu.stats().unknown_opcodes, 1u);
  }

  // Truncated packet is rejected.
  {
    Gpu gpu;
    std::string error;
    std::vector<uint32_t> buf = {type3(5, kPm4DrawIndex2), 0, 0};
    CHECK(!gpu.submit(buf, error));
    CHECK(!error.empty());
  }

  return finish("test_gpu");
}
