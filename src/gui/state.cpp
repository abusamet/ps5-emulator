#include "gui/state.h"

namespace ps5emu::gui {

const char* GuiState::view_name(View v) {
  switch (v) {
    case View::kLibrary: return "Library";
    case View::kEmulation: return "Emulation";
    case View::kSettings: return "Settings";
    case View::kControls: return "Controls";
    case View::kCompat: return "Compatibility";
    case View::kLog: return "Log";
  }
  return "?";
}

bool GuiState::select_game(const std::string& title_id) {
  if (title_id.empty()) return false;
  selected_title_id_ = title_id;
  return true;
}

bool GuiState::start_session() {
  if (selected_title_id_.empty()) return false;
  if (session_ == SessionState::kRunning || session_ == SessionState::kPaused) return false;
  session_ = SessionState::kRunning;
  view_ = View::kEmulation;
  osd_ = OsdStats{};
  return true;
}

bool GuiState::pause_session() {
  if (session_ != SessionState::kRunning) return false;
  session_ = SessionState::kPaused;
  return true;
}

bool GuiState::resume_session() {
  if (session_ != SessionState::kPaused) return false;
  session_ = SessionState::kRunning;
  return true;
}

void GuiState::finish_session(bool faulted) {
  session_ = faulted ? SessionState::kFaulted : SessionState::kFinished;
}

void GuiState::stop_session() {
  session_ = SessionState::kIdle;
  osd_ = OsdStats{};
}

void GuiState::add_log_line(LogLevel level, const std::string& subsystem,
                            const std::string& message) {
  log_lines_.push_back(LogLine{level, subsystem, message});
  if (log_lines_.size() > kMaxLogLines) {
    log_lines_.erase(log_lines_.begin(),
                     log_lines_.begin() + static_cast<std::ptrdiff_t>(
                                              log_lines_.size() - kMaxLogLines));
  }
}

bool GuiState::mark_slot_occupied(size_t slot, const std::string& label) {
  if (slot >= kSaveSlots) return false;
  slots_[slot].occupied = true;
  slots_[slot].label = label;
  return true;
}

bool GuiState::clear_slot(size_t slot) {
  if (slot >= kSaveSlots) return false;
  slots_[slot] = SaveSlot{};
  return true;
}

}  // namespace ps5emu::gui
