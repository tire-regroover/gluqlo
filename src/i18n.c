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
  uint8_t *data = NULL;
  size_t fsize = 0;

#ifdef __ANDROID__
  /* On Android, translation files are in the APK assets directory.
     Read using SDL's IO API. */
  SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
  if (!stream) return 0;

  /* Get file size */
  Sint64 size = SDL_GetIOSize(stream);
  if (size < 28) {
    SDL_CloseIO(stream);
    return 0;
  }
  fsize = (size_t)size;

  data = (uint8_t *)malloc(fsize);
  if (!data) {
    SDL_CloseIO(stream);
    return 0;
  }

  if (SDL_ReadIO(stream, data, fsize) != (size_t)fsize) {
    free(data);
    SDL_CloseIO(stream);
    return 0;
  }
  SDL_CloseIO(stream);
#else
  /* On desktop platforms, use standard file I/O. */
  FILE *f = fopen(path, "rb");
  if (!f) return 0;

  fseek(f, 0, SEEK_END);
  long file_size = ftell(f);
  fseek(f, 0, SEEK_SET);

  if (file_size < 28) {
    fclose(f);
    return 0;
  }
  fsize = (size_t)file_size;

  data = (uint8_t *)malloc(fsize);
  if (!data) {
    fclose(f);
    return 0;
  }

  if (fread(data, 1, fsize, f) != fsize) {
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

/* Bumped every time i18n_set_locale() changes the language, so date caches
   (the clock's date texture, the retro bars' strftime lines) know to rebuild
   even when the day itself has not changed. */
static unsigned i18n_epoch = 0;

unsigned i18n_locale_epoch(void) { return i18n_epoch; }

/* -lang controls the WHOLE locale, not just the catalogue: switch LC_TIME
   (weekday/month names in every date line) and LC_CTYPE along with the UI
   strings. A bare code ("fr") is tried as-is, then with the common UTF-8
   suffixes, so it works on hosts that only generate fr_FR.UTF-8. If no
   system locale matches, the previous one stays (the date keeps its old
   language) and a warning says so once. */
static void i18n_apply_time_locale(const char *code) {
  if (!code || !*code) {
    setlocale(LC_TIME, "");
    setlocale(LC_CTYPE, "");
    return;
  }
  char candidate[32];
  const char *suffixes[] = {"", ".UTF-8", ".utf8"};
  for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++) {
    snprintf(candidate, sizeof(candidate), "%s%s", code, suffixes[i]);
    if (setlocale(LC_TIME, candidate)) {
      setlocale(LC_CTYPE, candidate);
      return;
    }
  }
  /* A bare code ("fr") also tries the language's home region, since many
     hosts only generate fr_FR.UTF-8, not fr.UTF-8. */
  if (!strchr(code, '_') && strlen(code) <= 3) {
    char upper[4];
    snprintf(upper, sizeof(upper), "%s", code);
    for (size_t i = 0; upper[i]; i++)
      if (upper[i] >= 'a' && upper[i] <= 'z') upper[i] -= 'a' - 'A';
    snprintf(candidate, sizeof(candidate), "%s_%s.UTF-8", code, upper);
    if (setlocale(LC_TIME, candidate)) {
      setlocale(LC_CTYPE, candidate);
      return;
    }
  }
  diagnostic_warning("No system locale for '%s'; the date keeps its previous language. "
                     "Generate it on the host (e.g. %s.UTF-8 in /etc/locale.gen).\n",
                     code, code);
}

/* Resolve the requested locale to a language code, and optionally a regional
   variant. "fr_CA.UTF-8" -> variant "fr_CA", base "fr"; "fr" -> base "fr",
   no variant. The loader tries the variant catalogue first, then the base,
   so fr_CA falls back to fr until a dedicated Québécois catalogue exists.
   Precedence: explicit override, then GLUQLO_LANG, then the same order as
   setlocale(LC_ALL, ""): LC_ALL, LC_MESSAGES, LANG (LANGUAGE first if set,
   like gettext). Not cached: i18n_set_locale() can change it at runtime. */
static const char *i18n_locale_string(void) {
  if (lang_override[0]) return lang_override;
  const char *locale = getenv("GLUQLO_LANG");
  if (!locale || !*locale) locale = getenv("LC_ALL");
  if (!locale || !*locale) locale = getenv("LC_MESSAGES");
  if (!locale || !*locale) locale = getenv("LANGUAGE");
  if (!locale || !*locale) locale = getenv("LANG");
  if (!locale || !*locale) return "en";
  return locale;
}

/* Copy the leading language letters (2-3, e.g. "fr", "pt", "fil") into out.
   Returns the count, or 0 if there is no valid language code. */
static size_t i18n_lang_letters(const char *locale, char *out, size_t cap) {
  size_t n = 0;
  while (n < 3 && n + 1 < cap && locale[n] >= 'a' && locale[n] <= 'z') n++;
  if (n < 2) return 0;
  memcpy(out, locale, n);
  out[n] = '\0';
  return n;
}

static const char *i18n_get_locale_code(void) {
  /* LANGUAGE may be a colon-separated priority list ("fr:en"); take the
     first entry. The base language code is what the catalogue lookup uses
     when there is no regional variant. */
  static char lang_code[16];
  const char *locale = i18n_locale_string();
  if (i18n_lang_letters(locale, lang_code, sizeof(lang_code)) == 0) return "en";
  return lang_code;
}

/* Build the regional variant code ("fr_CA") from a locale string if it
   carries a region ("fr_CA.UTF-8", "fr-CA", "fr_CA"). Returns 1 and fills
   out when present. */
static int i18n_get_variant_from(const char *locale, char *out, size_t cap) {
  char base[4];
  size_t n = i18n_lang_letters(locale, base, sizeof(base));
  if (n == 0) return 0;
  const char *p = locale + n;
  if (*p != '_' && *p != '-') return 0;
  p++;
  char region[4];
  size_t r = 0;
  while (r < 3 && r + 1 < sizeof(region) &&
         ((p[r] >= 'A' && p[r] <= 'Z') || (p[r] >= 'a' && p[r] <= 'z'))) r++;
  if (r < 2) return 0;
  memcpy(region, p, r);
  region[r] = '\0';
  /* Normalise the region to upper case, as catalogue names use fr_CA. */
  for (size_t i = 0; region[i]; i++)
    if (region[i] >= 'a' && region[i] <= 'z') region[i] -= 'a' - 'A';
  /* base <= 3 chars, region <= 3 chars: "xx_YY" fits in 8 bytes. */
  snprintf(out, cap, "%s_%s", base, region);
  return 1;
}

static int i18n_get_variant(char *out, size_t cap) {
  return i18n_get_variant_from(i18n_locale_string(), out, cap);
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

  /* A regional variant (fr_CA, fr_FR, fr_BE, …) tries its own catalogue
     first, then falls back to the base language (fr). For now every French
     variant shares the one fr catalogue — the humour carries — but a
     dedicated fr_CA can be dropped in later without touching this code. */
  char variant[16];
  int have_variant = i18n_get_variant(variant, sizeof(variant));

  /* Search order: Android assets, explicit GLUQLO_LOCALEDIR, system installs,
     then the build tree — relative to the cwd AND relative to the executable. */
  char path_buffer[1024];
#ifdef __ANDROID__
  /* On Android, translation files are in the APK assets directory.
     SDL_IOFromFile() searches relative to SDL_GetBasePath(), which on Android 3.4.22
     is "./", so "./<lang>.mo" resolves to the assets directory. */
  const char *android_paths[] = {"./%s.mo", "translations/%s.mo"};
#endif
  const char *env_dir = getenv("GLUQLO_LOCALEDIR");
  const char *paths[] = {
      "/usr/share/gluqlo/locale/%s.mo",       /* System install */
      "/usr/local/share/gluqlo/locale/%s.mo", /* Local install */
      "translations/%s.mo",                   /* Development, from repo root */
  };
  const char *exe_dir = i18n_exe_dir();
  /* Candidate catalogue names, most specific first: the regional variant
     (if any), then the base language. */
  const char *names[2];
  int name_count = 0;
  if (have_variant) names[name_count++] = variant;
  names[name_count++] = lang;
  for (int n = 0; n < name_count; n++) {
    const char *name = names[n];
#ifdef __ANDROID__
    /* Try Android asset paths first */
    for (size_t i = 0; i < sizeof(android_paths) / sizeof(android_paths[0]); i++) {
      snprintf(path_buffer, sizeof(path_buffer), android_paths[i], name);
      if (i18n_load_mo(path_buffer)) return;
    }
#endif
    if (env_dir && *env_dir) {
      snprintf(path_buffer, sizeof(path_buffer), "%s/%s.mo", env_dir, name);
      if (i18n_load_mo(path_buffer)) return;
    }
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
      snprintf(path_buffer, sizeof(path_buffer), paths[i], name);
      if (i18n_load_mo(path_buffer)) return;
    }
    if (exe_dir[0]) {
      snprintf(path_buffer, sizeof(path_buffer), "%s/translations/%s.mo", exe_dir, name);
      if (i18n_load_mo(path_buffer)) return;
    }
  }
  /* A non-English locale was requested but no catalogue was found: say so
     once on stderr instead of silently falling back to English. */
  diagnostic_warning(i18n("No translation file found for '%s'; using English. "
                          "Run from the build directory or set GLUQLO_LOCALEDIR.\n"), lang);
}

void i18n_cleanup(void) { i18n_unload(); }

void i18n_set_locale(const char *locale) {
  /* Accept a full locale ("fr_CA.UTF-8"), a regional code ("fr_CA" / "fr-CA")
     or a bare language ("fr"); store the language plus region (if present) as
     the override so it wins over the environment. The loader tries the
     regional catalogue first, then the base language. NULL or "en"/"C" clears
     the override and unloads any catalogue. The override drives the WHOLE
     locale: LC_TIME/LC_CTYPE follow it too, so every date line (clock and
     retro bars) switches language with the UI. */
  if (locale && *locale) {
    char base[16];
    size_t n = i18n_lang_letters(locale, base, sizeof(base));
    if (n >= 2) {
      char variant[16];
      if (i18n_get_variant_from(locale, variant, sizeof(variant)))
        snprintf(lang_override, sizeof(lang_override), "%s", variant);
      else
        snprintf(lang_override, sizeof(lang_override), "%s", base);
    } else {
      lang_override[0] = '\0';
    }
  } else {
    lang_override[0] = '\0';
  }
  i18n_apply_time_locale(lang_override);
  i18n_epoch++;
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
