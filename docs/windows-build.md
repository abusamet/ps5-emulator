# Windows 11 build

Two ways to build `ps5emu.exe` for Windows 11 (x86-64). Both produce
statically linked executables — no MinGW or MSVC runtime DLLs needed
on the target machine.

## Option A — cross-build from Linux (MinGW-w64, verified)

Used for the v0.1.0 Windows package. Requires a Debian/Ubuntu host
(or any distro with a `mingw-w64` package).

```bash
# 1. Install the cross compiler (Debian/Ubuntu)
sudo apt-get update
sudo apt-get install -y g++-mingw-w64-x86-64 binutils-mingw-w64-x86-64

# 2. Configure with the toolchain file (tests off: the test binaries
#    are Windows executables and cannot run on the Linux host)
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-x86_64.cmake \
  -DBUILD_TESTING=OFF

# 3. Build
cmake --build build-win -j

# Result: build-win/ps5emu.exe, build-win/ps5emu_bench.exe
```

Verified 8 Dec 2026: clean build, 0 errors (one pre-existing
`-Wunused-parameter` warning in `src/compat/compatdb.cpp`, also
present on Linux). `ps5emu.exe` is a valid PE32+ x86-64 console
executable importing only `KERNEL32.dll` and `msvcrt.dll` — no
MinGW DLLs. The exe was **not** run: no Wine and no real Windows 11
machine were available in the build environment, so run it on
Windows 11 before calling it tested.

## Option B — native build on Windows (MSVC, documented, not yet run)

```powershell
# Prerequisites: Visual Studio 2022 (Desktop development with C++),
# CMake 3.20+, Python 3 (for the synthetic test ELF).
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Notes for MSVC:

- The code already has `_MSC_VER` paths where they matter:
  `src/cpu/features.cpp` uses `__cpuidex`/`_xgetbv`, and
  `src/gpu/capabilities.cpp` probes Vulkan with
  `LoadLibraryA`/`GetProcAddress` (`vulkan-1.dll`).
- `src/common/log.cpp` uses `localtime_s` on Windows.
- C++20, `/std:c++20`. LTO (`PS5EMU_ENABLE_LTO`) is on for Release;
  turn it off with `-DPS5EMU_ENABLE_LTO=OFF` if link times hurt.

## Why no code changes were needed

The port was already mostly done before this build: the only
platform-specific code is the Vulkan loader probe
(`src/gpu/capabilities.cpp`, Linux `dlopen` / Windows
`LoadLibraryA`) and the CPU feature detection
(`src/cpu/features.cpp`, MSVC intrinsics / GCC `<cpuid.h>` +
inline asm — both work under MinGW-w64 GCC). Everything else is
standard C++20 (`std::filesystem`, `std::thread`, `std::fstream`).

## Packaging a release zip

```bash
# After the cross-build above:
mkdir -p pkg/ps5emu-v0.1.0-windows-x86_64
cp build-win/ps5emu.exe build-win/ps5emu_bench.exe pkg/ps5emu-v0.1.0-windows-x86_64/
cp README.md LICENSE pkg/ps5emu-v0.1.0-windows-x86_64/
# + a short WINDOWS-README.txt (how to run on Windows 11)
cd pkg && zip -r ps5emu-v0.1.0-windows-x86_64.zip ps5emu-v0.1.0-windows-x86_64
sha256sum ps5emu-v0.1.0-windows-x86_64.zip
```

## Troubleshooting

- `CMAKE_CXX_COMPILER ... was not found in the PATH` — the
  cross compiler is not installed, or the install did not persist
  (some sandboxes reset `/usr` between sessions; the `.deb` files
  stay in `/var/cache/apt/archives/` and can be reinstalled with
  `sudo dpkg -i /var/cache/apt/archives/*mingw*.deb`).
- `ctest` failures in a Windows build dir on Linux — expected:
  the tests are Windows binaries. Run them on Windows, or under
  Wine (`wine build-win/ps5emu.exe --help`).
- LTO link errors under MinGW — configure with
  `-DPS5EMU_ENABLE_LTO=OFF`.
