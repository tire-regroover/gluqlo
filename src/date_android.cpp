/* JNI bridge between the native clock and the Android framework, for the localized date only.
 * Desktop equivalents cited inline: create_pango_date_layout(), render_pango_layout_surface(),
 * convert_locale_text_to_utf8() and strftime("%A, %d %B %Y") in src/clock_render.c.
 *
 * Everything here is Android-only. Including the header leaves declarations in this
 * translation unit on every platform (a TU with no declarations is ill-formed in C++), and
 * the typedef below makes that explicit for an accidental desktop compile, which then
 * produces an object file with no code in it.
 */
#include "date_android.h"

#if !defined(__ANDROID__)
typedef int gluqlo_date_android_is_android_only;
#endif

#ifdef __ANDROID__

#include <SDL3/SDL_system.h>  // SDL_GetAndroidJNIEnv(), SDL_GetAndroidActivity()
#include <android/bitmap.h>   // AndroidBitmap_getInfo(), lock/unlockPixels
#include <android/log.h>
#include <jni.h>

#include <cstring>

/* Failures are logged rather than silent: a JNI problem must be diagnosable in logcat,
 * because its only visible effect is the numeric date. Tag matches the rest of the port. */
#define DATE_WARN(...) __android_log_print(ANDROID_LOG_WARN, "gluqlo", __VA_ARGS__)
#define DATE_INFO(...) __android_log_print(ANDROID_LOG_INFO, "gluqlo", __VA_ARGS__)

static const char kDateClassName[] = "com/tireregroover/gluqlo/GluqloDate";
static const char kDateDottedName[] = "com.tireregroover.gluqlo.GluqloDate";

namespace {

/* Cached for the life of the process. This is a screensaver that outlives the activity, and
 * two global refs plus two method ids are not worth a teardown hook. The date is rendered at
 * most once a day, so the first-use cost is invisible. */
jclass g_date_class = nullptr;
jmethodID g_format_method = nullptr;
jmethodID g_render_method = nullptr;

/* NewStringUTF() and GetStringUTFChars() speak Modified UTF-8, where an astral codepoint is
 * six bytes; the C side holds plain UTF-8, where it is four. Long-date strings are built from
 * CLDR month and weekday names, all of which live in the BMP, so the two encodings are
 * byte-identical for anything that can actually reach here. Refuse the string anyway rather
 * than mangle it, so the caller falls back to the numeric date. */
bool utf8_is_basic_plane(const char *text) {
  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(text); *p != 0; p++) {
    if (*p >= 0xF0u) return false;  // lead byte of a four-byte (astral) sequence
  }
  return true;
}

/* FindClass resolves an application class through the class loader of the calling Java frame.
 * gluqlo runs on SDL's own "SDLThread", started from SDLActivity's SDLMain, so that loader is
 * the app's in practice -- SDL itself resolves org/libsdl/app classes the same way. If it ever
 * stops being true, go through the activity's ClassLoader instead of losing localization.
 * Returns a local reference; the caller owns it. */
jclass find_date_class(JNIEnv *env) {
  jclass direct = env->FindClass(kDateClassName);
  if (direct) return direct;
  env->ExceptionClear();

  // SDL_GetAndroidActivity() returns void* and, per its contract, a local reference that this
  // function must release.
  jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (!activity) {
    env->ExceptionClear();
    return nullptr;
  }

  jclass result = nullptr;
  jclass activity_class = env->GetObjectClass(activity);
  jobject loader = nullptr;
  jclass loader_class = env->FindClass("java/lang/ClassLoader");
  jstring dotted_name = nullptr;

  if (activity_class && loader_class) {
    jmethodID get_loader =
        env->GetMethodID(activity_class, "getClassLoader", "()Ljava/lang/ClassLoader;");
    loader = get_loader ? env->CallObjectMethod(activity, get_loader) : nullptr;
    if (loader) {
      jmethodID load_class =
          env->GetMethodID(loader_class, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
      dotted_name = env->NewStringUTF(kDateDottedName);
      if (load_class && dotted_name) {
        jobject loaded = env->CallObjectMethod(loader, load_class, dotted_name);
        if (loaded) result = static_cast<jclass>(loaded);
      }
    }
  }
  if (env->ExceptionCheck()) env->ExceptionClear();

  if (dotted_name) env->DeleteLocalRef(dotted_name);
  if (loader) env->DeleteLocalRef(loader);
  if (loader_class) env->DeleteLocalRef(loader_class);
  if (activity_class) env->DeleteLocalRef(activity_class);
  env->DeleteLocalRef(activity);
  return result;
}

bool cache_jni(JNIEnv *env) {
  if (g_date_class && g_format_method && g_render_method) return true;

  jclass local = find_date_class(env);
  if (!local) {
    DATE_WARN("GluqloDate not found; using the numeric date.");
    return false;
  }
  jmethodID format_method =
      env->GetStaticMethodID(local, "formatLongDate", "(IIII)Ljava/lang/String;");
  if (env->ExceptionCheck()) env->ExceptionClear();
  jmethodID render_method = env->GetStaticMethodID(
      local, "renderDate", "(Ljava/lang/String;IFI)Landroid/graphics/Bitmap;");
  if (env->ExceptionCheck()) env->ExceptionClear();

  if (!format_method || !render_method) {
    g_format_method = nullptr;
    g_render_method = nullptr;
    env->DeleteLocalRef(local);
    DATE_WARN("GluqloDate methods not found; using the numeric date.");
    return false;
  }

  jclass global = static_cast<jclass>(env->NewGlobalRef(local));
  env->DeleteLocalRef(local);
  if (!global) {
    g_format_method = nullptr;
    g_render_method = nullptr;
    DATE_WARN("NewGlobalRef(GluqloDate) failed; using the numeric date.");
    return false;
  }
  g_date_class = global;
  g_format_method = format_method;
  g_render_method = render_method;
  return true;
}

/* Copies a software android.graphics.Bitmap into a new SDL surface.
 *
 * Two things must happen here. Bitmap.Config.ARGB_8888 is stored as the bytes R,G,B,A (the NDK
 * calls it ANDROID_BITMAP_FORMAT_RGBA_8888), which read as a little-endian Uint32 is
 * 0xAABBGGRR -- *not* the 0xAARRGGBB layout the desktop cairo path reads in
 * render_pango_layout_surface(), so the pixels are taken byte by byte rather than by shifting
 * a Uint32. And android.graphics writes premultiplied alpha while SDL's ARGB8888 is straight
 * alpha, so the components are un-premultiplied with the same rounding the Pango path uses;
 * skipping that darkens every antialiased glyph edge against the outline. */
SDL_Surface *bitmap_to_surface(JNIEnv *env, jobject bitmap) {
  AndroidBitmapInfo info;
  std::memset(&info, 0, sizeof info);
  if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS) {
    DATE_WARN("AndroidBitmap_getInfo() failed; using the numeric date.");
    return nullptr;
  }
  if (info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width == 0 || info.height == 0) {
    DATE_WARN("unexpected bitmap: format %d, %u x %u", static_cast<int>(info.format),
              static_cast<unsigned>(info.width), static_cast<unsigned>(info.height));
    return nullptr;
  }

  void *pixels = nullptr;
  if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS || !pixels) {
    DATE_WARN("AndroidBitmap_lockPixels() failed; using the numeric date.");
    return nullptr;
  }

  SDL_Surface *surface =
      SDL_CreateSurface(static_cast<int>(info.width), static_cast<int>(info.height),
                        SDL_PIXELFORMAT_ARGB8888);
  if (!surface) {
    DATE_WARN("SDL_CreateSurface() failed: %s", SDL_GetError());
    AndroidBitmap_unlockPixels(env, bitmap);
    return nullptr;
  }
  if (!SDL_LockSurface(surface)) {
    DATE_WARN("SDL_LockSurface() failed: %s", SDL_GetError());
    AndroidBitmap_unlockPixels(env, bitmap);
    SDL_DestroySurface(surface);
    return nullptr;
  }

  const SDL_PixelFormatDetails *format = SDL_GetPixelFormatDetails(surface->format);
  const Uint8 *source = static_cast<const Uint8 *>(pixels);
  // info.flags only means anything from API 30; below that the platform writes the old
  // four-field struct and the memset above leaves 0, which reads as premultiplied -- the
  // right assumption for a software ARGB_8888 bitmap on every Android version.
  const bool premultiplied =
      (info.flags & ANDROID_BITMAP_FLAGS_ALPHA_MASK) != ANDROID_BITMAP_FLAGS_ALPHA_UNPREMUL;

  for (Uint32 y = 0; y < info.height; y++) {
    const Uint8 *row = source + static_cast<size_t>(y) * info.stride;
    Uint8 *destination = static_cast<Uint8 *>(surface->pixels) +
                         static_cast<size_t>(y) * surface->pitch;
    for (Uint32 x = 0; x < info.width; x++) {
      const Uint8 *pixel = row + static_cast<size_t>(x) * 4;
      Uint8 r = pixel[0];
      Uint8 g = pixel[1];
      Uint8 b = pixel[2];
      Uint8 a = pixel[3];
      if (premultiplied && a > 0 && a < 255) {
        int ur = (r * 255 + a / 2) / a;
        int ug = (g * 255 + a / 2) / a;
        int ub = (b * 255 + a / 2) / a;
        r = static_cast<Uint8>(ur > 255 ? 255 : ur);
        g = static_cast<Uint8>(ug > 255 ? 255 : ug);
        b = static_cast<Uint8>(ub > 255 ? 255 : ub);
      }
      Uint32 mapped = SDL_MapRGBA(format, nullptr, r, g, b, a);
      std::memcpy(destination + static_cast<size_t>(x) * format->bytes_per_pixel, &mapped,
                  format->bytes_per_pixel);
    }
  }

  SDL_UnlockSurface(surface);
  AndroidBitmap_unlockPixels(env, bitmap);
  SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_BLEND);
  return surface;
}

}  // namespace

extern "C" bool android_format_long_date(const struct tm *date, char *text, size_t text_size) {
  if (!date || !text || text_size == 0) return false;

  JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
  if (!env) {
    DATE_WARN("SDL_GetAndroidJNIEnv() returned NULL; using the numeric date.");
    return false;
  }
  if (!cache_jni(env)) return false;

  // tm_wday (Sunday == 0) and tm_mon (January == 0) are passed straight through; GluqloDate
  // knows which of the two java.text arrays is one-based.
  jstring result = static_cast<jstring>(env->CallStaticObjectMethod(
      g_date_class, g_format_method, static_cast<jint>(date->tm_wday),
      static_cast<jint>(date->tm_mon), static_cast<jint>(date->tm_mday),
      static_cast<jint>(date->tm_year + 1900)));
  if (env->ExceptionCheck()) {
    env->ExceptionDescribe();
    env->ExceptionClear();
    DATE_WARN("GluqloDate.formatLongDate() threw; using the numeric date.");
  }
  if (!result) {
    DATE_WARN("GluqloDate.formatLongDate() returned no string; using the numeric date.");
    return false;
  }

  const char *utf8 = env->GetStringUTFChars(result, nullptr);
  if (!utf8) {
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(result);
    DATE_WARN("GetStringUTFChars() failed on the formatted date; using the numeric date.");
    return false;
  }

  // Modified UTF-8, but the string is BMP-only by construction (see utf8_is_basic_plane()),
  // so its length is the UTF-8 length. Same rejection rule as desktop's
  // bytes_written >= text_size check in convert_locale_text_to_utf8().
  const size_t length = std::strlen(utf8);
  const bool ok = length > 0 && length < text_size;
  if (ok) {
    std::memcpy(text, utf8, length);
    text[length] = '\0';
    DATE_INFO("localized date: %s", text);
  } else if (length == 0) {
    DATE_WARN("GluqloDate.formatLongDate() returned an empty string; using the numeric date.");
  } else {
    DATE_WARN("localized date needs %zu bytes but the buffer holds %zu; using the numeric date.",
              length, text_size);
  }

  env->ReleaseStringUTFChars(result, utf8);
  env->DeleteLocalRef(result);
  return ok;
}

extern "C" SDL_Surface *android_render_date_surface(const char *utf8_text, SDL_Color color,
                                                    float pixel_size, int max_width) {
  if (!utf8_text || utf8_text[0] == '\0' || !(pixel_size > 0.0f) || max_width < 1) return nullptr;
  if (!utf8_is_basic_plane(utf8_text)) {
    DATE_WARN("date text has a codepoint outside the BMP; using the numeric date.");
    return nullptr;
  }

  JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
  if (!env) {
    DATE_WARN("SDL_GetAndroidJNIEnv() returned NULL; using the numeric date.");
    return nullptr;
  }
  if (!cache_jni(env)) return nullptr;

  jstring jtext = env->NewStringUTF(utf8_text);
  if (env->ExceptionCheck()) env->ExceptionClear();
  if (!jtext) {
    DATE_WARN("NewStringUTF() failed on the date text; using the numeric date.");
    return nullptr;
  }

  // Paint.setColor() takes one packed ARGB int. Build it in Uint32 arithmetic -- colour.a << 24
  // overflows a signed int -- and memcpy it rather than cast, which is implementation defined
  // for values above INT_MAX.
  const Uint32 argb_value = (static_cast<Uint32>(color.a) << 24) |
                            (static_cast<Uint32>(color.r) << 16) |
                            (static_cast<Uint32>(color.g) << 8) | static_cast<Uint32>(color.b);
  jint argb = 0;
  std::memcpy(&argb, &argb_value, sizeof argb);

  jobject bitmap = env->CallStaticObjectMethod(g_date_class, g_render_method, jtext, argb,
                                               static_cast<jfloat>(pixel_size),
                                               static_cast<jint>(max_width));
  if (env->ExceptionCheck()) {
    env->ExceptionDescribe();
    env->ExceptionClear();
    DATE_WARN("GluqloDate.renderDate() threw; using the numeric date.");
  }

  SDL_Surface *surface = nullptr;
  if (!bitmap) {
    // Java declined: no font on this device covers every codepoint, or the line still does not
    // fit at 55% of the requested size. Desktop returns NULL from create_pango_date_layout()
    // for the same two reasons.
    DATE_INFO("GluqloDate.renderDate() declined the date; using the numeric form.");
  } else {
    surface = bitmap_to_surface(env, bitmap);
    env->DeleteLocalRef(bitmap);
  }
  env->DeleteLocalRef(jtext);
  return surface;
}

#endif  // __ANDROID__
