# Compatibility: database and patches

## Why this exists

No emulator runs every game the same way. Each title needs a rating
(how far it gets) and sometimes a small fix for something the general
emulation cannot handle yet. shadPS4 and RPCS3 both have compatibility
trackers and patch systems; this project has both from the start so the
evidence accumulates in the repo instead of in people's heads.

## Compatibility database (`src/compat/compatdb.{h,cpp}`)

Ratings, using the same scheme as shadPS4's tracker:

| Status | Meaning |
| --- | --- |
| `nothing` | Does not boot |
| `loads` | Boots to a menu or black screen |
| `intro` | Reaches intro video / title screen |
| `ingame` | Reaches gameplay, major issues |
| `playable` | Playable start to finish (or near enough) |

Format: a plain TSV file, one row per title, versioned in git so ratings
are reviewed in pull requests:

```
CUSA12345<TAB>Game Title<TAB>playable<TAB>1.00<TAB>runs at 60fps after patch #3
```

The database reports a per-status summary. A rating of `playable`
requires evidence (a playthrough note, not optimism) — see
docs/state-of-ps5-emulation.md for why that rule matters.

## Patches / hacks (`src/compat/patches.{h,cpp}`)

A patch is a small, reviewable, per-game fix in a text file:

```
# CUSA12345 Game Title
[patch]
title=Unlock 60 FPS
author=ps5emu
type=byte
address=0x00401234
original=0x74
patched=0xEB
```

Semantics:

- `address` is a guest virtual address.
- When applied, the bytes at that address are replaced by `patched` —
  **but only if they currently equal `original`**. That safety check
  means a patch never silently writes into the wrong build of a game.
- Types: `byte`, `word`, `dword`, `qword`, `bytes` (hex list).
- Patches are per-game and opt-in (per-game config: `patches_enabled`).

Typical uses: FPS unlock (a 30 FPS cap is usually a game-side wait or a
vsync-locked frame counter — patch the wait), bypassing a check the
emulator cannot satisfy yet, forcing a setting. The same mechanism
shadPS4's patches/cheats system and RPCS3's patch.yml provide.

## Grand Theft Auto VI

GTA VI (`PPSA38500`) has its own profile in `src/compat/gta_vi.{h,cpp}`
and a full write-up in [docs/gta-vi-compatibility.md](gta-vi-compatibility.md).
Short version: status `nothing` in ps5emu, best public status "Logo"
(KytyPS5, Nov 2026), and no PS5 emulator in the world can play it.
The profile lists 7 blockers with evidence sources, and the GUI's
Compatibility view renders them. The bundled database
(`data/compat.tsv`) carries the GTA VI row.
