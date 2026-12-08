// Grand Theft Auto VI compatibility profile.
//
// GTA VI (title id PPSA38500, Rockstar Games, released 19 Nov 2026 on
// PS5 and Xbox Series X|S; no PC version exists) is the game most
// people ask this emulator about, so it gets a profile of its own.
// The honest status, from the public trackers (see
// docs/gta-vi-compatibility.md for sources):
//
//   - ps5emu: nothing — this emulator cannot load or run it at all.
//   - KytyPS5 (the furthest PS5 emulator, Dec 2026): "Logo" — the game
//     starts, shows the opening logo, then stops; its log shows
//     repeated "Unresolved import stub called" lines, and one report
//     crashes in the loading screen after pressing X.
//   - AnyPS5 (a relinker, not an emulator): local builds reach the 3D
//     world at 0.01-0.04 FPS with 30-55 GB of RAM.
//
// No PS5 emulator in the world can play GTA VI. This profile records
// the blockers so contributors know exactly what has to land first.
// Blockers are data, not code: the GUI's Compatibility view renders
// them, and the compat DB entry (data/compat.tsv) points at this doc.
#pragma once

#include <string>
#include <vector>

#include "compat/compatdb.h"

namespace ps5emu::compat {

// One thing standing between GTA VI and a playable state.
struct GtaViBlocker {
  std::string id;          // e.g. "unresolved-imports"
  std::string subsystem;   // emulator subsystem: "linker", "gpu", ...
  std::string title;
  std::string description;  // what fails, in plain language
  std::string needed;       // what has to be built to clear it
  std::string status;       // "blocked" | "partial" | "research"
  std::string source;       // where the evidence comes from
};

struct GtaViProfile {
  std::string title_id = "PPSA38500";
  std::string title = "Grand Theft Auto VI";
  CompatStatus ps5emu_status = CompatStatus::kNothing;
  // Best status any public PS5 emulator reports (KytyPS5, Nov 2026).
  std::string best_public_status = "Logo";
  std::vector<GtaViBlocker> blockers;
};

// The single profile instance (built once, read-only after that).
const GtaViProfile& gta_vi_profile();

}  // namespace ps5emu::compat
