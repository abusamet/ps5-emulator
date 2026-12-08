// GuiSettings tests: defaults, validation, INI round-trip.
#include <cstdio>
#include <filesystem>

#include "gui/settings.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu::gui;
using namespace ps5emu::gpu;
namespace fs = std::filesystem;

int main() {
  // Defaults are sane and cover every bindable action.
  GuiSettings s;
  s.defaults();
  CHECK_EQ(s.resolution_scale, 1);
  CHECK_EQ(s.volume, 80);
  CHECK(s.vsync);
  CHECK(s.audio_backend == "SDL");
  CHECK(s.bindings.size() == kBindableActionCount);
  CHECK(s.bindings["Cross"] == "Z");
  CHECK(s.bindings["DPad Up"] == "Up");

  // Validation clamps instead of failing where a clamp is safe...
  GuiSettings bad;
  bad.defaults();
  bad.resolution_scale = 99;
  bad.volume = -5;
  std::string error;
  CHECK(bad.validate(error));
  CHECK_EQ(bad.resolution_scale, 4);
  CHECK_EQ(bad.volume, 0);

  // ...but rejects what it cannot fix.
  GuiSettings bad2;
  bad2.defaults();
  bad2.audio_backend = "pulseaudio";
  CHECK(!bad2.validate(error));
  GuiSettings bad3;
  bad3.defaults();
  bad3.bindings["NotAButton"] = "Q";
  CHECK(!bad3.validate(error));
  GuiSettings bad4;
  bad4.defaults();
  bad4.bindings["Cross"] = "";
  CHECK(!bad4.validate(error));

  // INI round-trip through a temp file.
  fs::path tmp = fs::temp_directory_path() / "ps5emu_gui_settings_test.ini";
  GuiSettings written;
  written.defaults();
  written.resolution_scale = 2;
  written.upscaler = gpu::UpscaleMethod::kNearest;
  written.vsync = false;
  written.volume = 42;
  written.audio_backend = "none";
  written.game_dir = "/games";
  written.bindings["Cross"] = "Space";
  CHECK(written.save(tmp.string(), error));

  GuiSettings read;
  read.defaults();
  CHECK(read.load(tmp.string(), error));
  CHECK_EQ(read.resolution_scale, 2);
  CHECK(read.upscaler == gpu::UpscaleMethod::kNearest);
  CHECK(!read.vsync);
  CHECK_EQ(read.volume, 42);
  CHECK(read.audio_backend == "none");
  CHECK(read.game_dir == "/games");
  CHECK(read.bindings["Cross"] == "Space");
  CHECK(read.bindings["Circle"] == "X");  // untouched bindings survive

  // Missing file: defaults apply, no error.
  GuiSettings missing;
  missing.defaults();
  CHECK(missing.load("/tmp/definitely-not-here-ps5emu.ini", error));

  // Bad upscaler name in the file: rejected, not silently defaulted.
  fs::path bad_ini = fs::temp_directory_path() / "ps5emu_gui_bad.ini";
  {
    std::FILE* f = std::fopen(bad_ini.string().c_str(), "w");
    std::fputs("[graphics]\nupscaler=magic\n", f);
    std::fclose(f);
  }
  GuiSettings bad5;
  bad5.defaults();
  CHECK(!bad5.load(bad_ini.string(), error));

  fs::remove(tmp);
  fs::remove(bad_ini);
  return ps5emu_test::finish("test_gui_settings");
}
