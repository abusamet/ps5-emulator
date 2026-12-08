// GuiState tests: the whole frontend flow without SDL or ImGui.
#include <cstdio>

#include "gui/state.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu::gui;

int main() {
  // Navigation + selection.
  GuiState s;
  CHECK(s.view() == View::kLibrary);
  CHECK(!s.has_selection());
  CHECK(!s.select_game(""));
  CHECK(s.select_game("CUSA00001"));
  CHECK(s.has_selection());
  CHECK(s.selected_title_id() == "CUSA00001");
  s.set_view(View::kSettings);
  CHECK(s.view() == View::kSettings);

  // Session lifecycle: cannot start without a selection, cannot start
  // twice, pause/resume only from the right states.
  GuiState no_game;
  CHECK(!no_game.start_session());
  CHECK(s.start_session());
  CHECK(s.session() == SessionState::kRunning);
  CHECK(s.view() == View::kEmulation);  // launching switches the view
  CHECK(!s.start_session());
  CHECK(s.pause_session());
  CHECK(s.session() == SessionState::kPaused);
  CHECK(!s.pause_session());
  CHECK(s.resume_session());
  CHECK(s.session() == SessionState::kRunning);
  s.finish_session(true);
  CHECK(s.session() == SessionState::kFaulted);
  s.stop_session();
  CHECK(s.session() == SessionState::kIdle);
  CHECK(!s.pause_session());
  CHECK(!s.resume_session());

  // OSD stats round-trip.
  OsdStats stats;
  stats.fps = 60.0;
  stats.steps_per_second = 123456;
  stats.total_steps = 999;
  stats.outcome = "ok";
  s.set_osd(stats);
  CHECK(s.osd().fps == 60.0);
  CHECK_EQ(s.osd().total_steps, 999u);

  // Log ring: capped at kMaxLogLines, oldest dropped first.
  for (size_t i = 0; i < GuiState::kMaxLogLines + 10; ++i) {
    s.add_log_line(LogLevel::Info, "test", "line " + std::to_string(i));
  }
  CHECK(s.log_lines().size() == GuiState::kMaxLogLines);
  CHECK(s.log_lines().front().message == "line 10");
  s.clear_log();
  CHECK(s.log_lines().empty());

  // Save slots: bounds-checked, labels stick.
  CHECK(!s.mark_slot_occupied(4, "x"));
  CHECK(!s.clear_slot(9));
  CHECK(s.mark_slot_occupied(0, "Slot 1 — 2026-12-08"));
  CHECK(s.save_slots()[0].occupied);
  CHECK(s.save_slots()[0].label == "Slot 1 — 2026-12-08");
  CHECK(s.clear_slot(0));
  CHECK(!s.save_slots()[0].occupied);

  // Binding capture.
  CHECK(!s.capturing());
  s.start_capture("Cross");
  CHECK(s.capturing());
  CHECK(s.capturing_action() == "Cross");
  s.stop_capture();
  CHECK(!s.capturing());

  // Search filter.
  s.set_search_filter("gta");
  CHECK(s.search_filter() == "gta");

  // View names are all distinct.
  CHECK(std::string(GuiState::view_name(View::kLibrary)) == "Library");
  CHECK(std::string(GuiState::view_name(View::kLog)) == "Log");

  return ps5emu_test::finish("test_gui_state");
}
