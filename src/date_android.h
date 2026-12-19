#ifndef GLUQLO_DATE_ANDROID_H
#define GLUQLO_DATE_ANDROID_H

/* Android-only JNI bridge for the localized date (phase 2 of the Android port).
 *
 * Desktop formats the date with strftime("%A, %d %B %Y") under the user's LC_TIME and renders
 * text the bundled face cannot draw through Pango + Fontconfig. Android has neither: bionic's
 * setlocale(LC_TIME, "") always yields "C", and the NDK ships no Pango/Cairo/Fontconfig/GLib.
 * The Java framework is the platform equivalent, so both halves go through JNI to
 * com.tireregroover.gluqlo.GluqloDate: java.text.DateFormatSymbols for the translated names
 * and android.graphics Paint/Canvas for the system-font glyph fallback.
 *
 * Both functions are expected to fail quietly. false / NULL makes render_clock() draw the
 * numeric date instead of a wrong or half-drawn one, so a JNI problem is a cosmetic
 * downgrade, never a crash.
 *
 * Only the Android target compiles the implementation (see the if(ANDROID) block in
 * CMakeLists.txt); the prototypes live here so the desktop build never sees JNI types.
 */

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes `date` as desktop's literal "%A, %d %B %Y" -- weekday, ", ", zero-padded day of
 * month, " ", month name, " ", four-digit year -- using the device locale's names, as
 * NUL-terminated UTF-8 in `text`.
 * Returns false if the JNI call fails, the string is empty, or it does not fit in
 * `text_size`; the caller then falls back to the numeric date. */
bool android_format_long_date(const struct tm *date, char *text, size_t text_size);

/* Renders `utf8_text` in bold at `pixel_size` with the system font stack, shrinking until the
 * line fits `max_width` (desktop's create_pango_date_layout() policy). Returns a new
 * SDL_Surface in SDL_PIXELFORMAT_ARGB8888 with straight alpha, or NULL if the text is empty,
 * no font on the device covers every codepoint, the line still does not fit at the minimum
 * size, or any JNI/Bitmap step fails. */
SDL_Surface *android_render_date_surface(const char *utf8_text, SDL_Color color, float pixel_size,
                                         int max_width);

#ifdef __cplusplus
}
#endif

#endif /* GLUQLO_DATE_ANDROID_H */
