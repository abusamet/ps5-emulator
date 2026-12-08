# System: Orbis OS syscall HLE, SPRX modules, save data, trophies, profiles

## Orbis OS

Orbis OS is a FreeBSD derivative. The kernel is not run — it is
**reimplemented** (HLE): each syscall and each system-library function
the game calls is implemented by the emulator. This is the same approach
shadPS4 and RPCS3 take, and it is the long pole of the whole project:
the OS/API layer is the hard problem, not x86-64 translation.

## Syscalls (`src/kernel/syscall.{h,cpp}`)

- The table starts from the public FreeBSD base numbers: exit 1, read 3,
  write 4, open 5, close 6, getpid 20, ioctl 54, mmap 477.
- Orbis adds its own syscalls in higher ranges (sceKernel* services),
  which are largely undocumented publicly — a research task.
- `dispatch()` currently returns "not implemented" for everything. The
  table and plumbing are real; implementations land one syscall at a
  time. Start with write/exit (homebrew needs them first), then
  mmap/open/read.

## NIDs (`src/kernel/nid.{h,cpp}`)

- Import/export symbols are identified by NIDs: 11-character encodings
  of a hash of the symbol name, qualified by library/module.
- The registry resolves NIDs from loaded modules' import tables. No
  real NIDs are hardcoded by design.

## SPRX module loading (`src/kernel/modules.{h,cpp}`)

What works: load an ELF (or raw ELF bytes), map its PT_LOAD segments
into guest Memory with the right permissions (map writable, copy,
`protect()` to the real permissions), record entry point and base
address.

What does NOT work yet:

- **PT_SCE_DYNLIBDATA parsing** — the segment that lists needed
  libraries and import/export NIDs. Layout is a research task.
- **Relocations (PT_SCE_RELA)** — needed before any real module runs.
- **TLS setup (PT_TLS)** — the fs-based thread-local block.
- **Export registration** into the NID registry.

## Save data (`src/kernel/savedata.{h,cpp}`)

- File-based save slots under the user directory, with checksums.
- Works today as a standalone manager; wiring it to the game's
  save syscalls is part of the syscall HLE work.

## Trophies (`src/kernel/trophy.{h,cpp}`)

- Trophy sets with the real Platinum rule: Platinum auto-unlocks when
  all non-Platinum trophies are unlocked.
- Works today as a standalone manager; the NP trophy syscalls are
  future HLE work.

## User profiles (`src/kernel/profile.{h,cpp}`)

- File-based user profiles (name, avatar, settings) under the user
  directory. The NP/profile syscalls that games call are future HLE work.
