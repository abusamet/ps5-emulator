// PUP parsing and decryption scaffolding. See src/storage/pup.h and
// docs/pup-format.md. No key material appears in this file.
#include "storage/pup.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>

#ifdef PS5EMU_HAVE_PUP_CRYPTO
#include <openssl/evp.h>
#include <zlib.h>
#endif

namespace ps5emu::storage {
namespace {

uint32_t rd32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}
uint64_t rd64(const uint8_t* p) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(p[i]) << (8 * i);
  return v;
}

bool printable_name(const uint8_t* p, size_t n) {
  // A file name: printable ASCII, NUL-terminated within the field, and
  // ending in ".PUP" (outer wrapper) — anything else is an entry table.
  size_t len = 0;
  while (len < n && p[len] != 0) {
    if (p[len] < 0x20 || p[len] > 0x7E) return false;
    ++len;
  }
  if (len < 5 || len >= n) return false;
  std::string s(reinterpret_cast<const char*>(p), len);
  return s.size() >= 4 && s.compare(s.size() - 4, 4, ".PUP") == 0;
}

std::string trim(const std::string& s) {
  size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

bool hex_decode(const std::string& hex, std::vector<uint8_t>& out) {
  if (hex.size() % 2 != 0) return false;
  out.clear();
  auto nib = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  for (size_t i = 0; i < hex.size(); i += 2) {
    int hi = nib(hex[i]), lo = nib(hex[i + 1]);
    if (hi < 0 || lo < 0) return false;
    out.push_back(static_cast<uint8_t>((hi << 4) | lo));
  }
  return true;
}

}  // namespace

// ---------------------------------------------------------------------------
// Entry names (public table from the 5.50 PUP analysis)
// ---------------------------------------------------------------------------

std::string pup_entry_name(uint64_t id) {
  switch (id) {
    case 0x100: return "eap_kernel";
    case 0x200: return "emc_ipl";
    case 0x300: return "tee";
    case 0x400: return "bios";
    case 0x600: return "smf_ipl";
    case 0x1000: return "kernel";
    case 0x1100: return "bootloader0";
    case 0x1300: return "psp_bl";
    case 0x1400: return "psp_kernel";
    case 0x2000: return "update_package";
    case 0x4000: return "version_info";
    case 0x5000: return "swu_manifest";
    case 0x20000: return "gpu_ucode";
    case 0x30000: return "sio_firmware";
    default: return "unknown";
  }
}

std::string PupEntry::name() const { return pup_entry_name(id); }

// ---------------------------------------------------------------------------
// Parsing
// ---------------------------------------------------------------------------

bool is_slb2(const uint8_t* data, size_t size) {
  return size >= 4 && std::memcmp(data, "SLB2", 4) == 0;
}
bool is_slb2(const std::vector<uint8_t>& bytes) {
  return is_slb2(bytes.data(), bytes.size());
}

bool parse_slb2_header(const std::vector<uint8_t>& bytes, Slb2Header& out,
                       std::string& error) {
  if (bytes.size() < kSlb2HeaderSize) {
    error = "file too small for an SLB2 header (need 0x30 bytes, got " +
            std::to_string(bytes.size()) + ")";
    return false;
  }
  if (!is_slb2(bytes)) {
    error = "bad magic: expected \"SLB2\" at offset 0";
    return false;
  }
  const uint8_t* p = bytes.data();
  out.version = rd32(p + 0x04);
  out.mode = rd32(p + 0x08);
  out.file_count = rd32(p + 0x0C);
  out.field_0x10 = rd64(p + 0x10);
  out.field_0x18 = rd64(p + 0x18);
  out.field_0x20 = rd32(p + 0x20);
  out.field_0x24 = rd32(p + 0x24);
  return true;
}

bool parse_pup(const std::vector<uint8_t>& bytes, PupFile& out,
               std::string& error) {
  if (!parse_slb2_header(bytes, out.header, error)) return false;
  if (out.header.file_count == 0) {
    error = "SLB2 header reports zero entries";
    return false;
  }
  // Sanity cap: a PUP has at most a few hundred entries. Anything larger
  // means the header is not what we think it is.
  if (out.header.file_count > 4096) {
    error = "implausible entry count " +
            std::to_string(out.header.file_count);
    return false;
  }

  if (printable_name(bytes.data() + kOuterNameOffset, kOuterNameSize)) {
    // Outer wrapper: one (or more) named, encrypted PUP fragments.
    out.is_outer_wrapper = true;
    const uint8_t* name = bytes.data() + kOuterNameOffset;
    size_t len = 0;
    while (len < kOuterNameSize && name[len] != 0) ++len;
    out.outer_name.assign(reinterpret_cast<const char*>(name), len);
    if (bytes.size() >= 0x210) {
      out.opaque_0x200.assign(bytes.begin() + 0x200, bytes.begin() + 0x210);
    }
    if (bytes.size() >= 0x400) {
      out.opaque_0x3e0.assign(bytes.begin() + 0x3E0, bytes.begin() + 0x400);
    }
    if (bytes.size() >= kOuterFragmentOffset + 4 &&
        rd32(bytes.data() + kOuterFragmentOffset) == kPupFragmentMagic) {
      out.has_fragment_magic = true;
      size_t n = std::min(kPupFragmentPlainHeader,
                          bytes.size() - kOuterFragmentOffset);
      out.fragment_plain_header.assign(
          bytes.begin() + static_cast<std::ptrdiff_t>(kOuterFragmentOffset),
          bytes.begin() +
              static_cast<std::ptrdiff_t>(kOuterFragmentOffset + n));
    }
    return true;
  }

  // Decrypted fragment: 48-byte entry records starting at 0x30.
  out.is_outer_wrapper = false;
  size_t table_bytes = static_cast<size_t>(out.header.file_count) *
                       kSlb2EntrySize;
  if (bytes.size() < kSlb2HeaderSize + table_bytes) {
    error = "file too small for the entry table (" +
            std::to_string(out.header.file_count) + " x 0x30 records)";
    return false;
  }
  out.entries.clear();
  for (uint32_t i = 0; i < out.header.file_count; ++i) {
    const uint8_t* e = bytes.data() + kSlb2HeaderSize +
                       static_cast<size_t>(i) * kSlb2EntrySize;
    PupEntry entry;
    entry.id = rd64(e + 0x00);
    entry.compressed_size = rd64(e + 0x08);
    entry.uncompressed_size = rd64(e + 0x10);
    entry.data_offset = rd64(e + 0x18);
    entry.flags = rd32(e + 0x20);
    // The record's trailing 12 bytes are padding; they must be zero in
    // every PUP observed so far, but we do not fail on them — future
    // firmware may use them.
    if (entry.compressed_size > bytes.size() ||
        entry.data_offset > bytes.size() ||
        entry.data_offset + entry.compressed_size > bytes.size()) {
      error = "entry " + std::to_string(i) + " (id 0x" +
              [&] {
                std::ostringstream ss;
                ss << std::hex << entry.id;
                return ss.str();
              }() +
              ") has a data range outside the file";
      return false;
    }
    if (entry.compressed() &&
        entry.uncompressed_size < entry.compressed_size) {
      error = "entry " + std::to_string(i) +
              " claims to compress to a larger size than the original";
      return false;
    }
    out.entries.push_back(entry);
  }
  return true;
}

// ---------------------------------------------------------------------------
// Entropy / plaintext detection
// ---------------------------------------------------------------------------

double shannon_entropy(const uint8_t* data, size_t size) {
  if (size == 0) return 0.0;
  uint64_t counts[256] = {};
  for (size_t i = 0; i < size; ++i) ++counts[data[i]];
  double entropy = 0.0;
  for (int i = 0; i < 256; ++i) {
    if (counts[i] == 0) continue;
    double p = static_cast<double>(counts[i]) / static_cast<double>(size);
    entropy -= p * std::log2(p);
  }
  return entropy;
}

bool looks_like_known_plaintext(const uint8_t* data, size_t size,
                                std::string& what) {
  if (size >= 4 && std::memcmp(data, "\x7F" "ELF", 4) == 0) {
    what = "ELF";
    return true;
  }
  if (size >= 4 && std::memcmp(data, "SLB2", 4) == 0) {
    what = "SLB2";
    return true;
  }
  if (size >= 4 && rd32(data) == kPupFragmentMagic) {
    what = "SELF/PUP fragment";
    return true;
  }
  if (size >= 2 && data[0] == 0x1F && data[1] == 0x8B) {
    what = "gzip";
    return true;
  }
  if (size >= 2 && data[0] == 0x78 &&
      (data[1] == 0x01 || data[1] == 0x9C || data[1] == 0xDA)) {
    what = "zlib";
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------
// Keys
// ---------------------------------------------------------------------------

std::vector<std::string> Keyring::names() const {
  std::vector<std::string> out;
  for (const auto& kv : keys) out.push_back(kv.first);
  return out;
}

bool load_key_file(const std::string& path, Keyring& out,
                   std::string& error) {
  std::ifstream in(path);
  if (!in) {
    error = "cannot open key file '" + path +
            "' (expected a \"name = hex\" file; see tools/pup-decrypt/README.md)";
    return false;
  }
  Keyring fresh;
  std::string line;
  int lineno = 0;
  while (std::getline(in, line)) {
    ++lineno;
    std::string s = trim(line);
    if (s.empty() || s[0] == '#') continue;
    size_t eq = s.find('=');
    if (eq == std::string::npos) {
      error = "key file line " + std::to_string(lineno) +
              ": expected \"name = hex\"";
      return false;
    }
    std::string name = trim(s.substr(0, eq));
    std::string hex = trim(s.substr(eq + 1));
    if (name.empty() || hex.empty()) {
      error = "key file line " + std::to_string(lineno) +
              ": empty name or value";
      return false;
    }
    std::vector<uint8_t> value;
    if (!hex_decode(hex, value) || value.empty()) {
      // The error names the key, never its value.
      error = "key file line " + std::to_string(lineno) + ": key '" + name +
              "' is not valid hex";
      return false;
    }
    fresh.keys[name] = value;
  }
  if (fresh.keys.empty()) {
    error = "key file '" + path + "' contains no keys";
    return false;
  }
  out = fresh;
  return true;
}

// ---------------------------------------------------------------------------
// Decryption / decompression
// ---------------------------------------------------------------------------

bool aes128_cbc_decrypt(const std::vector<uint8_t>& key,
                        const std::vector<uint8_t>& iv, const uint8_t* in,
                        size_t in_size, std::vector<uint8_t>& out,
                        std::string& error) {
#ifdef PS5EMU_HAVE_PUP_CRYPTO
  if (key.size() != 16 || iv.size() != 16) {
    error = "AES-128-CBC needs a 16-byte key and a 16-byte IV";
    return false;
  }
  if (in_size == 0 || in_size % 16 != 0) {
    error = "ciphertext size must be a non-zero multiple of 16";
    return false;
  }
  out.resize(in_size);
  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  if (!ctx) {
    error = "failed to allocate cipher context";
    return false;
  }
  bool ok = false;
  int out_len = 0, final_len = 0;
  if (EVP_DecryptInit_ex(ctx, EVP_aes_128_cbc(), nullptr, key.data(),
                         iv.data()) == 1 &&
      EVP_DecryptUpdate(ctx, out.data(), &out_len, in,
                        static_cast<int>(in_size)) == 1 &&
      EVP_DecryptFinal_ex(ctx, out.data() + out_len, &final_len) == 1) {
    out.resize(static_cast<size_t>(out_len + final_len));
    ok = true;
  } else {
    error = "AES-128-CBC decryption failed (wrong key/IV or bad padding)";
  }
  EVP_CIPHER_CTX_free(ctx);
  if (!ok) out.clear();
  return ok;
#else
  (void)key;
  (void)iv;
  (void)in;
  (void)in_size;
  (void)out;
  error = "this build was compiled without OpenSSL, so decryption is "
          "unavailable (see docs/pup-format.md)";
  return false;
#endif
}

bool decrypt_pup_range(const Keyring& keys, const uint8_t* ciphertext,
                       size_t size, std::vector<uint8_t>& out,
                       std::string& error) {
  if (!keys.has(kKeyPupContainer)) {
    error = std::string("refusing to decrypt: no key named '") +
            kKeyPupContainer +
            "' in the keyring. Keys are never embedded in this tool; "
            "supply a key file with --keys (see "
            "tools/pup-decrypt/README.md). No public key is currently "
            "known for the PUP container — see docs/pup-format.md.";
    return false;
  }
  if (!keys.has(kKeyPupContainerIv)) {
    error = std::string("refusing to decrypt: no key named '") +
            kKeyPupContainerIv +
            "' in the keyring. Supply both the container key and its IV.";
    return false;
  }
  return aes128_cbc_decrypt(keys.keys.at(kKeyPupContainer),
                            keys.keys.at(kKeyPupContainerIv), ciphertext,
                            size, out, error);
}

bool zlib_decompress(const uint8_t* in, size_t in_size, size_t expected,
                     std::vector<uint8_t>& out, std::string& error) {
#ifdef PS5EMU_HAVE_PUP_CRYPTO
  out.resize(expected);
  z_stream strm{};
  strm.next_in = const_cast<Bytef*>(in);
  strm.avail_in = static_cast<uInt>(in_size);
  strm.next_out = out.data();
  strm.avail_out = static_cast<uInt>(expected);
  if (inflateInit(&strm) != Z_OK) {
    error = "zlib inflateInit failed";
    out.clear();
    return false;
  }
  int ret = inflate(&strm, Z_FINISH);
  size_t produced = strm.total_out;
  inflateEnd(&strm);
  if (ret != Z_STREAM_END || produced != expected) {
    error = "zlib decompression failed (stream end: " +
            std::to_string(ret) + ", produced " + std::to_string(produced) +
            " of " + std::to_string(expected) + " expected bytes)";
    out.clear();
    return false;
  }
  return true;
#else
  (void)in;
  (void)in_size;
  (void)expected;
  (void)out;
  error = "this build was compiled without zlib, so decompression is "
          "unavailable";
  return false;
#endif
}

}  // namespace ps5emu::storage
