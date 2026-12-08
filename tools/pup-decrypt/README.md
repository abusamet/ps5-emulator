# ps5emu-pup — PUP decoder

A command-line tool for PlayStation 5 update packages (PUP files).
It parses the SLB2 container, lists entries, extracts raw components,
and can AES-decrypt a range — **only with keys you supply in a file
outside this repository**.

```
ps5emu-pup list    <pup>
ps5emu-pup info    <pup>
ps5emu-pup extract <pup> --index N --out <file> [--raw]
ps5emu-pup decrypt <pup> --keys <keyfile> --out <file> [--fragment | --index N]
```

## What it can do today

- **Parse the outer wrapper** (the file Sony distributes): SLB2 header,
  embedded fragment name (`PS5UPDATE1.PUP`), inner fragment magic,
  entropy sampling. No keys needed.
- **Parse a decrypted fragment's entry table**: 48-byte records with
  entry id, compressed/uncompressed sizes, offsets, and
  compressed/signed/encrypted flags, with human-readable component
  names for known ids. No keys needed.
- **Extract** unencrypted entries (decompressing zlib segments), or dump
  raw bytes with `--raw`.
- **Decrypt** a range with AES-128-CBC from a key file, validating the
  output (ELF/SLB2/SELF/gzip/zlib magic) before writing anything.
  On failure nothing is written.

## Keys — read this first

**No public key is currently known that decrypts the PUP container.**
See the "Blocker" section of `docs/pup-format.md`: independent public
research (GBAtemp, 2026) exhaustively tested every published key and
derivation chain against real 14.00/14.10 PUPs and found the container
key is not in any public dump — it is used inside the Titania security
processor by the console's own decrypt service. The only public route
to a decrypted PUP is `ps5-pup-decrypt` running **on a hacked PS5**.

So in practice `decrypt` will refuse or fail until a key and its
algorithm are published, or a console-side decryption is available.
That is an honest limitation, not a bug. The decryptor machinery is
implemented and unit-tested (synthetic AES round-trip in
`tests/test_pup.cpp`) so it is ready when that day comes.

### Key file format

Keys live in a file **outside this repository**, for example:

```
~/.config/ps5emu/keys
```

One `name = hex` per line; `#` starts a comment:

```
# ps5emu key file — keep private, never commit, never share.
pup_container_key = <32 hex chars = 16 bytes, AES-128>
pup_container_iv  = <32 hex chars = 16 bytes>
```

Rules the tool enforces:

- `decrypt` **refuses to run without `--keys`**.
- It refuses when the file lacks `pup_container_key` or
  `pup_container_iv`, naming the missing key.
- Key **values are never printed, logged, or embedded** anywhere in
  this tool, its tests, or its docs — only key names.
- Nothing in this repository contains, or will ever contain, a key.

## Build

The tool is built with the rest of the project:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ps5emu-pup
```

AES decryption needs OpenSSL and zlib decompression needs zlib. Both
are optional: if either is missing at configure time the parser still
builds, and `decrypt`/`extract` of compressed entries report
"not compiled in" instead of failing obscurely.

## See also

- `docs/pup-format.md` — the full format + decode pipeline + blocker.
- `docs/firmware-architecture.md` — boot chain, PUP overview, security.
- `src/storage/pup.h` / `src/storage/pup.cpp` — the parser library.
- `tests/test_pup.cpp` — unit tests (synthetic fixtures, no real keys).
