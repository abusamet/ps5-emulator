#include "compat/gta_vi.h"

namespace ps5emu::compat {

const GtaViProfile& gta_vi_profile() {
  static const GtaViProfile kProfile = {
      "PPSA38500",
      "Grand Theft Auto VI",
      CompatStatus::kNothing,
      "Logo",
      {
          {"unresolved-imports", "linker",
           "Unresolved imports stop the game at the logo",
           "KytyPS5's GTA VI log shows repeated \"Unresolved import stub "
           "called\" lines (e.g. a libSceVideoOut function); the game "
           "starts, shows the logo, and stops. One report crashes in the "
           "loading screen after pressing X with an unhandled host "
           "exception in the runtime linker (null access).",
           "NID-based import resolution for every library the game needs "
           "(PT_SCE_DYNLIBDATA parsing, relocations, TLS) plus HLE stubs "
           "for the called functions, starting with libSceVideoOut.",
           "blocked",
           "KytyPS5 issue #2587 (27 Nov 2026); pcgaming.io GTA VI status "
           "summary (Nov 2026)"},
          {"shader-translation", "gpu",
           "GNM shaders are not translated to anything the host can run",
           "GTA VI's RAGE engine issues thousands of GNM shaders. AnyPS5 "
           "reports 20-35 minutes of black screen per run while compute "
           "pipelines build one at a time, even with a warm shader cache. "
           "Without a GNM-to-SPIR-V translator plus async pipeline "
           "compilation, frames never get produced.",
           "GNM shader translator (see docs/gpu-translation.md), async "
           "shader compile pipeline, pipeline cache on disk.",
           "blocked",
           "gta6pc.buzz AnyPS5 progress (3 Dec 2026)"},
          {"syscall-hle-coverage", "kernel",
           "Most system-library functions are not implemented",
           "AnyPS5 has implemented 18,983 of 39,797 discovered PS5 system "
           "library functions (47.7%, 3 Dec 2026) and the pace collapsed "
           "after the console launch. GTA VI calls into audio, video, "
           "network, save and system services throughout; every missing "
           "function is a crash or a hang.",
           "HLE implementations one syscall at a time, starting with the "
           "functions the game's log actually calls (see "
           "docs/system.md).",
           "blocked",
           "gta6pc.buzz AnyPS5 progress (3 Dec 2026)"},
          {"streaming-memory", "memory/storage",
           "The open world needs far more memory than a PC typically has",
           "AnyPS5 runs of the 3D world use 30-55 GB of system RAM and "
           "12+ GB of VRAM; a 16 GB machine stays stuck. The RAGE engine "
           "streams the world from storage continuously, so the SSD model "
           "and page management have to keep up too.",
           "Working set reduction (real GPU memory, streaming from disk "
           "instead of pinning everything), the SSD async queue already "
           "in src/storage/ssd.cpp, and a Vulkan renderer.",
           "blocked",
           "gta6pc.buzz AnyPS5 progress (3 Dec 2026)"},
          {"audio-codecs", "audio",
           "Audio decoders are missing",
           "The KytyPS5 GTA VI log shows an AJM codec entry (MP3 decoder) "
           "among the unresolved imports. Audio is not what stops the "
           "game first, but it is on the critical path once the game "
           "loads.",
           "AJM/AT9 codec HLE in src/audio (see docs/audio.md).",
           "blocked",
           "KytyPS5 issue #2587 log excerpt (27 Nov 2026)"},
          {"no-decrypted-dump", "legal/availability",
           "There is no public decrypted PS5 dump of the game",
           "PS5 firmware 14.23 is still uncracked (Dec 2026), so there is "
           "no legitimate public path to a decrypted GTA VI dump for "
           "testing. Every 'GTA 6 PC download' circulating is fake, and "
           "fake KytyPS5/AnyPS5 repositories are distributing an "
           "infostealer (NordVPN Threat Intelligence / Bitdefender Labs, "
           "Dec 2026).",
           "Nothing the emulator can do: testers must dump a game they "
           "own from their own console. The GUI warns about fake "
           "downloads in the Compatibility view.",
           "blocked",
           "pro-gamer.gg GTA 6 emulator status (4 Dec 2026)"},
          {"frame-rate", "perf",
           "Even the furthest build is seconds per frame",
           "AnyPS5's 3D-world runs measure 0.01-0.04 FPS (30-40 seconds "
           "per frame); one run hit 29.97 FPS on loading art only, which "
           "is a picture, not gameplay. No public, repeatable test takes "
           "GTA VI through the campaign on PC.",
           "A real Vulkan renderer, the JIT (not the interpreter), and "
           "the GPU translation pipeline — the whole roadmap in "
           "docs/roadmap.md.",
           "blocked",
           "gta6.how emulation tracker (Dec 2026)"},
      },
  };
  return kProfile;
}

}  // namespace ps5emu::compat
