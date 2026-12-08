# MinGW-w64 cross toolchain — build Windows (x86-64) binaries on Linux.
#
#   cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-x86_64.cmake
#   cmake --build build-win -j
#
# Requires: g++-mingw-w64-x86_64 (Debian/Ubuntu) or the equivalent
# mingw-w64 package on your distro. No MSVC needed.
#
# The runtimes are linked statically (-static) so the produced .exe
# runs on a plain Windows 11 machine with no MinGW DLLs installed.
# The CTest suite is not run for this target: the test binaries are
# Windows executables and cannot run on the Linux build host (use
# Wine for a smoke test — see docs/windows-build.md).

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Static runtime: the .exe must not depend on libgcc/libstdc++/libwinpthread
# DLLs from the cross toolchain.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-static")
