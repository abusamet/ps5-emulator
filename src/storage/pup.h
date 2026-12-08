// PUP (PlayStation Update Package) parsing and decryption scaffolding.
//
// A PUP is Sony's firmware delivery container. Two layers are involved:
//
//   1. Outer wrapper ("BLS"/SLB2): a plaintext container holding one or
//      more encrypted PUP fragments. The downloaded file from Sony is this
//      wrapper. Its header and file names are readable; everything past
//      the header is encrypted.
//   2. Inner fragments: each fragment is itself a container (magic
//      0xEEF51454, first 0x10 bytes plaintext, the rest encrypted) holding
//      firmware components as segments. A *decrypted* fragment exposes an
//      SLB2 entry table of 48-byte records (id, sizes, offset, flags).
//
// This module parses layer 1 completely and layer 2's entry table when
// the fragment has already been decrypted (e.g. by a console-side tool).
// It never contains keys, never prints keys, and never decrypts anything
// unless the caller supplies a keyring loaded from a file outside this
// repository (see load_key_file). Without keys, decryption is refused
// with a clear error, not attempted.
//
// Format references: docs/pup-format.md (primary), psdevwiki "PUP",
// zecoxao/ps5-pup-unpacker, sickgaming PUP 5.50 analysis.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ps5emu::storage {

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

// "SLB2" as a little-endian u32.
constexpr uint32_t kSlb2Magic = 0x32424C53;
// Inner PUP fragment / PS5 SELF magic as a little-endian u32.
constexpr uint32_t kPupFragmentMagic = 0xEEF51454;
// ELF magic (first 4 bytes).
constexpr uint32_t kElfMagic = 0x464C457F;  // "\x7FELF" little-endian

constexpr size_t kSlb2HeaderSize = 0x30;   // outer header size
constexpr size_t kSlb2EntrySize = 0x30;    // inner entry record size (48)
constexpr size_t kOuterNameOffset = 0x30;  // file name inside outer wrapper
constexpr size_t kOuterNameSize = 32;      // NUL-terminated file name field
// Offset of the inner PUP fragment inside the outer wrapper, as observed
// in the 14.23 update PUP (fragment magic 0xEEF51454 found here).
constexpr size_t kOuterFragmentOffset = 0x400;
// How many plaintext bytes the inner fragment header has (psdevwiki:
// after the initial 0x10 bytes the rest of the header is encrypted).
constexpr size_t kPupFragmentPlainHeader = 0x10;

// SLB2 entry flags (inner entry table).
constexpr uint32_t kPupFlagCompressed = 1u << 0;
constexpr uint32_t kPupFlagSigned = 1u << 1;
constexpr uint32_t kPupFlagEncrypted = 1u << 2;

// Names of the keys the decryptor looks up in a keyring. These are
// *names only* — no key material ever appears in this file.
constexpr const char* kKeyPupContainer = "pup_container_key";  // AES-128
constexpr const char* kKeyPupContainerIv = "pup_container_iv";  // 16 bytes

// ---------------------------------------------------------------------------
// Structures
// ---------------------------------------------------------------------------

struct Slb2Header {
  uint32_t version = 0;
  uint32_t mode = 0;
  uint32_t file_count = 0;
  // Field at 0x10. In the 5.50 analysis this is called "header size";
  // in the 14.23 outer wrapper it holds 0x25BB85, which does not match
  // any header size we can verify, so it is reported raw and unnamed.
  uint64_t field_0x10 = 0;
  // Field at 0x18. Zero in the 14.23 outer wrapper.
  uint64_t field_0x18 = 0;
  // Fields at 0x20. 0x20 is 2 and 0x24 is 0x4B77047D in the 14.23 outer
  // wrapper; both are unidentified. Reported raw, never interpreted.
  uint32_t field_0x20 = 0;
  uint32_t field_0x24 = 0;
};

// One 48-byte record from a decrypted fragment's entry table.
struct PupEntry {
  uint64_t id = 0;
  uint64_t compressed_size = 0;
  uint64_t uncompressed_size = 0;
  uint64_t data_offset = 0;
  uint32_t flags = 0;

  bool compressed() const { return (flags & kPupFlagCompressed) != 0; }
  bool signed_() const { return (flags & kPupFlagSigned) != 0; }
  bool encrypted() const { return (flags & kPupFlagEncrypted) != 0; }
  // Human-readable component name for known entry ids ("unknown" if the
  // id is not in the public table). Names come from the 5.50 analysis.
  std::string name() const;
};

struct PupFile {
  Slb2Header header;
  // True when the file is the outer wrapper (a printable ".PUP" file name
  // sits at 0x30 instead of an entry table). False when the file is an
  // already-decrypted fragment with a 48-byte entry table.
  bool is_outer_wrapper = false;
  // Outer wrapper only: the embedded fragment file name, e.g.
  // "PS5UPDATE1.PUP".
  std::string outer_name;
  // Outer wrapper only: opaque 16-byte value at file offset 0x200 and
  // opaque 32-byte value at file offset 0x3E0. Unidentified — possibly
  // IV/digest material — reported as hex, never interpreted.
  std::vector<uint8_t> opaque_0x200;
  std::vector<uint8_t> opaque_0x3e0;
  // True when the inner fragment magic (0xEEF51454) was found at
  // kOuterFragmentOffset, plus the 16 plaintext header bytes there.
  bool has_fragment_magic = false;
  std::vector<uint8_t> fragment_plain_header;
  // Decrypted-fragment only: the component entry table.
  std::vector<PupEntry> entries;
};

// ---------------------------------------------------------------------------
// Parsing (no keys needed)
// ---------------------------------------------------------------------------

bool is_slb2(const std::vector<uint8_t>& bytes);
bool is_slb2(const uint8_t* data, size_t size);

// Parse the 0x30-byte SLB2 header. Fails on a bad magic or a short file.
bool parse_slb2_header(const std::vector<uint8_t>& bytes, Slb2Header& out,
                       std::string& error);

// Parse a whole PUP file: outer wrapper or decrypted fragment, detected
// from the bytes at 0x30 (printable ".PUP" name => wrapper, otherwise an
// entry table). Validates that every entry's data range lies inside the
// file. Never decrypts anything.
bool parse_pup(const std::vector<uint8_t>& bytes, PupFile& out,
               std::string& error);

// Human-readable name for a known entry id, or "unknown".
std::string pup_entry_name(uint64_t id);

// Shannon entropy in bits per byte (0.0 for uniform input, ~8.0 for
// random/encrypted data). Used to tell ciphertext apart from plaintext.
double shannon_entropy(const uint8_t* data, size_t size);

// True when the buffer starts with a recognisable plaintext container:
// ELF, SLB2, SELF/PUP fragment magic, gzip, or zlib. `what` receives a
// short label ("ELF", "SLB2", "SELF", "gzip", "zlib", ...).
bool looks_like_known_plaintext(const uint8_t* data, size_t size,
                                std::string& what);

// ---------------------------------------------------------------------------
// Keys (loaded from a file OUTSIDE this repository, never embedded)
// ---------------------------------------------------------------------------

// A set of named keys. Only names are ever printed or logged; values are
// held in memory only for the duration of one decrypt operation.
struct Keyring {
  std::map<std::string, std::vector<uint8_t>> keys;
  bool has(const std::string& name) const { return keys.count(name) != 0; }
  std::vector<std::string> names() const;
};

// Key file format: one "name = hex" per line; "#" starts a comment;
// blank lines ignored. `path` is typically ~/.config/ps5emu/keys or a
// --keys argument. Fails if the file cannot be read or a line is
// malformed. Never logs key values.
bool load_key_file(const std::string& path, Keyring& out, std::string& error);

// ---------------------------------------------------------------------------
// Decryption / decompression (built only when OpenSSL+zlib are available;
// see PS5EMU_HAVE_PUP_CRYPTO in CMakeLists.txt)
// ---------------------------------------------------------------------------

// AES-128-CBC decrypt. `key` must be 16 bytes, `iv` 16 bytes. Returns
// false (with `error`) when the keyring lacks the key, when crypto
// support was not compiled in, or when decryption fails. The caller must
// validate the output with looks_like_known_plaintext before trusting it.
bool aes128_cbc_decrypt(const std::vector<uint8_t>& key,
                        const std::vector<uint8_t>& iv,
                        const uint8_t* in, size_t in_size,
                        std::vector<uint8_t>& out, std::string& error);

// Decrypt one inner entry (or the outer fragment) using keys from `keys`.
// `ciphertext` is the raw encrypted range; on success `out` holds the
// decrypted bytes, which the caller validates before writing anywhere.
// Refuses — with an error naming the missing key — when the keyring does
// not contain kKeyPupContainer / kKeyPupContainerIv.
bool decrypt_pup_range(const Keyring& keys, const uint8_t* ciphertext,
                       size_t size, std::vector<uint8_t>& out,
                       std::string& error);

// zlib decompress (raw zlib stream, as used by PUP segments). `expected`
// is the uncompressed size from the entry table; the output must match
// it exactly. Returns false on any mismatch.
bool zlib_decompress(const uint8_t* in, size_t in_size, size_t expected,
                     std::vector<uint8_t>& out, std::string& error);

}  // namespace ps5emu::storage
