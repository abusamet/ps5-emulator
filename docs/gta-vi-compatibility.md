# Grand Theft Auto VI compatibility

## The honest status

**No PS5 emulator in the world can play Grand Theft Auto VI.**
GTA VI (title id `PPSA38500`, Rockstar Games) launched on PS5 and
Xbox Series X|S on 19 November 2026. There is no PC version. The
best any public PS5 emulator reports, as of December 2026, is the
game starting, showing its opening logo, and stopping there.

In this emulator the status is `nothing`: ps5emu cannot load or run
GTA VI at all, and this document exists so nobody mistakes the new
GUI for a playable game. The GUI's Compatibility view shows the
blockers below, and the profile lives in code at
`src/compat/gta_vi.{h,cpp}` (tested by `tests/test_gta_vi.cpp`).

## What the furthest emulators actually do

### KytyPS5 — "Logo" (report #2557, build of 25 Nov 2026)

KytyPS5 is the furthest PS5 emulator. Its public compatibility
tracker rates GTA VI "Logo": the game starts, shows the opening logo
and stops. Its log shows repeated `Unresolved import stub called`
lines — calls the emulator does not handle. A second report (issue
#2587, 27 Nov 2026, Windows 11, Core i7-12700KF + RTX 2080 Ti)
crashes in the loading screen after pressing X, with an unhandled
host exception in the runtime linker (`runtimeLinker.cpp:702`, a null
access). Another report reached the initial setup and terms screen,
then sound over a black screen, a hang and a crash.

About half of the ~300 titles in KytyPS5's community list reach
gameplay; GTA VI is not one of them.

### AnyPS5 — 3D world at 0.01–0.04 FPS (local builds only)

AnyPS5 is not an emulator: it relinks the game's executable and
reimplements the PS5 system libraries it calls, translating RDNA
shaders to SPIR-V for Vulkan. As of 3 Dec 2026 it has implemented
18,983 of 39,797 discovered system library functions (47.7%), and
the pace collapsed after the console launch (zero new functions on
1–2 Dec, 30 on 3 Dec, against 300–650 a day in early November).
Contributors running their own builds report the game booting, passing
the title screen and loading cards, and reaching the 3D world — at
0.01 to 0.04 frames per second (30–40 seconds per frame), using
30–55 GB of system RAM and 12+ GB of VRAM. Large compute pipelines
build one at a time, so users report 20–35 minutes of black screen
per run even with a warm shader cache. One run reached 29.97 FPS on
loading art only — a picture, not gameplay. No public, repeatable
test takes GTA VI through the campaign on PC.

### shadPS4 — not applicable

shadPS4 emulates the PS4, not the PS5. It cannot run GTA VI, which
exists only for PS5 and Xbox Series X|S.

## The blockers

| # | Blocker | Subsystem | What has to be built |
| --- | --- | --- | --- |
| 1 | Unresolved imports stop the game at the logo | Linker / kernel | NID import resolution for every library (PT_SCE_DYNLIBDATA, relocations, TLS) + HLE stubs for the called functions, starting with libSceVideoOut |
| 2 | GNM shaders are not translated | GPU | GNM → SPIR-V translator, async pipeline compilation, on-disk pipeline cache |
| 3 | Most system-library functions missing | Kernel | HLE implementations one syscall at a time, starting with what the game's log actually calls |
| 4 | The open world needs 30–55 GB RAM | Memory / storage | Real GPU memory, streaming from disk instead of pinning everything, working SSD model |
| 5 | Audio decoders missing | Audio | AJM/AT9 codec HLE (an AJM MP3 decoder appears in the KytyPS5 log) |
| 6 | No public decrypted PS5 dump exists | Availability | Nothing the emulator can do — testers must dump a game they own from their own console; PS5 firmware 14.23 is still uncracked |
| 7 | Seconds per frame even in the furthest build | Performance | A real Vulkan renderer, the JIT (not the interpreter), and the whole GPU pipeline |

Each blocker is also a record in `src/compat/gta_vi.cpp` with the
evidence source attached.

## Fake downloads — read this before searching

Every "GTA 6 PC download", "GTA 6 emulator", and "GTA6_Keygen.exe"
circulating is fake. Between 1–3 Dec 2026, NordVPN Threat
Intelligence and Bitdefender Labs flagged fake KytyPS5 and AnyPS5
repositories distributing a sandbox-evading infostealer: the malware
checks for a physical GPU and more than 2 GB of RAM so it only
triggers on real gaming PCs, adds Microsoft Defender exclusions, and
steals browser passwords, session tokens, and crypto wallets.
Turnkey scam kits sell for ~$200 on the dark web. Get emulators only
from their official GitHub release pages, and never run a
"GTA 6 installer" from anywhere.

## Sources

- KytyPS5 issue #2557 (compatibility report, 26 Nov 2026) and issue
  #2587 (loading-screen crash, 27 Nov 2026) —
  github.com/KytyPS5/KytyPS5/issues/2587
- pcgaming.io, "GTA 6 on a PS5 emulator? KytyPS5 status and fake
  downloads" (Nov 2026) —
  pcgaming.io/en-us/blog/gta-6-ps5-emulator-kytyps5-fake-pc-downloads
- gta6pc.buzz, "AnyPS5 Stalls at 47.7%" (3 Dec 2026) —
  gta6pc.buzz/blog/anyps5-gta-6-pc-progress-stalled-december/
- gta6.how, "GTA 6 Emulation Tracker" (Dec 2026) —
  gta6.how/emulation/
- pro-gamer.gg, "GTA 6 PC Emulator Status: KytyPS5, shadPS4 & Malware
  List" (4 Dec 2026) —
  pro-gamer.gg/gta-6-pc-emulator-ps5-kytyps5-shadps4-status-malware-blacklist/
- cpscount.com, "GTA 6 in KytyPS5: New Tests" (Nov 2026) —
  cpscount.com/news/gta-6-in-kytyps5-new-test-reports-reach-setup-while/
