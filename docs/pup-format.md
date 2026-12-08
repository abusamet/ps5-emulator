# PS5 PUP format and decode pipeline

Original research for the ps5emu loader, written December 2026 from
public sources and from direct analysis of one real file: the PS5
system-software 14.23 update PUP. Every claim is either sourced or
explicitly marked as observed-but-unverified. Nothing in this document
is Sony code, a firmware dump, or a key — **no key values appear
anywhere in this repository, ever.**

Scope: format and decoding research for the emulator's loader. This
is not a jailbreak guide and contains no exploit instructions. For the
boot chain and security context, see `docs/firmware-architecture.md`.

## 1. What a PUP is

A PUP (PlayStation Update Package) is the container Sony uses to
deliver PS5 system software. Two kinds exist:

- **Update PUP** — only the components that changed; installs over the
  current firmware. This is the file a console downloads, and the file
  analysed here.
- **Recovery PUP** — the complete firmware; a full reinstall from Safe
  Mode. The outer wrapper of a recovery PUP holds two fragments
  (`PS5UPDATE1.PUP` and `PS5UPDATE2.PUP`); an update PUP holds one.

Version numbers are shown in two forms (psdevwiki, *System Software*):
long `YY.SS-MM.mm.nn.nn-UU.UU.UU.U.b` and short `YY.SS-MM.mm.nn`.
Firmware **14.23** is short form `26.07-14.23.00`, released 17–18
November 2026, patch notes a single line — "We've made some security
fixes to the system software" — with no new features. Press reporting
at the time (VGC, Twisted Voxel) notes it was required for online play
and for *Grand Theft Auto VI*, which launched 19 November 2026.

## 2. The file analysed

| Item | Value |
| --- | --- |
| Version | 26.07-14.23.00 (firmware 14.23) |
| Kind | Update PUP (single fragment) |
| Source | Softpedia mirror of Sony's update file: `https://us.softpedia-secure-download.com/dl/f078115f4402b824ad3feeffc34f723d/6b17ff81/301508580/drivers/console/Sony/PS5/26.07-14.23.00/PS5UPDATE.PUP` |
| Size | 1,266,092,544 bytes (1207.44 MiB, 1.18 GiB) |
| SHA-256 (observed) | `87537cddbf0dcbcc16ae75fb891f889918f7bf87a14fc8c0595a899750828182` |
| MD5 (observed) | `101ac4d04284413b838b3120217f1639` |

Notes on the download and verification (8 December 2026):

- **No published hash was found** for this file in any reputable
  source (Sony does not publish PUP hashes; neither Softpedia nor
  TechSpot lists one for 14.23). The hashes above are the hashes of
  *this download*, recorded so a future download can be compared
  against them — they are not an official reference value.
- The size matches the expected ~1.2 GB update PUP (Sony/press say
  "about 1.3 GB"; the recovery PUP is the larger ~1.4 GB file).
- The first download attempt failed at 99% (`curl: (18) transfer
  closed with 5360506 bytes remaining to read`) and was resumed with
  `curl -C -` to completion. The completed file's size matches the
  server's announced 1207 MiB total.
- The file was **not** stored in this repository and **not** stored in
  `/tmp`: `/tmp` on this machine is a 512 MB tmpfs, too small for a
  1.2 GB file plus output. It lives outside the repo at
  `~/ps5-pup-work/PS5UPDATE-14.23.PUP` (working copy; delete after use).
  No decrypted output was produced (see §6), so there was nothing to
  delete.

## 3. Outer wrapper: the SLB2 ("BLS") container

The downloaded file starts with a plaintext SLB2 header. This is the
outer wrapper; everything past the header is encrypted.

### 3.1 Header (0x30 bytes)

| Offset | Size | Field | Value in 14.23 |
| --- | --- | --- | --- |
| 0x00 | 4 | Magic: `53 4C 42 32` ("SLB2") | `SLB2` |
| 0x04 | 4 | Format version | 3 |
| 0x08 | 4 | Mode (undocumented) | `0x00010000` |
| 0x0C | 4 | File count | 1 |
| 0x10 | 8 | Unidentified | `0x25BB85` (2,472,837) |
| 0x18 | 8 | Unidentified | 0 |
| 0x20 | 4 | Unidentified | 2 |
| 0x24 | 4 | Unidentified | `0x4B77047D` |
| 0x28 | 8 | Padding (zero) | 0 |

The 5.50 analysis (sickgaming) calls 0x10 "header size" and 0x18
"data size (total file size)". Those labels do **not** fit this file:
0x10 holds 2,472,837, which is neither the header size (the header
is 0x400 bytes — see §3.2) nor the file size (1,266,092,544), and
0x18 is zero. The bytes at 0x25BB85 are random ciphertext with no
structure, so 0x10 is not an offset either. The fields are therefore
reported raw and labelled unidentified. They may be a checksum, a
size in some other unit, or a field whose meaning changed between
firmware 5.50 and 14.23. **Do not build on them.**

### 3.2 File table and fragment (0x30–0x400)

| Offset | Contents |
| --- | --- |
| 0x30 | File name, 32-byte NUL-terminated field: `PS5UPDATE1.PUP` |
| 0x50–0x1FF | Zeros |
| 0x200–0x20F | 16 opaque bytes: `e462192b2a72d50a6417fd1db86aa965` |
| 0x210–0x3DF | Zeros |
| 0x3E0–0x3FF | 32 opaque bytes: `f3dfacdecddd30156d1adfa1c4052a69dc6a8aab0c0dd7661f62175cf6a1511a` |
| 0x400 | Inner PUP fragment begins (magic `0xEEF51454`) |

The 16-byte value at 0x200 and the 32-byte value at 0x3E0 are
unidentified. Their lengths (16 and 32) are consistent with an
AES IV and a SHA-256 digest, but that is a guess, not a finding —
they are reported as hex and never interpreted. The fragment data
runs from 0x400 to the end of the file.

### 3.3 What the bytes show

Verification performed on the downloaded file with
`tools/pup-decrypt` (`ps5emu-pup info`) and direct inspection:

- Magic `SLB2` at offset 0, version 3, mode `0x10000`, file count 1.
- The only meaningful printable string in the whole 1.2 GB file is
  `PS5UPDATE1.PUP` at 0x30. (A scan finds ~2M short printable runs,
  but those are the random 6-character runs expected in 1.2 GB of
  ciphertext, not real strings.)
- `SLB2` occurs twice in the file and the fragment magic
  `0xEEF51454` occurs twice — once each at their real positions
  (0x00 and 0x400) and once each as a chance byte sequence inside
  the ciphertext.
- Shannon entropy is ~7.98–7.997 bits/byte everywhere sampled
  (0x0, 0x1000, 0x100000), i.e. indistinguishable from random data —
  what AES ciphertext looks like.
- The last 64 bytes of the file are all zero (trailing padding).

## 4. Inner fragment: the PUP itself

At offset 0x400 begins the inner fragment, `PS5UPDATE1.PUP`. Its
first 16 bytes are plaintext:

```
54 14 f5 ee  10 01 01 32  04 00 00 00  b0 05 e0 0d
```

- Bytes 0–3: magic `0xEEF51454` (little-endian). This is the same
  magic the PS5 SELF container uses, and the fragment header is
  structured like a SELF header — the PUP fragment format and the
  SELF format share this header.
- Bytes 4–15: plaintext header fields. Their exact split is not
  reliably decoded from this sample (public documentation of the
  fragment header is thin and partly big-endian), so they are
  reported as raw bytes, not interpreted.
- **From byte 0x10 of the fragment (file offset 0x410) on, the
  fragment is encrypted** — header, segment table, metadata, and
  segment data alike (psdevwiki, *PUP*: "after the initial 0x10
  bytes, the remaining 0x10 bytes are encrypted along with the
  metadata that follows it").

### 4.1 What a decrypted fragment contains

This is known only from *decrypted* fragments (produced on a console
— see §6), analysed in the 5.50 PUP research. A decrypted fragment
is itself an SLB2 container with the same 0x30-byte header layout
(§3.1), followed by an entry table of 48-byte (0x30) records:

| Offset | Size | Field |
| --- | --- | --- |
| 0x00 | 8 | Entry ID (64-bit component type) |
| 0x08 | 8 | Compressed size (size as stored) |
| 0x10 | 8 | Uncompressed size (equals compressed size if not compressed) |
| 0x18 | 8 | Data offset (from the start of the fragment file) |
| 0x20 | 4 | Flags: bit 0 = compressed, bit 1 = signed, bit 2 = encrypted |
| 0x24 | 12 | Padding |

The 5.50 update PUP contained **95 entries across 14 component
types**. Duplicate IDs are normal: primary + backup copies, and
different builds for different hardware revisions (e.g. 11 identical
copies of the GPU microcode entry, 5 copies of `eap_kernel` at
different sizes).

### 4.2 Known entry IDs (from the 5.50 analysis)

| ID | Name | What it is | Sizes seen in 5.50 |
| --- | --- | --- | --- |
| 0x100 | `eap_kernel` | Aeolia security-processor OS (ARM cores) | ~330–466 MB × 5 |
| 0x200 | `emc_ipl` | Aeolia embedded-controller IPL; contains an x86-64 SELF | ~14 MB |
| 0x300 | `tee` | Trusted Execution Environment | ~9 KB |
| 0x400 | `bios` | System BIOS, per-hardware-variant copies | ~365–482 MB × 5 |
| 0x600 | `smf_ipl` | System Management Firmware IPL | ~238 KB |
| 0x1000 | `kernel` | Main PS5 kernel | ~4 KB / ~2.2 MB |
| 0x1100 | `bootloader0` | First-stage bootloader | ~4 KB / ~45 KB |
| 0x1300 | `psp_bl` | Security-processor bootloader | ~4.8 KB |
| 0x1400 | `psp_kernel` | Security-processor kernel | ~449 KB / ~5 KB |
| 0x2000 | `update_package` | Small update blobs | 2–8 KB × 22 |
| 0x4000 | `version_info` | Per-component version tags | 1–4 B × 32 (one ~4 MB) |
| 0x5000 | `swu_manifest` | Software-update manifest | ~20 KB and ~808 MB |
| 0x20000 | `gpu_ucode` | GPU microcode | ~594 KB × 11 (identical) |
| 0x30000 | `sio_firmware` | System I/O controller firmware | ~2.3 MB |

Entry IDs are type identifiers, not filenames. The 14.23 entry
table cannot be listed from the encrypted file — it will differ
from 5.50 (different firmware, different component set), and any
list would be a guess. When a decrypted 14.23 fragment exists, the
table above is the lookup for its IDs.

## 5. The decode pipeline

```
PS5UPDATE.PUP (downloaded)
  └─ SLB2 outer wrapper ......... plaintext header (§3), encrypted body
       └─ PS5UPDATE1.PUP fragment ... 16 plaintext header bytes, then encrypted
            └─ SLB2 entry table ......... visible only after decryption
                 └─ entry (component blob)
                      ├─ AES decrypt (per-entry key/IV from the fragment metadata)
                      ├─ decompress (zlib inflate in public unpackers)
                      └─ component: SELF executable, filesystem image,
                         microcode blob, or opaque encrypted blob
```

Three things to understand about the pipeline:

1. **Two encryption layers.** The outer wrapper and the fragment are
   one layer (the container key — §6); each component inside is a
   second layer. A decrypted PUP (`.PUP.dec`) has had only the outer
   layer removed: headers become readable, entries can be extracted,
   but the components themselves are still encrypted.
2. **Inner SELF segments stay encrypted.** Components in SELF format
   (magic `0xEEF51454`, type `0xFE00`) have plaintext headers — ELF
   structure, segment layouts, load addresses, entry points are
   readable — but the segment *data* is AES-encrypted with keys
   specific to that binary, held in the security processor's secure
   storage. Measured entropy on component segment data is ~7.95–7.997
   bits/byte. The `emc_ipl` and `smf_ipl` entries were found to contain
   the same embedded x86-64 SELF binary (5.50 analysis).
3. **Some components are opaque.** `psp_kernel` and `sio_firmware`
   begin with opaque encrypted data and contain no recognisable
   container signatures (no SLB2, SELF, BLS, or SEAD) — either a
   processor-specific format or a fully opaque blob.
4. **Encryption is applied after compression** (psdevwiki, *PUP*):
   decrypt first, then decompress. Blocked segments (large images)
   need the accompanying info segments and their block tables.

## 6. Decryption — what is public, and the blocker

### 6.1 What public research established

- **Fail0verflow, November 2021.** The group announced it had
  obtained "all (symmetric) ps5 root keys", obtainable from software,
  including the per-console root key, and published a screenshot of
  decrypted firmware files (notably the secure loader). The signing
  (asymmetric) keys were **not** obtained and are not on the console
  to find. Fail0verflow did not publish the key values or the method.
  (Ars Technica, 8 Nov 2021; TechSpot; PlayStation Lifestyle.)
- **On-console decryption works.** `ps5-pup-decrypt` (zecoxao,
  2022) runs on a hacked PS5 through the ELF loader and asks the
  console's own EncryptService to decrypt a PUP; `ps5-pup-unpacker`
  (same author, based on idc's `ps4-pup_unpack`) then unpacks the
  decrypted fragment into components. Decrypted PUPs for firmwares
  3.00–7.01 were shared by the community from consoles running the
  tool. The decryptor must run on the system — there is no PC-only
  equivalent in public tooling.
- **BootROM key leak, 31 December 2025.** PS5 BootROM (Level 0) keys
  were publicly dumped and catalogued on psdevwiki's *Keys* page,
  alongside ROM key blocks, keyseeds, OTP/KDF parameters, Titania
  master keys, and inner-firmware AES keys. Press coverage
  (Notebookcheck, WCCFTech, January 2026) stresses this is not by
  itself a working jailbreak.
- **Layer 0 derivation confirmed (2026).** Independent public work
  (GBAtemp, 2026) confirmed the Layer 0 key derivation is
  PBKDF2-HMAC-SHA256, 16-byte output, 1000 iterations — it exactly
  reproduces the documented Titania Rev 2 master key from the
  published OTP root and salt. The same work replicated the KMB_AES
  derivation chain from psdevwiki.

### 6.2 The blocker — no public key decrypts the container

The same independent work (GBAtemp, 2026) built a PC-based PUP
decrypt tool, then **exhaustively tested every known key and
derivation chain against real PUPs from two firmware versions
(14.00 and 14.10)** — and hit a wall:

> The PUP container encryption key is not in the public key dump. It
> lives inside the Titania Security Processor, used by
> `encsrv_decrypt_header()`. The key is almost certainly burned into
> ROM or silicon — it is universal across all consoles and has been
> there since firmware 1.0.

Consequences, stated plainly:

- **The 14.23 PUP downloaded for this research was not decrypted.**
  No decryption was attempted with guessed keys, because there is no
  documented key→container mapping to try: a failed trial would prove
  nothing (wrong key vs. wrong IV vs. wrong algorithm are
  indistinguishable from the outside), and a "successful" trial
  without validation would be fabrication. No decrypted output exists
  and none was written anywhere.
- The fail0verflow symmetric root keys were announced, not published
  as usable values with a container-decryption procedure; the
  published key material that does exist (BootROM dump, Titania
  master keys, inner-firmware keys) covers inner layers, and the
  exhaustive public test above already showed none of it opens the
  outer container on 14.00/14.10. The 14.23 container is the same
  format (verified: same SLB2 wrapper, same fragment magic, same
  16-byte plaintext header), so the same blocker applies.
- The only known route to a decrypted 14.23 PUP today is running
  `ps5-pup-decrypt` on a hacked PS5 (which requires a console on
  firmware ≤ 13.60 with a public exploit chain) — hardware this
  project does not have.
- Inner SELF segment decryption is a separate, further problem: it
  needs per-binary keys from the security processor's secure storage,
  and is blocked independently of the container key.

This is the honest state of the art for PC-side PUP decryption as of
December 2026. If a container key and its algorithm are ever
published, or a console-side decryption becomes available, the tool
in `tools/pup-decrypt/` is ready: its decrypt path is implemented
and unit-tested (synthetic AES round-trip), and takes keys only from
a file outside the repo.

## 7. The tool: `tools/pup-decrypt/` (`ps5emu-pup`)

Built with the project (`cmake --build build --target ps5emu-pup`).
Source: `src/storage/pup.{h,cpp}` (parser library, linked into the
core), CLI in `tools/pup-decrypt/main.cpp`, tests in
`tests/test_pup.cpp`, usage in `tools/pup-decrypt/README.md`.

| Command | Keys needed | What it does |
| --- | --- | --- |
| `list <pup>` | No | SLB2 header + entry table (or wrapper summary) |
| `info <pup>` | No | `list` + entropy samples + opaque-field hex |
| `extract <pup> --index N --out <file> [--raw]` | No | Copy one entry out; decompresses zlib segments; refuses encrypted entries unless `--raw` |
| `decrypt <pup> --keys <file> --out <file> [--fragment \| --index N]` | Yes | AES-128-CBC decrypt one range; validates output before writing; writes nothing on failure |

Key rules (enforced by the tool, not just documented):

- `decrypt` **refuses to run without `--keys`**, with a message
  saying so.
- Keys come only from a file outside the repo (default suggestion
  `~/.config/ps5emu/keys`, or any `--keys` path), in `name = hex`
  format. The decryptor looks up `pup_container_key` and
  `pup_container_iv` by name and refuses — naming the missing key —
  when either is absent.
- **No key is ever embedded** in the tool, its tests, its README, or
  its logs. Only key *names* are printed. Key values never appear in
  output, files, or error messages.
- Crypto (OpenSSL AES, zlib inflate) is optional at build time: if
  either library is missing (e.g. the MinGW cross build), the parser
  still builds and the crypto functions report "not compiled in".

## 8. What remains unknown

- The meaning of SLB2 header fields 0x10, 0x18, 0x20, 0x24 in the
  14.23 outer wrapper (§3.1), and of the opaque 16/32-byte values at
  0x200/0x3E0 (§3.2). The 5.50 labels for 0x10/0x18 do not fit this
  file — the format (or its documentation) changed, or the 5.50
  labels were wrong.
- The exact field split of the inner fragment's 16 plaintext header
  bytes (§4).
- The 14.23 entry table itself (IDs, sizes, counts) — encrypted,
  see §6.2.
- The segment/block structure inside the fragment (info segments,
  block tables, digests) and the exact compression per segment.
  Public unpackers use zlib inflate; that is not independently
  verified on 14.23.
- The container key and its algorithm (the §6.2 blocker).
- Whether the update PUP and recovery PUP for the same version share
  the outer-wrapper layout (recovery PUPs hold two fragments; only
  the update PUP was analysed here).

## Sources

- psdevwiki, *System Software* (version format; PUP overview) —
  https://www.psdevwiki.com/ps5/index.php?title=System_Software
- psdevwiki, *PUP* (PS4 page; fragment header, segments, metadata,
  unpacking notes; PS5 uses the same structure) —
  https://www.psdevwiki.com/ps4/PUP
- psdevwiki, *Keys* (catalogue of published key material; values not
  reproduced here) — https://www.psdevwiki.com/ps5/Keys
- sickgaming, *PS5 PUP Format Reverse Engineered — Breakdown, Tools
  and 5.50 Analysis* (full SLB2 header/entry layout, 14 known entry
  IDs, two-layer encryption, inner SELF analysis) —
  https://sickgaming.net/thread-113455.html
- zecoxao, `ps5-pup-unpacker` (unpacks decrypted PUPs; based on
  idc/ps4-pup_unpack) — https://github.com/zecoxao/ps5-pup-unpacker
- zecoxao, `ps5-pup-decrypt` (on-console decryptor via EncryptService)
  — https://github.com/zecoxao/ps5-pup-decrypt
- Wololo, *PS5 release: ps5-pup-unpacker, ps5-pup-decrypt + decrypted
  PS5 Firmware PUP files* (3.00–6.02) —
  https://wololo.net/2022/10/18/ps5-release-ps5-pup-unpacker-ps5-pup-decrypt-decrypted-ps5-firmware-pup-files/
- Ars Technica, *Hacking group says it has found encryption keys
  needed to unlock the PS5* (fail0verflow, Nov 2021) —
  https://arstechnica.com/?p=1811284
- GBAtemp, *Built a PC-based PUP decrypt tool — one key away from
  decrypting any firmware forever* (PBKDF2 Layer 0 confirmation;
  exhaustive key test on 14.00/14.10; container key not public) —
  https://gbatemp.net/threads/built-a-pc-based-pup-decrypt-tool-one-key-away-from-decrypting-any-firmware-forever-need-someone-on-13-60-to-run-an-extraction-payload.685380/
- Notebookcheck, *Sony faces an unfixable PS5 vulnerability as
  BootROM keys are dumped and shared publicly* (31 Dec 2025 leak) —
  https://www.notebookcheck.net/Sony-faces-an-unfixable-PS5-vulnerability-as-BootROM-keys-are-dumped-and-shared-publicly.1194911.0.html
- VGC, *Sony updates PS5 firmware for the fourth time in six weeks*
  (14.23 release, 17–18 Nov 2026) —
  https://www.videogameschronicle.com/news/sony-updates-ps5-firmware-for-the-fourth-time-in-six-weeks-as-it-continues-to-fight-jailbreaks/
- Twisted Voxel, *PS5 System Update 26.07-14.23.00 Released With
  Security Fixes Ahead of GTA VI Launch* —
  https://twistedvoxel.com/ps5-system-update-26-07-14-23-00-released-with-security-fixes-ahead-of-gta-vi-launch/
- TechSpot, *Sony PlayStation 5 Firmware 26.07-14.23.00* (download
  page; no hash published) —
  https://www.techspot.com/drivers/downloadnow/18244/?evp=fc4767a8749be3330de8473171a5b1c1&file=25558
- PlayStation support, *PS5 system software* (official update /
  reinstall instructions) —
  https://www.playstation.com/en-sg/support/hardware/ps5/system-software/
