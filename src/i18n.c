#include "i18n.h"
#include "diagnostics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <stdint.h>
#ifdef __linux__
#include <unistd.h>
#endif
#ifdef __ANDROID__
#include <SDL3/SDL.h>
#include <jni.h>
#endif

/* .mo file format: binary gettext translation file
   See: https://www.gnu.org/software/gettext/manual/gettext.html#MO-Files
*/

#define MO_MAGIC_LE 0x950412DE
#define MO_MAGIC_BE 0xDE120495

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t num_strings;
  uint32_t offset_original;
  uint32_t offset_translation;
  uint32_t hash_size;
  uint32_t offset_hash;
} MO_Header;

typedef struct {
  uint32_t length;
  uint32_t offset;
} MO_String;

static struct {
  uint8_t *data;
  size_t size;
  int is_little_endian;
  MO_Header header;
  MO_String *originals;
  MO_String *translations;
} mo_state = {NULL, 0, 1, {0}, NULL, NULL};

static uint32_t read_u32(const uint8_t *buf, int little_endian) {
  if (little_endian)
    return buf[0] | (buf[1] << 8) | (buf[2] << 16) | (buf[3] << 24);
  else
    return (buf[0] << 24) | (buf[1] << 16) | (buf[2] << 8) | buf[3];
}

static void i18n_unload(void) {
  if (mo_state.data) {
    free(mo_state.data);
    mo_state.data = NULL;
  }
  if (mo_state.originals) {
    free(mo_state.originals);
    mo_state.originals = NULL;
  }
  if (mo_state.translations) {
    free(mo_state.translations);
    mo_state.translations = NULL;
  }
  mo_state.size = 0;
}

static int i18n_load_mo(const char *path) {
#ifdef __ANDROID__
  /* fopen cannot see inside the APK; SDL's IO layer resolves relative paths
     against internal storage and then the bundled asset tree. */
  SDL_IOStream *io = SDL_IOFromFile(path, "rb");
  if (!io) return 0;
  Sint64 fsize64 = SDL_GetIOSize(io);
  if (fsize64 < 28 || fsize64 > 16 * 1024 * 1024) {
    SDL_CloseIO(io);
    return 0;
  }
  size_t fsize = (size_t)fsize64;
  uint8_t *data = (uint8_t *)malloc(fsize);
  if (!data) {
    SDL_CloseIO(io);
    return 0;
  }
  if (SDL_ReadIO(io, data, fsize) != fsize) {
    free(data);
    SDL_CloseIO(io);
    return 0;
  }
  SDL_CloseIO(io);
#else
  FILE *f = fopen(path, "rb");
  if (!f) return 0;

  fseek(f, 0, SEEK_END);
  long fsize = ftell(f);
  fseek(f, 0, SEEK_SET);

  if (fsize < 28) {
    fclose(f);
    return 0;
  }

  uint8_t *data = (uint8_t *)malloc(fsize);
  if (!data) {
    fclose(f);
    return 0;
  }

  if (fread(data, 1, fsize, f) != (size_t)fsize) {
    free(data);
    fclose(f);
    return 0;
  }
  fclose(f);
#endif

  /* Detect endianness from magic number */
  uint32_t magic = *(uint32_t *)data;
  int is_le = (magic == MO_MAGIC_LE);
  if (magic != MO_MAGIC_LE && magic != MO_MAGIC_BE) {
    free(data);
    return 0;
  }

  /* Parse header */
  MO_Header *hdr = &mo_state.header;
  hdr->magic = read_u32(data, is_le);
  hdr->version = read_u32(data + 4, is_le);
  hdr->num_strings = read_u32(data + 8, is_le);
  hdr->offset_original = read_u32(data + 12, is_le);
  hdr->offset_translation = read_u32(data + 16, is_le);
  hdr->hash_size = read_u32(data + 20, is_le);
  hdr->offset_hash = read_u32(data + 24, is_le);

  /* Validate */
  if (hdr->num_strings == 0 || hdr->offset_original + hdr->num_strings * 8 > (uint32_t)fsize ||
      hdr->offset_translation + hdr->num_strings * 8 > (uint32_t)fsize) {
    free(data);
    return 0;
  }

  /* Allocate string tables */
  MO_String *originals = (MO_String *)malloc(hdr->num_strings * sizeof(MO_String));
  MO_String *translations = (MO_String *)malloc(hdr->num_strings * sizeof(MO_String));
  if (!originals || !translations) {
    free(originals);
    free(translations);
    free(data);
    return 0;
  }

  /* Parse string tables */
  for (uint32_t i = 0; i < hdr->num_strings; i++) {
    uint32_t off_orig = hdr->offset_original + i * 8;
    uint32_t off_trans = hdr->offset_translation + i * 8;
    originals[i].length = read_u32(data + off_orig, is_le);
    originals[i].offset = read_u32(data + off_orig + 4, is_le);
    translations[i].length = read_u32(data + off_trans, is_le);
    translations[i].offset = read_u32(data + off_trans + 4, is_le);

    if (originals[i].offset + originals[i].length > (uint32_t)fsize ||
        translations[i].offset + translations[i].length > (uint32_t)fsize) {
      free(originals);
      free(translations);
      free(data);
      return 0;
    }
  }

  /* Success: install */
  i18n_unload();
  mo_state.data = data;
  mo_state.size = fsize;
  mo_state.is_little_endian = is_le;
  mo_state.originals = originals;
  mo_state.translations = translations;
  return 1;
}

/* Language override set by -lang or i18n_set_locale(); empty = use the env. */
static char lang_override[16] = "";

#ifdef __ANDROID__
/* The device locale from java.util.Locale (bionic's setlocale always yields
   "C", so the env carries nothing). Queried once through the already-attached
   SDL thread's JNI env; failures fall back to English. */
static const char *i18n_android_locale(void) {
  static char code[16] = "";
  static int resolved = 0;
  if (resolved) return code;
  resolved = 1;
  JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
  if (!env) return code;
  jclass locale_cls = env->FindClass("java/util/Locale");
  if (!locale_cls) { env->ExceptionClear(); return code; }
  jmethodID get_default = env->GetStaticMethodID(locale_cls, "getDefault", "()Ljava/util/Locale;");
  jmethodID get_language = env->GetMethodID(locale_cls, "getLanguage", "()Ljava/lang/String;");
  if (!get_default || !get_language) { env->ExceptionClear(); return code; }
  jobject locale = env->CallStaticObjectMethod(locale_cls, get_default);
  if (!locale) { env->ExceptionClear(); return code; }
  jstring lang = (jstring)env->CallObjectMethod(locale, get_language);
  if (lang) {
    const char *utf = env->GetStringUTFChars(lang, NULL);
    if (utf) {
      size_t n = 0;
      while (n < 3 && utf[n] >= 'a' && utf[n] <= 'z') n++;
      if (n >= 2) {
        memcpy(code, utf, n);
        code[n] = '\0';
      }
      env->ReleaseStringUTFChars(lang, utf);
    }
    env->DeleteLocalRef(lang);
  } else {
    env->ExceptionClear();
  }
  env->DeleteLocalRef(locale);
  return code;
}
#endif

static const char *i18n_get_locale_code(void) {
  /* Extract language code from the locale (e.g., "fr_FR.UTF-8" -> "fr").
     Precedence: explicit override, then GLUQLO_LANG, then the same order as
     setlocale(LC_ALL, ""): LC_ALL, LC_MESSAGES, LANG (LANGUAGE first if set,
     like gettext). Not cached: i18n_set_locale() can change it at runtime. */
  if (lang_override[0]) return lang_override;

#ifdef __ANDROID__
  const char *env_lang = getenv("GLUQLO_LANG");
  if (env_lang && *env_lang) {
    static char env_code[16];
    size_t n = 0;
    while (n < 3 && env_lang[n] >= 'a' && env_lang[n] <= 'z') n++;
    if (n >= 2) {
      memcpy(env_code, env_lang, n);
      env_code[n] = '\0';
      return env_code;
    }
  }
  const char *android_code = i18n_android_locale();
  return android_code[0] ? android_code : "en";
#else
  const char *locale = getenv("GLUQLO_LANG");
  if (!locale || !*locale) locale = getenv("LC_ALL");
  if (!locale || !*locale) locale = getenv("LC_MESSAGES");
  if (!locale || !*locale) locale = getenv("LANGUAGE");
  if (!locale || !*locale) locale = getenv("LANG");
  if (!locale || !*locale) return "en";

  /* LANGUAGE may be a colon-separated priority list ("fr:en"); take the first.
     Copy the leading language letters (2-3, e.g. "fr", "pt", "fil"). */
  static char lang_code[16];
  size_t n = 0;
  while (n < 3 && locale[n] >= 'a' && locale[n] <= 'z') n++;
  if (n < 2) return "en";
  memcpy(lang_code, locale, n);
  lang_code[n] = '\0';
  return lang_code;
#endif
}

/* Directory of the running executable, so a build-tree binary finds its
   translations/ no matter what the working directory is (e.g. launched from
   a desktop file or another directory on Arch). Empty if not resolvable. */
static const char *i18n_exe_dir(void) {
  static char dir[512];
  static int resolved = 0;
  if (!resolved) {
    resolved = 1;
#ifdef __linux__
    ssize_t n = readlink("/proc/self/exe", dir, sizeof(dir) - 1);
    if (n > 0) {
      dir[n] = '\0';
      char *slash = strrchr(dir, '/');
      if (slash) *slash = '\0';
      else dir[0] = '\0';
    } else {
      dir[0] = '\0';
    }
#else
    dir[0] = '\0';
#endif
  }
  return dir;
}

void i18n_init(void) {
  const char *lang = i18n_get_locale_code();

  /* Only load non-English locales */
  if (strcmp(lang, "en") == 0 || strcmp(lang, "C") == 0) return;

  /* Search order: explicit GLUQLO_LOCALEDIR, system installs, then the
     build tree — relative to the cwd AND relative to the executable. */
  char path_buffer[1024];
#ifdef __ANDROID__
  /* Catalogues ship at the root of the APK asset tree (syncGluqloAssets);
     SDL resolves "./fr.mo" against internal storage, then the assets. */
  snprintf(path_buffer, sizeof(path_buffer), "./%s.mo", lang);
  if (i18n_load_mo(path_buffer)) return;
#endif
  const char *env_dir = getenv("GLUQLO_LOCALEDIR");
  if (env_dir && *env_dir) {
    snprintf(path_buffer, sizeof(path_buffer), "%s/%s.mo", env_dir, lang);
    if (i18n_load_mo(path_buffer)) return;
  }
  const char *paths[] = {
      "/usr/share/gluqlo/locale/%s.mo",       /* System install */
      "/usr/local/share/gluqlo/locale/%s.mo", /* Local install */
      "translations/%s.mo",                   /* Development, from repo root */
  };
  for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
    snprintf(path_buffer, sizeof(path_buffer), paths[i], lang);
    if (i18n_load_mo(path_buffer)) return;
  }
  const char *exe_dir = i18n_exe_dir();
  if (exe_dir[0]) {
    snprintf(path_buffer, sizeof(path_buffer), "%s/translations/%s.mo", exe_dir, lang);
    if (i18n_load_mo(path_buffer)) return;
  }
  /* A non-English locale was requested but no catalogue was found: say so
     once on stderr instead of silently falling back to English. */
  diagnostic_warning(i18n("No translation file found for '%s'; using English. "
                          "Run from the build directory or set GLUQLO_LOCALEDIR.\n"), lang);
}

void i18n_cleanup(void) { i18n_unload(); }

void i18n_set_locale(const char *locale) {
  /* Accept a full locale ("fr_FR.UTF-8") or a bare language ("fr"); store the
     language code as the override so it wins over the environment. NULL or
     "en"/"C" clears the override and unloads any catalogue. */
  if (locale && *locale) {
    size_t n = 0;
    while (n < 3 && locale[n] >= 'a' && locale[n] <= 'z') n++;
    if (n >= 2) {
      memcpy(lang_override, locale, n);
      lang_override[n] = '\0';
    } else {
      lang_override[0] = '\0';
    }
  } else {
    lang_override[0] = '\0';
  }
  i18n_unload();
  i18n_init();
}

const char *i18n(const char *key) {
  if (!key || !mo_state.data || mo_state.header.num_strings == 0) return key;

  /* Linear search for the key (simple but adequate for ~100 strings).
     For larger catalogs, a hash-based lookup would be better. */
  for (uint32_t i = 0; i < mo_state.header.num_strings; i++) {
    MO_String *orig = &mo_state.originals[i];
    if (orig->offset + orig->length <= mo_state.size) {
      const char *orig_str = (const char *)(mo_state.data + orig->offset);
      if (strncmp(orig_str, key, orig->length) == 0 && key[orig->length] == '\0') {
        /* Match found; return translation */
        MO_String *trans = &mo_state.translations[i];
        if (trans->offset + trans->length <= mo_state.size) {
          return (const char *)(mo_state.data + trans->offset);
        }
      }
    }
  }

  /* Fallback: return the key itself (English) */
  return key;
}
