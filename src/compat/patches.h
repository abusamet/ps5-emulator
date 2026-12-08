// Game patches / hacks.
//
// Emulators ship small per-game fixes for things the general emulation
// cannot handle yet: bypassing a check, unlocking the frame rate, or
// forcing a setting. shadPS4 has a patches/cheats system for this, and
// RPCS3 has one too (patch.yml). ps5emu uses a simple text format so a
// fix can be reviewed and shared in one file:
//
//   # <title_id> <game title>
//   [patch]
//   title=Unlock 60 FPS
//   author=ps5emu
//   type=byte
//   address=0x00401234
//   original=0x74
//   patched=0xEB
//
// Semantics: `address` is a guest virtual address. When the patch is
// applied, the bytes at that address are replaced by `patched` — but
// only if they currently equal `original` (a safety check so a patch
// never silently writes into the wrong build of a game). Patches are
// per-game and opt-in (per-game config: patches_enabled).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "memory/memory.h"

namespace ps5emu::compat {

enum class PatchType {
  kByte,   // one byte
  kWord,   // 2 bytes, little-endian
  kDword,  // 4 bytes, little-endian
  kQword,  // 8 bytes, little-endian
  kBytes,  // arbitrary byte sequence
};

struct Patch {
  std::string title;
  std::string author;
  uint64_t address = 0;
  PatchType type = PatchType::kByte;
  std::vector<uint8_t> original;  // expected bytes at the address
  std::vector<uint8_t> patched;   // replacement bytes
};

struct PatchFile {
  std::string title_id;
  std::string game_title;
  std::vector<Patch> patches;
};

// Parse patch text (see header comment). Returns false on error.
bool parse_patch_file(const std::string& text, PatchFile& out, std::string& error);

// Apply one patch to guest memory. Verifies `original` first; returns
// false (and writes nothing) on a mismatch or an unmapped address.
bool apply_patch(Memory& mem, const Patch& patch, std::string& error);

// Verify a patch without writing anything.
bool check_patch(const Memory& mem, const Patch& patch, std::string& error);

}  // namespace ps5emu::compat
