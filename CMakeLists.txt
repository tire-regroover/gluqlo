cmake_minimum_required(VERSION 3.16)
project(gluqlo C CXX)

# Alternate build system for the Makefile. The Makefile remains the way to build on
# Linux, macOS and Windows/MSYS2; this file exists mainly so the Android port can be
# built with the NDK's CMake toolchain (see android/ and dev/android/README.md).
#
#   desktop:  cmake -B build -G Ninja && cmake --build build
#   android:  dev/android/build_native.sh

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(GLUQLO_SOURCES
  src/gluqlo.c
  src/gfx_primitives.c
  src/scene_core.c
  src/ships_battles.c
  src/hill_events_01.c
  src/hill_events_02.c
  src/sky_events_01.c
  src/sky_events_02.c
  src/backdrop.c
  src/clock_render.c
  src/scene_gallery.c
  src/life_gallery.c
  src/retro_gallery.c
  src/fish_gallery.c
  src/fish_photo.c
  src/moon_gallery.c
  src/i18n.c
  src/effect_info.c
  src/menu.c
  src/trees_2d.c
  src/trees_3d.c
  src/trees_gallery.c
)

# The .c files use C++ features (bool, mixed declarations), exactly as the Makefile
# compiles them with -x c++.
set_source_files_properties(${GLUQLO_SOURCES} PROPERTIES LANGUAGE CXX)

if(ANDROID)
  # Android: the app is a shared library whose SDL_main() is called by SDLActivity's
  # native thread. Fonts come from the APK asset tree, resolved through SDL's IO layer.
  add_library(main SHARED ${GLUQLO_SOURCES})
  # The fonts sit at the root of the APK asset tree (android/app/build.gradle syncs them
  # from ../assets). SDL resolves a relative path against internal storage and then the
  # asset system, and GetAssetPath() strips the leading "./", so "./gluqlo.ttf" reaches
  # the bundled file. The macros are C string literals, so the quotes must survive into
  # the preprocessor definition.
  target_compile_definitions(main PRIVATE
    "FONT=\"./gluqlo.ttf\""
    "DATE_FONT_PRIMARY_PATH=\"./Audiowide-Regular.ttf\""
    "DATE_FONT_PATH=\"./ChakraPetch-Bold.ttf\""
  )
  target_include_directories(main PRIVATE src)

  # SDL3 and SDL3_ttf targets normally come from android/app/jni/CMakeLists.txt, which
  # add_subdirectory()es the source trees fetched by dev/android/setup_deps.sh. If this
  # project is configured on its own, fall back to installed package configs.
  if(NOT TARGET SDL3::SDL3)
    find_package(SDL3 CONFIG REQUIRED)
  endif()
  if(NOT TARGET SDL3_ttf::SDL3_ttf)
    find_package(SDL3_ttf CONFIG REQUIRED)
  endif()
  target_link_libraries(main PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)

  # android.log is where stderr/stdout go on Android, so the diagnostics in the code
  # reach logcat without extra plumbing. jnigraphics lets src/date_android.cpp read the
  # pixels of the Bitmap that android.graphics drew for the localized date.
  target_link_libraries(main PRIVATE log jnigraphics)

  # The localized-date JNI bridge. Deliberately NOT added to GLUQLO_SOURCES: it includes
  # <jni.h> and <android/bitmap.h>, so the desktop build must never see it. target_sources
  # keeps it in the Android target only, and .cpp needs no LANGUAGE CXX property.
  target_sources(main PRIVATE src/date_android.cpp)
else()
  add_executable(gluqlo ${GLUQLO_SOURCES})
  set(GLUQLO_INSTALL_FONT_DIR "/usr/share/gluqlo" CACHE STRING "Where make install puts the fonts")
  target_compile_definitions(gluqlo PRIVATE
    "FONT=\"${GLUQLO_INSTALL_FONT_DIR}/gluqlo.ttf\""
    "DATE_FONT_PRIMARY_PATH=\"${GLUQLO_INSTALL_FONT_DIR}/Audiowide-Regular.ttf\""
    "DATE_FONT_PATH=\"${GLUQLO_INSTALL_FONT_DIR}/ChakraPetch-Bold.ttf\""
  )
  target_include_directories(gluqlo PRIVATE src)

  find_package(PkgConfig REQUIRED)
  pkg_check_modules(GLUQLO_DEPS REQUIRED sdl3 sdl3-ttf fontconfig pangocairo)
  target_include_directories(gluqlo PRIVATE ${GLUQLO_DEPS_INCLUDE_DIRS})
  target_link_directories(gluqlo PRIVATE ${GLUQLO_DEPS_LIBRARY_DIRS})
  target_link_libraries(gluqlo PRIVATE ${GLUQLO_DEPS_LIBRARIES} m)
endif()
