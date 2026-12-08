# State of PS5 emulation (December 2026)

Researched from public sources, December 2026. This is the honest
picture the rest of the project is built on. Nothing here is invented;
claims carry their source.

## Short answer

**No PS5 emulator runs commercial PS5 games in a playable state.**
As of late 2026, the field is at the "boots menus and simple 2D games"
stage. Anyone claiming otherwise — a download that "plays 94 PS5 games"
— is a scam. (See "Scams" below.)

## The projects that exist

### KytyPS5

- C++, GPL-2.0, lead developer Nmzik. A fork of the PS4 emulator Kyty
  (which itself is unrelated to shadPS4).
- ~10,700 GitHub stars (Nov 2026). Official site: kytyps5.github.io.
- What it can do: GTA V runs 40–60 FPS before crashing; GTA 6 stops at
  the logo screen; Marvel's Wolverine runs at single-digit FPS; Gran
  Turismo 7 runs ~22 FPS at 4K on an RTX 5090 with a game-specific fork.
  Sources: KytyPS5 GitHub, creator interviews and gameplay videos,
  Nov–Dec 2026.
- Verdict: the furthest along, still far from playable for most games.

### SharpEmu

- C#, GPL-2.0, ~51,400 GitHub stars — the most-starred PS5 emulator.
  Official site: sharpemu.app. Version 0.0.6 (18 Oct 2026).
- Compatibility tracker (7 Nov 2026): 102 of 9,389 tracked PS5 titles
  tested; 72 reaching gameplay; 46 rated "playable". The developer
  cautions that "playable" games were not tested start to finish.
- Verdict: the broadest testing effort, mostly 2D/indie titles so far.

### RPCSX

- From the RPCS3 team. Early development; boots some 2D/indie menus.
  No public compatibility list yet.

### AnyPS5

- Not an emulator: a relinker that converts PS5 executables into native
  programs. Version 0.1.4 (30 Oct 2026). Interesting research, different
  goal from this project.

### What they have in common

- All three serious projects are **HLE-based** (reimplement the OS and
  system libraries; run guest x86-64 code natively or through a JIT).
- None of them has a working Tempest audio path, a full DualSense path,
  or a complete Orbis kernel — those are the long poles.
- Realistic timeline from the community and from the PS4 precedent:
  2026 — splash screens, menus, simple 2D games booting;
  2027–2028 — first indie/2D games playable;
  2029–2030+ — earliest window for AAA games.
  (shadPS4 took 3+ years to reach partial 3D compatibility on the
  *easier* PS4.)

## The PS4 precedent (shadPS4)

- shadPS4 is PS4-only, not PS5. Version 0.21.0 (30 Oct 2026), ~34,000
  stars, 419 playable reports (7 Nov 2026).
- Compatibility (15 Nov 2026): 1,015 tested Windows titles, 167
  (16.45%) playable, 299 (29.46%) in-game.
- Architecture lessons this project copies: CPU not emulated (guest
  x86-64 runs natively, needs x86-64-v3); system libraries reimplemented
  (HLE) or loaded from firmware modules (LLE); GPU fully emulated via
  PM4 packets → Vulkan, shader recompiler GCN → SPIR-V (yuzu Hades
  blueprint); SDL3/ImGui/OpenAL; Vulkan 1.3 + VK_KHR_swapchain +
  VK_KHR_push_descriptor; minimum 4c/6t CPU, 2 GB VRAM, 8 GB RAM.
- The hard problem for PS4/PS5 is the **OS/API layer** (Orbis kernel
  modules, libSceGnmDriver, system libraries), not x86-64 opcode
  translation.

## Scams — do not download these

- `shadps5.com` is **not** the real shadPS4 (real site: shadps4.net).
  Its claims (94 playable PS5 games including Death Stranding 2) are
  unverified.
- **PCSX4, PCSX5, PS5Emux are scams.**
- Fake GitHub repos impersonating KytyPS5/AnyPS5 distributed password
  stealers in October 2026 (NordVPN finding).
- Official sites: shadPS4 = shadps4.net, SharpEmu = sharpemu.app,
  KytyPS5 = kytyps5.github.io, AnyPS5 = boykopovar.github.io/AnyPS5.

## Sources

- KytyPS5 GitHub and gameplay reports (Nov–Dec 2026)
- SharpEmu GitHub, sharpemu.app, compatibility tracker (7 Nov 2026)
- shadPS4 GitHub, shadps4.net, compatibility tracker (15 Nov 2026)
- digitaloft (Aug 2026): "no PS5 emulator can run commercial games in
  a playable state"
- psdevwiki (SELF/SPRX, PKG formats)
- Sony PlayStation 5 technical reveal (March 2020); Wikipedia AMD
  custom APU table
- NordVPN research on fake emulator repos (Oct 2026)
