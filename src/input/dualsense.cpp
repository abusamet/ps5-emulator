#include "input/dualsense.h"

#include <cstring>

namespace ps5emu::input {
namespace {

// Convert an unsigned 0-255 stick axis to signed -32768..32767.
int16_t axis_u8_to_s16(uint8_t v) {
  return static_cast<int16_t>((static_cast<int>(v) - 128) * 256);
}

int16_t load_i16(const uint8_t* p) {
  return static_cast<int16_t>(static_cast<uint16_t>(p[0]) |
                              (static_cast<uint16_t>(p[1]) << 8));
}

}  // namespace

bool DualSenseReport::parse(const uint8_t* data, size_t size, InputState& out,
                            std::string& error) {
  // Layout per the Game Controller Collective wiki DualSense input report
  // and SDL's hidapi PS5 driver (same offsets): report id at [0], then
  // LX [1], LY [2], RX [3], RY [4], L2 [5], R2 [6], buttons [8..10],
  // gyro [16..21], accel [22..27], touch points [33..40].
  if (size < 48) {
    error = "DualSense report too short";
    return false;
  }
  if (data[0] != kUsbInputReportId) {
    error = "not a DualSense USB input report (bad report id)";
    return false;
  }
  out = InputState{};
  out.lx = axis_u8_to_s16(data[1]);
  out.ly = axis_u8_to_s16(data[2]);
  out.rx = axis_u8_to_s16(data[3]);
  out.ry = axis_u8_to_s16(data[4]);
  out.l2 = data[5];
  out.r2 = data[6];

  uint8_t b8 = data[8];
  uint8_t b9 = data[9];
  uint8_t b10 = data[10];
  out.dpad = b8 & 0x0F;
  if (b8 & 0x10) out.buttons |= kBtnSquare;
  if (b8 & 0x20) out.buttons |= kBtnCross;
  if (b8 & 0x40) out.buttons |= kBtnCircle;
  if (b8 & 0x80) out.buttons |= kBtnTriangle;
  if (b9 & 0x01) out.buttons |= kBtnL1;
  if (b9 & 0x02) out.buttons |= kBtnR1;
  if (b9 & 0x04) out.buttons |= kBtnL2;
  if (b9 & 0x08) out.buttons |= kBtnR2;
  if (b9 & 0x10) out.buttons |= kBtnShare;
  if (b9 & 0x20) out.buttons |= kBtnOptions;
  if (b9 & 0x40) out.buttons |= kBtnL3;
  if (b9 & 0x80) out.buttons |= kBtnR3;
  if (b10 & 0x01) out.buttons |= kBtnPs;
  if (b10 & 0x02) out.buttons |= kBtnTouchpad;
  if (b10 & 0x04) out.buttons |= kBtnMute;

  out.gyro_x = load_i16(data + 16);
  out.gyro_y = load_i16(data + 18);
  out.gyro_z = load_i16(data + 20);
  out.accel_x = load_i16(data + 22);
  out.accel_y = load_i16(data + 24);
  out.accel_z = load_i16(data + 26);

  // Touch points: 4 bytes each at [33..36] and [37..40].
  // Layout per the community report tables (same as DualShock 4):
  // byte 0 bit 7 = finger NOT touching (0 = touching); X is 11 bits
  // (byte 0 bits 0-6 + byte 1 low nibble << 7); Y is 12 bits (byte 2 +
  // byte 1 high nibble << 4). Touchpad resolution is 1920x1080.
  for (int i = 0; i < 2; ++i) {
    const uint8_t* t = data + 33 + i * 4;
    out.touch[i].active = (t[0] & 0x80) == 0;
    out.touch[i].x = static_cast<uint16_t>((t[0] & 0x7F) | ((t[1] & 0x0F) << 7));
    out.touch[i].y = static_cast<uint16_t>(t[2] | ((t[1] & 0xF0) << 4));
  }

  // Battery: bits at [53]: low nibble = level 0-10, bit 4 = charging.
  // (Offset per the community report tables.)
  if (size > 53) {
    out.battery = data[53] & 0x0F;
    out.charging = (data[53] & 0x10) != 0;
  }
  return true;
}

std::array<uint8_t, 48> DualSenseReport::build_output_report(const Output& output) {
  std::array<uint8_t, 48> frame{};
  frame[0] = 0x02;  // output report id
  // Byte 1: valid-flags. Bits are set for the fields present below.
  // The exact bit assignments follow the PS5 Developer wiki output
  // report table; they are filled in as verified against hardware.
  uint8_t flags = 0;
  if (output.rumble_small || output.rumble_large) flags |= 0x01;
  if (output.light_r || output.light_g || output.light_b) flags |= 0x02;
  if (output.l2_effect.mode != TriggerEffectMode::kOff ||
      output.r2_effect.mode != TriggerEffectMode::kOff) {
    flags |= 0x04;
  }
  frame[1] = flags;
  // Rumble motors and light bar are encoded in the payload area; the
  // byte offsets are being verified against the wiki table (see
  // docs/input.md) and are intentionally zeroed until then.
  (void)output;
  return frame;
}

}  // namespace ps5emu::input
