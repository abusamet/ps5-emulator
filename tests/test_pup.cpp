// Tests for the PUP (SLB2) parser and decryptor scaffolding.
//
// All fixtures are synthetic — built in-process, no real firmware, no
// keys. The crypto round-trip test encrypts a buffer with a throwaway
// test key (generated in-process) and decrypts it through the library;
// it proves the machinery works, not that any real PUP can be decrypted.
#include <cstdio>
#include <cstring>
#include <fstream>

#include "storage/pup.h"
#include "test_harness.h"

#ifdef PS5EMU_HAVE_PUP_CRYPTO
#include <openssl/evp.h>
#include <zlib.h>
#endif

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::storage;

namespace {

void put32(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 0; i < 4; ++i)
    out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}
void put64(std::vector<uint8_t>& out, uint64_t v) {
  for (int i = 0; i < 8; ++i)
    out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}

void put_slb2_header(std::vector<uint8_t>& out, uint32_t version,
                     uint32_t mode, uint32_t count) {
  out.insert(out.end(), {'S', 'L', 'B', '2'});
  put32(out, version);
  put32(out, mode);
  put32(out, count);
  put64(out, 0x25BB85);  // field 0x10 (raw, as in the 14.23 wrapper)
  put64(out, 0);         // field 0x18
  put32(out, 2);         // field 0x20
  put32(out, 0x4B77047D);  // field 0x24
  put64(out, 0);         // padding 0x28-0x2F (header is 0x30 bytes)
}

// Synthetic outer wrapper: header + "PS5UPDATE1.PUP" name + fragment
// magic at 0x400, mirroring the observed 14.23 layout.
std::vector<uint8_t> make_outer_wrapper() {
  std::vector<uint8_t> out;
  put_slb2_header(out, 3, 0x10000, 1);
  const char* name = "PS5UPDATE1.PUP";
  out.insert(out.end(), name, name + std::strlen(name) + 1);
  while (out.size() < 0x200) out.push_back(0);
  for (int i = 0; i < 16; ++i) out.push_back(0xAB);  // opaque @0x200
  while (out.size() < 0x3E0) out.push_back(0);
  for (int i = 0; i < 32; ++i) out.push_back(0xCD);  // opaque @0x3E0
  // Fragment magic + 12 more plaintext header bytes at 0x400.
  put32(out, kPupFragmentMagic);
  for (int i = 0; i < 12; ++i) out.push_back(static_cast<uint8_t>(i));
  // Encrypted-looking payload after the 16-byte plain header.
  for (int i = 0; i < 256; ++i) out.push_back(static_cast<uint8_t>(i * 7));
  return out;
}

// Synthetic decrypted fragment: header + N 48-byte entry records + data.
std::vector<uint8_t> make_inner_fragment() {
  std::vector<uint8_t> out;
  put_slb2_header(out, 3, 0, 3);
  // Entry 0: eap_kernel, plain, 16 bytes at 0x90.
  // Entry 1: gpu_ucode, compressed (zlib), 8 -> 4 bytes at 0xA0.
  // Entry 2: kernel, encrypted flag, 16 bytes at 0xB0.
  struct Rec {
    uint64_t id, cs, us, off;
    uint32_t flags;
  };
  Rec recs[3] = {
      {0x100, 16, 16, 0x90, 0},
      {0x20000, 4, 8, 0xA0, kPupFlagCompressed},
      {0x1000, 16, 16, 0xB0, kPupFlagEncrypted},
  };
  for (const Rec& r : recs) {
    put64(out, r.id);
    put64(out, r.cs);
    put64(out, r.us);
    put64(out, r.off);
    put32(out, r.flags);
    for (int i = 0; i < 12; ++i) out.push_back(0);
  }
  while (out.size() < 0x90) out.push_back(0);
  for (int i = 0; i < 16; ++i) out.push_back('A');  // entry 0 data
  for (int i = 0; i < 16; ++i) out.push_back('B');  // entry 1 data (fake)
  for (int i = 0; i < 16; ++i) out.push_back('C');  // entry 2 data
  return out;
}

std::string write_temp_key_file(const std::string& content) {
  std::string path = "/tmp/ps5emu_test_keys.txt";
  std::ofstream out(path, std::ios::trunc);
  out << content;
  return path;
}

}  // namespace

int main() {
  // --- outer wrapper parsing -------------------------------------------
  {
    std::vector<uint8_t> bytes = make_outer_wrapper();
    CHECK(is_slb2(bytes));
    PupFile pup;
    std::string error;
    CHECK(parse_pup(bytes, pup, error));
    CHECK(pup.is_outer_wrapper);
    CHECK_EQ(pup.header.version, 3u);
    CHECK_EQ(pup.header.mode, 0x10000u);
    CHECK_EQ(pup.header.file_count, 1u);
    CHECK_EQ(pup.header.field_0x10, 0x25BB85ull);
    CHECK(pup.outer_name == "PS5UPDATE1.PUP");
    CHECK(pup.has_fragment_magic);
    CHECK_EQ(pup.fragment_plain_header.size(), 16u);
    CHECK_EQ(pup.opaque_0x200.size(), 16u);
    CHECK_EQ(pup.opaque_0x3e0.size(), 32u);
    CHECK(pup.entries.empty());
  }

  // --- decrypted fragment parsing --------------------------------------
  {
    std::vector<uint8_t> bytes = make_inner_fragment();
    PupFile pup;
    std::string error;
    CHECK(parse_pup(bytes, pup, error));
    CHECK(!pup.is_outer_wrapper);
    CHECK_EQ(pup.entries.size(), 3u);
    CHECK_EQ(pup.entries[0].id, 0x100ull);
    CHECK(pup.entries[0].name() == "eap_kernel");
    CHECK(!pup.entries[0].compressed());
    CHECK(!pup.entries[0].encrypted());
    CHECK_EQ(pup.entries[1].id, 0x20000ull);
    CHECK(pup.entries[1].name() == "gpu_ucode");
    CHECK(pup.entries[1].compressed());
    CHECK_EQ(pup.entries[1].compressed_size, 4u);
    CHECK_EQ(pup.entries[1].uncompressed_size, 8u);
    CHECK(pup.entries[2].encrypted());
    CHECK(pup.entries[2].name() == "kernel");
    CHECK(pup_entry_name(0x9999) == "unknown");
  }

  // --- malformed inputs -------------------------------------------------
  {
    PupFile pup;
    std::string error;
    CHECK(!parse_pup({}, pup, error));  // empty
    std::vector<uint8_t> bad = {'N', 'O', 'P', 'E'};
    CHECK(!parse_pup(bad, pup, error));  // bad magic
    std::vector<uint8_t> small = {'S', 'L', 'B', '2'};
    CHECK(!parse_pup(small, pup, error));  // truncated header
    // Entry table claims more records than the file holds.
    std::vector<uint8_t> hdr;
    put_slb2_header(hdr, 3, 0, 100);
    CHECK(!parse_pup(hdr, pup, error));
    // Entry whose data range leaves the file.
    std::vector<uint8_t> inner = make_inner_fragment();
    inner[0x30 + 0x18] = 0xFF;  // corrupt entry 0 offset low byte
    inner[0x30 + 0x19] = 0xFF;
    inner[0x30 + 0x1A] = 0xFF;
    inner[0x30 + 0x1B] = 0xFF;
    CHECK(!parse_pup(inner, pup, error));
  }

  // --- entropy / plaintext detection ------------------------------------
  {
    std::vector<uint8_t> zeros(4096, 0);
    CHECK_EQ(shannon_entropy(zeros.data(), zeros.size()), 0.0);
    std::vector<uint8_t> all_bytes(256);
    for (int i = 0; i < 256; ++i) all_bytes[i] = static_cast<uint8_t>(i);
    double e = shannon_entropy(all_bytes.data(), all_bytes.size());
    CHECK(e > 7.99 && e < 8.01);
    std::string what;
    std::vector<uint8_t> elf = {0x7F, 'E', 'L', 'F', 2, 1, 1, 0};
    CHECK(looks_like_known_plaintext(elf.data(), elf.size(), what));
    CHECK(what == "ELF");
    std::vector<uint8_t> slb2 = {'S', 'L', 'B', '2'};
    CHECK(looks_like_known_plaintext(slb2.data(), slb2.size(), what));
    CHECK(what == "SLB2");
    std::vector<uint8_t> gz = {0x1F, 0x8B, 8, 0};
    CHECK(looks_like_known_plaintext(gz.data(), gz.size(), what));
    CHECK(what == "gzip");
    std::vector<uint8_t> random = {0x3A, 0xF1, 0x07, 0x9C, 0x55};
    CHECK(!looks_like_known_plaintext(random.data(), random.size(), what));
  }

  // --- key file loading --------------------------------------------------
  {
    Keyring keys;
    std::string error;
    // Missing file.
    CHECK(!load_key_file("/tmp/ps5emu_no_such_keys.txt", keys, error));
    // Valid file: comments, blank lines, two keys. The key bytes are
    // generated in-process (sequential test vector 0x00..0x0F) — no key
    // literal appears in this test.
    auto to_hex = [](const std::vector<uint8_t>& bytes) {
      static const char* digits = "0123456789abcdef";
      std::string out;
      for (uint8_t b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 0xF];
      }
      return out;
    };
    std::vector<uint8_t> test_key(16);
    for (int i = 0; i < 16; ++i) test_key[i] = static_cast<uint8_t>(i);
    std::string path = write_temp_key_file(
        "# test key file\n"
        "pup_container_key = " +
        to_hex(test_key) +
        "\n"
        "pup_container_iv  = 00000000000000000000000000000000\n");
    CHECK(load_key_file(path, keys, error));
    CHECK(keys.has("pup_container_key"));
    CHECK(keys.has("pup_container_iv"));
    CHECK_EQ(keys.keys.at("pup_container_key").size(), 16u);
    CHECK(keys.keys.at("pup_container_key") == test_key);
    CHECK_EQ(keys.names().size(), 2u);
    // Malformed line.
    path = write_temp_key_file("this line has no equals sign\n");
    CHECK(!load_key_file(path, keys, error));
    // Bad hex.
    path = write_temp_key_file("pup_container_key = zzzz\n");
    CHECK(!load_key_file(path, keys, error));
    // Empty file.
    path = write_temp_key_file("# only a comment\n");
    CHECK(!load_key_file(path, keys, error));
    std::remove("/tmp/ps5emu_test_keys.txt");
  }

  // --- decryption refuses without keys -----------------------------------
  {
    Keyring empty;
    std::vector<uint8_t> cipher(32, 0xAA), plain;
    std::string error;
    CHECK(!decrypt_pup_range(empty, cipher.data(), cipher.size(), plain,
                             error));
    // The refusal must name the missing key, not print any value.
    CHECK(error.find("pup_container_key") != std::string::npos);
    CHECK(error.find("00010203") == std::string::npos);
  }

#ifdef PS5EMU_HAVE_PUP_CRYPTO
  // --- AES round-trip with a throwaway test key ---------------------------
  {
    std::vector<uint8_t> key = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66,
                                0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD,
                                0xEE, 0xFF};
    std::vector<uint8_t> iv(16, 0);
    // Plaintext starts with the ELF magic so validation can recognise it.
    std::vector<uint8_t> plain = {0x7F, 'E', 'L', 'F', 2, 1, 1, 0,
                                  'h', 'e', 'l', 'l', 'o', ' ', 'p', 'u'};
    // Encrypt with OpenSSL directly (fixture only — the library is
    // decrypt-only by design).
    std::vector<uint8_t> cipher(plain.size() + 16);
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    int out_len = 0, final_len = 0;
    CHECK(EVP_EncryptInit_ex(ctx, EVP_aes_128_cbc(), nullptr, key.data(),
                             iv.data()) == 1);
    CHECK(EVP_EncryptUpdate(ctx, cipher.data(), &out_len, plain.data(),
                            static_cast<int>(plain.size())) == 1);
    CHECK(EVP_EncryptFinal_ex(ctx, cipher.data() + out_len, &final_len) ==
          1);
    EVP_CIPHER_CTX_free(ctx);
    cipher.resize(static_cast<size_t>(out_len + final_len));

    Keyring keys;
    keys.keys["pup_container_key"] = key;
    keys.keys["pup_container_iv"] = iv;
    std::vector<uint8_t> decrypted;
    std::string error;
    CHECK(decrypt_pup_range(keys, cipher.data(), cipher.size(), decrypted,
                            error));
    CHECK(decrypted == plain);
    std::string what;
    CHECK(looks_like_known_plaintext(decrypted.data(), decrypted.size(),
                                     what));
    CHECK(what == "ELF");
    // Wrong key must fail validation (bad padding or wrong plaintext).
    Keyring wrong = keys;
    wrong.keys["pup_container_key"][0] ^= 0xFF;
    CHECK(!decrypt_pup_range(wrong, cipher.data(), cipher.size(), decrypted,
                             error));
  }

  // --- zlib round-trip -----------------------------------------------------
  {
    const std::string text = "ps5emu pup test payload 1234567890";
    uLong bound = compressBound(static_cast<uLong>(text.size()));
    std::vector<uint8_t> compressed(bound);
    uLong comp_size = bound;
    CHECK(compress(compressed.data(), &comp_size,
                   reinterpret_cast<const Bytef*>(text.data()),
                   static_cast<uLong>(text.size())) == Z_OK);
    std::vector<uint8_t> out;
    std::string error;
    CHECK(zlib_decompress(compressed.data(), comp_size, text.size(), out,
                          error));
    CHECK(out.size() == text.size());
    CHECK(std::memcmp(out.data(), text.data(), text.size()) == 0);
    // Wrong expected size must fail.
    CHECK(!zlib_decompress(compressed.data(), comp_size, text.size() + 1,
                           out, error));
  }
#endif

  return finish("test_pup");
}
