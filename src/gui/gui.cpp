#include "gui/gui.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include <SDL.h>
#include <SDL_opengl.h>

#include "common/log.h"
#include "compat/gta_vi.h"
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"

namespace ps5emu::gui {
namespace {

namespace fs = std::filesystem;

std::string now_label() {
  std::time_t t = std::time(nullptr);
  std::tm tm{};
  localtime_r(&t, &tm);
  char buf[64];
  std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm);
  return buf;
}

const char* status_label(compat::CompatStatus s) {
  return compat::status_name(s);
}

}  // namespace

Gui::Gui(Config cfg, GuiSettings settings, int max_frames)
    : cfg_(std::move(cfg)),
      settings_(std::move(settings)),
      pergame_(settings_.user_dir),
      max_frames_(max_frames) {}

bool Gui::init(std::string& error) {
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
    error = std::string("SDL_Init failed: ") + SDL_GetError();
    return false;
  }

  // Prefer OpenGL 3.3 core; fall back to SDL_Renderer if the GL
  // context cannot be created (headless / driver-less machines).
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

  window_ = SDL_CreateWindow("ps5emu — PlayStation 5 emulator (research build)",
                             SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
                             SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                                 SDL_WINDOW_ALLOW_HIGHDPI);
  if (!window_) {
    error = std::string("SDL_CreateWindow failed: ") + SDL_GetError();
    SDL_Quit();
    return false;
  }

  gl_context_ = SDL_GL_CreateContext(window_);
  if (gl_context_) {
    use_gl_ = true;
    SDL_GL_MakeCurrent(window_, gl_context_);
    SDL_GL_SetSwapInterval(settings_.vsync ? 1 : 0);
  } else {
    use_gl_ = false;
    PS5EMU_LOG(Warn, "gui",
               std::string("OpenGL context failed (") + SDL_GetError() +
                   "); falling back to SDL_Renderer");
    renderer_ = SDL_CreateRenderer(
        window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
      renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer_) {
      error = std::string("SDL_CreateRenderer failed: ") + SDL_GetError();
      SDL_DestroyWindow(window_);
      SDL_Quit();
      return false;
    }
  }

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ImGui::StyleColorsDark();

  if (use_gl_) {
    ImGui_ImplSDL2_InitForOpenGL(window_, gl_context_);
    ImGui_ImplOpenGL3_Init("#version 330 core");
  } else {
    ImGui_ImplSDL2_InitForSDLRenderer(window_, renderer_);
    ImGui_ImplSDLRenderer2_Init(renderer_);
  }

  // Log lines go to the in-app log viewer as well as stderr.
  set_log_sink([this](LogLevel level, const std::string& subsystem,
                      const std::string& message) {
    state_.add_log_line(level, subsystem, message);
  });

  // Compatibility database: user copy first, bundled copy as fallback.
  std::string db_error;
  std::string user_db = (fs::path(settings_.user_dir) / "compat.tsv").string();
  if (!compat_.load(user_db, db_error) || compat_.size() == 0) {
    compat_.load("data/compat.tsv", db_error);
  }
  // GTA VI is always present, even without a database file.
  const auto& gta = compat::gta_vi_profile();
  if (!compat_.find(gta.title_id)) {
    compat_.upsert(compat::CompatEntry{gta.title_id, gta.title, gta.ps5emu_status,
                                       "1.00",
                                       "Best public status: Logo (KytyPS5). See "
                                       "docs/gta-vi-compatibility.md"});
  }

  rescan_library();
  running_ = true;
  return true;
}

void Gui::shutdown() {
  if (use_gl_) {
    ImGui_ImplOpenGL3_Shutdown();
  } else {
    ImGui_ImplSDLRenderer2_Shutdown();
  }
  ImGui_ImplSDL2_Shutdown();
  ImGui::DestroyContext();
  if (gl_context_) SDL_GL_DeleteContext(gl_context_);
  if (renderer_) SDL_DestroyRenderer(renderer_);
  if (window_) SDL_DestroyWindow(window_);
  SDL_Quit();
  set_log_sink(nullptr);
}

void Gui::rescan_library() {
  std::string dir = settings_.game_dir.empty() ? cfg_.game_dir : settings_.game_dir;
  library_.clear();
  if (!dir.empty()) library_.scan(dir);
}

bool Gui::launch_selected() {
  launch_error_.clear();
  if (!state_.has_selection()) {
    launch_error_ = "no game selected";
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  const frontend::GameEntry* game = nullptr;
  for (const auto& g : library_.games()) {
    if (g.title_id == state_.selected_title_id()) { game = &g; break; }
  }
  if (!game) {
    launch_error_ = "selected game is not in the library";
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  fs::path eboot = fs::path(game->path) / "eboot.bin";
  if (!fs::exists(eboot)) {
    launch_error_ = "no eboot.bin in " + game->path;
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  std::string error;
  if (!session_.load_elf(eboot.string(), error)) {
    launch_error_ = "failed to load " + eboot.string() + ": " + error;
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  // Per-game overrides for this title.
  pergame_loaded_ = pergame_.load(state_.selected_title_id(), pergame_settings_, error);
  state_.reset_slots();
  if (!state_.start_session()) {
    launch_error_ = "could not start session";
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  PS5EMU_LOG(Info, "gui", "launched " + game->title + " (" + game->title_id + ")");
  return true;
}

void Gui::step_session() {
  if (state_.session() != SessionState::kRunning) return;
  static uint64_t window_steps = 0;
  static auto window_start = std::chrono::steady_clock::now();

  SliceResult r = session_.run_slice(20000);
  window_steps += r.steps;
  if (r.outcome == SliceOutcome::kHalted) {
    state_.finish_session(false);
    PS5EMU_LOG(Info, "gui", "program halted after " +
                                 std::to_string(session_.total_steps()) + " steps");
  } else if (r.outcome == SliceOutcome::kFaulted) {
    state_.finish_session(true);
    PS5EMU_LOG(Error, "gui",
               "guest fault: " + (r.error.empty() ? "unknown fault" : r.error));
  }

  auto now = std::chrono::steady_clock::now();
  double elapsed =
      std::chrono::duration<double>(now - window_start).count();
  if (elapsed >= 0.5) {
    OsdStats stats;
    stats.fps = frame_dt_ > 0 ? 1.0 / frame_dt_ : 0.0;
    stats.steps_per_second = window_steps / elapsed;
    stats.total_steps = session_.total_steps();
    stats.outcome = r.outcome == SliceOutcome::kFaulted
                        ? "fault"
                        : (r.outcome == SliceOutcome::kHalted ? "halted" : "ok");
    state_.set_osd(stats);
    window_steps = 0;
    window_start = now;
  }
}

void Gui::poll_controller() {
  controller_name_.clear();
  controller_buttons_ = 0;
  if (SDL_NumJoysticks() <= 0) return;
  // Open the first game controller (kept open for the process lifetime
  // by SDL's controller subsystem; closed on shutdown).
  static SDL_GameController* pad = nullptr;
  if (!pad) {
    if (SDL_IsGameController(0)) pad = SDL_GameControllerOpen(0);
    if (!pad) return;
  }
  controller_name_ = SDL_GameControllerName(pad);
  uint32_t bits = 0;
  for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; ++b) {
    if (SDL_GameControllerGetButton(pad, static_cast<SDL_GameControllerButton>(b))) {
      bits |= (1u << b);
    }
  }
  controller_buttons_ = bits;
}

void Gui::handle_key_for_capture(const SDL_KeyboardEvent& key) {
  if (!state_.capturing()) return;
  std::string action = state_.capturing_action();
  const char* name = SDL_GetKeyName(key.keysym.sym);
  if (name && name[0] != '\0') {
    settings_.bindings[action] = name;
    std::string error;
    std::string path =
        (fs::path(settings_.user_dir) / "gui.ini").string();
    if (!settings_.save(path, error)) {
      PS5EMU_LOG(Warn, "gui", "could not save settings: " + error);
    }
    PS5EMU_LOG(Info, "gui", "bound " + action + " to " + name);
  }
  state_.stop_capture();
}

int Gui::run() {
  uint64_t last_ticks = SDL_GetTicks64();
  int exit_code = 0;
  while (running_) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      ImGui_ImplSDL2_ProcessEvent(&ev);
      if (ev.type == SDL_QUIT) {
        running_ = false;
      } else if (ev.type == SDL_KEYDOWN && state_.capturing()) {
        handle_key_for_capture(ev.key);
      } else if (ev.type == SDL_WINDOWEVENT &&
                 ev.window.event == SDL_WINDOWEVENT_CLOSE &&
                 ev.window.windowID == SDL_GetWindowID(window_)) {
        running_ = false;
      }
    }

    uint64_t now_ticks = SDL_GetTicks64();
    frame_dt_ = (now_ticks - last_ticks) / 1000.0;
    last_ticks = now_ticks;

    step_session();
    poll_controller();

    if (use_gl_) {
      ImGui_ImplOpenGL3_NewFrame();
    } else {
      ImGui_ImplSDLRenderer2_NewFrame();
    }
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    draw_menu_bar();
    switch (state_.view()) {
      case View::kLibrary: draw_library(); break;
      case View::kEmulation: draw_emulation(); break;
      case View::kSettings: draw_settings(); break;
      case View::kControls: draw_controls(); break;
      case View::kCompat: draw_compat(); break;
      case View::kLog: draw_log(); break;
    }

    ImGui::Render();
    if (use_gl_) {
      int w = 0, h = 0;
      SDL_GL_GetDrawableSize(window_, &w, &h);
      glViewport(0, 0, w, h);
      glClearColor(0.05f, 0.05f, 0.07f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT);
      ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
      SDL_GL_SwapWindow(window_);
    } else {
      SDL_SetRenderDrawColor(renderer_, 13, 13, 18, 255);
      SDL_RenderClear(renderer_);
      ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer_);
      SDL_RenderPresent(renderer_);
    }

    ++frame_count_;
    if (max_frames_ > 0 && frame_count_ >= max_frames_) {
      running_ = false;
    }
  }

  if (max_frames_ > 0) {
    std::printf(
        "SMOKE OK: frames=%d games=%zu session=%d total_steps=%llu "
        "renderer=%s\n",
        frame_count_, library_.games().size(), static_cast<int>(state_.session()),
        static_cast<unsigned long long>(session_.total_steps()),
        use_gl_ ? "opengl" : "sdlrenderer");
  }
  return exit_code;
}

// ---------------------------------------------------------------------------
// Panels
// ---------------------------------------------------------------------------

void Gui::draw_menu_bar() {
  if (!ImGui::BeginMainMenuBar()) return;
  if (ImGui::BeginMenu("File")) {
    if (ImGui::MenuItem("Rescan library")) rescan_library();
    if (ImGui::MenuItem("Quit")) running_ = false;
    ImGui::EndMenu();
  }
  if (ImGui::BeginMenu("View")) {
    for (auto v : {View::kLibrary, View::kEmulation, View::kSettings, View::kControls,
                   View::kCompat, View::kLog}) {
      if (ImGui::MenuItem(GuiState::view_name(v), nullptr,
                          state_.view() == v)) {
        state_.set_view(v);
      }
    }
    ImGui::EndMenu();
  }
  if (ImGui::BeginMenu("Help")) {
    if (ImGui::MenuItem("About")) {
      PS5EMU_LOG(Info, "gui",
                 "ps5emu 0.1.0 — PS5 emulator research build. "
                 "No game runs yet; see README.md.");
    }
    ImGui::EndMenu();
  }
  ImGui::EndMainMenuBar();
}

void Gui::draw_library() {
  ImGui::Begin("Library");
  ImGui::Text("Games in: %s",
              (settings_.game_dir.empty() ? cfg_.game_dir : settings_.game_dir).c_str());
  ImGui::SameLine();
  if (ImGui::Button("Rescan")) rescan_library();
  ImGui::InputText("Search", search_buf_, sizeof(search_buf_));
  state_.set_search_filter(search_buf_);

  if (library_.games().empty()) {
    ImGui::TextWrapped(
        "No games found. Point the game directory at a folder containing "
        "game subdirectories (each with eboot.bin or param.sfo) — see "
        "Settings > Paths. The bundled test game works with the smoke "
        "test; real games cannot run yet.");
    ImGui::End();
    return;
  }

  if (ImGui::BeginTable("games", 6,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders |
                            ImGuiTableFlags_Resizable |
                            ImGuiTableFlags_ScrollY)) {
    ImGui::TableSetupColumn("Title ID");
    ImGui::TableSetupColumn("Title");
    ImGui::TableSetupColumn("Version");
    ImGui::TableSetupColumn("Size");
    ImGui::TableSetupColumn("Status");
    ImGui::TableSetupColumn("Favourite");
    ImGui::TableHeadersRow();
    for (const auto& g : library_.games()) {
      std::string filter = state_.search_filter();
      if (!filter.empty()) {
        std::string hay = g.title_id + " " + g.title;
        std::string needle = filter;
        std::transform(hay.begin(), hay.end(), hay.begin(), ::tolower);
        std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
        if (hay.find(needle) == std::string::npos) continue;
      }
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      bool selected = state_.selected_title_id() == g.title_id;
      if (ImGui::Selectable(g.title_id.c_str(), selected,
                            ImGuiSelectableFlags_SpanAllColumns)) {
        state_.select_game(g.title_id);
      }
      if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
        launch_selected();
      }
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(g.title.c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(g.version.c_str());
      ImGui::TableNextColumn();
      ImGui::Text("%llu MiB",
                  static_cast<unsigned long long>(g.size_bytes / (1024 * 1024)));
      ImGui::TableNextColumn();
      const compat::CompatEntry* c = compat_.find(g.title_id);
      ImGui::TextUnformatted(c ? status_label(c->status) : "unknown");
      ImGui::TableNextColumn();
      bool fav = g.favourite;
      std::string fav_label = std::string(fav ? "★##fav" : "☆##fav") + g.title_id;
      if (ImGui::Button(fav_label.c_str())) {
        library_.set_favourite(g.title_id, !fav);
      }
    }
    ImGui::EndTable();
  }

  if (ImGui::Button("Launch selected game", ImVec2(220, 0))) {
    launch_selected();
  }
  if (!launch_error_.empty()) {
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", launch_error_.c_str());
  }
  ImGui::End();
}

void Gui::draw_emulation() {
  ImGui::Begin("Emulation");
  if (!state_.session_active() && state_.session() != SessionState::kFinished &&
      state_.session() != SessionState::kFaulted) {
    ImGui::TextWrapped(
        "Nothing running. Pick a game in the Library and press Launch. "
        "Note: the GPU renderer is not implemented yet, so there is no "
        "video output — the interpreter runs and the registers below show "
        "what it did.");
    ImGui::End();
    return;
  }

  draw_osd();
  draw_pause_menu();

  // Viewport placeholder: the real framebuffer lands here once the
  // Vulkan renderer exists (see docs/gpu-translation.md).
  ImVec2 avail = ImGui::GetContentRegionAvail();
  ImGui::BeginChild("viewport", ImVec2(avail.x, std::max(avail.y - 130.0f, 120.0f)),
                    true);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImVec2 p0 = ImGui::GetCursorScreenPos();
  ImVec2 p1 = ImVec2(p0.x + ImGui::GetWindowWidth(), p0.y + ImGui::GetWindowHeight());
  draw->AddRectFilled(p0, p1, IM_COL32(8, 8, 12, 255));
  ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.7f, 1.0f),
                     "No video output yet — GPU renderer not implemented.");
  ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.7f, 1.0f),
                     "Session: %s  |  steps: %llu",
                     state_.session() == SessionState::kRunning
                         ? "running"
                         : (state_.session() == SessionState::kPaused ? "paused"
                             : (state_.session() == SessionState::kFaulted ? "FAULTED"
                                                                          : "finished")),
                     static_cast<unsigned long long>(session_.total_steps()));
  ImGui::EndChild();

  // Register dump — the only "picture" the interpreter can show today.
  if (session_.total_steps() > 0) {
    const auto& r = session_.regs();
    ImGui::Text("rax=0x%llx rcx=0x%llx rdx=0x%llx rbx=0x%llx",
                static_cast<unsigned long long>(r.gpr[0]),
                static_cast<unsigned long long>(r.gpr[1]),
                static_cast<unsigned long long>(r.gpr[2]),
                static_cast<unsigned long long>(r.gpr[3]));
    ImGui::Text("rsp=0x%llx rbp=0x%llx rip=0x%llx rflags=0x%llx",
                static_cast<unsigned long long>(r.gpr[4]),
                static_cast<unsigned long long>(r.gpr[5]),
                static_cast<unsigned long long>(r.rip),
                static_cast<unsigned long long>(r.rflags));
  } else {
    ImGui::Text("Registers: (not started)");
  }
  ImGui::End();
}

void Gui::draw_osd() {
  const OsdStats& s = state_.osd();
  ImGui::Text("FPS: %.1f   Steps/s: %.0f   Total steps: %llu   Outcome: %s", s.fps,
              s.steps_per_second, static_cast<unsigned long long>(s.total_steps),
              s.outcome.empty() ? "-" : s.outcome.c_str());
}

void Gui::draw_pause_menu() {
  if (ImGui::Button(state_.session() == SessionState::kPaused ? "Resume" : "Pause")) {
    if (state_.session() == SessionState::kRunning) {
      state_.pause_session();
    } else if (state_.session() == SessionState::kPaused) {
      state_.resume_session();
    }
  }
  ImGui::SameLine();
  if (ImGui::Button("Stop")) {
    session_.unload();
    state_.stop_session();
    state_.set_view(View::kLibrary);
  }
  ImGui::SameLine();
  ImGui::Text("Save states:");
  for (size_t slot = 0; slot < GuiState::kSaveSlots; ++slot) {
    ImGui::SameLine();
    const auto& s = state_.save_slots()[slot];
    std::string label = "S" + std::to_string(slot + 1) + (s.occupied ? " *" : "");
    if (ImGui::Button(label.c_str())) {
      std::string error;
      if (session_.save_state(static_cast<int>(slot), settings_.user_dir, error)) {
        state_.mark_slot_occupied(slot, "Slot " + std::to_string(slot + 1) + " — " +
                                            now_label());
        PS5EMU_LOG(Info, "gui", "saved state to slot " + std::to_string(slot + 1));
      } else {
        PS5EMU_LOG(Error, "gui", "save state failed: " + error);
      }
    }
    if (ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s",
                        s.occupied ? s.label.c_str() : "Empty slot — click to save");
    }
  }
  ImGui::SameLine();
  ImGui::Text("Load:");
  for (size_t slot = 0; slot < GuiState::kSaveSlots; ++slot) {
    ImGui::SameLine();
    std::string label = "L" + std::to_string(slot + 1);
    bool enabled = state_.save_slots()[slot].occupied;
    ImGui::BeginDisabled(!enabled);
    if (ImGui::Button(label.c_str())) {
      std::string error;
      if (session_.load_state(static_cast<int>(slot), settings_.user_dir, error)) {
        PS5EMU_LOG(Info, "gui", "loaded state from slot " + std::to_string(slot + 1));
      } else {
        PS5EMU_LOG(Error, "gui", "load state failed: " + error);
      }
    }
    ImGui::EndDisabled();
  }
}

void Gui::draw_settings() {
  ImGui::Begin("Settings");
  if (ImGui::BeginTabBar("settings_tabs")) {
    if (ImGui::BeginTabItem("Graphics")) {
      ImGui::SliderInt("Resolution scale", &settings_.resolution_scale, 1, 4);
      const char* upscalers[] = {"none", "nearest", "bilinear", "fsr1", "dlss"};
      int current = static_cast<int>(settings_.upscaler);
      if (ImGui::Combo("Upscaler", &current, upscalers, 5)) {
        settings_.upscaler =
            static_cast<gpu::UpscaleMethod>(current);
      }
      if (settings_.upscaler == gpu::UpscaleMethod::kFsr1) {
        ImGui::TextWrapped("FSR 1 is not implemented yet — it needs the "
                           "FidelityFX SDK and a real renderer (see "
                           "docs/gpu-translation.md).");
      }
      if (settings_.upscaler == gpu::UpscaleMethod::kDlss) {
        ImGui::TextWrapped("DLSS needs the NVIDIA SDK and an RTX GPU, and "
                           "is off by default (see docs/dlss.md).");
      }
      ImGui::Checkbox("VSync", &settings_.vsync);
      ImGui::Checkbox("FPS unlock", &settings_.fps_unlock);
      ImGui::Checkbox("Async shader compilation", &settings_.async_shaders);
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Audio")) {
      ImGui::SliderInt("Volume", &settings_.volume, 0, 100);
      const char* backends[] = {"SDL", "none"};
      int current = settings_.audio_backend == "none" ? 1 : 0;
      if (ImGui::Combo("Backend", &current, backends, 2)) {
        settings_.audio_backend = backends[current];
      }
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Paths")) {
      char game_dir[512];
      std::snprintf(game_dir, sizeof(game_dir), "%s", settings_.game_dir.c_str());
      if (ImGui::InputText("Game directory", game_dir, sizeof(game_dir))) {
        settings_.game_dir = game_dir;
      }
      char user_dir[512];
      std::snprintf(user_dir, sizeof(user_dir), "%s", settings_.user_dir.c_str());
      if (ImGui::InputText("User directory", user_dir, sizeof(user_dir))) {
        settings_.user_dir = user_dir;
      }
      if (ImGui::Button("Rescan library")) rescan_library();
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Per-game")) {
      if (!state_.has_selection()) {
        ImGui::Text("Select a game in the Library to edit its overrides.");
      } else {
        ImGui::Text("Overrides for %s", state_.selected_title_id().c_str());
        int scale = pergame_settings_.resolution_scale;
        if (ImGui::SliderInt("Resolution scale (-1 = global)", &scale, -1, 4)) {
          pergame_settings_.resolution_scale = scale;
        }
        ImGui::Checkbox("FPS unlock (override)", &pergame_settings_.fps_unlock);
        ImGui::Checkbox("Patches enabled", &pergame_settings_.patches_enabled);
        if (ImGui::Button("Save per-game settings")) {
          std::string error;
          if (pergame_.save(state_.selected_title_id(), pergame_settings_, error)) {
            PS5EMU_LOG(Info, "gui",
                       "saved per-game settings for " + state_.selected_title_id());
          } else {
            PS5EMU_LOG(Error, "gui", "per-game save failed: " + error);
          }
        }
      }
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }
  if (ImGui::Button("Save settings")) {
    std::string error;
    if (!settings_.validate(error)) {
      PS5EMU_LOG(Error, "gui", "settings invalid: " + error);
    } else if (!settings_.save(
                   (fs::path(settings_.user_dir) / "gui.ini").string(), error)) {
      PS5EMU_LOG(Error, "gui", "could not save settings: " + error);
    } else {
      PS5EMU_LOG(Info, "gui", "settings saved");
    }
  }
  ImGui::SameLine();
  if (ImGui::Button("Reset to defaults")) {
    settings_.defaults();
  }
  ImGui::End();
}

void Gui::draw_controls() {
  ImGui::Begin("Controls");
  ImGui::Text("Controller: %s",
              controller_name_.empty() ? "(none connected)" : controller_name_.c_str());
  if (controller_buttons_ != 0) {
    ImGui::SameLine();
    ImGui::Text("live buttons: 0x%08x", controller_buttons_);
  }
  ImGui::TextWrapped(
      "Click Bind, then press a key. Bindings are saved to <user_dir>/gui.ini "
      "immediately. Keyboard only for now — a real DualSense is read through "
      "SDL's game controller API for display, and guest input wiring is "
      "still a stub (see docs/input.md).");
  if (state_.capturing()) {
    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                       "Press a key for: %s (Esc cancels)",
                       state_.capturing_action().c_str());
  }
  if (ImGui::BeginTable("bindings", 3,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders |
                            ImGuiTableFlags_Resizable)) {
    ImGui::TableSetupColumn("DualSense action");
    ImGui::TableSetupColumn("Key");
    ImGui::TableSetupColumn("");
    ImGui::TableHeadersRow();
    for (size_t i = 0; i < kBindableActionCount; ++i) {
      const std::string action = kBindableActions[i];
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(action.c_str());
      ImGui::TableNextColumn();
      auto it = settings_.bindings.find(action);
      ImGui::TextUnformatted(it == settings_.bindings.end() ? "-" : it->second.c_str());
      ImGui::TableNextColumn();
      std::string btn = "Bind##" + action;
      if (ImGui::Button(btn.c_str())) state_.start_capture(action);
    }
    ImGui::EndTable();
  }
  ImGui::End();
}

void Gui::draw_compat() {
  ImGui::Begin("Compatibility");
  auto summary = compat_.summary();
  std::string line = "Database: ";
  for (const auto& kv : summary) {
    line += kv.first + "=" + std::to_string(kv.second) + "  ";
  }
  ImGui::TextUnformatted(line.c_str());

  if (ImGui::BeginTable("compat", 4,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders |
                            ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY)) {
    ImGui::TableSetupColumn("Title ID");
    ImGui::TableSetupColumn("Title");
    ImGui::TableSetupColumn("Status");
    ImGui::TableSetupColumn("Notes");
    ImGui::TableHeadersRow();
    for (const auto& e : compat_.entries()) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(e.title_id.c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(e.title.c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(status_label(e.status));
      ImGui::TableNextColumn();
      ImGui::TextWrapped("%s", e.notes.c_str());
    }
    ImGui::EndTable();
  }

  // GTA VI blockers — the game everyone asks about.
  const auto& gta = compat::gta_vi_profile();
  if (ImGui::CollapsingHeader("Grand Theft Auto VI (PPSA38500) — blockers",
                              ImGuiTreeNodeFlags_DefaultOpen)) {
    ImGui::TextWrapped(
        "Status in ps5emu: nothing. Best public status anywhere: %s "
        "(KytyPS5, Nov 2026). No PS5 emulator in the world can play GTA "
        "VI — see docs/gta-vi-compatibility.md for sources.",
        gta.best_public_status.c_str());
    ImGui::TextWrapped(
        "Warning: every 'GTA 6 PC download' is fake. Fake KytyPS5/AnyPS5 "
        "repositories distribute an infostealer. Only download emulators "
        "from their official GitHub release pages, and only test a game "
        "you dumped from your own console.");
    for (const auto& b : gta.blockers) {
      if (ImGui::TreeNode(b.title.c_str())) {
        ImGui::Text("Subsystem: %s   Status: %s", b.subsystem.c_str(),
                    b.status.c_str());
        ImGui::TextWrapped("%s", b.description.c_str());
        ImGui::TextWrapped("Needed: %s", b.needed.c_str());
        ImGui::TextWrapped("Source: %s", b.source.c_str());
        ImGui::TreePop();
      }
    }
  }
  ImGui::End();
}

bool Gui::launch_file(const std::string& path) {
  launch_error_.clear();
  std::string error;
  if (!session_.load_elf(path, error)) {
    launch_error_ = "failed to load " + path + ": " + error;
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  state_.select_game(session_.title_id());
  pergame_loaded_ = pergame_.load(state_.selected_title_id(), pergame_settings_, error);
  state_.reset_slots();
  if (!state_.start_session()) {
    launch_error_ = "could not start session";
    PS5EMU_LOG(Error, "gui", launch_error_);
    return false;
  }
  PS5EMU_LOG(Info, "gui", "launched " + path);
  return true;
}

bool Gui::smoke_launch_first() {
  if (library_.games().empty()) return false;
  state_.select_game(library_.games().front().title_id);
  return launch_selected();
}

void Gui::draw_log() {
  ImGui::Begin("Log");
  static int level_filter = 0;  // 0 = all, 1 = info+, 2 = warn+, 3 = error
  const char* levels[] = {"All", "Info and above", "Warnings and errors", "Errors only"};
  ImGui::Combo("Level", &level_filter, levels, 4);
  ImGui::SameLine();
  if (ImGui::Button("Clear")) state_.clear_log();
  ImGui::SameLine();
  static bool autoscroll = true;
  ImGui::Checkbox("Auto-scroll", &autoscroll);

  ImGui::BeginChild("log_scroll", ImVec2(0, 0), true);
  for (const auto& line : state_.log_lines()) {
    if (level_filter == 1 && line.level < LogLevel::Info) continue;
    if (level_filter == 2 && line.level < LogLevel::Warn) continue;
    if (level_filter == 3 && line.level < LogLevel::Error) continue;
    ImVec4 color = ImVec4(0.85f, 0.85f, 0.85f, 1.0f);
    if (line.level == LogLevel::Warn) color = ImVec4(1.0f, 0.8f, 0.2f, 1.0f);
    if (line.level == LogLevel::Error) color = ImVec4(1.0f, 0.35f, 0.35f, 1.0f);
    ImGui::TextColored(color, "[%s] %s: %s", log_level_name(line.level),
                       line.subsystem.c_str(), line.message.c_str());
  }
  if (autoscroll) ImGui::SetScrollHereY(1.0f);
  ImGui::EndChild();
  ImGui::End();
}

}  // namespace ps5emu::gui
