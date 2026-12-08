# PS5 firmware architecture

A research summary of what is publicly known about the PlayStation 5
firmware — boot chain, Orbis OS, update packages, security model, and
module loading — written for emulator developers. Every claim below is
either sourced or explicitly marked as unverified. Nothing in this
document is Sony code, a firmware dump, or a key.

> **Scope note.** Sony has never published a PS5 firmware specification.
> Almost everything in this document comes from public security
> research, community wikis, and open-source tooling. Where sources
> disagree or a claim rests on a single blog post, this document says
> so. Do not treat anything here as a Sony-confirmed fact.

## 1. Names and lineage

- The PS5 system software is a FreeBSD-derived operating system.
  Public writing usually calls the PS4's OS **Orbis OS** and the PS5's
  OS **Prospero OS**, but Sony does not officially brand either name,
  and no complete PS5 kernel source tree has ever been published.
- The FreeBSD lineage is real but limited: the kernel keeps FreeBSD
  concepts (processes, `kqueue`, a POSIX-like syscall surface), while
  Sony replaced the security model, the driver stack, the graphics
  stack, and the application environment. A FreeBSD version label
  alone does not make the kernel portable — public sources disagree
  on the exact branch, and the often-repeated "FreeBSD 11.x" label
  should be treated as **unverified** for the PS5 specifically. The
  PS4-era migration from FreeBSD 9 to FreeBSD 11 is documented in
  researcher statements (TheFloW, via Motherboard, 2022), which is
  where the FreeBSD 11 association comes from.
- Research as recent as November 2026 shows the real PS5 13.60 kernel
  can be booted as an x86-64 FreeBSD kernel in QEMU (R0nov4,
  `ps5-kernel-qemu`), reaching full SYSINIT execution with a
  hand-built loader and in-memory patches — strong evidence that the
  kernel remains structurally a FreeBSD kernel under Sony's layers.

Sources: [ps5-kernel-qemu](https://github.com/R0nov4/ps5-kernel-qemu),
[laptopjudge.com — PS5 OS specs](https://laptopjudge.com/ps5-operating-system-specs/),
[laptopjudge.com — emulation limitations](https://laptopjudge.com/ps5-os-emulation-limitations/).

## 2. Boot chain and secure boot

Public descriptions agree on the shape of the chain, though the
internals of each stage are not public:

1. **ROM bootloader** — immutable code burned into silicon. This is
   the root of trust; it cannot be updated.
2. **Secure loader (`secldr`)** — a signed stage that sets up the
   security environment. Decrypted firmware listings published by
   researchers in 2021 reference this component by name.
3. **Kernel bootloader / BIOS** — loads the (non-secure) kernel.
4. **Orbis kernel** — the FreeBSD-derived kernel.
5. **Signed executables** — every binary that runs (system modules
   and games alike) must be cryptographically signed by Sony.

Each stage verifies the signature of the next before handing off
control; if any check fails, boot halts. This is why the security
research community treats the boot chain as the hardest part of the
platform: without Sony's private signing keys, no modified stage can
be made to boot.

### SAMU — Secure Asset Management Unit

SAMU is the PS5's security coprocessor / secure enclave, descended
from the PS4's design. Public knowledge is thin and mostly
inferential:

- SAMU holds and manages cryptographic keys and performs secure
  operations (decryption, signing checks) that the main CPU never
  sees in the clear.
- The PS5 developer wiki records a **potential** SAMU keyring issue
  (a missing HMAC length check in the secure kernel, firmware
  ≤ 4.03) as *untested* — it is a lead, not a confirmed
  vulnerability.
- What is known for certain is that SAMU is the reason the symmetric
  root keys matter: Fail0verflow's November 2021 announcement ("We
  got all (symmetric) ps5 root keys. They can all be obtained from
  software") showed the keys could be extracted from software,
  which allowed researchers to decrypt most system-software files
  (PUP contents, secure loader, kernel, system modules) on a PC.
- **Keys, high level only.** Two key classes matter and they are
  different things:
  - *Symmetric (encryption/decryption) root keys* — obtained by
    Fail0verflow in 2021. These let researchers *read* the
    firmware. No key values are reproduced in this repository,
    ever.
  - *Asymmetric (signing) keys* — the private keys Sony uses to
    sign code. These have **not** been obtained, and almost
    certainly never will be from the console itself. Without them,
    decrypted firmware cannot be re-signed into anything the
    console will boot.

Sources: [psdevwiki — Vulnerabilities](https://www.psdevwiki.com/ps5/index.php?title=Vulnerabilities&direction=next&oldid=1284),
[Ars Technica, Nov 2021](https://arstechnica.com/?p=1811284).

## 3. Orbis OS: kernel and process model

- **Two worlds, one hypervisor.** Public descriptions (and the
  hypervisor's own codename, **Hylonome**, surfaced in scene
  reporting) describe the PS5 as running a full system OS and a
  stripped-down game kernel side by side, with a thin hypervisor
  mediating hardware access and isolating the two worlds at the
  page-table level. The game kernel keeps only a small shim to the
  system OS for background tasks. Treat the exact split as
  *reported, not Sony-confirmed*: no official diagram exists.
- **Kernel.** FreeBSD-derived, x86-64, running on the AMD Zen 2
  CPU. The syscall interface is FreeBSD-like at the base (POSIX
  calls, `kqueue`) with a large Sony-specific layer on top
  (`sceKernel*`, `gnmDriver`, and hundreds of private services).
  The complete PS5 syscall table is **not** publicly mapped; any
  emulator must build it up from research, one call at a time.
- **Processes and modules.** A game is a process; its code is a
  main executable plus dynamically loaded shared modules (see
  §6). The kernel enforces ASLR and W^X (memory is writable *or*
  executable, never both), hardware-enforced through the memory
  controller according to public write-ups.
- **Memory.** 16 GiB unified GDDR6 shared by CPU and GPU. The
  figure "13 GiB for games" is widely repeated in public writing
  but is **not officially confirmed**; the OS reserve is not
  publicly documented. The emulator models the full 16 GiB pool
  and lets per-game configuration decide the split later.

Sources: [bipinbaral.com — Orbis OS](https://www.bipinbaral.com.np/secret-os-inside-playstation-orbis-os-freebsd)
(secondary blog — use with care),
[psxhax — PS5 4.03 kernel exploit](https://www.psxhax.com/threads/ps5-4-03-kernel-exploit-webkit-rop-implementation-via-specterdev.14405/page-4)
(hypervisor codename Hylonome).

## 4. Firmware components and update packages (PUP)

### Version format

System software versions are displayed in two forms
(psdevwiki, *System Software*):

- **Long:** `YY.SS-MM.mm.nn.nn-UU.UU.UU.U.b` — build year, semester
  (01 = first half, 02 = second half), major, minor, extended minor,
  an unknown component, and a flag (usually 1 on retail consoles).
- **Short:** `YY.SS-MM.mm.nn` — as shown on Sony's support page.
  Example: `26.08-14.40.00` is the version released in late 2026
  (firmware 14.40).

As of December 2026 the latest public firmware is **14.40**
(26.08-14.40.00). Earlier 2026 lines include 13.60, 13.40, 13.20,
14.20, and 14.22/14.23.

### PUP — PlayStation Update Package

A PUP (`PS5UPDATE.PUP`) is Sony's firmware delivery container.
Two kinds exist:

- **Update PUP** (~1.27 GB for 14.40) — only the components that
  changed; installs over the current firmware, keeps user data.
- **Recovery PUP** (~1.42 GB for 14.40) — the complete firmware;
  full reinstall, erases all data. Selected from Safe Mode.

The container format (reverse-engineered from real PUPs, e.g. the
5.50 analysis) is the **SLB2** container:

| Offset | Size | Field |
| --- | --- | --- |
| 0x00 | 4 | Magic: `53 4C 42 32` ("SLB2") |
| 0x04 | 4 | Format version |
| 0x08 | 4 | Mode (undocumented) |
| 0x0C | 4 | Entry count |
| 0x10 | 8 | Header size |
| 0x18 | 8 | Data size (total file size) |
| 0x20 | 16 | Padding |
| 0x30 | 0x30 × count | Entry table |

Each 48-byte entry record holds: a 64-bit entry ID (component
type), compressed size, uncompressed size, data offset, and flags
(bit 0 = compressed, bit 1 = signed, bit 2 = encrypted). The 5.50
update PUP contained **95 entries across 14 component types**,
including multiple copies of the same component (primary + backup,
and per-hardware-revision builds — e.g. 11 identical copies of the
GPU microcode entry, 5 copies of `eap_kernel` at different sizes).

Components inside a PUP include the kernel, secure loader pieces,
GPU microcode, system modules, and recovery data. Entry IDs are
type identifiers, not filenames; the full ID table is documented
on psdevwiki and in the 5.50 analysis.

Sources: [psdevwiki — System Software](https://www.psdevwiki.com/ps5/index.php?title=System_Software&oldid=2562),
[sickgaming — PUP format](https://sickgaming.net/thread-113455.html),
[PlayStation support — system software](https://www.playstation.com/en-sg/support/hardware/ps5/system-software/),
[vr.one — firmware 14.40](https://vr.one/blog/sony-ps5-firmware-update-14-40).

## 5. Security model

The PS5's security is layered. Each layer is a separate problem
for an emulator — and, deliberately, this emulator implements none
of them as security: it loads only files the user is entitled to
use, and never decrypts, verifies, or bypasses anything.

- **Secure boot** — §2. Signature chain from ROM to game.
- **Hypervisor isolation** — the game world cannot touch system-OS
  memory; the hypervisor enforces it at the page-table level.
- **Code signing** — every executable and module is signed; the
  loader verifies before mapping.
- **Encryption** — firmware components, game files, and internal
  storage are encrypted. The internal SSD uses a proprietary
  encrypted filesystem: a drive pulled from a PS5 and attached to
  a PC is unreadable and prompts to format.
- **Sandboxing** — games run in a restricted process sandbox with
  a limited syscall surface; system services are reached through
  brokered modules, not direct kernel access.
- **ASLR + W^X** — see §3.

### What public jailbreak research has shown

A short, sourced timeline (2021–2026). This is history, not a
how-to; no exploit code or technique detail is reproduced here.

| When | What (public record) |
| --- | --- |
| Nov 2021 | Fail0verflow obtains all **symmetric** PS5 root keys from software. Signing keys not obtained. |
| Jan–Sep 2022 | TheFloW (Andy Nguyen) reports an IPv6 kernel use-after-free to Sony (Jan 2022, $10,000 bounty); disclosure goes public Sep 2022. |
| Oct 2022 | SpecterDev publishes a WebKit ROP implementation of the IPv6 UAF for firmware 4.03: arbitrary kernel read/write, **no code execution**, ~30% success rate, enables Debug Settings and root privileges. |
| 2022–2026 | Fragmented progress: BD-JB (Blu-ray Java) chain, patched at 8.00; WebKit footholds (PsFree, UMTX2) reaching 5.50; low-firmware kernel exploits only. |
| 16 Sep 2026 | Sony ships firmware **14.00**, closing the vulnerability behind Relapse. 14.10 follows on 1 Oct 2026. |
| 29 Sep 2026 | **Relapse** published: kernel read/write on firmware 7.00–13.60, including PS5 Pro. Not persistent across reboot; must be re-run each boot. |
| 13 Oct 2026 | **Byepervisor Reborn** published: hypervisor exploit via the S3 rest-mode resume path. On resume, the `startup_mp` hypercall brings up cores 1–15 under an insecure Nested Page Table configuration, allowing shellcode with read/write access into hypervisor address space (including VM Control Blocks). Disables XOM (execute-only memory) and enables kernel dumping/patching. Supported: 11.60 (hardware-validated), 13.60, 13.20; 13.00 untested; in principle exploitable from 6.xx. Ships no HEN/patches — a base exploit for developers only. The bug was originally found by theflow0. |
| Mid-Oct 2026 | Sony enforces a server-side check: consoles below firmware 14.10 are denied PlayStation Network access. |
| Dec 2026 | No public exploit for firmware 14.00+. Latest firmware 14.40. |

Two lessons from this timeline matter for emulator design:

1. **Kernel access ≠ code execution.** The 2022 exploit gave
   read/write but no execution; the hypervisor and VM protections
   had to fall separately (2026) before deeper access was
   possible. An emulator that models "the kernel" as one flat
   thing is modelling the wrong system.
2. **The hypervisor is the real boundary.** Byepervisor Reborn's
   S3-resume/NPT bug is the first public hypervisor break; before
   it, every exploit stopped at the hypervisor. Any future
   high-fidelity emulation of the security model would need to
   model the hypervisor, its nested page tables, and XOM — none
   of which is in scope for this project.

Sources: [gamepadclub — PS5 jailbreak in 2026](https://gamepadclub.com/2026/10/22/ps5-jailbreak-in-2026-what-works-now-what-it-costs/),
[Byepervisor-Reborn](https://github.com/gzimbric/Byepervisor-Reborn),
[psxhax — 4.03 exploit](https://www.psxhax.com/threads/ps5-4-03-kernel-exploit-webkit-rop-implementation-via-specterdev.14405/page-4),
[fossbytes — 4.03 jailbreak](https://fossbytes.com/ps5-has-been-jailbroken-pirated-games-a-possibility/),
[engadget — 4.03 jailbreak](https://www.engadget.com/ps5-jailbreak-pt-firmware-155201757.html).

## 6. Executable and module loading

### SELF / SPRX

- A PS5 executable is an **ELF64** file wrapped in a **SELF**
  (Signed ELF) container. The loader in this repository already
  parses both (see `docs/file-formats.md`).
- System libraries are **SPRX** files — Sony PRX, a shared-object
  format. At runtime the dynamic linker (`rtld`) resolves a
  process's imports from the real `.sprx` files loaded in that
  process.
- The main executable's program headers include Sony-specific
  types: `SCE_PROCPARAM` (0x61000001) and `SCE_MODULE_PARAM`
  (0x61000002), plus `PT_SCE_DYNLIBDATA` and `PT_SCE_RELA` for
  dynamic-linking data and relocations.

### NIDs — how symbols are named

Sony does not ship plain symbol names. Every exported/imported
symbol is identified by a **NID** (Name ID), a hash of the symbol
name:

- Symbols are named `<NID>#<LibraryID>#<ModuleID>`.
- The NID is computed as: SHA-1 of the symbol name plus a fixed
  16-byte suffix, taking the first 8 digest bytes as a
  little-endian u64, then base64-encoding it big-endian
  (algorithm as implemented in public tooling, e.g.
  `ps5_dynlib.py`; the suffix bytes are public knowledge in
  those tools).
- The community NID database (`aerolib.csv`, maintained at
  `zecoxao/sce_symbols`) maps NID hashes back to human-readable
  symbol names. New stubs for the PS5 payload SDK are generated
  from decrypted `.sprx` files plus this database.
- Dynamic tags include Sony-specific entries such as
  `DT_SCE_EXPORT_LIB` (0x61000047), `DT_SCE_IMPORT_LIB`
  (0x61000049), `DT_SCE_NEEDED_MODULE` (0x61000045), and
  `DT_SCE_MODULE_INFO` (0x61000043).
- Relocations used by the loader: `RELATIVE`, `ABS64`,
  `GLOB_DAT`, `JUMP_SLOT`.

### Verification and loading (high level)

On real hardware, loading is: verify the SELF signature →
decrypt (SAMU) → map PT_LOAD segments with W^X permissions →
parse the dynamic section → load needed SPRX modules → apply
relocations → resolve NID imports against module exports →
run initialisers → jump to the entry point. The emulator's
loader implements the *structure* of this flow (parse, map,
relocate, resolve by NID) without any of the cryptography:
it only accepts files that are already decrypted and that the
user is entitled to use.

Sources: [ps5-payload-dev/sdk — generating stubs](https://deepwiki.com/ps5-payload-dev/sdk/5.2-generating-new-stubs),
[ps5rs](https://github.com/claimore22/ps5rs),
[ps5_dynlib.py](https://theghostonline.dev/theghostonline/Ghost-VR/src/branch/main/pc/ps5xr/tools/ps5_dynlib.py).

## 7. Filesystem and storage

What the firmware sees, at the level public sources support:

- **Internal SSD** — 825 GB (launch) / 1 TB (Slim) NVMe SSD on a
  custom controller, 5.5 GB/s raw (Kraken-compressed data
  effectively faster). The internal filesystem is **proprietary
  and encrypted**: a drive removed from a PS5 cannot be read on
  a PC. Its internal partition layout is **not publicly
  documented** — do not trust partition tables reproduced from
  secondary sources.
- **M.2 expansion** — a user-installed NVMe SSD (with heatsink)
  is formatted by the PS5 itself and becomes part of console
  storage; it is locked to the console the same way.
- **USB extended storage** — a USB drive (250 GB–8 TB, SuperSpeed
  USB 5 Gbps or faster) can be formatted by the PS5 as
  console-managed game storage. PS5 games stored there must be
  moved back to internal/M.2 storage before they can be played.
- **exFAT external media** — USB drives formatted exFAT are used
  for screenshots, video clips, save transfers, and homebrew
  file workspaces. exFAT and PS5 extended storage are different
  modes and are not interchangeable.
- **Safe Mode / recovery** — a USB drive with
  `PS5/UPDATE/PS5UPDATE.PUP` (FAT32 or exFAT) is how the console
  is updated or reinstalled when it cannot boot normally.

Sources: [PlayStation support](https://www.playstation.com/en-sg/support/hardware/ps5/system-software/),
[aomeitech — PS5 storage](https://www.aomeitech.com/pa-tips/add-storage-to-ps5-0725-ri.html),
[slashgear — exFAT](https://www.slashgear.com/1678295/playstation-format-as-exfat-meaning/),
[sekin.in — homebrew storage](https://sekin.in/what-storage-drive-and-usb-setup-are-best-for-ps5-homebrew-applications/).

## 8. What is NOT publicly known

Be explicit about the gaps — these are research problems, not
details to guess:

- **Boot ROM contents and the secure loader's internals.** No
  public dump or disassembly of the boot ROM exists; everything
  about the earliest boot stages is inferred from behaviour and
  from the decrypted files Fail0verflow's keys made readable.
- **SAMU firmware and the full key hierarchy.** The symmetric
  root keys are known to exist and to have been extracted; the
  key derivation tree, per-console keys, and SAMU's firmware
  itself are not public.
- **The exact kernel branch and full syscall table.** The kernel
  is FreeBSD-derived, but Sony's branch, its private syscalls,
  and its driver interfaces are only partially mapped by the
  community.
- **Hypervisor internals.** Beyond the codename (Hylonome) and
  what the Byepervisor exploits revealed (nested page tables,
  XOM, VMCBs, S3 resume behaviour), the hypervisor's design is
  not public.
- **Internal SSD partition layout and filesystem format.** Only
  the user-visible behaviours (encryption, PS5-only readability)
  are known.
- **PS5 Pro differences.** The Pro has 2 GB of extra DDR5
  (noted in Byepervisor Reborn: the hypervisor sits at a
  different physical address, `0x8E0800000` vs `0x062800000`
  on non-Pro); its full firmware deltas are not public.
- **Signing keys.** The private asymmetric keys have never been
  obtained and are not on any console to find.

## 9. Emulator relevance — what this repo has vs what is out of scope

| Firmware area | In this repo | Status |
| --- | --- | --- |
| SELF/ELF parsing | `src/loader/elf.cpp`, `self.cpp` | Done — headers, segments, PS4/PS5 magics |
| SPRX module loading | `src/kernel/modules.cpp` | Done (basic) — PT_LOAD mapping; DYNLIBDATA/reloc/TLS still to do |
| NID resolution | `src/kernel/nid.cpp` | Done — registry; full community NID DB not vendored |
| Syscall HLE | `src/kernel/syscall.cpp` | Stub — table + dispatch real; handlers not implemented |
| PKG metadata | `src/storage/pkg.cpp` | Done (metadata) — PFS layer is a research task |
| Virtual filesystem | `src/storage/filesystem.cpp` | Done — mounts, traversal protection |
| SSD model | `src/storage/ssd.cpp` | Done — 5.5 GB/s bandwidth model + async queue |
| Memory / GDDR6 pools | `src/memory/` | Done — 16 KiB pages, garlic/onion pools |
| PUP / SLB2 parsing | `src/storage/pup.cpp`, `tools/pup-decrypt/` | Done (Dec 2026) — parses the outer wrapper and decrypted-fragment entry tables; see `docs/pup-format.md`. The emulator never installs firmware, and decryption is blocked: no public key opens the container (see the doc). |
| Secure boot / SAMU / keys | — | **Out of scope, deliberately** — no decryption, no signature verification, no keys, ever |
| Hypervisor / XOM / NPT | — | **Out of scope** — the emulator is a user-mode model of the game world, not of the security boundary |
| Encrypted internal filesystem | — | **Out of scope** — the virtual filesystem is a plain host directory tree by design |

Design consequences for contributors:

- The loader reads **headers only** and cannot decrypt anything.
  A `--elf` file must be one the user is legally entitled to use
  (synthetic test ELFs from `tools/make_test_elf.py`, or decrypted
  homebrew built from scratch).
- Kernel HLE is built bottom-up from public research: each
  syscall handler is added only when its behaviour is documented
  well enough to implement honestly. Guessing a syscall's
  semantics from its name is how emulators get subtle bugs.
- The firmware research in this document is the reference for
  *why* the emulator is shaped the way it is: the security
  boundary is modelled as "already crossed" (the user provides a
  decrypted file), and the emulator's job starts after loading.

## Sources

- psdevwiki, *System Software* — https://www.psdevwiki.com/ps5/index.php?title=System_Software&oldid=2562
- psdevwiki, *Vulnerabilities* — https://www.psdevwiki.com/ps5/index.php?title=Vulnerabilities&direction=next&oldid=1284
- Ars Technica, *Hacking group says it has found encryption keys needed to unlock the PS5* (Nov 2021) — https://arstechnica.com/?p=1811284
- R0nov4, *ps5-kernel-qemu* — https://github.com/R0nov4/ps5-kernel-qemu
- gamepadclub, *PS5 Jailbreak In 2026: What Works Now* — https://gamepadclub.com/2026/10/22/ps5-jailbreak-in-2026-what-works-now-what-it-costs/
- gzimbric, *Byepervisor-Reborn* — https://github.com/gzimbric/Byepervisor-Reborn
- psxhax, *PS5 4.03 Kernel Exploit* — https://www.psxhax.com/threads/ps5-4-03-kernel-exploit-webkit-rop-implementation-via-specterdev.14405/page-4
- fossbytes, *PS5 Has Finally Been Jailbroken* — https://fossbytes.com/ps5-has-been-jailbroken-pirated-games-a-possibility/
- engadget, *There's an apparent PS5 jailbreak, but only for old firmware* — https://www.engadget.com/ps5-jailbreak-pt-firmware-155201757.html
- sickgaming, *PS5 PUP Format Reverse Engineered* — https://sickgaming.net/thread-113455.html
- PlayStation support, *How to update system software on a PS5 console* — https://www.playstation.com/en-sg/support/hardware/ps5/system-software/
- vr.one, *Sony PS5 firmware update 14.40* — https://vr.one/blog/sony-ps5-firmware-update-14-40
- ps5-payload-dev/sdk, *Generating New Stubs* (DeepWiki) — https://deepwiki.com/ps5-payload-dev/sdk/5.2-generating-new-stubs
- claimore22, *ps5rs* — https://github.com/claimore22/ps5rs
- Ghost-VR, *ps5_dynlib.py* — https://theghostonline.dev/theghostonline/Ghost-VR/src/branch/main/pc/ps5xr/tools/ps5_dynlib.py
- bipinbaral.com, *The Secret OS Inside PlayStation* — https://www.bipinbaral.com.np/secret-os-inside-playstation-orbis-os-freebsd
- laptopjudge.com, *PS5 Operating System Specs* — https://laptopjudge.com/ps5-operating-system-specs/
- laptopjudge.com, *PS5 OS Emulation Limitations* — https://laptopjudge.com/ps5-os-emulation-limitations/
- aomeitech, *How to Add Storage to PS5* — https://www.aomeitech.com/pa-tips/add-storage-to-ps5-0725-ri.html
- slashgear, *What Does Format As exFAT Mean On PS5?* — https://www.slashgear.com/1678295/playstation-format-as-exfat-meaning/
- sekin.in, *Best USB SSD and Storage Setup for PS5 Homebrew* — https://sekin.in/what-storage-drive-and-usb-setup-are-best-for-ps5-homebrew-applications/
