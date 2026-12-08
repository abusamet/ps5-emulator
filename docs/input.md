# Input: DualSense

## Hardware recap

The DualSense (PS5 controller) has: two sticks, face buttons, D-pad,
L1/R1, L2/R2 (adaptive triggers with variable resistance), haptic
feedback (voice-coil actuators, not rumble motors), a touchpad
(1920x1080), six-axis motion (gyro + accel), a light bar, player LEDs,
a microphone, a speaker, and a 3.5mm headset jack.

Transport matters (per Sony and community docs):

- **Wired USB-C**: full feature set — haptics, adaptive triggers,
  headset jack, audio.
- **Bluetooth**: pairs as a generic HID gamepad; haptics and the headset
  jack do **not** work over Bluetooth on PC; adaptive triggers are
  game-dependent.
- USB input report 0x02 (64 bytes); Bluetooth report 0x31 (78 bytes)
  with the same 47-byte state struct + CRC32. Audio over USB is USB
  Audio Class 4-channel 48 kHz 16-bit (L/R speaker, LS/RS haptics);
  over Bluetooth it is HID report 0x39 (547 bytes).

## What exists today

`src/input/dualsense.{h,cpp}`:

- **InputState**: the controller-neutral state the guest's input
  syscalls will read (sticks, buttons, triggers, gyro/accel, touch,
  battery).
- **DualSenseReport::parse()**: decodes a USB input report (report
  0x02, 64 bytes) into InputState. Field layout follows the public
  community documentation (Game Controller Collective wiki DualSense
  report tables; SDL's hidapi PS5 driver uses the same offsets):
  sticks [1..4], triggers [5..6], buttons [8..10], gyro [16..21],
  accel [22..27], touch points [33..40], battery [53].
  Marked to be verified against hardware.
- **TriggerEffect**: the adaptive-trigger effect model — Off,
  Continuous, Section, Weapon, Vibration, Spring. Only Off is encoded
  today; the other modes are a stub.
- **build_output_report()**: builds a 48-byte USB output frame (report
  id + valid-flags). Rumble/light-bar/trigger payload byte offsets are
  being verified against the PS5 Developer wiki output report table and
  are intentionally zeroed until then.

## What is missing

1. **HID transport.** Reading real controllers needs hidapi or SDL
   (SDL3's PS5 driver is the reference). That is a future system
   dependency, not vendored code.
2. **Output-report wire bytes.** The trigger-effect encodings (the
   10-byte effect blocks per trigger) are not verified — the encoder
   implements Off only, and the design notes the gap rather than
   guessing bytes.
3. **Bluetooth path.** Report 0x31 parsing + CRC32, and the reduced
   feature set over Bluetooth.
4. **The input syscall surface.** Games read the controller through
   libScePad (NID-based). Those functions need HLE implementations that
   read `InputState`.
5. **Touchpad as a mouse/trackpad, light-bar colour, player LEDs,
   microphone/speaker audio** — all later.
6. **Multiple controllers / hot-plug** — the state machine assumes one
   controller today.
