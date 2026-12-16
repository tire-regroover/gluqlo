cmake_minimum_required(VERSION 3.22)

# Native entry point for the Android build. Gradle configures this file through
# android/app/build.gradle; the gluqlo sources themselves live in the repository root
# and are built by ../../../CMakeLists.txt (shared with the desktop Makefile).
#
# SDL3 and SDL3_ttf are fetched into this directory by dev/android/setup_deps.sh and are
# built from source here, because the NDK has no system copies of them. Both are linked
# statically so the APK ships a single libmain.so.

project(gluqlo_android_native)

# Everything here ends up inside libmain.so, a shared library, so every static archive
# must be position-independent. Neither SDL3 (which sets the property only on SDL3-shared)
# nor SDL3_ttf (which sets it only when SDL3_ttf itself is shared) does this for a static
# build, so set it globally before adding either subdirectory. Without it the link fails
# with "relocation R_AARCH64_ADR_PREL_PG_HI16 ... can not be used when making a shared
# object; recompile with -fPIC".
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

# SDL3_ttf needs freetype and harfbuzz. The NDK provides neither, so use SDL3_ttf's
# vendored copies (the libsdl-org forks, fetched as submodules by setup_deps.sh).
set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDLTTF_HARFBUZZ ON CACHE BOOL "" FORCE)
set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
set(SDLTTF_TESTS OFF CACHE BOOL "" FORCE)
set(SDLTTF_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(SDL)
add_subdirectory(SDL_ttf)

# The gluqlo project in the repository root. It sees ANDROID set by the NDK toolchain
# file and builds the `main` shared library that SDLActivity loads.
add_subdirectory(../../.. ${CMAKE_BINARY_DIR}/gluqlo)
