# File formats

Publicly documented formats this project understands. Sources:
psdevwiki (SELF/SPRX, PKG), public 010 Editor PKG template
(SocraticBliss), ShadPKG HOWWORKS, shadPS4's `elf.h`.

## ELF64 (PS5 executables)

Standard ELF64 with Sony extensions:

- `e_type`: `ET_SCE_EXEC` 0xFE00, `ET_SCE_RELEXEC` 0xFE04,
  `ET_SCE_STUBLIB` 0xFE0C, `ET_SCE_DYNEXEC` 0xFE10 (eboot, with ASLR),
  `ET_SCE_DYNAMIC` 0xFE18 (SPRX shared library).
- `EI_OSABI` = FreeBSD 0x09. `e_machine` = x86-64 (62).
- Program header types: `PT_SCE_RELA` 0x60000000,
  `PT_SCE_DYNLIBDATA` 0x61000000, `PT_SCE_PROCPARAM` 0x61000001,
  `PT_SCE_MODULE_PARAM` 0x61000002, `PT_SCE_RELRO` 0x61000010,
  `PT_SCE_COMMENT` 0x6FFFFF00, `PT_SCE_LIBVERSION` 0x6FFFFF01.
- Orbis page size: 16 KiB (0x4000). TLS via the `fs` register.
- The parser is strict about bounds: every offset is validated against
  the file size before it is read.

## SELF (Signed Executable and Linkable Format)

The container PS5 executables ship in:

- Magic: PS4 `0x1D3D154F`, PS5 `0xEEF51454`.
- Header (0x20 bytes): magic u32, version/mode/endian/attrs u8,
  key_type u32, header_size u16, meta_size u16, file_size u64,
  num_entries u16, flags u16.
- Entries (0x20 bytes each): flags, offset, enc_size, dec_size (u64s).
- Segment flags: ordered 0x1, encrypted 0x2, signed 0x4, deflated 0x8,
  block 0x800.
- **This parser reads headers only.** It never decrypts or decompresses
  anything: the project has no keys and no crypto.

## SPRX (shared libraries)

Each SPRX is a SELF-wrapped ELF with `ET_SCE_DYNAMIC`. The loader maps
its `PT_LOAD` segments, assigns a base address, and resolves imports
against the NID registry. `PT_SCE_DYNLIBDATA` parsing, relocations
(`PT_SCE_RELA`) and TLS setup are research tasks — see docs/system.md.

## NIDs

Import/export symbols are identified by NIDs: 11-character encodings of
a hash of the symbol name, qualified by library/module, e.g.
`b4fpgH5ZXxQ#Graphics5Driver#Graphics5Driver`. The registry resolves
NIDs from loaded modules' import tables; no real NIDs are hardcoded.

## PKG (game packages)

- Magic `0x7F434E54` ("\x7F""CNT"), **big-endian header** (unlike the
  rest of the console, which is little-endian).
- Header fields: magic u32 @0x00, revision u16 @0x04, type u16 @0x06,
  file_count u32 @0x0C, table_ents u32 @0x10, sys_ents u16 @0x14,
  table_offset u32 @0x18, ent_data_size u32 @0x1C, body_offset u32 @0x24
  (usually 0x200), body_size u32 @0x2C, content_id 36 bytes @0x40.
- Entry IDs: DIGESTS 0x1, ENTRY_KEYS 0x10, IMAGE_KEY 0x20, METAS 0x100,
  ENTRY_NAMES 0x200, LICENSE_DAT 0x400, SFO 0x1000, ICON0_PNG 0x1200.
- Entries are 32-byte records; the file data lives in a PFS
  (PlayStation File System) image inside the body.
- **The entry payload layout (offset/size/name resolution) is not fully
  verified** — the parser exposes raw 32-byte records and documents this
  as a research task. PKG contents are encrypted/signed in practice;
  the parser reads headers/metadata only, never decrypts.

## param.sfo

Title metadata: magic `"\0PSF"` (0x00505346), header with key/data table
offsets and entry count, entries with key offset, data format, lengths
and data offset. `TITLE_ID` and `TITLE` are the keys the game list reads.
