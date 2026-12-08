# Frontend / UI

## What exists today

The frontend is a CLI (`src/main.cpp`) plus library modules. A graphical
UI (Qt/ImGui, like shadPS4's QtLauncher) is planned; the CLI is the
frontend until the emulation core earns one.

### Game list (`src/frontend/gamelist.{h,cpp}`)

- Scans a directory: each subdirectory containing `eboot.bin` or
  `param.sfo` becomes a game entry (title id, title, version, size,
  play time, favourite).
- Title metadata comes from param.sfo (`TITLE_ID`, `TITLE`) when present.
- Saved/loaded as a TSV file so the library survives restarts.
- `ps5emu --game <dir> --list-games` prints it.

### Settings (`src/common/config.{h,cpp}`)

- Global INI file (`ps5emu.ini`) + CLI flags: log level/file, max steps,
  resolution scale, FPS unlock, async shaders, user dir.
- Unknown INI keys are ignored so old configs keep working.

### Per-game config (`src/frontend/pergame.{h,cpp}`)

- Overrides by title id, stored as `<user_dir>/per-game/<title_id>.ini`:
  `resolution_scale`, `fps_unlock`, `patches_enabled`, `log_level`.
- Same idea as shadPS4's per-game settings in its Qt launcher.

### Debugger (`src/debugger/debugger.{h,cpp}`)

- Breakpoints on guest RIP, single step, run-to-breakpoint, register
  dump, hex memory dump.
- Interactive REPL (`--debug`): `step`, `continue`, `break <addr>`,
  `regs`, `mem <addr> <size>`, `quit`.
- Works because the interpreter executes one instruction at a time.
  The JIT/native path will need its own hooks (breakpoints become
  page-guard traps or recompiled check-points) — see docs/cpu-jit.md.

### Logging (`src/common/log.{h,cpp}`)

- Leveled (trace/debug/info/warn/error), subsystem-tagged lines to
  stderr, optionally to a file. Every subsystem logs through it; keep
  it dependency-free.

## Planned GUI

When the core can boot a homebrew demo, the GUI work starts:

- Game list with icons (from ICON0.PNG in the PKG), search, favourites
  — the shadPS4 QtLauncher columns are the reference (icon, name,
  serial, region, firmware, size, version, play time, path, favourite).
- Settings tabs (General, Graphics, Input, Paths, Log, Debug).
- Debugger window (disassembly, memory view, breakpoints).
- Trophy viewer, Discord Rich Presence, Big Picture Mode — all later,
  all optional.
