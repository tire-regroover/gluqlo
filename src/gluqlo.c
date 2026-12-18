#include "gluqlo.h"
#include "gfx_primitives.h"
#include "scene_core.h"
#include "ships_battles.h"
#include "hill_events.h"
#include "sky_events.h"
#include "backdrop.h"
#include "clock_render.h"

#include <errno.h>
#include <locale.h>
#include <time.h>

const char *TITLE = "Gluqlo L-Space";
const int DEFAULT_WIDTH = 1024;
const int DEFAULT_HEIGHT = 768;

bool twentyfourh = true;
bool leadingzero = false;
bool fullscreen = false;
bool animate = true;
bool anykeyclose = false;
bool show_clock = true;
bool show_date = true;
int past_h = -1, past_m = -1;
int width = DEFAULT_WIDTH;
int height = DEFAULT_HEIGHT;
static const Uint32 AMBIENT_FRAME_INTERVAL = 100;
bool profile_rendering = false;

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

Uint32 SDLCALL update_time(void *userdata, SDL_TimerID timerID, Uint32 interval) {
  (void)userdata;
  (void)timerID;
  SDL_Event e;
  SDL_Event pending_event;
  int pending = SDL_PeepEvents(&pending_event, 1, SDL_PEEKEVENT, user_event_type, user_event_type);
  if (pending < 0) {
    fprintf(stderr, "Unable to check pending clock events: %s\n", SDL_GetError());
    return interval;
  }
  if (pending == 0) {
    SDL_zero(e);
    e.type = user_event_type;
    e.user.code = 0;
    e.user.data1 = NULL;
    e.user.data2 = NULL;
    if (!SDL_PushEvent(&e)) {
      fprintf(stderr, "Unable to queue clock event: %s\n", SDL_GetError());
    }
  }

  return interval;
}


// Returns the value that follows option argv[*i] and advances *i, or NULL (with
// a message) if it is missing.
static const char *option_value(int argc, char **argv, int *i) {
  if (*i + 1 >= argc) {
    fprintf(stderr, "Option %s needs a value\n", argv[*i]);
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


static bool item_list_add(ItemList *list, const EffectSpec *spec, int kind) {
  if (list->count == list->capacity) {
    size_t capacity = list->capacity ? list->capacity * 2 : 64;
    SequenceItem *grown = (SequenceItem *)realloc(list->items, capacity * sizeof(SequenceItem));
    if (!grown) {
      fprintf(stderr, "Out of memory for the -effect list\n");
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


// Parses the kinds of one effect: N, A-B (either way round), A- (to the last
// kind) or all, and adds each in order.
static bool add_kinds(ItemList *list, const EffectSpec *spec, const char *text) {
  if (spec->kind_count == 0) {
    fprintf(stderr, "Effect %s has no kinds\n", spec->name);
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
      fprintf(stderr, "Invalid kind -- %s (expected N, A-B, A- or all)\n", text);
      return false;
    }
  }
  if (first < 0 || first > last || final_kind < 0 || final_kind > last) {
    fprintf(stderr, "Effect %s takes kinds from 0 to %ld\n", spec->name, last);
    return false;
  }
  long step = first <= final_kind ? 1 : -1;
  for (long kind = first;; kind += step) {
    if (!item_list_add(list, spec, (int)kind)) return false;
    if (kind == final_kind) break;
  }
  return true;
}


// Parses the -effect list: comma separated, each NAME[:KINDS], where a piece
// that starts with a digit adds more kinds to the effect before it
// ("retro:0-2,5,hill_event:3"). A NAME with no kinds means all of its kinds.
static bool parse_effect_list(const char *text, ItemList *list) {
  char *copy = strdup(text);
  if (!copy) return false;
  bool ok = true;
  const EffectSpec *current = NULL;  // the effect that a bare kind piece belongs to
  char *piece = copy;
  while (ok && piece) {
    char *comma = strchr(piece, ',');
    if (comma) *comma++ = '\0';
    if (*piece >= '0' && *piece <= '9') {
      if (!current) {
        fprintf(stderr, "Kind %s needs an effect name before it (NAME:KINDS)\n", piece);
        ok = false;
      } else {
        ok = add_kinds(list, current, piece);
      }
    } else if (*piece != '\0') {
      char *colon = strchr(piece, ':');
      if (colon) *colon++ = '\0';
      const EffectSpec *spec = find_effect(piece);
      if (!spec) {
        fprintf(stderr, "Unknown effect -- %s\nTry -effect list for the available effects.\n",
                piece);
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
    fprintf(stderr, "-effect needs at least one effect name\n");
    ok = false;
  }
  return ok;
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
  bool ctype_locale_set = setlocale(LC_CTYPE, "") != NULL;
  bool time_locale_set = setlocale(LC_TIME, "") != NULL;
  if (!ctype_locale_set || !time_locale_set) {
    fprintf(stderr, "Unable to set the date locale; using the numeric date format.\n");
  }

  for (int i = 1; i < argc; i++) {
    if (strcmp("--help", argv[i]) == 0 || strcmp("-help", argv[i]) == 0) {
      printf("Usage: %s [OPTION...]\nOptions:\n", argv[0]);
      printf("  -help\t\tDisplay this\n");
      printf("  -root\t\tFullscreen\n");
      printf("  -window-id ID\tDraw into an existing window (XScreenSaver)\n");
      printf("  -w WIDTH\tWindow width\n");
      printf("  -h HEIGHT\tWindow height\n");
      printf("  -r WxH\tWindow resolution, e.g. 1280x720 (same as -w and -h together)\n");
      printf("  -s SCALE\tDisplay scale factor\n");
      printf("  -noflip\tDisable the flip animation (change time in one frame)\n");
      printf("  -anykeyclose\tClose app when mouse move or any key pressed\n");
      printf("  -ampm\t\tUse 12-hour clock format (AM/PM)\n");
      printf("  -leadingzero\tAlways display hour with two digits\n");
      printf("  -noclock\tDo not display the clock\n");
      printf("  -nodate\tDo not display the date\n");
      printf(
          "  -seed N\tStart the scenery (season, weather, effects) at a fixed "
          "point instead of a random one\n");
      printf(
          "  -effect LIST\tShow only these effects, in order, repeating. LIST is "
          "NAME[:KINDS][,NAME[:KINDS]...]\n"
          "\t\twhere KINDS is N, A-B, A- or all (NAME alone means all its kinds), e.g.\n"
          "\t\t-effect retro:0-3,hill_event:300,5. -effect list lists the effects\n");
      printf("  -pause SECONDS\tWith -effect, the rest between events (default 4)\n");
      printf("  -time SECONDS\tWith -effect, cut each event off after SECONDS\n");
      printf("  -shuffle\tWith -effect, show the events in a new random order each pass\n");
      return 0;
    } else if (strcmp("-root", argv[i]) == 0) {
      fullscreen = true;
    } else if (strcmp("-noflip", argv[i]) == 0) {
      animate = false;
    } else if (strcmp("-anykeyclose", argv[i]) == 0) {
      anykeyclose = true;
    } else if (strcmp("-ampm", argv[i]) == 0) {
      twentyfourh = false;
    } else if (strcmp("-leadingzero", argv[i]) == 0) {
      leadingzero = true;
    } else if (strcmp("-noclock", argv[i]) == 0) {
      show_clock = false;
    } else if (strcmp("-nodate", argv[i]) == 0) {
      show_date = false;
    } else if (strcmp("-r", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      int parsed_width, parsed_height;
      char trailing;
      if (sscanf(value, "%dx%d%c", &parsed_width, &parsed_height, &trailing) != 2 ||
          parsed_width < 1 || parsed_width > 16384 || parsed_height < 1 || parsed_height > 16384) {
        fprintf(stderr, "Invalid resolution -- %s (expected WxH, e.g. 1280x720)\n", value);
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
        fprintf(stderr, "Invalid %s -- %s\n", is_width ? "width" : "height", value);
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
        fprintf(stderr, "Invalid scale factor -- %s (expected a number above 0)\n", value);
        return 1;
      }
      display_scale_factor = parsed;
    } else if (strcmp("-window-id", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      long parsed;
      if (!parse_int_in_range(value, 1, 0xffffffffL, &parsed)) {
        fprintf(stderr, "Invalid window id -- %s\n", value);
        return 1;
      }
      wid = (Uint32)parsed;
    } else if (strcmp("-seed", argv[i]) == 0) {
      const char *value = option_value(argc, argv, &i);
      if (!value) return 1;
      long parsed;
      if (!parse_int_in_range(value, 0, 0xffffffffL, &parsed)) {
        fprintf(stderr, "Invalid seed -- %s (expected a number)\n", value);
        return 1;
      }
      scene_seed = (Uint32)parsed;
      seed_given = true;
    } else if (strcmp("-shuffle", argv[i]) == 0) {
      shuffle_events = true;
    } else if (strcmp("-pause", argv[i]) == 0 || strcmp("-time", argv[i]) == 0) {
      bool is_pause = argv[i][1] == 'p';
      const char *value = option_value(argc, argv, &i);
      double seconds;
      if (!value || !parse_seconds(value, 3600.0, &seconds) || (!is_pause && seconds <= 0.0)) {
        fprintf(stderr, "%s takes a number of seconds%s\n", is_pause ? "-pause" : "-time",
                is_pause ? " from 0 to 3600" : " above 0, up to 3600");
        return 1;
      }
      if (is_pause)
        event_pause_ms = (Uint32)(seconds * 1000.0);
      else
        event_limit_ms = (Uint32)(seconds * 1000.0);
    } else if (strcmp("-effect", argv[i]) == 0) {
      const char *effect_value = option_value(argc, argv, &i);
      if (!effect_value) {
        fprintf(stderr, "Try -effect list for the available effects.\n");
        return 1;
      }
      if (strcmp(effect_value, "list") == 0) {
        for (size_t effect = 0; effect < effect_count; effect++) {
          if (effect_table[effect]->kind_count > 0) {
            printf("%s (kinds 0-%d)\n", effect_table[effect]->name,
                   effect_table[effect]->kind_count - 1);
          } else {
            printf("%s\n", effect_table[effect]->name);
          }
        }
        return 0;
      }
      effect_list = effect_value;
    } else {
      fprintf(stderr, "Invalid option -- %s\n", argv[i]);
      fprintf(stderr, "Try --help for more information.\n");
      return 1;
    }
  }

  if (!effect_list && (event_pause_ms != 4000 || event_limit_ms != 0 || shuffle_events)) {
    fprintf(stderr, "-pause, -time and -shuffle need -effect LIST\n");
    return 1;
  }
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

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    fprintf(stderr, "Unable to init SDL: %s\n", SDL_GetError());
    return 1;
  }
  atexit(SDL_Quit);

  if (!TTF_Init()) {
    fprintf(stderr, "Unable to init SDL_ttf: %s\n", SDL_GetError());
    return 1;
  }
  atexit(TTF_Quit);

  SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, TITLE);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, !fullscreen && wid == 0);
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
    fprintf(stderr, "Unable to create window: %s\n", SDL_GetError());
    return 1;
  }

  renderer = SDL_CreateRenderer(window, NULL);
  if (!renderer) {
    fprintf(stderr, "Unable to create renderer: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    return 1;
  }
  SDL_SetRenderVSync(renderer, 1);
  screen_target.renderer = renderer;

  if (fullscreen || wid) {
    SDL_HideCursor();
  }

  user_event_type = SDL_RegisterEvents(1);
  if (user_event_type == 0) {
    fprintf(stderr, "Unable to register timer event: %s\n", SDL_GetError());
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 1;
  }

  layout_clock(display_scale_factor);
  render_clock(20, 19, false);

  // main loop
  bool done = false;
  SDL_Event event;
  SDL_TimerID timer = SDL_AddTimer(AMBIENT_FRAME_INTERVAL, update_time, NULL);
  if (!timer) {
    fprintf(stderr, "Unable to start clock timer: %s\n", SDL_GetError());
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

  while (!done && SDL_WaitEvent(&event)) {
    if (event.type == user_event_type) {
      time_t rawtime;
      struct tm current_time;
      time(&rawtime);
      if (!localtime_safe(&rawtime, &current_time)) {
        fprintf(stderr, "Unable to convert the current time to local time\n");
        continue;
      }
      bool time_changed = current_time.tm_hour != past_h || current_time.tm_min != past_m;
      if (time_changed) {
        render_animation();
      } else {
        render_clock(20, 19, true);
      }
      continue;
    }
    switch (event.type) {
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      case SDL_EVENT_WINDOW_RESIZED:
        layout_clock(display_scale_factor);
        render_clock(20, 19, true);
        break;

      case SDL_EVENT_KEY_DOWN:
        if (anykeyclose) {
          done = true;
          break;
        }
        switch (event.key.key) {
          case SDLK_ESCAPE:
          case SDLK_Q:
            done = true;
            break;
          default:
            break;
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
