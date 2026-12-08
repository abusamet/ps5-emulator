# Storage: PKG, filesystem, SSD

## PS5 storage recap

- Custom 825 GB SSD, PCIe 4.0 x4, 12-channel controller, 5.5 GB/s raw,
  8–9 GB/s compressed, Kraken hardware decompression, custom I/O
  coprocessors, DMA, cache scrubbers.
- Games are distributed as **PKG** files; inside a PKG the files live in
  a **PFS** (PlayStation File System) image.
- Games stream assets assuming that throughput — an emulator reading
  from a host HDD at 100 MB/s would stall constantly, so the I/O path
  has to be async and the bandwidth model has to be honest about it.

## PKG (`src/storage/pkg.{h,cpp}`)

- Parses the big-endian header (magic, revision, type, file count,
  table offset, body offset/size, content_id) and the 32-byte entry
  table (DIGESTS, METAS, SFO, ICON0, ...).
- **Research gap**: the entry payload layout (how offset/size/name are
  resolved from a 32-byte record) is not fully verified — the parser
  exposes raw records and documents this.
- PKG contents are encrypted/signed in practice. This parser reads
  headers/metadata only and never decrypts anything.

## PFS (research task)

The layer format inside a PKG body. Public documentation exists
(psdevwiki "PFS") but the full structure — superblock, inode table,
extent mapping, compression — is not yet implemented here. The plan:

1. Parse the PFS superblock from the PKG body.
2. Walk the file table to resolve paths (`/app0/eboot.bin`, ...).
3. Feed decrypted/decompressed file data to the virtual filesystem.
   (Decryption needs keys this project will never have — PFS work
   targets unencrypted/homebrew packages and the metadata layer.)

## Virtual filesystem (`src/storage/filesystem.{h,cpp}`)

- Maps guest path prefixes to host directories: `/app0` (the game),
  `/savedata`, `/system`, `/user`, ...
- Path traversal (".." escaping a mount) is rejected.
- Same idea as shadPS4's virtual file system, which maps the game
  folder into the PS4 directory layout and layers updates on top.
- **Update layering** (base game + patch PKG overlaid) is future work.

## SSD model (`src/storage/ssd.{h,cpp}`)

- Bandwidth model: 5.5 GB/s raw by default (configurable), with a
  simulated-latency function so the scheduler can plan around reads
  without sleeping.
- Async read queue on a worker thread (requests complete in submission
  order, like a real submission queue).
- Real Kraken decompression and PFS reads are future work.
