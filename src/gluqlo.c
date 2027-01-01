#include "gluqlo.h"
#include "gfx_primitives.h"
#include "scene_core.h"
#include "scene_gallery.h"
#include "ships_battles.h"
#include "hill_events.h"
#include "sky_events.h"
#include "backdrop.h"
#include "clock_render.h"
#include "effect_info.h"
#include "menu.h"
#include "diagnostics.h"
#include "i18n.h"

#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <stdarg.h>
#include <time.h>

#ifdef __ANDROID__
#include <SDL3/SDL_main.h>
#endif

const char *TITLE = "Gluqlo L-Space";
const int DEFAULT_WIDTH = 1024;
const int DEFAULT_HEIGHT = 768;

bool twentyfourh = false;
bool leadingzero = false;
bool fullscreen = false;
bool animate = true;
bool anykeyclose = false;
bool show_clock = true;
bool show_date = true;
bool date_user_toggled = false;
int past_h = -1, past_m = -1;
int width = DEFAULT_WIDTH;
int height = DEFAULT_HEIGHT;
static const Uint32 AMBIENT_FRAME_INTERVAL = 100;
bool profile_rendering = false;
bool show_effect_info = false;
bool info_descriptions = true;
bool info_next_event = true;

TTF_Font *font_time = NULL;
TTF_Font *font_mode = NULL;
TTF_Font *font_date = NULL;

const SDL_Color FONT_COLOR = {0xda, 0xda, 0xe2, 255};
const SDL_Color DATE_COLOR = {0xb9, 0xc6, 0xdf, 255};
const SDL_Color BACKGROUND_COLOR = {0x12, 0x14, 0x1d, 255};
const SDL_Color CARD_BORDER_COLOR = {0x37, 0x3d, 0x4e, 255};

static SDL_Window *window = NULL;
SDL_Renderer *renderer = NULL;
static RenderTarget screen_target = {NULL, DEFAULT_WIDTH, DEFAULT_HEIGHT};
RenderTarget *screen = &screen_target;
static Uint32 user_event_type = 0;
static MenuState menu;
static bool menu_open = false;
static bool applied_shuffle = false;

// Remote intruder alert, e.g. over ssh (POSIX only — Windows has no SIGUSR):
//   ssh you@clockbox 'pkill -USR1 -x gluqlo'   red alert    (retro:5)
//   ssh you@clockbox 'pkill -USR2 -x gluqlo'   yellow alert (retro:6, lower level)
// The handler only records which signal arrived; the timer callback
// (main-thread context, at most AMBIENT_FRAME_INTERVAL later) pushes a wakeup
// event, and the main loop does the sequence switch, like a menu Play.
#ifdef SIGUSR1
static volatile sig_atomic_t alert_requested = 0;  // 0 none, 5 red, 6 yellow
static Uint32 alert_event_type = 0;

static void alert_signal_handler(int sig) {
  alert_requested = sig == SIGUSR2 ? RETRO_INTRUDERS_ORANGE_KIND : RETRO_INTRUDERS_ALERT_KIND;
}
#endif

void render_application_overlay(void) {
  if (show_effect_info) effect_info_render();
  if (menu_open) menu_render(&menu);
}

Uint32 SDLCALL update_time(void *userdata, SDL_TimerID timerID, Uint32 interval) {
  (void)userdata;
  (void)timerID;
#ifdef SIGUSR1
  // A SIGUSR1/SIGUSR2 asked for an intruder alert: forward it to the main loop.
  if (alert_requested) {
    SDL_Event alert;
    SDL_zero(alert);
    alert.type = alert_event_type;
    alert.user.code = (int)alert_requested;
    alert_requested = 0;
    SDL_PushEvent(&alert);
  }
#endif
  SDL_Event e;
  SDL_Event pending_event;
  int pending = SDL_PeepEvents(&pending_event, 1, SDL_PEEKEVENT, user_event_type, user_event_type);
  if (pending < 0) {
    diagnostic_error(i18n("Unable to check pending clock events: %s\n"), SDL_GetError());
    return interval;
  }
  if (pending == 0) {
    SDL_zero(e);
    e.type = user_event_type;
    e.user.code = 0;
    e.user.data1 = NULL;
    e.user.data2 = NULL;
    if (!SDL_PushEvent(&e)) {
      diagnostic_error(i18n("Unable to queue clock event: %s\n"), SDL_GetError());
    }
  }

  return interval;
}


// Returns the value that follows option argv[*i] and advances *i, or NULL (with
// a message) if it is missing.
static const char *option_value(int argc, char **argv, int *i) {
  if (*i + 1 >= argc) {
    diagnostic_error(i18n("Option %s needs a value\n"), argv[*i]);
    return NULL;
  }
  return argv[++*i];
}


static bool parse_int_in_range(const char *text, long min, long max, long *value) {
  char *end = NULL;
  errno = 0;
  long parsed = strtol(text, &end, 0);
  if (errno != 0 || end == text || *end != '\0' || parsed < min || parsed > max) return false;
  *value = parsed;
  return true;
}

static bool parse_uint32(const char *text, Uint32 *value) {
  char *end = NULL;
  errno = 0;
  long long parsed = strtoll(text, &end, 0);
  if (errno != 0 || end == text || *end != '\0' || parsed < 0 || parsed > UINT32_MAX) return false;
  *value = (Uint32)parsed;
  return true;
}


static bool parse_seconds(const char *text, double max, double *seconds) {
  char *end = NULL;
  errno = 0;
  double parsed = strtod(text, &end);
  if (errno != 0 || end == text || *end != '\0' || !(parsed >= 0.0 && parsed <= max)) return false;
  *seconds = parsed;
  return true;
}


typedef struct {
  SequenceItem *items;
  size_t count, capacity;
} ItemList;

static char effect_error_message[512];

static void effect_error(const char *format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(effect_error_message, sizeof(effect_error_message), format, args);
  va_end(args);
  diagnostic_error("%s\n", effect_error_message);
}


static bool item_list_add(ItemList *list, const EffectSpec *spec, int kind) {
  if (list->count == list->capacity) {
    size_t capacity = list->capacity ? list->capacity * 2 : 64;
    SequenceItem *grown = (SequenceItem *)realloc(list->items, capacity * sizeof(SequenceItem));
    if (!grown) {
      effect_error("%s", i18n("Out of memory for the -effect list"));
      return false;
    }
    list->items = grown;
    list->capacity = capacity;
  }
  list->items[list->count].spec = spec;
  list->items[list->count].kind = kind;
  list->count++;
  return true;
}


// Parses the kinds of one effect: N, A-B (ascending, A <= B, like print
// ranges), A- (to the last kind) or all, and adds each in order.
static bool add_kinds(ItemList *list, const EffectSpec *spec, const char *text) {
  if (spec->kind_count == 0) {
    effect_error(i18n("Effect %s has no kinds"), spec->name);
    return false;
  }
  long last = spec->kind_count - 1, first = 0, final_kind = last;
  if (strcmp(text, "all") != 0) {
    char *end = NULL;
    first = strtol(text, &end, 10);
    final_kind = first;
    bool valid = end != text;
    if (valid && *end == '-') {
      const char *rest = end + 1;
      if (*rest == '\0') {
        final_kind = last;
      } else {
        char *rest_end = NULL;
        final_kind = strtol(rest, &rest_end, 10);
        valid = rest_end != rest && *rest_end == '\0';
      }
    } else if (valid && *end != '\0') {
      valid = false;
    }
    if (!valid) {
      effect_error(i18n("Invalid kind -- %s (expected N, A-B, A- or all)"), text);
      return false;
    }
    if (final_kind < first) {
      effect_error(i18n("Invalid range -- %s (ranges count up: A-B with A <= B)"), text);
      return false;
    }
  }
  if (first < 0 || first > last || final_kind < 0 || final_kind > last) {
    effect_error(i18n("Effect %s takes kinds from 0 to %ld"), spec->name, last);
    return false;
  }
  for (long kind = first; kind <= final_kind; kind++) {
    if (!item_list_add(list, spec, (int)kind)) return false;
  }
  return true;
}


// Parses the -effect list: comma separated, each NAME[:KINDS], where a piece
// that starts with a digit adds more kinds to the effect before it
// ("retro:0-2,5,hill_event:3"). A NAME with no kinds means all of its kinds.
static bool parse_effect_list(const char *text, ItemList *list) {
  effect_error_message[0] = '\0';
  char *copy = strdup(text);
  if (!copy) {
    effect_error("%s", i18n("Out of memory for the -effect list"));
    return false;
  }
  bool ok = true;
  const EffectSpec *current = NULL;  // the effect that a bare kind piece belongs to
  char *piece = copy;
  while (ok && piece) {
    char *comma = strchr(piece, ',');
    if (comma) *comma++ = '\0';
    if (*piece >= '0' && *piece <= '9') {
      if (!current) {
        effect_error(i18n("Kind %s needs an effect name before it (NAME:KINDS)"), piece);
        ok = false;
      } else {
        ok = add_kinds(list, current, piece);
      }
    } else if (*piece != '\0') {
      char *colon = strchr(piece, ':');
      if (colon) *colon++ = '\0';
      const EffectSpec *spec = find_effect(piece);
      if (!spec) {
        effect_error(i18n("Unknown effect -- %s\nTry -effect list for the available effects."), piece);
        ok = false;
      } else if (colon) {
        current = spec;
        ok = add_kinds(list, spec, colon);
      } else {
        current = NULL;
        ok = spec->kind_count > 0 ? add_kinds(list, spec, "all") : item_list_add(list, spec, -1);
      }
    }
    piece = comma;
  }
  free(copy);
  if (ok && list->count == 0) {
    effect_error("-effect needs at least one effect name");
    ok = false;
  }
  return ok;
}

static void close_menu(Uint32 wid) {
  menu_destroy(&menu);
  menu_open = false;
  // Resume the per-frame orientation snapshot the menu suspended; the next
  // drawn frame captures a fresh one so a rotation can fade again.
  orientation_transition_resume();
  if (fullscreen || wid) SDL_HideCursor();
}

// The menu's toggle shortcuts (S F A Z L C T) apply immediately: copy the
// menu's flags into the running state and re-layout, exactly like Apply
// settings but without touching the value fields. I / D / Q keep their own
// global handlers.
static void apply_menu_toggles(double scale) {
  twentyfourh = !menu.ampm;
  leadingzero = menu.leadingzero;
  animate = menu.flip;
  show_clock = menu.clock;
  show_date = menu.date;
  layout_clock(scale);
}

static void open_menu(void) {
  if (!fullscreen) {
    int current_width, current_height;
    if (SDL_GetWindowSize(window, &current_width, &current_height))
      SDL_snprintf(menu.resolution, sizeof(menu.resolution), "%dx%d", current_width, current_height);
    else
      diagnostic_error(i18n("Cannot read window size: %s\n"), SDL_GetError());
  }
  menu_open = true;
  // The menu needs 60 fps for drags and flings. On Android every visible frame
  // otherwise pays a full-screen SDL_RenderReadPixels + texture upload for the
  // rotation snapshot — a synchronous GPU stall that made scrolling lag. The
  // menu covers the scene, so the snapshot is worthless while it is open.
  orientation_transition_suspend();
  SDL_ShowCursor();
  render_clock(20, 19, true);
}

static bool apply_menu_settings(Uint32 wid, double *scale, bool *seed_given, Uint32 *seed,
                                Uint32 *pause_ms, Uint32 *limit_ms) {
  Uint32 parsed_seed = 0;
  double pause, limit;
  char *end = NULL;
  double parsed_scale = strtod(menu.scale, &end);
  int new_width, new_height;
  char trailing;
  if (end == menu.scale || *end != '\0' || !(parsed_scale > 0.0 && parsed_scale <= 16.0)) {
    SDL_strlcpy(menu.error, "Scale must be above 0 and at most 16.", sizeof(menu.error));
    return false;
  }
  if (sscanf(menu.resolution, "%dx%d%c", &new_width, &new_height, &trailing) != 2 ||
      new_width < 1 || new_width > 16384 || new_height < 1 || new_height > 16384) {
    SDL_strlcpy(menu.error, "Resolution must be WxH, from 1 to 16384 pixels.", sizeof(menu.error));
    return false;
  }
  if (menu.custom_timing) {
    if (!parse_seconds(menu.pause, 3600.0, &pause) || !parse_seconds(menu.time, 3600.0, &limit)) {
      SDL_strlcpy(menu.error, "Pause and time must be between 0 and 3600 seconds.", sizeof(menu.error));
      return false;
    }
  } else {
    /* Custom time/pause off: each scene's own length, standard 4 s gap.
       The boxes are left untouched so flipping the toggle back restores
       whatever was typed. */
    pause = 4.0;
    limit = 0.0;
  }
  if (menu.seed[0] && !parse_uint32(menu.seed, &parsed_seed)) {
    SDL_strlcpy(menu.error, "Seed must be an integer from 0 to 4294967295.", sizeof(menu.error));
    return false;
  }
  bool new_seed_given = menu.seed[0] != '\0';
  bool seed_changed = new_seed_given != *seed_given ||
                      (new_seed_given && parsed_seed != *seed);
  Uint32 new_pause = (Uint32)(pause * 1000.0), new_limit = (Uint32)(limit * 1000.0);
  bool sequence_changed = seed_changed || new_pause != *pause_ms || new_limit != *limit_ms ||
                          menu.shuffle != applied_shuffle;
  if (menu.fullscreen != fullscreen && !SDL_SetWindowFullscreen(window, menu.fullscreen)) {
    SDL_snprintf(menu.error, sizeof(menu.error), i18n("Cannot change fullscreen: %s"), SDL_GetError());
    diagnostic_error("%s\n", menu.error);
    return false;
  }
  fullscreen = menu.fullscreen;
  if (!fullscreen && !wid && !(SDL_GetWindowFlags(window) & SDL_WINDOW_RESIZABLE) &&
      !SDL_SetWindowResizable(window, true)) {
    SDL_snprintf(menu.error, sizeof(menu.error), i18n("Cannot make window resizable: %s"), SDL_GetError());
    diagnostic_error("%s\n", menu.error);
    return false;
  }
  if (!fullscreen) {
    int current_width, current_height;
    if (!SDL_GetWindowSize(window, &current_width, &current_height) ||
        ((new_width != current_width || new_height != current_height) &&
         !SDL_SetWindowSize(window, new_width, new_height))) {
      SDL_snprintf(menu.error, sizeof(menu.error), i18n("Cannot resize window: %s"), SDL_GetError());
      diagnostic_error("%s\n", menu.error);
      return false;
    }
  }
  width = new_width;
  height = new_height;
  *scale = parsed_scale;
  *pause_ms = new_pause;
  *limit_ms = new_limit;
  *seed_given = new_seed_given;
  if (*seed_given) *seed = parsed_seed;
  applied_shuffle = menu.shuffle;
  if (event_sequence_active() && sequence_changed) {
    configure_event_sequence(*pause_ms, *limit_ms, applied_shuffle,
                             *seed_given ? *seed : random_scene_offset());
    scene_offset = (Uint32)(0 - SDL_GetTicks());
  } else if (!event_sequence_active() && seed_changed) {
    scene_offset = *seed_given ? scene_offset_from_seed(*seed) : random_scene_offset();
  }
  twentyfourh = !menu.ampm;
  leadingzero = menu.leadingzero;
  animate = menu.flip;
  show_clock = menu.clock;
  show_date = menu.date;
  show_effect_info = menu.info;
  info_descriptions = menu.info_desc;
  info_next_event = menu.info_next;
  layout_clock(*scale);
  menu.error[0] = '\0';
  menu.apply_flash_ticks = SDL_GetTicks();
  return true;
}

static bool handle_menu_action(MenuAction action, Uint32 wid, double *scale, bool *seed_given,
                               Uint32 *seed, Uint32 *pause_ms, Uint32 *limit_ms, bool *done) {
  if (action == MENU_ACTION_NONE) return false;
  if (action == MENU_ACTION_CLOSE) {
    close_menu(wid);
    return true;
  }
  if (action == MENU_ACTION_QUIT) {
    *done = true;
    return false;
  }
  if (action == MENU_ACTION_SCENE_PREV || action == MENU_ACTION_SCENE_NEXT) {
    // The scene tour: jump to the previous/next scheduled scene and close
    // the menu so it plays. A signal alert owns the screen — not interrupted.
    if (scene_step(action == MENU_ACTION_SCENE_NEXT ? 1 : -1, NULL)) close_menu(wid);
    return true;
  }
  ItemList list = {NULL, 0, 0};
  if (action == MENU_ACTION_PLAY_SELECTED || action == MENU_ACTION_PLAY_ALL) {
    if (menu.effect_index >= effect_count) {
      SDL_strlcpy(menu.error, "Select an effect.", sizeof(menu.error));
      return true;
    }
    const EffectSpec *spec = effect_table[menu.effect_index];
    bool added;
    if (action == MENU_ACTION_PLAY_ALL && spec->kind_count) {
      added = add_kinds(&list, spec, "all");
    } else {
      long kind = -1;
      if (action == MENU_ACTION_PLAY_SELECTED && spec->kind_count &&
          !parse_int_in_range(menu.kind, 0, spec->kind_count - 1, &kind)) {
        SDL_snprintf(menu.error, sizeof(menu.error), "%s kind must be from 0 to %d.",
                     spec->name, spec->kind_count - 1);
        return true;
      }
      added = item_list_add(&list, spec, (int)kind);
    }
    if (!added) {
      free(list.items);
      SDL_strlcpy(menu.error, "Unable to allocate the effect list.", sizeof(menu.error));
      return true;
    }
  } else if (action == MENU_ACTION_PLAY_LIST) {
    if (!parse_effect_list(menu.effect_list, &list)) {
      free(list.items);
      SDL_strlcpy(menu.error, effect_error_message, sizeof(menu.error));
      return true;
    }
  }
  if (!apply_menu_settings(wid, scale, seed_given, seed, pause_ms, limit_ms)) {
    free(list.items);
    return true;
  }
  if (list.count) {
    set_event_sequence(list.items, list.count, *pause_ms, *limit_ms, menu.shuffle,
                       *seed_given ? *seed : random_scene_offset());
    scene_offset = (Uint32)(0 - SDL_GetTicks());
    close_menu(wid);
  } else if (action == MENU_ACTION_RESET_SCHEDULED) {
    clear_event_sequence();
    scene_offset = *seed_given ? scene_offset_from_seed(*seed) : random_scene_offset();
    close_menu(wid);
  }
  free(list.items);
  return true;
}


int main(int argc, char **argv) {
  char *wid_env;
  double display_scale_factor = 1;
  bool seed_given = false;
  const char *effect_list = NULL;
  Uint32 event_pause_ms = 4000, event_limit_ms = 0;
  bool shuffle_events = false;
  Uint32 scene_seed = 0;
  profile_rendering = getenv("GLUQLO_PROFILE") != NULL;

  Uint32 wid = 0;
  i18n_init();
  bool ctype_locale_set = setlocale(LC_CTYPE, "") != NULL;
  bool time_locale_set = setlocale(LC_TIME, "") != NULL;
  if (!ctype_locale_set || !time_locale_set) {
    diagnostic_warning("%s", i18n("Unable to set the date locale; using the numeric date format.\n"));
  }

  for (int i = 1; i < argc; i++) {
    if (strcmp("-help", argv[i]) == 0) {
      printf("gluqlo %s\n", GLUQLO_VERSION);
      printf("%s", i18n("A flip-clock screensaver with a living demoscene landscape.\n"));
      printf("\n");
      printf(i18n("Usage: %s [OPTION...] [LIST]\n"), argv[0]);
      printf(i18n("  or:  %s -effect LIST [OPTION...]\n"), argv[0]);
      printf("%s", i18n("The -effect flag is optional: a bare LIST works the same (gluqlo retro:12).\n"
                        "With no LIST, play the normal schedule; with one, play those effects\n"
                        "in order, repeating. LIST is NAME[:KINDS][,NAME[:KINDS]...], e.g.\n"
                        "retro:12 or life,fractal; 'list' alone lists the effects.\n"));
      printf("\n");
      printf("%s", i18n("Options:\n"));
      // Same order as the man page: meta, display, clock, info, playback.
      // Each toggle pair sits together, positive (default) form first.
      printf("  -help\t\t%s", i18n("Display this\n"));
      printf("  -version\t%s", i18n("Display the version and exit\n"));
      printf("  -root\t\t%s", i18n("Fullscreen\n"));
      printf("  -window\t%s", i18n("Windowed mode (the default)\n"));
      printf("  -window-id ID\t%s", i18n("Draw into an existing window (XScreenSaver)\n"));
      printf("  -w WIDTH\t%s", i18n("Window width\n"));
      printf("  -h HEIGHT\t%s", i18n("Window height\n"));
      printf("  -r WxH\t%s", i18n("Window resolution, e.g. 1280x720 (same as -w and -h together)\n"));
      printf("  -s SCALE\t%s", i18n("Display scale factor\n"));
      printf("  -flip\t\t%s", i18n("Enable the flip animation (the default)\n"));
      printf("  -noflip\t%s", i18n("Disable the flip animation (change time in one frame)\n"));
      printf("  -anykeyclose\t%s", i18n("Close app when mouse move or any key pressed\n"));
      printf("  -ampm\t\t%s", i18n("Use 12-hour clock format (AM/PM) (the default)\n"));
      printf("  -24h\t\t%s", i18n("Use 24-hour clock format\n"));
      printf("  -leadingzero\t%s", i18n("Always display hour with two digits\n"));
      printf("  -noleadingzero\t%s", i18n("Do not pad the hour (the default)\n"));
      printf("  -clock\t%s", i18n("Display the clock (the default)\n"));
      printf("  -noclock\t%s", i18n("Do not display the clock\n"));
      printf("  -date\t\t%s", i18n("Display the date (the default)\n"));
      printf("  -nodate\t%s", i18n("Do not display the date\n"));
      printf("  -show-info\t%s", i18n("Show the running event and kind information (i toggles it)\n"));
      printf("  -hide-info\t%s", i18n("Hide the event information overlay (the default)\n"));
      printf("  -no-info-desc\t%s", i18n("With -show-info, hide the kind descriptions (d toggles them)\n"));
      printf("  -info-next\t%s", i18n("With -show-info, show the next queued event (the default)\n"));
      printf("  -no-info-next\t%s", i18n("With -show-info, hide the next queued event (q toggles it)\n"));
      printf("  -info NAME[:KIND]\t%s", i18n("Print an effect's kind names and descriptions, then exit (no KIND = every kind)\n"));
      printf("  -seed N\t%s", i18n("Start the scenery (season, weather, effects) at a fixed point instead of a random one\n"));
      printf("  -effect LIST\t%s", i18n("Show only these effects, in order, repeating. LIST is NAME[:KINDS][,NAME[:KINDS]...]\n"
          "\t\twhere KINDS is N, A-B, A- or all (NAME alone means all its kinds), e.g.\n"
          "\t\t-effect retro:0-3,hill_event:300,5. -effect list lists the effects and kind\n"
          "\t\tranges; -info NAME lists every kind's name. The flag is optional: a bare\n"
          "\t\tlist (gluqlo retro:12) works too\n"));
      printf("  -pause SECONDS\t%s", i18n("With -effect, the rest between events (default 4)\n"));
      printf("  -time SECONDS\t%s", i18n("With -effect, cut each event off after SECONDS (0 = default length)\n"));
      printf("  -shuffle\t%s", i18n("With -effect, show the events in a new random order each pass\n"));
      printf("  -noshuffle\t%s", i18n("Keep the effect list in order (the default)\n"));
      printf("  -new\t\t%s", i18n("Play the scenes new and updated since the last release (falls back to the previous release's novelties right after a release)\n"));
      printf("  -unreleased\t%s", i18n("Play only the kinds added since the last release; errors if there are none\n"));
      printf("  -lang LANG\t%s", i18n("Language for everything: UI text and dates (e.g. fr, en); default: the system locale\n"));
      return 0;
    } else if (strcmp("-version", argv[i]) == 0) {
      printf("gluqlo %s\n", GLUQLO_VERSION);
      return 0;
    } else if (strcmp("-lang", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      i18n_set_locale(value);
    } else if (strcmp("-root", argv[i]) == 0) {
      fullscreen = true;
    } else if (strcmp("-window", argv[i]) == 0) {
      fullscreen = false;
    } else if (strcmp("-noflip", argv[i]) == 0) {
      animate = false;
    } else if (strcmp("-flip", argv[i]) == 0) {
      animate = true;
    } else if (strcmp("-anykeyclose", argv[i]) == 0) {
      anykeyclose = true;
    } else if (strcmp("-ampm", argv[i]) == 0) {
      twentyfourh = false;
    } else if (strcmp("-24h", argv[i]) == 0) {
      twentyfourh = true;
    } else if (strcmp("-leadingzero", argv[i]) == 0) {
      leadingzero = true;
    } else if (strcmp("-noleadingzero", argv[i]) == 0) {
      leadingzero = false;
    } else if (strcmp("-noclock", argv[i]) == 0) {
      show_clock = false;
    } else if (strcmp("-clock", argv[i]) == 0) {
      show_clock = true;
    } else if (strcmp("-nodate", argv[i]) == 0) {
      show_date = false;
    } else if (strcmp("-date", argv[i]) == 0) {
      show_date = true;
    } else if (strcmp("-show-info", argv[i]) == 0) {
      show_effect_info = true;
    } else if (strcmp("-hide-info", argv[i]) == 0) {
      show_effect_info = false;
    } else if (strcmp("-no-info-desc", argv[i]) == 0) {
      info_descriptions = false;
    } else if (strcmp("-no-info-next", argv[i]) == 0) {
      info_next_event = false;
    } else if (strcmp("-info-next", argv[i]) == 0) {
      info_next_event = true;
    } else if (strcmp("-r", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      int parsed_width, parsed_height;
      char trailing;
      if (sscanf(value, "%dx%d%c", &parsed_width, &parsed_height, &trailing) != 2 ||
          parsed_width < 1 || parsed_width > 16384 || parsed_height < 1 || parsed_height > 16384) {
        diagnostic_error(i18n("Invalid resolution -- %s (expected WxH, e.g. 1280x720)\n"), value);
        return 1;
      }
      width = parsed_width;
      height = parsed_height;
    } else if (strcmp("-w", argv[i]) == 0 || strcmp("-h", argv[i]) == 0) {
      bool is_width = argv[i][1] == 'w';
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      long parsed;
      if (!parse_int_in_range(value, 1, 16384, &parsed)) {
        diagnostic_error(i18n("Invalid %s -- %s\n"), is_width ? i18n("width") : i18n("height"), value);
        return 1;
      }
      if (is_width)
        width = (int)parsed;
      else
        height = (int)parsed;
    } else if (strcmp("-s", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      char *end = NULL;
      double parsed = strtod(value, &end);
      if (end == value || *end != '\0' || !(parsed > 0.0 && parsed <= 16.0)) {
        diagnostic_error(i18n("Invalid scale factor -- %s (expected a number above 0)\n"), value);
        return 1;
      }
      display_scale_factor = parsed;
    } else if (strcmp("-window-id", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      long parsed;
      if (!parse_int_in_range(value, 1, 0xffffffffL, &parsed)) {
        diagnostic_error(i18n("Invalid window id -- %s\n"), value);
        return 1;
      }
      wid = (Uint32)parsed;
    } else if (strcmp("-seed", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      if (strcmp(value, "random") == 0) {
        seed_given = false;
      } else {
        Uint32 parsed;
        if (!parse_uint32(value, &parsed)) {
          diagnostic_error(i18n("Invalid seed -- %s (expected a number or 'random')\n"), value);
          return 1;
        }
        scene_seed = parsed;
        seed_given = true;
      }
    } else if (strcmp("-shuffle", argv[i]) == 0) {
      shuffle_events = true;
    } else if (strcmp("-noshuffle", argv[i]) == 0) {
      shuffle_events = false;
    } else if (strcmp("-pause", argv[i]) == 0 || strcmp("-time", argv[i]) == 0) {
      bool is_pause = argv[i][1] == 'p';
      const char *value = option_value(argc, argv, &i);
      double seconds;
      if (!value || !parse_seconds(value, 3600.0, &seconds)) {
        diagnostic_error(i18n("%s takes a number of seconds from 0 to 3600\n"),
                is_pause ? "-pause" : "-time");
        return 1;
      }
      if (is_pause)
        event_pause_ms = (Uint32)(seconds * 1000.0);
      else
        event_limit_ms = (Uint32)(seconds * 1000.0);
    } else if (strcmp("-effect", argv[i]) == 0) {
      const char *effect_value = option_value(argc, argv, &i);
      if (!effect_value) {
        diagnostic_error("%s", i18n("Try -effect list for the available effects.\n"));
        return 1;
      }
      if (strcmp(effect_value, "list") == 0) {
        for (size_t effect = 0; effect < effect_count; effect++) {
          if (effect_table[effect]->kind_count > 0) {
            printf(i18n("%s (kinds 0-%d)\n"), effect_table[effect]->name,
                   effect_table[effect]->kind_count - 1);
          } else {
            printf("%s\n", effect_table[effect]->name);
          }
        }
        return 0;
      }
      effect_list = effect_value;
    } else if (strcmp("-info", argv[i]) == 0) {
      // -info NAME[:KIND] — the menu's kind detail, on the terminal.
      const char *arg = option_value(argc, argv, &i);
      if (!arg) return 1;
      char name[64];
      int kind = -1;
      const char *colon = strchr(arg, ':');
      if (colon) {
        size_t n = (size_t)(colon - arg);
        if (n >= sizeof(name)) n = sizeof(name) - 1;
        memcpy(name, arg, n);
        name[n] = '\0';
        kind = atoi(colon + 1);
      } else {
        snprintf(name, sizeof(name), "%s", arg);
      }
      const EffectSpec *spec = find_effect(name);
      if (!spec) {
        diagnostic_error(i18n("Unknown effect -- %s (try -effect list)\n"), name);
        return 1;
      }
      if (kind >= 0 && (spec->kind_count == 0 || kind >= spec->kind_count)) {
        diagnostic_error(i18n("Effect %s has no kind %d\n"), name, kind);
        return 1;
      }
      if (kind >= 0)
        printf("%s kind %d: %s\n%s\n", spec->name, kind, effect_kind_name(spec, kind),
               effect_kind_description(spec, kind));
      else if (spec->kind_count > 0) {
        for (int k = 0; k < spec->kind_count; k++)
          printf("%s kind %d: %s\n%s\n", spec->name, k, effect_kind_name(spec, k),
                 effect_kind_description(spec, k));
      } else
        printf("%s\n%s\n", spec->name, effect_kind_description(spec, -1));
      return 0;
    } else if (strcmp("-unreleased", argv[i]) == 0 || strcmp("-new", argv[i]) == 0) {
      // What's-new flags, public like every other flag (in -help, the man
      // page, and tab completion). -unreleased plays the kinds added since
      // since the last release (the *_NEW_KINDS markers). -new plays those PLUS
      // the existing kinds changed since the release (CHANGED_KINDS_SINCE_RELEASE)
      // — new AND updated scenes, derived from the release markers, not a
      // hand-curated reel. Right after a release, when nothing is new/changed
      // yet, -new falls back to what that release shipped (the *_PREV_NEW_KINDS
      // markers, i.e. new since the previous release) so it still has a reel.
      bool want_new = strcmp("-new", argv[i]) == 0;
      static char list[256];
      // Append "name:first-" for each family whose first-new kind is below its
      // count; a family with nothing new is left out.
      auto add_ranges = [&](int sky, int hill, int life, int fish, int retro, int moon) {
        list[0] = '\0';
        char piece[40];
        if (sky < RARE_SKY_KINDS) {
          SDL_snprintf(piece, sizeof(piece), "rare_sky:%d-", sky);
          SDL_strlcat(list, piece, sizeof(list));
        }
        if (hill < HILL_EVENT_KINDS) {
          if (list[0]) SDL_strlcat(list, ",", sizeof(list));
          SDL_snprintf(piece, sizeof(piece), "hill_event:%d-", hill);
          SDL_strlcat(list, piece, sizeof(list));
        }
        if (life < LIFE_GALLERY_KIND_COUNT) {
          if (list[0]) SDL_strlcat(list, ",", sizeof(list));
          SDL_snprintf(piece, sizeof(piece), "life:%d-", life);
          SDL_strlcat(list, piece, sizeof(list));
        }
        if (fish < FISH_GALLERY_KIND_COUNT) {
          if (list[0]) SDL_strlcat(list, ",", sizeof(list));
          SDL_snprintf(piece, sizeof(piece), "fish:%d-", fish);
          SDL_strlcat(list, piece, sizeof(list));
        }
        if (retro < RETRO_GALLERY_KIND_COUNT) {
          if (list[0]) SDL_strlcat(list, ",", sizeof(list));
          SDL_snprintf(piece, sizeof(piece), "retro:%d-", retro);
          SDL_strlcat(list, piece, sizeof(list));
        }
        if (moon < MOON_GALLERY_KIND_COUNT) {
          if (list[0]) SDL_strlcat(list, ",", sizeof(list));
          SDL_snprintf(piece, sizeof(piece), "moon:%d-", moon);
          SDL_strlcat(list, piece, sizeof(list));
        }
      };
      add_ranges(RARE_SKY_NEW_KINDS, HILL_EVENT_NEW_KINDS, LIFE_NEW_KINDS,
                 FISH_NEW_KINDS, RETRO_NEW_KINDS, MOON_NEW_KINDS);
      if (want_new && CHANGED_KINDS_SINCE_RELEASE[0]) {
        if (list[0]) SDL_strlcat(list, ",", sizeof(list));
        SDL_strlcat(list, CHANGED_KINDS_SINCE_RELEASE, sizeof(list));
      }
      if (want_new && !list[0]) {
        // Just released: nothing new/changed yet — show the previous release.
        add_ranges(RARE_SKY_PREV_NEW_KINDS, HILL_EVENT_PREV_NEW_KINDS,
                   LIFE_PREV_NEW_KINDS, FISH_PREV_NEW_KINDS, RETRO_PREV_NEW_KINDS,
                   MOON_PREV_NEW_KINDS);
        if (CHANGED_KINDS_PREV_RELEASE[0]) {
          if (list[0]) SDL_strlcat(list, ",", sizeof(list));
          SDL_strlcat(list, CHANGED_KINDS_PREV_RELEASE, sizeof(list));
        }
      }
      if (!list[0]) {
        diagnostic_error(want_new
          ? "-new: nothing new or changed since the last release, and the previous release added nothing\n"
          : "-unreleased: this is the released version; nothing new since the last release\n");
        return 1;
      }
      effect_list = list;
    } else {
      // Bare effect lists are the default option: `gluqlo retro:12` means
      // `gluqlo -effect retro:12`. Anything whose first comma-token names a
      // known effect (NAME, NAME:KINDS, or "list") is taken as the list;
      // -effect still works and wins if both are given. Anything else is
      // still an invalid option.
      char head[64];
      const char *comma = strchr(argv[i], ',');
      const char *colon = strchr(argv[i], ':');
      const char *end = comma ? comma : argv[i] + strlen(argv[i]);
      if (colon && colon < end) end = colon;
      size_t n = (size_t)(end - argv[i]);
      if (n > 0 && n < sizeof(head)) {
        memcpy(head, argv[i], n);
        head[n] = '\0';
        if (strcmp(head, "list") == 0 && !comma && !colon) {
          for (size_t effect = 0; effect < effect_count; effect++) {
            if (effect_table[effect]->kind_count > 0) {
              printf(i18n("%s (kinds 0-%d)\n"), effect_table[effect]->name,
                     effect_table[effect]->kind_count - 1);
            } else {
              printf("%s\n", effect_table[effect]->name);
            }
          }
          return 0;
        }
        if (find_effect(head)) {
          effect_list = argv[i];
          continue;
        }
      }
      diagnostic_error(i18n("Invalid option -- %s\n"), argv[i]);
      diagnostic_error("%s", i18n("Try -help for more information.\n"));
      return 1;
    }
  }

  // -pause/-time/-shuffle without -effect are accepted (like the menu, which
  // stores them any time); they stay inert until a sequence is played.
  if (effect_list) {
    ItemList list = {NULL, 0, 0};
    if (!parse_effect_list(effect_list, &list)) {
      free(list.items);
      return 1;
    }
    set_event_sequence(list.items, list.count, event_pause_ms, event_limit_ms, shuffle_events,
                       seed_given ? scene_seed : random_scene_offset());
    free(list.items);
  }

  // Each launch starts at a different point of the season/weather/effect
  // schedule. -effect starts at 0 so the first event begins straight away.
  if (event_sequence_active())
    scene_offset = 0;
  else if (seed_given)
    scene_offset = scene_offset_from_seed(scene_seed);
  else
    scene_offset = random_scene_offset();

  if (wid == 0) {
    if ((wid_env = getenv("XSCREENSAVER_WINDOW")) != NULL) {
      wid = (Uint32)strtol(wid_env, NULL, 0);
    }
  }

#ifdef __ANDROID__
  SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    diagnostic_error(i18n("Unable to init SDL: %s\n"), SDL_GetError());
    return 1;
  }
  atexit(SDL_Quit);

  if (!TTF_Init()) {
    diagnostic_error(i18n("Unable to init SDL_ttf: %s\n"), SDL_GetError());
    return 1;
  }
  atexit(TTF_Quit);

#ifdef __ANDROID__
  fullscreen = true;
  int android_display_count = 0;
  SDL_DisplayID *android_displays = SDL_GetDisplays(&android_display_count);
  if (android_displays) {
    SDL_Rect android_bounds;
    if (android_display_count > 0 && SDL_GetDisplayBounds(android_displays[0], &android_bounds)) {
      width = android_bounds.w;
      height = android_bounds.h;
    }
    SDL_free(android_displays);
  }
  if (width <= 1 || height <= 1) {
    width = DEFAULT_WIDTH;
    height = DEFAULT_HEIGHT;
  }
#endif

  SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, TITLE);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
#ifdef __ANDROID__
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
#else
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, !fullscreen && wid == 0);
#endif
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
  if (fullscreen && wid == 0) {
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);
  }
  if (wid != 0) {
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X11_WINDOW_NUMBER, (Sint64)wid);
  }
  window = SDL_CreateWindowWithProperties(props);
  SDL_DestroyProperties(props);
  if (!window) {
    diagnostic_error(i18n("Unable to create window: %s\n"), SDL_GetError());
    return 1;
  }

  renderer = SDL_CreateRenderer(window, NULL);
  if (!renderer) {
    diagnostic_error(i18n("Unable to create renderer: %s\n"), SDL_GetError());
    SDL_DestroyWindow(window);
    return 1;
  }
  SDL_SetRenderVSync(renderer, 1);
  screen_target.renderer = renderer;

  // A screensaver that lets the display blank is useless. SDL only inhibits the
  // screen saver when asked, and the Android driver routes this to FLAG_KEEP_SCREEN_ON.
  if (!SDL_DisableScreenSaver()) {
    fprintf(stderr, "Unable to keep the display awake: %s\n", SDL_GetError());
  }

  if (fullscreen || wid) {
    SDL_HideCursor();
  }

  user_event_type = SDL_RegisterEvents(1);
  if (user_event_type == 0) {
    diagnostic_error(i18n("Unable to register timer event: %s\n"), SDL_GetError());
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 1;
  }
#ifdef SIGUSR1
  alert_event_type = SDL_RegisterEvents(1);
  if (alert_event_type == 0) {
    diagnostic_error(i18n("Unable to register alert event: %s\n"), SDL_GetError());
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 1;
  }
  // SIGUSR1 = red alert, SIGUSR2 = yellow alert (see alert_signal_handler).
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = alert_signal_handler;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESTART;
  if (sigaction(SIGUSR1, &sa, NULL) != 0)
    diagnostic_warning(i18n("Unable to install the SIGUSR1 alert handler: %s\n"), strerror(errno));
  if (sigaction(SIGUSR2, &sa, NULL) != 0)
    diagnostic_warning(i18n("Unable to install the SIGUSR2 alert handler: %s\n"), strerror(errno));
#endif

  layout_clock(display_scale_factor);
  menu_init(&menu, window);
  menu.fullscreen = fullscreen;
  menu.ampm = !twentyfourh;
  menu.leadingzero = leadingzero;
  menu.flip = animate;
  menu.clock = show_clock;
  menu.date = show_date;
  menu.info = show_effect_info;
  menu.info_desc = info_descriptions;
  menu.info_next = info_next_event;
  menu.shuffle = shuffle_events;
  applied_shuffle = shuffle_events;
  /* Launching with -pause/-time means those values are wanted. */
  menu.custom_timing = event_pause_ms != 4000 || event_limit_ms != 0;
  SDL_snprintf(menu.scale, sizeof(menu.scale), "%.17g", display_scale_factor);
  SDL_snprintf(menu.resolution, sizeof(menu.resolution), "%dx%d", width, height);
  SDL_snprintf(menu.pause, sizeof(menu.pause), "%.3f", event_pause_ms / 1000.0);
  SDL_snprintf(menu.time, sizeof(menu.time), "%.3f", event_limit_ms / 1000.0);
  if (seed_given) SDL_snprintf(menu.seed, sizeof(menu.seed), "%u", scene_seed);
  if (effect_list && SDL_strlcpy(menu.effect_list, effect_list, sizeof(menu.effect_list)) >=
                         sizeof(menu.effect_list)) {
    menu.effect_list[0] = '\0';
    SDL_strlcpy(menu.error, i18n("The launch effect list is too long to edit here."), sizeof(menu.error));
  }
  orientation_transition_arm();
  render_clock(20, 19, false);

  // main loop
  bool done = false;
  SDL_Event event;
  SDL_TimerID timer = SDL_AddTimer(AMBIENT_FRAME_INTERVAL, update_time, NULL);
  if (!timer) {
    diagnostic_error(i18n("Unable to start clock timer: %s\n"), SDL_GetError());
    menu_destroy(&menu);
    effect_info_shutdown();
    destroy_clock_caches();
    if (backdrop_base) SDL_DestroyTexture(backdrop_base);
    if (date_texture_cache) SDL_DestroyTexture(date_texture_cache);
    if (ship_target_tex) SDL_DestroyTexture(ship_target_tex);
    TTF_CloseFont(font_time);
    TTF_CloseFont(font_mode);
    TTF_CloseFont(font_date);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 1;
  }

  float mouse_x = -1.0f;
  float mouse_y = -1.0f;

  while (!done) {
    // While a touch drag/fling or an orientation crossfade is in progress the
    // app needs ~60 fps frames even when no events arrive; otherwise keep the
    // idle SDL_WaitEvent path.
    bool menu_animating = menu_open && (menu.touch_active || menu.fling_velocity != 0);
    if (menu_animating || orientation_transition_active()) {
      if (!SDL_WaitEventTimeout(&event, 16)) {
        render_clock(20, 19, true);
        continue;
      }
    } else if (!SDL_WaitEvent(&event)) {
      break;
    }
#ifdef SIGUSR1
    if (event.type == alert_event_type) {
      // SIGUSR1 = red alert (retro:5), SIGUSR2 = yellow lower-level alert
      // (retro:6). Slams on at full strength from t=0 and runs in timed
      // stages: red for 3 minutes, then yellow for 3 more, then back to the
      // schedule; yellow alone runs 3 minutes. Another signal restarts the
      // sequence; a menu play or reset releases it early.
      int alert_kind = event.user.code == RETRO_INTRUDERS_ORANGE_KIND
                           ? RETRO_INTRUDERS_ORANGE_KIND : RETRO_INTRUDERS_ALERT_KIND;
      const EffectSpec *spec = find_effect("retro");
      if (spec && alert_kind < spec->kind_count) {
        hold_event(spec, alert_kind);
        scene_offset = (Uint32)(0 - SDL_GetTicks());
        if (menu_open) close_menu(wid);
        // The alert owns the screen: hide the info overlay (i brings it
        // back). The clock cards STAY — the time ticking calmly over the
        // alarm is the frightening part.
        show_effect_info = false;
        menu.info = false;
        render_animation();
      }
      continue;
    }
#endif
    if (event.type == user_event_type) {
      time_t rawtime;
      struct tm current_time;
      time(&rawtime);
      if (!localtime_safe(&rawtime, &current_time)) {
        diagnostic_error("%s", i18n("Unable to convert the current time to local time\n"));
        continue;
      }
      bool time_changed = current_time.tm_hour != past_h || current_time.tm_min != past_m;
      // The Apply flash animates on the ambient ticks while the menu is open.
      bool flash_active = menu_open && menu.apply_flash_ticks &&
                          SDL_GetTicks() - menu.apply_flash_ticks < 350;
      if (event_sequence_active()) {
        // A forced sequence (signal alert or -effect list) animates every
        // tick; alert_hold_tick inside the render path steps the alert
        // stages down and releases them on time.
        render_clock(20, 19, false);
      } else if (flash_active) {
        // Just the flash: a plain repaint each ambient tick, no flip cascade.
        render_clock(20, 19, true);
      } else if (time_changed) {
        render_animation();
      } else {
        render_clock(20, 19, true);
      }
      continue;
    }
    if (menu_open &&
        (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_TEXT_INPUT ||
         event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_WHEEL ||
         event.type == SDL_EVENT_FINGER_DOWN || event.type == SDL_EVENT_FINGER_MOTION ||
         event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_FINGER_CANCELED)) {
      MenuAction action = menu_handle_event(&menu, &event);
      bool handled = handle_menu_action(action, wid, &display_scale_factor, &seed_given, &scene_seed,
                                        &event_pause_ms, &event_limit_ms, &done);
      if (!done) {
        // Toggle shortcuts apply at once; other menu changes still wait for
        // Apply settings / Play.
        if (!handled && event.type == SDL_EVENT_KEY_DOWN) apply_menu_toggles(display_scale_factor);
        render_clock(20, 19, true);
      }
      continue;
    }
    switch (event.type) {
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      case SDL_EVENT_WINDOW_RESIZED:
      case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        // Crossfade from the last composed frame into the new layout instead
        // of snapping. begin() is a no-op when no snapshot exists (first
        // resize, readback unsupported), so the old instant path remains.
        orientation_transition_begin();
        layout_clock(display_scale_factor);
        render_clock(20, 19, true);
        break;
      case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        render_clock(20, 19, true);
        break;
      case SDL_EVENT_WINDOW_EXPOSED:
      case SDL_EVENT_WINDOW_SHOWN:
      case SDL_EVENT_WINDOW_RESTORED:
        // Visible again: keep a fresh snapshot so the next rotation can fade.
        orientation_transition_arm();
        render_clock(20, 19, true);
        break;
      case SDL_EVENT_WINDOW_HIDDEN:
      case SDL_EVENT_WINDOW_MINIMIZED:
        orientation_transition_pause();
        break;

      case SDL_EVENT_KEY_DOWN:
        if (anykeyclose) {
          done = true;
          break;
        }
        switch (event.key.key) {
          case SDLK_SPACE:
            open_menu();
            break;
          case SDLK_LEFT:
          case SDLK_RIGHT:
            // Step within the forced -effect list, or the normal schedule
            // when no list is active (never an intruder alert).
            if (scene_step(event.key.key == SDLK_RIGHT ? 1 : -1, NULL)) render_animation();
            break;
          case SDLK_I:
            show_effect_info = !show_effect_info;
            menu.info = show_effect_info;
            render_clock(20, 19, true);
            break;
          case SDLK_D:
            info_descriptions = !info_descriptions;
            menu.info_desc = info_descriptions;
            if (show_effect_info) render_clock(20, 19, true);
            break;
          case SDLK_Q:
            info_next_event = !info_next_event;
            menu.info_next = info_next_event;
            if (show_effect_info) render_clock(20, 19, true);
            break;
          case SDLK_S:
            shuffle_events = !shuffle_events;
            menu.shuffle = shuffle_events;
            applied_shuffle = shuffle_events;
            if (event_sequence_active())
              configure_event_sequence(event_pause_ms, event_limit_ms, shuffle_events,
                                       seed_given ? scene_seed : random_scene_offset());
            render_clock(20, 19, true);
            break;
          case SDLK_F:
            menu.fullscreen = !fullscreen;
            if (apply_menu_settings(wid, &display_scale_factor, &seed_given, &scene_seed,
                                    &event_pause_ms, &event_limit_ms))
              render_clock(20, 19, true);
            break;
          case SDLK_A:
            twentyfourh = !twentyfourh;
            menu.ampm = !twentyfourh;
            layout_clock(display_scale_factor);
            render_clock(20, 19, true);
            break;
          case SDLK_Z:
            leadingzero = !leadingzero;
            menu.leadingzero = leadingzero;
            layout_clock(display_scale_factor);
            render_clock(20, 19, true);
            break;
          case SDLK_L:
            animate = !animate;
            menu.flip = animate;
            render_clock(20, 19, true);
            break;
          case SDLK_C:
            show_clock = !show_clock;
            menu.clock = show_clock;
            render_clock(20, 19, true);
            break;
          case SDLK_T:
            show_date = !show_date;
            date_user_toggled = true;
            menu.date = show_date;
            render_clock(20, 19, true);
            break;
          case SDLK_ESCAPE:
          case SDLK_X:
            done = true;
            break;
#ifdef __ANDROID__
          case SDLK_AC_BACK:
            done = true;
            break;
#endif
          default:
            break;
        }
        break;

      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (!anykeyclose && event.button.which != SDL_TOUCH_MOUSEID) {
          open_menu();
        }
        break;

      case SDL_EVENT_FINGER_DOWN:
        if (!anykeyclose) {
          open_menu();
        }
        break;

      case SDL_EVENT_MOUSE_MOTION:
        if ((mouse_x < 0.0f) || (mouse_y < 0.0f)) {
          mouse_x = event.motion.x;
          mouse_y = event.motion.y;
        }
        if (((mouse_x != event.motion.x) || (mouse_y != event.motion.y)) && anykeyclose)
          done = true;
        break;

      case SDL_EVENT_QUIT:
        done = true;
        break;
    }
  }

  SDL_RemoveTimer(timer);

  menu_destroy(&menu);
  effect_info_shutdown();
  orientation_transition_end();
  destroy_clock_caches();
  if (backdrop_base) SDL_DestroyTexture(backdrop_base);
  if (ship_target_tex) SDL_DestroyTexture(ship_target_tex);
  if (date_texture_cache) SDL_DestroyTexture(date_texture_cache);

  TTF_CloseFont(font_time);
  TTF_CloseFont(font_mode);
  TTF_CloseFont(font_date);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);

  return 0;
}
