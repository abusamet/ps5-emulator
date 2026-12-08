// DualSense input.
//
// The PS5 controller is the game's main input device: sticks, buttons,
// adaptive triggers, voice-coil haptics, touchpad, gyro/accel, light bar,
// player LEDs, microphone, speaker. On PC the feature set depends on the
// transport (Sony: haptics and the headset jack require wired USB-C;
// Windows Bluetooth pairs it as a generic HID gamepad and drops the
// extras).
//
// What is real here:
//   - InputState: the emulator's controller-neutral state (what the
//     guest's input syscalls will read).
//   - DualSenseReport::parse(): decodes a USB input report (report 0x02,
//     64 bytes; the 47-byte state struct) into InputState. Field layout
//     follows the public community documentation (Game Controller
//     Collective wiki DualSense report tables; SDL's hidapi PS5 driver
//     uses the same offsets). Marked to be verified against hardware.
//   - TriggerEffect: the adaptive-trigger effect model (off / continuous
//     / section / weapon / vibration / spring). The wire encoding of
//     effects lives in the output report; only Off is encoded today —
//     the rest are a stub with the design in docs/input.md.
// What is NOT here: HID transport (hidapi/SDL is a future system dep),
// output-report construction beyond the frame header.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace ps5emu::input {

// Controller-neutral button bits.
constexpr uint32_t kBtnSquare = 1u << 0;
constexpr uint32_t kBtnCross = 1u << 1;
constexpr uint32_t kBtnCircle = 1u << 2;
constexpr uint32_t kBtnTriangle = 1u << 3;
constexpr uint32_t kBtnL1 = 1u << 4;
constexpr uint32_t kBtnR1 = 1u << 5;
constexpr uint32_t kBtnL2 = 1u << 6;
constexpr uint32_t kBtnR2 = 1u << 7;
constexpr uint32_t kBtnShare = 1u << 8;
constexpr uint32_t kBtnOptions = 1u << 9;
constexpr uint32_t kBtnL3 = 1u << 10;
constexpr uint32_t kBtnR3 = 1u << 11;
constexpr uint32_t kBtnPs = 1u << 12;
constexpr uint32_t kBtnTouchpad = 1u << 13;
constexpr uint32_t kBtnMute = 1u << 14;

struct TouchPoint {
  bool active = false;
  uint16_t x = 0;  // 0-1920
  uint16_t y = 0;  // 0-1080
};

struct InputState {
  int16_t lx = 0, ly = 0;  // sticks, -32768..32767 (from 0-255 raw)
  int16_t rx = 0, ry = 0;
  uint8_t l2 = 0, r2 = 0;  // trigger pressure 0-255
  uint32_t buttons = 0;
  uint8_t dpad = 0;  // 0-7 directions, 8 = neutral
  int16_t gyro_x = 0, gyro_y = 0, gyro_z = 0;
  int16_t accel_x = 0, accel_y = 0, accel_z = 0;
  std::array<TouchPoint, 2> touch{};
  uint8_t battery = 0;     // 0-10 level, 0 = unknown
  bool charging = false;
};

enum class TriggerEffectMode {
  kOff,          // no resistance
  kContinuous,   // constant resistance (stub: wire bytes TBD)
  kSection,      // resistance over a section of travel (stub)
  kWeapon,       // weapon-style pull with snap (stub)
  kVibration,    // vibration while pressing (stub)
  kSpring,       // spring resistance (stub)
};

struct TriggerEffect {
  TriggerEffectMode mode = TriggerEffectMode::kOff;
  uint8_t start = 0;      // start position 0-255
  uint8_t force = 0;      // resistance force 0-255
  uint8_t frequency = 0;  // for vibration mode
};

// DualSense USB input report (report id 0x02, 64 bytes). Parses the
// 47-byte state struct inside it. Returns false on a bad report id or
// a short buffer.
class DualSenseReport {
 public:
  static constexpr uint8_t kUsbInputReportId = 0x02;
  static constexpr size_t kUsbReportSize = 64;

  static bool parse(const uint8_t* data, size_t size, InputState& out,
                    std::string& error);

  // Build a 48-byte USB output report frame (report id 0x02). Today this
  // sets the report id and the valid-flags byte; rumble/light-bar/
  // trigger-effect payload layout follows the PS5 Developer wiki output
  // report table and is filled in by set_output() as those fields are
  // verified. The requested effects are always stored in `output` so the
  // state machine is testable even before the wire bytes are final.
  struct Output {
    uint8_t rumble_small = 0;  // left (small) motor 0-255
    uint8_t rumble_large = 0;  // right (large) motor 0-255
    uint8_t light_r = 0, light_g = 0, light_b = 0;
    TriggerEffect l2_effect;
    TriggerEffect r2_effect;
  };
  static std::array<uint8_t, 48> build_output_report(const Output& output);
};

}  // namespace ps5emu::input
