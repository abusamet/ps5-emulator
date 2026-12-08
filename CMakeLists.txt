cmake_minimum_required(VERSION 3.20)
project(ps5emu VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
# DLSS (NVIDIA, proprietary): off by default. Turning it on requires the
# DLSS SDK (not bundled — see docs/dlss.md) and an RTX GPU at runtime.
# The build refuses to configure without DLSS_SDK_DIR so the failure is
# a clear message, not a missing-header error halfway through.
option(USE_DLSS "Enable the NVIDIA DLSS backend (requires the DLSS SDK)" OFF)
if(USE_DLSS)
  if(NOT DEFINED DLSS_SDK_DIR)
    message(FATAL_ERROR
      "USE_DLSS=ON needs -DDLSS_SDK_DIR=<path to the DLSS SDK>. "
      "The SDK is proprietary and cannot be bundled; get it from "
      "NVIDIA's developer site and see docs/dlss.md.")
  endif()
  add_compile_definitions(PS5EMU_USE_DLSS)
  include_directories(${DLSS_SDK_DIR}/include)
endif()

# Link-time optimisation: on for Release builds when the compiler
# supports it (measured: small win, kept optional so debug builds stay
# fast). See docs/performance.md for build-time numbers.
option(PS5EMU_ENABLE_LTO "Enable link-time optimisation (Release only)" ON)
if(PS5EMU_ENABLE_LTO AND CMAKE_BUILD_TYPE STREQUAL "Release")
  include(CheckIPOSupported)
  check_ipo_supported(RESULT ipo_ok OUTPUT ipo_msg)
  if(ipo_ok)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
  else()
    message(STATUS "LTO not supported: ${ipo_msg}")
  endif()
endif()

# Native CPU tuning (-march=native): off by default. It makes the
# binary unportable, so it is an explicit opt-in for local runs.
option(PS5EMU_MARCH_NATIVE "Compile for the local CPU (-march=native)" OFF)
if(PS5EMU_MARCH_NATIVE)
  add_compile_options(-march=native)
endif()

# ---------------------------------------------------------------------------
# Core library: everything except the CLI entry point, so tests can link it.
# ---------------------------------------------------------------------------
add_library(ps5emu_core
  src/common/log.cpp
  src/common/config.cpp
  src/common/threadpool.h
  src/loader/elf.cpp
  src/loader/self.cpp
  src/cpu/cpu.cpp
  src/cpu/jit.cpp
  src/cpu/features.cpp
  src/memory/memory.cpp
  src/memory/pools.cpp
  src/gpu/gpu.cpp
  src/gpu/shader.cpp
  src/gpu/upscale.cpp
  src/gpu/dlss.cpp
  src/gpu/raytracing.cpp
  src/gpu/capabilities.cpp
  src/kernel/syscall.cpp
  src/kernel/nid.cpp
  src/kernel/modules.cpp
  src/kernel/savedata.cpp
  src/kernel/trophy.cpp
  src/kernel/profile.cpp
  src/storage/pkg.cpp
  src/storage/pup.cpp
  src/storage/filesystem.cpp
  src/storage/ssd.cpp
  src/audio/audio.cpp
  src/input/dualsense.cpp
  src/frontend/gamelist.cpp
  src/frontend/pergame.cpp
  src/debugger/debugger.cpp
  src/compat/compatdb.cpp
  src/compat/patches.cpp
  src/compat/gta_vi.cpp
  src/perf/framepacing.cpp
  src/perf/savestate.cpp
)
target_include_directories(ps5emu_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
# dlopen() for the Vulkan loader probe (src/gpu/capabilities.cpp).
# CMAKE_DL_LIBS is empty on glibc >= 2.34 and "dl" on older systems.
target_link_libraries(ps5emu_core PUBLIC ${CMAKE_DL_LIBS})

# PUP decryption scaffolding (src/storage/pup.cpp) needs OpenSSL (AES) and
# zlib (segment decompression). Both are optional: when either is missing
# (e.g. the MinGW cross build) the parser still builds and the crypto
# functions report "not compiled in" instead of decrypting. See
# docs/pup-format.md.
find_package(OpenSSL QUIET)
find_package(ZLIB QUIET)
if(OpenSSL_FOUND AND ZLIB_FOUND)
  target_compile_definitions(ps5emu_core PUBLIC PS5EMU_HAVE_PUP_CRYPTO)
  target_link_libraries(ps5emu_core PUBLIC OpenSSL::Crypto ZLIB::ZLIB)
else()
  message(STATUS "PUP crypto disabled: OpenSSL or zlib not found "
                 "(parser still builds; decrypt/decompress will refuse)")
endif()

# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------
add_executable(ps5emu src/main.cpp)
target_link_libraries(ps5emu PRIVATE ps5emu_core)

# ---------------------------------------------------------------------------
# Benchmarks (not run by ctest — measurement tool, see bench/bench.cpp)
# ---------------------------------------------------------------------------
add_executable(ps5emu_bench bench/bench.cpp)
target_link_libraries(ps5emu_bench PRIVATE ps5emu_core)

# ---------------------------------------------------------------------------
# GUI frontend (Dear ImGui + SDL2 + OpenGL 3.3)
# ---------------------------------------------------------------------------
# Why this stack (see docs/gui.md): SDL2 is the dependency this
# environment already has, ImGui is MIT and vendored under
# third_party/imgui (the standard choice for emulator debug UIs), and
# the whole thing builds with the same CMake as the core. Qt would have
# been the shadPS4-style choice, but no Qt dev packages exist here.
# The GUI is optional: without SDL2/OpenGL the CLI still builds.
option(PS5EMU_BUILD_GUI "Build the ImGui graphical frontend (needs SDL2 + OpenGL)" ON)
if(PS5EMU_BUILD_GUI)
  find_package(SDL2 QUIET)
  find_package(OpenGL QUIET)
  if(NOT SDL2_FOUND OR NOT OpenGL_FOUND)
    message(WARNING
      "SDL2 or OpenGL not found — skipping ps5emu-gui (the CLI still builds). "
      "Install libsdl2-dev and libgl1-mesa-dev, then re-run CMake.")
  else()
    # Dear ImGui 1.91.9b, vendored (MIT) — see third_party/imgui/LICENSE.txt.
    add_library(imgui STATIC
      third_party/imgui/imgui.cpp
      third_party/imgui/imgui_draw.cpp
      third_party/imgui/imgui_widgets.cpp
      third_party/imgui/imgui_tables.cpp
      third_party/imgui/backends/imgui_impl_sdl2.cpp
      third_party/imgui/backends/imgui_impl_opengl3.cpp
      third_party/imgui/backends/imgui_impl_sdlrenderer2.cpp)
    target_include_directories(imgui PUBLIC
      third_party/imgui third_party/imgui/backends)
    target_link_libraries(imgui PUBLIC SDL2::SDL2 ${CMAKE_DL_LIBS})

    # GUI logic without any SDL/ImGui dependency (state machine,
    # session, settings) — unit tested without a window.
    add_library(ps5emu_gui_lib
      src/gui/state.cpp
      src/gui/session.cpp
      src/gui/settings.cpp)
    target_include_directories(ps5emu_gui_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(ps5emu_gui_lib PUBLIC ps5emu_core)

    add_executable(ps5emu-gui src/gui/main_gui.cpp src/gui/gui.cpp)
    target_link_libraries(ps5emu-gui PRIVATE
      ps5emu_gui_lib imgui SDL2::SDL2 OpenGL::GL ${CMAKE_DL_LIBS})
  endif()
endif()

# PUP decoder CLI (tools/pup-decrypt/): list/info/extract/decrypt for
# PS5 update packages. Keys are never embedded; see its README.
add_executable(ps5emu-pup tools/pup-decrypt/main.cpp)
target_link_libraries(ps5emu-pup PRIVATE ps5emu_core)

# ---------------------------------------------------------------------------
# Tests (CTest). Each test binary links the core library.
# ---------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
  foreach(test_name IN ITEMS
      test_elf test_self test_memory test_cpu test_cpu_features test_gpu
      test_dlss test_raytracing test_capabilities
      test_pkg test_pup test_patches test_savestate test_audio test_compat test_gta_vi)
    add_executable(${test_name} tests/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE ps5emu_core)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()

  # GUI-logic tests (no window needed).
  if(TARGET ps5emu_gui_lib)
    foreach(test_name IN ITEMS test_gui_state test_gui_settings)
      add_executable(${test_name} tests/${test_name}.cpp)
      target_link_libraries(${test_name} PRIVATE ps5emu_gui_lib)
      add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()
  endif()

  # Synthetic ELF for the CLI smoke test, generated by the Python tool.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_FOUND)
    add_custom_command(
      OUTPUT ${CMAKE_BINARY_DIR}/test-data/test.elf
      COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/test-data
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_test_elf.py
              --out ${CMAKE_BINARY_DIR}/test-data/test.elf
      DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_test_elf.py
      COMMENT "Generating synthetic test ELF"
    )
    add_custom_target(test_elf_file ALL
      DEPENDS ${CMAKE_BINARY_DIR}/test-data/test.elf)
    add_test(NAME cli_dump_synthetic_elf
      COMMAND ps5emu --elf ${CMAKE_BINARY_DIR}/test-data/test.elf --dump --run)

    # GUI smoke test: a one-game library (synthetic ELF as eboot.bin +
    # a real param.sfo) under a virtual display. Proves the interface
    # starts, lists the game, launches it, steps the interpreter, and
    # renders frames — all headless, no GPU needed (llvmpipe).
    if(TARGET ps5emu-gui)
      find_program(XVFBRUN xvfb-run)
      if(XVFBRUN)
        add_custom_command(
          OUTPUT ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001/eboot.bin
                 ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001/param.sfo
          COMMAND ${CMAKE_COMMAND} -E make_directory
                  ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001
          COMMAND ${Python3_EXECUTABLE}
                  ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_test_elf.py
                  --out ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001/eboot.bin
          COMMAND ${Python3_EXECUTABLE}
                  ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_test_sfo.py
                  --out ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001/param.sfo
                  --title-id CUSA00001 --title "Test Game"
          DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_test_elf.py
                  ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_test_sfo.py
          COMMENT "Generating GUI smoke-test game"
        )
        add_custom_target(gui_game_fixture ALL
          DEPENDS ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001/eboot.bin
                  ${CMAKE_BINARY_DIR}/test-data/gui-games/CUSA00001/param.sfo)
        add_test(NAME gui_smoke_test
          COMMAND ${XVFBRUN} -a $<TARGET_FILE:ps5emu-gui>
                  --smoke-test --frames 90
                  --game ${CMAKE_BINARY_DIR}/test-data/gui-games
                  --user-dir ${CMAKE_BINARY_DIR}/test-data/gui-user)
        set_tests_properties(gui_smoke_test PROPERTIES
          DEPENDS gui_game_fixture)
      endif()
    endif()
  endif()
endif()
