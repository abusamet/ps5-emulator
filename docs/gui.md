# Graphical interface (ps5emu-gui)

## The choice: Dear ImGui + SDL2 + OpenGL 3.3

The GUI is [Dear ImGui](https://github.com/ocornut/imgui) 1.91.9b
(MIT, vendored under `third_party/imgui/` with its LICENSE.txt) on
SDL2 with an OpenGL 3.3 core renderer — the standard stack for
emulator debug UIs. It was chosen because it is the stack that
actually builds here:

- SDL2 is the dependency this environment already has
  (`libsdl2-dev`, `libgl1-mesa-dev`).
- ImGui is a handful of files, no build system of its own, and the
  same CMake builds it.
- Qt would have been the shadPS4-style choice (shadPS4's launcher is
  Qt), but no Qt dev packages exist in this environment, and Qt is a
  far heavier dependency for a research project.
- If OpenGL context creation fails (headless or driver-less machine),
  the GUI falls back to the SDL_Renderer backend automatically.

## What it is

`ps5emu-gui` is a second binary next to the CLI (`ps5emu`). It shares
the whole core library: the same loader, memory, CPU, and save-state
code — the GUI is a shell, not a second emulator.

```
./build/ps5emu-gui --game ~/games
./build/ps5emu-gui --elf /tmp/test.elf
```

## Panels

| View | What it does |
| --- | --- |
| Library | Game list from `src/frontend/gamelist.cpp`: title id, title, version, size, compatibility status, favourite. Search filter, double-click or Launch button. |
| Emulation | Viewport placeholder (no video output yet — the GPU renderer does not exist), OSD (FPS, steps/s, total steps, outcome), pause menu, 4 save-state slots with save/load, register dump. |
| Settings | Tabs: Graphics (resolution scale 1–4, upscaler incl. FSR1/DLSS with honest "not implemented" notes, vsync, FPS unlock, async shaders), Audio (volume, backend), Paths (game/user dir), Per-game overrides for the selected title. Persists to `<user_dir>/gui.ini`. |
| Controls | DualSense button mapping: click Bind, press a key, it saves immediately. Shows the connected SDL game controller and its live button state. Guest input wiring is still a stub (see docs/input.md). |
| Compatibility | The TSV database with per-status summary, plus the GTA VI blocker list (see docs/gta-vi-compatibility.md) and the fake-download warning. |
| Log | Live log viewer fed by the log sink hook (`set_log_sink` in src/common/log.h): level filter, clear, auto-scroll. |

## How the emulator runs inside the GUI

The GUI thread runs the interpreter in slices: one `run_slice(20000)`
call per frame (see `src/gui/session.h`). There is no worker thread
and no locking — the interface stays responsive because no single
frame can block on the guest for long. Pause stops the slices; Stop
unloads the session.

Save states go through `perf::SaveStateManager`: CPU registers + RAM
are real; GPU/audio/kernel sections are recorded as "not captured",
so loading a state for a game that used them fails loudly instead of
silently resuming a broken machine.

## Headless testing

The GUI is split so the logic is testable without a window:

- `src/gui/state.{h,cpp}` — the whole state machine (views, session
  lifecycle, OSD, log ring, save slots, binding capture). No SDL or
  ImGui dependency; covered by `tests/test_gui_state.cpp`.
- `src/gui/settings.{h,cpp}` — settings model + INI persistence;
  covered by `tests/test_gui_settings.cpp`.
- `src/gui/session.{h,cpp}` — the slice runner; exercised by the
  smoke test.

The smoke test runs the real binary under Xvfb (software GL via
llvmpipe — no GPU needed):

```bash
xvfb-run -a ./build/ps5emu-gui --smoke-test --frames 90 \
  --game build/test-data/gui-game --user-dir build/test-data/gui-user
# SMOKE OK: frames=90 games=1 session=2 total_steps=3 renderer=opengl
```

It proves the interface starts, lists the one-game test library,
launches the synthetic ELF end to end, steps the interpreter, and
renders frames. It is a CTest entry (`gui_smoke_test`) and runs with
the rest of the suite.

## What the GUI cannot do yet

- No video output: the viewport is a dark placeholder with a status
  line until the Vulkan renderer lands (docs/gpu-translation.md).
- No game icons (ICON0.PNG) in the library yet.
- No debugger window (the CLI REPL is still the debugger).
- No gamepad-to-guest input: the Controls view binds keyboard keys
  and displays a connected controller, but the guest does not read
  them yet.
- No trophy viewer, no Discord Rich Presence, no Big Picture Mode —
  all later, all optional.
