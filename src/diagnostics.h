#ifndef GLUQLO_DIAGNOSTICS_H
#define GLUQLO_DIAGNOSTICS_H

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

static inline bool diagnostic_color_enabled(void) {
  const char *no_color = getenv("NO_COLOR");
  const char *term = getenv("TERM");
  if ((no_color && *no_color) || (term && strcmp(term, "dumb") == 0)) return false;
#ifdef _WIN32
  if (!_isatty(_fileno(stderr))) return false;
  HANDLE console = (HANDLE)_get_osfhandle(_fileno(stderr));
  DWORD mode;
  if (!GetConsoleMode(console, &mode)) return false;
  return (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) ||
         SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
  return isatty(fileno(stderr)) != 0;
#endif
}

static inline void diagnostic_write(const char *color, const char *format, va_list args) {
  bool colored = diagnostic_color_enabled();
  if (colored) fputs(color, stderr);
  vfprintf(stderr, format, args);
  if (colored) fputs("\033[0m", stderr);
}

static inline void diagnostic_error(const char *format, ...) {
  va_list args;
  va_start(args, format);
  diagnostic_write("\033[31m", format, args);
  va_end(args);
}

static inline void diagnostic_warning(const char *format, ...) {
  va_list args;
  va_start(args, format);
  diagnostic_write("\033[33m", format, args);
  va_end(args);
}

#endif
