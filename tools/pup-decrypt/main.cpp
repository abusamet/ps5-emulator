// ps5emu-pup — PUP (PlayStation Update Package) decoder for ps5emu.
//
// Commands:
//   list    <pup>            List the SLB2 header and entry table.
//   info    <pup>            Header + entropy samples + fragment check.
//   extract <pup> --index N --out <file> [--raw]
//           Copy one entry's bytes out. Encrypted entries are refused
//           unless --raw is given (which dumps the ciphertext as-is).
//   decrypt <pup> --keys <file> --out <file> [--fragment | --index N]
//           AES-128-CBC decrypt one range using keys from a key file
//           OUTSIDE this repository. Refuses to run without --keys,
//           and refuses when the key file lacks the container key.
//           The output is validated (known-plaintext check) before it
//           is written; on failure nothing is left behind.
//
// Keys are NEVER embedded in this tool, its tests, its README, or its
// logs. Only key *names* are ever printed. See tools/pup-decrypt/README.md
// and docs/pup-format.md. No public key is currently known for the PUP
// container — see the "Blocker" section of docs/pup-format.md.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "storage/pup.h"

using namespace ps5emu::storage;

namespace {

void usage(const char* prog) {
  std::cerr
      << "Usage:\n"
      << "  " << prog << " list <pup>\n"
      << "  " << prog << " info <pup>\n"
      << "  " << prog << " extract <pup> --index N --out <file> [--raw]\n"
      << "  " << prog
      << " decrypt <pup> --keys <keyfile> --out <file> [--fragment | "
         "--index N]\n"
      << "\nKeys live in a file outside this repository, e.g. "
         "~/.config/ps5emu/keys\n"
      << "(format: \"name = hex\", one per line). This tool never embeds,\n"
      << "prints, or logs key values — only key names.\n";
}

bool read_file(const std::string& path, std::vector<uint8_t>& out,
               std::string& error) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) {
    error = "cannot open '" + path + "'";
    return false;
  }
  std::streamsize size = in.tellg();
  if (size < 0) {
    error = "cannot determine size of '" + path + "'";
    return false;
  }
  out.resize(static_cast<size_t>(size));
  in.seekg(0, std::ios::beg);
  if (!in.read(reinterpret_cast<char*>(out.data()), size)) {
    error = "failed reading '" + path + "'";
    out.clear();
    return false;
  }
  return true;
}

bool write_file(const std::string& path, const uint8_t* data, size_t size,
                std::string& error) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) {
    error = "cannot open '" + path + "' for writing";
    return false;
  }
  out.write(reinterpret_cast<const char*>(data),
            static_cast<std::streamsize>(size));
  if (!out) {
    error = "failed writing '" + path + "'";
    return false;
  }
  return true;
}

std::string hex(const uint8_t* data, size_t size) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  out.reserve(size * 2);
  for (size_t i = 0; i < size; ++i) {
    out += digits[data[i] >> 4];
    out += digits[data[i] & 0xF];
  }
  return out;
}

std::string flags_str(uint32_t flags) {
  std::string s;
  if (flags & kPupFlagCompressed) s += "compressed ";
  if (flags & kPupFlagSigned) s += "signed ";
  if (flags & kPupFlagEncrypted) s += "encrypted ";
  if (s.empty()) s = "none";
  return s;
}

int cmd_list(const PupFile& pup) {
  const Slb2Header& h = pup.header;
  std::printf("SLB2 header:\n");
  std::printf("  version:    %u\n", h.version);
  std::printf("  mode:       0x%08x\n", h.mode);
  std::printf("  file count: %u\n", h.file_count);
  std::printf("  field 0x10: 0x%016llx (unidentified, reported raw)\n",
              static_cast<unsigned long long>(h.field_0x10));
  std::printf("  field 0x18: 0x%016llx\n",
              static_cast<unsigned long long>(h.field_0x18));
  std::printf("  field 0x20: %u\n", h.field_0x20);
  std::printf("  field 0x24: 0x%08x (unidentified, reported raw)\n",
              h.field_0x24);
  if (pup.is_outer_wrapper) {
    std::printf("Outer wrapper: embedded fragment \"%s\"\n",
                pup.outer_name.c_str());
    std::printf("  fragment magic at 0x400: %s\n",
                pup.has_fragment_magic ? "0xEEF51454 (found)" : "not found");
    std::printf("  NOTE: this is the encrypted outer container. The entry\n"
                "  table inside the fragment is encrypted; use a decrypted\n"
                "  fragment (e.g. produced on a console) to list entries.\n");
    return 0;
  }
  std::printf("Decrypted fragment: %zu entries\n", pup.entries.size());
  std::printf("%-5s %-18s %-14s %-14s %-14s %s\n", "idx", "id", "comp size",
              "uncomp size", "offset", "flags");
  for (size_t i = 0; i < pup.entries.size(); ++i) {
    const PupEntry& e = pup.entries[i];
    std::printf("%-5zu 0x%016llx %-14llu %-14llu 0x%-12llx %s (%s)\n", i,
                static_cast<unsigned long long>(e.id),
                static_cast<unsigned long long>(e.compressed_size),
                static_cast<unsigned long long>(e.uncompressed_size),
                static_cast<unsigned long long>(e.data_offset),
                flags_str(e.flags).c_str(), e.name().c_str());
  }
  return 0;
}

int cmd_info(const std::string& path, const std::vector<uint8_t>& bytes,
             const PupFile& pup) {
  std::printf("File: %s (%zu bytes, %.2f GiB)\n", path.c_str(), bytes.size(),
              static_cast<double>(bytes.size()) / (1024.0 * 1024.0 * 1024.0));
  cmd_list(pup);
  std::printf("Entropy (bits/byte, ~8.0 = random/encrypted):\n");
  for (size_t off : {size_t{0}, size_t{0x1000}, size_t{0x100000}}) {
    if (off + 65536 <= bytes.size()) {
      std::printf("  @0x%08zx (64 KiB): %.3f\n", off,
                  shannon_entropy(bytes.data() + off, 65536));
    }
  }
  if (pup.is_outer_wrapper) {
    if (!pup.opaque_0x200.empty()) {
      std::printf("Opaque 16 bytes @0x200: %s (unidentified)\n",
                  hex(pup.opaque_0x200.data(), pup.opaque_0x200.size())
                      .c_str());
    }
    if (!pup.opaque_0x3e0.empty()) {
      std::printf("Opaque 32 bytes @0x3E0: %s (unidentified)\n",
                  hex(pup.opaque_0x3e0.data(), pup.opaque_0x3e0.size())
                      .c_str());
    }
    if (pup.has_fragment_magic) {
      std::printf("Inner fragment plain header (16 bytes @0x400): %s\n",
                  hex(pup.fragment_plain_header.data(),
                      pup.fragment_plain_header.size())
                      .c_str());
    }
  }
  return 0;
}

// Parse "--name value" / "--flag" options starting at argv[i].
bool get_opt(int argc, char** argv, int& i, const char* name,
             std::string& value) {
  if (std::strcmp(argv[i], name) == 0 && i + 1 < argc) {
    value = argv[++i];
    return true;
  }
  return false;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    usage(argv[0]);
    return 2;
  }
  const std::string cmd = argv[1];
  if (cmd != "list" && cmd != "info" && cmd != "extract" &&
      cmd != "decrypt") {
    std::cerr << "Unknown command: " << cmd << "\n";
    usage(argv[0]);
    return 2;
  }
  const std::string pup_path = argv[2];

  std::vector<uint8_t> bytes;
  std::string error;
  if (!read_file(pup_path, bytes, error)) {
    std::cerr << "Error: " << error << "\n";
    return 1;
  }
  PupFile pup;
  if (!parse_pup(bytes, pup, error)) {
    std::cerr << "Error: cannot parse PUP: " << error << "\n";
    return 1;
  }

  if (cmd == "list") return cmd_list(pup);
  if (cmd == "info") return cmd_info(pup_path, bytes, pup);

  // extract / decrypt option parsing.
  std::string out_path, keys_path, index_str;
  bool raw = false, fragment = false;
  for (int i = 3; i < argc; ++i) {
    if (get_opt(argc, argv, i, "--out", out_path)) continue;
    if (get_opt(argc, argv, i, "--keys", keys_path)) continue;
    if (get_opt(argc, argv, i, "--index", index_str)) continue;
    if (std::strcmp(argv[i], "--raw") == 0) {
      raw = true;
      continue;
    }
    if (std::strcmp(argv[i], "--fragment") == 0) {
      fragment = true;
      continue;
    }
    std::cerr << "Unknown option: " << argv[i] << "\n";
    usage(argv[0]);
    return 2;
  }

  if (out_path.empty()) {
    std::cerr << "Error: --out <file> is required.\n";
    return 2;
  }

  if (cmd == "extract") {
    if (pup.is_outer_wrapper) {
      std::cerr << "Error: this is the encrypted outer wrapper; it has no "
                   "extractable entries. Decrypt the fragment first (see "
                   "'decrypt --fragment'), or run this on a decrypted "
                   "fragment.\n";
      return 1;
    }
    if (index_str.empty()) {
      std::cerr << "Error: --index N is required for extract.\n";
      return 2;
    }
    size_t idx = std::stoul(index_str);
    if (idx >= pup.entries.size()) {
      std::cerr << "Error: index " << idx << " out of range ("
                << pup.entries.size() << " entries).\n";
      return 1;
    }
    const PupEntry& e = pup.entries[idx];
    if (e.encrypted() && !raw) {
      std::cerr << "Error: entry " << idx << " (" << e.name()
                << ") is flagged encrypted. Refusing to extract ciphertext "
                   "as if it were data. Use --raw to dump the raw bytes, "
                   "or 'decrypt --index "
                << idx << "' with a key file.\n";
      return 1;
    }
    if (e.compressed() && !raw) {
      std::vector<uint8_t> plain;
      if (!zlib_decompress(bytes.data() + e.data_offset, e.compressed_size,
                           e.uncompressed_size, plain, error)) {
        std::cerr << "Error: decompression failed: " << error << "\n";
        return 1;
      }
      if (!write_file(out_path, plain.data(), plain.size(), error)) {
        std::cerr << "Error: " << error << "\n";
        return 1;
      }
      std::printf("Extracted entry %zu (%s), %zu bytes (decompressed) -> %s\n",
                  idx, e.name().c_str(), plain.size(), out_path.c_str());
      return 0;
    }
    if (!write_file(out_path, bytes.data() + e.data_offset,
                    e.compressed_size, error)) {
      std::cerr << "Error: " << error << "\n";
      return 1;
    }
    std::printf("Extracted entry %zu (%s), %llu bytes%s -> %s\n", idx,
                e.name().c_str(),
                static_cast<unsigned long long>(e.compressed_size),
                raw ? " (raw ciphertext)" : "", out_path.c_str());
    return 0;
  }

  // decrypt
  if (keys_path.empty()) {
    std::cerr << "Error: refusing to decrypt without keys.\n"
              << "Decryption needs a key file supplied with --keys <file>\n"
              << "(e.g. ~/.config/ps5emu/keys). Keys are never embedded in\n"
              << "this tool. See tools/pup-decrypt/README.md.\n";
    return 2;
  }
  Keyring keys;
  if (!load_key_file(keys_path, keys, error)) {
    std::cerr << "Error: " << error << "\n";
    return 1;
  }
  std::printf("Loaded key file '%s' (%zu key(s):", keys_path.c_str(),
              keys.keys.size());
  for (const auto& name : keys.names()) std::printf(" %s", name.c_str());
  std::printf("). Key values are never printed.\n");

  const uint8_t* ciphertext = nullptr;
  size_t cipher_size = 0;
  std::string target;
  if (fragment) {
    if (!pup.is_outer_wrapper || !pup.has_fragment_magic) {
      std::cerr << "Error: --fragment needs an outer wrapper with an inner "
                   "fragment at 0x400.\n";
      return 1;
    }
    ciphertext = bytes.data() + kOuterFragmentOffset;
    cipher_size = bytes.size() - kOuterFragmentOffset;
    target = "outer fragment (offset 0x400 to end of file)";
  } else if (!index_str.empty()) {
    if (pup.is_outer_wrapper) {
      std::cerr << "Error: this is the outer wrapper; use --fragment, or "
                   "run decrypt on a decrypted fragment with --index.\n";
      return 1;
    }
    size_t idx = std::stoul(index_str);
    if (idx >= pup.entries.size()) {
      std::cerr << "Error: index " << idx << " out of range ("
                << pup.entries.size() << " entries).\n";
      return 1;
    }
    const PupEntry& e = pup.entries[idx];
    if (!e.encrypted()) {
      std::cerr << "Error: entry " << idx << " (" << e.name()
                << ") is not flagged encrypted; nothing to decrypt.\n";
      return 1;
    }
    ciphertext = bytes.data() + e.data_offset;
    cipher_size = e.compressed_size;
    target = "entry " + std::to_string(idx) + " (" + e.name() + ")";
  } else {
    std::cerr << "Error: decrypt needs --fragment or --index N.\n";
    return 2;
  }

  std::printf("Decrypting %s (%zu bytes) ...\n", target.c_str(), cipher_size);
  std::vector<uint8_t> plain;
  if (!decrypt_pup_range(keys, ciphertext, cipher_size, plain, error)) {
    std::cerr << "Decryption failed: " << error << "\n";
    return 1;
  }
  std::string what;
  if (!looks_like_known_plaintext(plain.data(), plain.size(), what)) {
    std::cerr << "Decryption produced no recognisable plaintext (no ELF, "
                 "SLB2, SELF, gzip, or zlib header). The key, IV, or "
                 "algorithm does not match this firmware. Nothing was "
                 "written.\n";
    return 1;
  }
  if (!write_file(out_path, plain.data(), plain.size(), error)) {
    std::cerr << "Error: " << error << "\n";
    return 1;
  }
  std::printf("Decrypted %s -> %s (%zu bytes, starts with %s, entropy %.2f "
              "bits/byte)\n",
              target.c_str(), out_path.c_str(), plain.size(), what.c_str(),
              shannon_entropy(plain.data(),
                              std::min<size_t>(plain.size(), 65536)));
  return 0;
}
