// GUI state machine — headless-testable.
//
// Everything the ImGui frontend needs to remember lives here, with no
// SDL or ImGui dependency, so the whole flow (select a game, launch,
// pause, save/load state, switch views, capture a binding) is unit
// tested in tests/test_gui_state.cpp. src/gui/gui.cpp only renders
// this state and forwards input events to it.
//
// The emulator itself runs on the GUI thread in slices (see
// src/gui/session.h): the GUI never spawns a worker thread, so no
// locking is needed anywhere in this file.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "common/log.h"

namespace ps5emu::gui {

enum class View {
  kLibrary,     // game list
  kEmulation,   // running game: viewport + OSD + pause menu
  kSettings,    // global settings
  kControls,    // DualSense / keyboard mapping
  kCompat,      // compatibility database + GTA VI blockers
  kLog,         // log viewer
};

enum class SessionState {
  kIdle,      // nothing loaded
  kRunning,   // session loaded, stepping each frame
  kPaused,    // session loaded, stepping suspended
  kFinished,  // program halted/returned cleanly
  kFaulted,   // program faulted (bad opcode, unmapped access, ...)
};

struct OsdStats {
  double fps = 0.0;             // GUI frames per second
  double steps_per_second = 0;  // guest interpreter steps per second
  uint64_t total_steps = 0;     // guest steps executed this session
  std::string outcome;          // last step outcome, e.g. "ok", "fault"
};

struct LogLine {
  LogLevel level = LogLevel::Info;
  std::string subsystem;
  std::string message;
};

// One save-state slot per game (4 slots, like most emulators).
struct SaveSlot {
  bool occupied = false;
  std::string label;  // e.g. "Slot 1 — 2026-12-08 18:30"
};

class GuiState {
 public:
  static constexpr size_t kMaxLogLines = 500;
  static constexpr size_t kSaveSlots = 4;

  // -- navigation -------------------------------------------------------
  View view() const { return view_; }
  void set_view(View v) { view_ = v; }
  static const char* view_name(View v);

  // -- game selection ---------------------------------------------------
  const std::string& selected_title_id() const { return selected_title_id_; }
  // Returns false when the id is empty (nothing to select).
  bool select_game(const std::string& title_id);
  void clear_selection() { selected_title_id_.clear(); }
  bool has_selection() const { return !selected_title_id_.empty(); }

  // -- session ----------------------------------------------------------
  SessionState session() const { return session_; }
  // Start a session for the selected game. Fails (returns false) with
  // no selection or when a session is already running/paused.
  bool start_session();
  bool pause_session();
  bool resume_session();
  void finish_session(bool faulted);
  void stop_session();
  bool session_active() const {
    return session_ == SessionState::kRunning || session_ == SessionState::kPaused;
  }

  // -- OSD ---------------------------------------------------------------
  const OsdStats& osd() const { return osd_; }
  void set_osd(const OsdStats& stats) { osd_ = stats; }

  // -- log ring -----------------------------------------------------------
  void add_log_line(LogLevel level, const std::string& subsystem,
                    const std::string& message);
  const std::vector<LogLine>& log_lines() const { return log_lines_; }
  void clear_log() { log_lines_.clear(); }

  // -- save slots ---------------------------------------------------------
  const std::array<SaveSlot, kSaveSlots>& save_slots() const { return slots_; }
  // Returns false for an out-of-range slot.
  bool mark_slot_occupied(size_t slot, const std::string& label);
  bool clear_slot(size_t slot);
  void reset_slots() { slots_ = {}; }

  // -- controller binding capture ----------------------------------------
  // When set, the next key/button pressed is captured as the binding for
  // this action instead of being handled normally.
  const std::string& capturing_action() const { return capturing_action_; }
  void start_capture(const std::string& action) { capturing_action_ = action; }
  void stop_capture() { capturing_action_.clear(); }
  bool capturing() const { return !capturing_action_.empty(); }

  // -- library search ------------------------------------------------------
  const std::string& search_filter() const { return search_filter_; }
  void set_search_filter(const std::string& f) { search_filter_ = f; }

 private:
  View view_ = View::kLibrary;
  std::string selected_title_id_;
  SessionState session_ = SessionState::kIdle;
  OsdStats osd_;
  std::vector<LogLine> log_lines_;
  std::array<SaveSlot, kSaveSlots> slots_{};
  std::string capturing_action_;
  std::string search_filter_;
};

}  // namespace ps5emu::gui
