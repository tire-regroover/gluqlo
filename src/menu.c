#include "menu.h"
#include "diagnostics.h"
#include "scene_core.h"
#include "effect_info.h"
#include "i18n.h"

enum {
  ROW_EFFECT, ROW_KIND, ROW_PAUSE, ROW_TIME, ROW_CUSTOM_TIMING, ROW_PLAY_SELECTED, ROW_PLAY_ALL,
  ROW_DETAIL, ROW_LIST, ROW_LIST_HINT, ROW_ADD_KIND, ROW_ADD_ALL, ROW_PLAY_LIST,
  ROW_CLEAR_LIST, ROW_SEED, ROW_RANDOM_SEED, ROW_SCALE, ROW_RESOLUTION, ROW_SHUFFLE, ROW_FULLSCREEN,
  ROW_AMPM, ROW_LEADINGZERO, ROW_FLIP, ROW_CLOCK, ROW_DATE, ROW_INFO, ROW_INFO_DESC,
  ROW_INFO_NEXT, ROW_ACTION_HINT,
  ROW_SCHEDULED, ROW_SCENE_PREV, ROW_SCENE_NEXT, ROW_APPLY, ROW_QUIT,
  ROW_COUNT
};

typedef struct {
  int w, h, x, y, width, height, body_y, body_h, row_h, font_size;
  int padding, label_h, footer_h;
  bool stacked, split_kind;
  float scale;
  int heights[ROW_COUNT], offsets[ROW_COUNT + 1];
} MenuLayout;

/* The layout cache in MenuState stores a raw copy of MenuLayout; the sizes
   must agree or the memcpy in menu_layout() would corrupt memory. */
static_assert(sizeof(((MenuState *)0)->layout_cache) >= sizeof(MenuLayout),
              "MenuState.layout_cache must fit MenuLayout (ROW_COUNT grew?)");

static const char *LIST_HINT = NULL;
static const char *ACTION_HINT = NULL;

static void init_hints(void) {
  if (!LIST_HINT) {
    LIST_HINT = i18n("Add the selected kind or all kinds below, or enter a list such as life:0-3,fractal:23. Tab completes effect names and kinds; repeated Tab cycles the matches.");
    ACTION_HINT = i18n("Changes take effect when Apply settings, Play all kinds, Play selected, Play list, or Normal scheduled mode is selected.");
  }
}

/* Direct keyboard shortcuts, shown as hints beside the rows. Toggle keys
   flip the setting and apply it immediately; action keys run the row's
   action through the parent, exactly like clicking it. Letters are matched
   case-insensitively; Ctrl/Alt combinations are left to the system. */
typedef struct {
  SDL_Keycode key;
  int row;
  const char *hint;
} RowKey;

static const RowKey row_keys[] = {
    {SDLK_S, ROW_SHUFFLE, "S"},
    {SDLK_F, ROW_FULLSCREEN, "F"},
    {SDLK_A, ROW_AMPM, "A"},
    {SDLK_Z, ROW_LEADINGZERO, "Z"},
    {SDLK_L, ROW_FLIP, "L"},
    {SDLK_C, ROW_CLOCK, "C"},
    {SDLK_T, ROW_DATE, "T"},
    {SDLK_I, ROW_INFO, "I"},
    {SDLK_D, ROW_INFO_DESC, "D"},
    {SDLK_Q, ROW_INFO_NEXT, "Q"},
    {SDLK_P, ROW_PLAY_SELECTED, "P"},
    {SDLK_K, ROW_PLAY_ALL, "K"},
    {SDLK_E, ROW_PLAY_LIST, "E"},
    {SDLK_N, ROW_SCHEDULED, "N"},
    {SDLK_B, ROW_SCENE_PREV, "B"},
    {SDLK_G, ROW_SCENE_NEXT, "G"},
};

static const RowKey *row_key(int row) {
  for (size_t i = 0; i < sizeof(row_keys) / sizeof(row_keys[0]); i++)
    if (row_keys[i].row == row) return &row_keys[i];
  return NULL;
}

enum {
  LOG_FONT_COPY, LOG_FONT_PRIMARY, LOG_FONT_DATE, LOG_FONT_BUNDLED, LOG_FONT_SIZE,
  LOG_TEXT_SIZE, LOG_TEXT_SURFACE, LOG_TEXT_WRAPPED, LOG_TEXTURE_CREATE,
  LOG_TEXTURE_RENDER, LOG_DRAW_COLOR, LOG_DRAW_FILL, LOG_CLIP, LOG_BLEND,
  LOG_RENDER_STATE, LOG_COORDINATES, LOG_TEXT_INPUT, LOG_NO_RENDERER,
  LOG_DISPLAY_SCALE, LOG_SAFE_AREA, LOG_TEXT_AREA
};

static void log_failure(MenuState *m, int operation, const char *what) {
  Uint64 bit = (Uint64)1 << operation;
  if (!(m->logged_failures & bit)) {
    bool colored = diagnostic_color_enabled();
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%sMenu: %s: %s%s",
                 colored ? "\033[31m" : "", what, SDL_GetError(), colored ? "\033[0m" : "");
    m->logged_failures |= bit;
  }
}

static void ensure_font(MenuState *m, int size);
static void invalidate_cache(MenuState *m);
static const EffectSpec *selected_effect(const MenuState *m);
static bool has_stepper(int row);
static void update_text_input_area(MenuState *m);

typedef struct {
  const char *name;
  const char *description;
  char fallback[80];
} DetailText;

static void detail_text(const MenuState *m, DetailText *detail) {
  memset(detail, 0, sizeof(*detail));
  const EffectSpec *spec = selected_effect(m);
  if (!spec) {
    detail->name = i18n("No effect selected");
  } else if (!spec->kind_count) {
    detail->name = effect_kind_name(spec, -1);
    detail->description = effect_kind_description(spec, -1);
  } else {
    char *end = NULL;
    long kind = strtol(m->kind, &end, 10);
    if (end != m->kind && *end == '\0' && kind >= 0 && kind < spec->kind_count) {
      detail->name = effect_kind_name(spec, (int)kind);
      detail->description = effect_kind_description(spec, (int)kind);
    } else {
      SDL_snprintf(detail->fallback, sizeof(detail->fallback), i18n("Enter a kind from 0 to %d"),
                   spec->kind_count - 1);
      detail->name = detail->fallback;
    }
  }
}

static int wrapped_height(MenuState *m, const char *text, int width) {
  if (!text || !*text || !m->ui_font) return 0;
  int height = 0;
  if (!TTF_GetStringSizeWrapped(m->ui_font, text, 0, width, NULL, &height)) {
    log_failure(m, LOG_TEXT_SIZE, "measuring wrapped text");
    return m->font_size + 5;
  }
  return height;
}

static int clamp_int(int value, int lo, int hi) {
  if (value < lo) return lo;
  if (value > hi) return hi;
  return value;
}

static void layout_metrics(MenuLayout *l, const SDL_Rect *safe) {
  l->padding = (int)ceilf(8 * l->scale);
  int margin = l->padding;
  if (2 * margin >= safe->w) margin = 0;
  l->x = safe->x + margin;
  l->y = safe->y;
  l->width = safe->w - 2 * margin;
  l->height = safe->h;
  l->row_h = (int)ceilf(48 * l->scale);
  l->font_size = (int)ceilf(16 * l->scale);
  l->label_h = l->font_size + l->padding;
  l->stacked = l->width < (int)ceilf(600 * l->scale);
  l->split_kind = l->stacked && l->width < 5 * l->row_h;
}

static MenuLayout menu_layout(MenuState *m) {
  int w = screen && screen->w > 0 ? screen->w : 1;
  int h = screen && screen->h > 0 ? screen->h : 1;
  float scale = m->window ? SDL_GetWindowDisplayScale(m->window) : 1.0f;
  if (!(scale > 0.0f)) {
    log_failure(m, LOG_DISPLAY_SCALE, "reading display scale");
    scale = 1.0f;
  }
  SDL_Rect safe = {0, 0, w, h};
  if (m->window && renderer) {
    SDL_Rect window_safe;
    float x1, y1, x2, y2;
    if (SDL_GetWindowSafeArea(m->window, &window_safe) &&
        SDL_RenderCoordinatesFromWindow(renderer, (float)window_safe.x, (float)window_safe.y, &x1, &y1) &&
        SDL_RenderCoordinatesFromWindow(renderer, (float)(window_safe.x + window_safe.w),
                                        (float)(window_safe.y + window_safe.h), &x2, &y2)) {
      int left = clamp_int((int)ceilf(x1), 0, w - 1);
      int top = clamp_int((int)ceilf(y1), 0, h - 1);
      int right = clamp_int((int)floorf(x2), left + 1, w);
      int bottom = clamp_int((int)floorf(y2), top + 1, h);
      safe = (SDL_Rect){left, top, right - left, bottom - top};
    } else {
      log_failure(m, LOG_SAFE_AREA, "reading window safe area");
    }
  }

  /* The cached layout is valid only while every input it was computed from
     is unchanged: size, display scale, safe area, font size, and the texts
     that drive row heights (selected effect/kind and the error message). */
  if (m->layout_cache_key.valid &&
      m->layout_cache_key.w == w &&
      m->layout_cache_key.h == h &&
      m->layout_cache_key.scale == scale &&
      SDL_RectsEqual(&m->layout_cache_key.safe, &safe) &&
      m->layout_cache_key.font_size == m->font_size &&
      m->layout_cache_key.effect_index == m->effect_index &&
      strcmp(m->layout_cache_key.kind, m->kind) == 0 &&
      strcmp(m->layout_cache_key.error, m->error) == 0) {
    MenuLayout cached;
    memcpy(&cached, &m->layout_cache, sizeof(cached));
    return cached;
  }

  MenuLayout l;
  l.w = w;
  l.h = h;
  l.scale = scale;
  layout_metrics(&l, &safe);
  ensure_font(m, l.font_size);
  init_hints();
  DetailText detail;
  detail_text(m, &detail);
  int wrap_width = l.width > 2 * l.padding ? l.width - 2 * l.padding : 1;
  int detail_h = l.font_size + l.padding + wrapped_height(m, detail.name, wrap_width) +
                 wrapped_height(m, detail.description, wrap_width);
  for (int row = 0; row < ROW_COUNT; ++row) l.heights[row] = l.row_h;
  if (l.stacked) {
    l.heights[ROW_EFFECT] += l.label_h;
    for (int row = 0; row < ROW_COUNT; row++)
      if (has_stepper(row)) l.heights[row] += l.label_h;
    if (l.split_kind) l.heights[ROW_KIND] += l.row_h;
  }
  if (detail_h > l.row_h) l.heights[ROW_DETAIL] = detail_h;
  int list_hint_h = wrapped_height(m, LIST_HINT, wrap_width) + l.padding;
  int action_hint_h = wrapped_height(m, ACTION_HINT, wrap_width) + l.padding;
  if (list_hint_h > l.row_h) l.heights[ROW_LIST_HINT] = list_hint_h;
  if (action_hint_h > l.row_h) l.heights[ROW_ACTION_HINT] = action_hint_h;
  l.offsets[0] = 0;
  for (int row = 0; row < ROW_COUNT; ++row)
    l.offsets[row + 1] = l.offsets[row] + l.heights[row];
  int header = l.row_h + l.font_size + l.padding;
  if (m->error[0]) {
    int needed = l.row_h + l.padding + wrapped_height(m, m->error, wrap_width);
    if (needed > header) header = needed;
  }
  if (header > l.height / 2) header = l.height / 2;
  l.footer_h = l.height >= l.row_h * 4 ? l.font_size + l.padding : 0;
  l.body_y = l.y + header;
  l.body_h = l.height - header - l.footer_h;
  if (l.body_h < 1) l.body_h = 1;
  
  /* Cache the computed layout and every input it was derived from. */
  memcpy(&m->layout_cache, &l, sizeof(l));
  m->layout_cache_key.valid = true;
  m->layout_cache_key.w = w;
  m->layout_cache_key.h = h;
  m->layout_cache_key.scale = scale;
  m->layout_cache_key.safe = safe;
  m->layout_cache_key.font_size = m->font_size;
  m->layout_cache_key.effect_index = m->effect_index;
  SDL_strlcpy(m->layout_cache_key.kind, m->kind, sizeof(m->layout_cache_key.kind));
  SDL_strlcpy(m->layout_cache_key.error, m->error, sizeof(m->layout_cache_key.error));

  return l;
}

static int max_scroll(const MenuLayout *l) {
  int max = l->offsets[ROW_COUNT] - l->body_h;
  return max > 0 ? max : 0;
}

static int row_top(const MenuLayout *l, int row) {
  return l->offsets[row];
}

static int row_height(const MenuLayout *l, int row) {
  return l->heights[row];
}

static void clamp_scroll(MenuState *m, const MenuLayout *l) {
  m->scroll = clamp_int(m->scroll, 0, max_scroll(l));
}

/* Fling momentum lives in menu_handle_event (velocity sampling) and
   menu_render (the per-frame coast), as on l-space commit 3322711.
   stop_fling() cancels the coast when a key, wheel or new touch arrives. */
static void stop_fling(MenuState *m) {
  m->fling_velocity = 0;
  m->fling_remainder = 0;
}

static void reveal_focus(MenuState *m, const MenuLayout *l) {
  int top = row_top(l, m->focus);
  int bottom = top + row_height(l, m->focus);
  if (bottom - top > l->body_h) {
    m->scroll = top;
    clamp_scroll(m, l);
    return;
  }
  if (top < m->scroll) m->scroll = top;
  if (bottom > m->scroll + l->body_h) m->scroll = bottom - l->body_h;
  clamp_scroll(m, l);
}

static char *field(MenuState *m, int row, size_t *capacity) {
  switch (row) {
    case ROW_KIND: *capacity = sizeof(m->kind); return m->kind;
    case ROW_LIST: *capacity = sizeof(m->effect_list); return m->effect_list;
    case ROW_PAUSE: *capacity = sizeof(m->pause); return m->pause;
    case ROW_TIME: *capacity = sizeof(m->time); return m->time;
    case ROW_SEED: *capacity = sizeof(m->seed); return m->seed;
    case ROW_SCALE: *capacity = sizeof(m->scale); return m->scale;
    case ROW_RESOLUTION: *capacity = sizeof(m->resolution); return m->resolution;
    default: *capacity = 0; return NULL;
  }
}

static const EffectSpec *selected_effect(const MenuState *m) {
  return effect_count && m->effect_index < effect_count ? effect_table[m->effect_index] : NULL;
}

static void complete_reset(MenuState *m);

static void stop_edit(MenuState *m) {
  if (m->editing && m->window && !SDL_StopTextInput(m->window))
    log_failure(m, LOG_TEXT_INPUT, "stopping text input");
  m->editing = false;
  m->select_all = false;
  m->text_area_set = false;
  complete_reset(m);
}

static void start_edit(MenuState *m) {
  size_t capacity;
  char *text = field(m, m->focus, &capacity);
  const EffectSpec *spec = selected_effect(m);
  if (!text || (m->focus == ROW_KIND && (!spec || spec->kind_count == 0))) return;
  /* Editing a timing box means you want it used. */
  if (m->focus == ROW_PAUSE || m->focus == ROW_TIME) m->custom_timing = true;
  text[capacity - 1] = '\0';
  m->cursor = strlen(text);
  m->editing = true;
  m->select_all = false;
  update_text_input_area(m);
  if (m->window && !SDL_StartTextInput(m->window))
    log_failure(m, LOG_TEXT_INPUT, "starting text input");
}

static void change_focus(MenuState *m, int row) {
  stop_edit(m);
  m->focus = row;
  MenuLayout l = menu_layout(m);
  reveal_focus(m, &l);
}

static void step_effect(MenuState *m, int direction) {
  if (!effect_count) return;
  if (m->effect_index >= effect_count) m->effect_index = 0;
  else if (direction > 0) m->effect_index = (m->effect_index + 1) % effect_count;
  else m->effect_index = (m->effect_index + effect_count - 1) % effect_count;
  SDL_strlcpy(m->kind, "0", sizeof(m->kind));
  m->error[0] = '\0';
}

static void step_kind(MenuState *m, int amount) {
  const EffectSpec *spec = selected_effect(m);
  if (!spec || spec->kind_count <= 0) return;
  char *end = NULL;
  long kind = strtol(m->kind, &end, 10);
  if (end == m->kind || *end != '\0' || kind < 0 || kind >= spec->kind_count) {
    SDL_snprintf(m->error, sizeof(m->error), i18n("%s kind must be from 0 to %d."),
                 spec->name, spec->kind_count - 1);
    return;
  }
  kind = (kind + amount % spec->kind_count + spec->kind_count) % spec->kind_count;
  SDL_snprintf(m->kind, sizeof(m->kind), "%ld", kind);
  m->error[0] = '\0';
}

typedef struct {
  SDL_Rect minus, plus, minus_fast, plus_fast, value;
} StepGeometry;

static StepGeometry step_geometry(const MenuLayout *l, int row, int y) {
  StepGeometry g = {};
  int left = l->stacked ? l->x : l->x + l->width * 43 / 100;
  int right = l->x + l->width;
  int available = right - left;
  int button = l->row_h;
  if (button * 3 > available) button = available / 3;
  int controls_y = y + (l->stacked ? l->label_h : 0);
  g.minus = (SDL_Rect){left, controls_y, button, l->row_h};
  g.plus = (SDL_Rect){right - button, controls_y, button, l->row_h};
  int value_left = left + button, value_right = right - button;
  if (row == ROW_KIND) {
    if (l->split_kind) {
      int half = available / 2;
      g.minus_fast = (SDL_Rect){left, controls_y + l->row_h, half, l->row_h};
      g.plus_fast = (SDL_Rect){left + half, controls_y + l->row_h, available - half, l->row_h};
    } else {
      g.minus_fast = (SDL_Rect){value_left, controls_y, button, l->row_h};
      g.plus_fast = (SDL_Rect){value_right - button, controls_y, button, l->row_h};
      value_left += button;
      value_right -= button;
    }
  }
  g.value = (SDL_Rect){value_left, controls_y, value_right - value_left, l->row_h};
  return g;
}

static bool has_stepper(int row) {
  return row == ROW_KIND || row == ROW_PAUSE || row == ROW_TIME || row == ROW_SEED ||
         row == ROW_SCALE || row == ROW_RESOLUTION;
}

static void step_preset(MenuState *m, char *text, size_t capacity, const double *presets,
                        size_t count, double minimum, double maximum, bool zero_allowed,
                        int direction) {
  char *end = NULL;
  double current = strtod(text, &end);
  if (end == text || *end != '\0' || !isfinite(current) ||
      current < minimum || current > maximum || (!zero_allowed && current == 0)) {
    SDL_strlcpy(m->error, i18n("Enter a valid value before choosing a preset."), sizeof(m->error));
    return;
  }
  if (direction > 0) {
    for (size_t i = 0; i < count; i++) {
      if (presets[i] > current) {
        SDL_snprintf(text, capacity, "%g", presets[i]);
        break;
      }
    }
  } else {
    for (size_t i = count; i > 0; i--) {
      if (presets[i - 1] < current) {
        SDL_snprintf(text, capacity, "%g", presets[i - 1]);
        break;
      }
    }
  }
  m->error[0] = '\0';
}

static void step_field(MenuState *m, int row, int direction) {
  static const double pauses[] = {0, 0.1, 0.25, 0.5, 1, 2, 4, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600};
  static const double times[] = {0, 0.1, 0.25, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600};
  static const double scales[] = {0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 3, 4, 8, 16};
  static const int resolutions[][2] = {
      {640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1920, 1080},
      {2560, 1440}, {3840, 2160}};
  if (row == ROW_KIND) {
    step_kind(m, direction);
  } else if (row == ROW_PAUSE) {
    m->custom_timing = true;
    step_preset(m, m->pause, sizeof(m->pause), pauses, sizeof(pauses) / sizeof(pauses[0]),
                0, 3600, true, direction);
  } else if (row == ROW_TIME) {
    m->custom_timing = true;
    step_preset(m, m->time, sizeof(m->time), times, sizeof(times) / sizeof(times[0]),
                0, 3600, true, direction);
  } else if (row == ROW_SCALE) {
    step_preset(m, m->scale, sizeof(m->scale), scales, sizeof(scales) / sizeof(scales[0]),
                0, 16, false, direction);
  } else if (row == ROW_SEED) {
    char *end = NULL;
    long long value = strtoll(m->seed, &end, 0);
    if (!m->seed[0]) {
      SDL_strlcpy(m->seed, "0", sizeof(m->seed));
    } else if (end == m->seed || *end != '\0' || value < 0 || value > UINT32_MAX) {
      SDL_strlcpy(m->error, i18n("Seed must be an integer from 0 to 4294967295."), sizeof(m->error));
      return;
    } else if ((direction < 0 && value == 0) || (direction > 0 && value == UINT32_MAX)) {
      m->seed[0] = '\0';
    } else {
      SDL_snprintf(m->seed, sizeof(m->seed), "%u", (unsigned)(value + direction));
    }
    m->error[0] = '\0';
  } else if (row == ROW_RESOLUTION) {
    int w, h;
    char trailing;
    if (sscanf(m->resolution, "%dx%d%c", &w, &h, &trailing) != 2 ||
        w < 1 || w > 16384 || h < 1 || h > 16384) {
      SDL_strlcpy(m->error, i18n("Resolution must be WxH, from 1 to 16384 pixels."), sizeof(m->error));
      return;
    }
    long area = (long)w * h;
    size_t count = sizeof(resolutions) / sizeof(resolutions[0]);
    for (size_t n = 0; n < count; n++) {
      size_t i = direction > 0 ? n : count - n - 1;
      long candidate = (long)resolutions[i][0] * resolutions[i][1];
      if ((direction > 0 && candidate > area) || (direction < 0 && candidate < area)) {
        SDL_snprintf(m->resolution, sizeof(m->resolution), "%dx%d", resolutions[i][0], resolutions[i][1]);
        break;
      }
    }
    m->error[0] = '\0';
  }
}

/* --- Tab completion in the effect-list field, the way bash/zsh do it ------
   Tab completes the comma-token under the cursor against the effect names
   (and name:kind once a colon is typed). A unique match completes fully;
   several matches extend to their longest common prefix, list the candidates
   in the hint line, and repeated Tab cycles through them. Any other edit
   resets the cycle. */
static void complete_reset(MenuState *m) {
  m->complete_count = 0;
  m->complete_cycling = false;
}

static size_t token_start(const char *text, size_t cursor) {
  size_t start = cursor;
  while (start > 0 && text[start - 1] != ',') start--;
  return start;
}

static void complete_list(MenuState *m, char *text, size_t capacity) {
  size_t start = token_start(text, m->cursor);
  size_t plen = m->cursor - start;
  if (plen >= sizeof(m->complete_prefix)) plen = sizeof(m->complete_prefix) - 1;
  memcpy(m->complete_prefix, text + start, plen);
  m->complete_prefix[plen] = '\0';
  m->complete_start = start;
  m->complete_count = 0;
  m->complete_index = 0;
  const char *colon = strchr(m->complete_prefix, ':');
  static char kind_candidates[64][160];  // stable storage for name:kind matches
  for (size_t i = 0; i < effect_count && m->complete_count < 64; i++) {
    const EffectSpec *spec = effect_table[i];
    if (colon) {
      // name:kind — complete the kind number against the effect's kinds.
      size_t nlen = (size_t)(colon - m->complete_prefix);
      if (strlen(spec->name) != nlen || strncmp(spec->name, m->complete_prefix, nlen))
        continue;
      for (int k = 0; k < spec->kind_count && m->complete_count < 64; k++) {
        char *slot = kind_candidates[m->complete_count];
        SDL_snprintf(slot, sizeof(kind_candidates[0]), "%s:%d", spec->name, k);
        if (!strncmp(slot, m->complete_prefix, plen))
          m->complete_matches[m->complete_count++] = slot;
      }
    } else if (!strncmp(spec->name, m->complete_prefix, plen)) {
      m->complete_matches[m->complete_count++] = spec->name;
    }
  }
  (void)capacity;
}

// Replace the token [complete_start, cursor) with `match`.
static void complete_apply(MenuState *m, char *text, size_t capacity, const char *match) {
  size_t len = strlen(text), mlen = strlen(match);
  size_t tail = len - m->cursor;
  if (m->complete_start + mlen + tail >= capacity) return;
  memmove(text + m->complete_start + mlen, text + m->cursor, tail + 1);
  memcpy(text + m->complete_start, match, mlen);
  m->cursor = m->complete_start + mlen;
}

static void complete_tab(MenuState *m, char *text, size_t capacity, bool back) {
  size_t start = token_start(text, m->cursor);
  size_t plen = m->cursor - start;
  // The cycle stays live while the token is exactly the common prefix or the
  // candidate last shown; any other edit rebuilds the candidate list.
  bool cycling = m->complete_cycling && m->complete_count > 1 &&
                 start == m->complete_start &&
                 ((plen == strlen(m->complete_prefix) &&
                   !strncmp(text + start, m->complete_prefix, plen)) ||
                  (plen == strlen(m->complete_matches[m->complete_index]) &&
                   !strncmp(text + start, m->complete_matches[m->complete_index], plen)));
  if (!cycling) complete_list(m, text, capacity);
  if (!m->complete_count) return;
  if (m->complete_count == 1) {
    complete_apply(m, text, capacity, m->complete_matches[0]);
    complete_reset(m);
    m->error[0] = '\0';
    return;
  }
  if (!cycling) {
    // First Tab: extend to the longest common prefix of all candidates and
    // remember it, so the next Tab starts cycling from candidate 0.
    size_t common = strlen(m->complete_matches[0]);
    for (size_t i = 1; i < m->complete_count; i++) {
      size_t j = 0;
      while (j < common && m->complete_matches[i][j] == m->complete_matches[0][j]) j++;
      common = j;
    }
    if (common >= sizeof(m->complete_prefix)) common = sizeof(m->complete_prefix) - 1;
    memcpy(m->complete_prefix, m->complete_matches[0], common);
    m->complete_prefix[common] = '\0';
    if (common > plen) complete_apply(m, text, capacity, m->complete_prefix);
    m->complete_cycling = true;
    m->complete_index = 0;
  } else {
    size_t shown = strlen(m->complete_matches[m->complete_index]);
    bool on_candidate = plen == shown &&
                        !strncmp(text + start, m->complete_matches[m->complete_index], plen);
    if (on_candidate)
      m->complete_index = (m->complete_index + (back ? m->complete_count - 1 : 1)) %
                          m->complete_count;
    else if (back)
      m->complete_index = m->complete_count - 1;
    complete_apply(m, text, capacity, m->complete_matches[m->complete_index]);
  }
  // Show the candidates in the hint line, bash-style.
  char listing[512] = "";
  size_t used = 0;
  for (size_t i = 0; i < m->complete_count; i++) {
    size_t n = strlen(m->complete_matches[i]);
    if (used + n + 2 >= sizeof(listing)) {
      SDL_strlcat(listing, " ...", sizeof(listing));
      break;
    }
    if (used) listing[used++] = ' ';
    memcpy(listing + used, m->complete_matches[i], n);
    used += n;
    listing[used] = '\0';
  }
  SDL_strlcpy(m->error, listing, sizeof(m->error));
}

static void add_to_list(MenuState *m, bool all) {
  const EffectSpec *spec = selected_effect(m);
  if (!spec) {
    SDL_strlcpy(m->error, i18n("Select an effect."), sizeof(m->error));
    return;
  }
  char item[128];
  if (!all && spec->kind_count) {
    char *end = NULL;
    long kind = strtol(m->kind, &end, 10);
    if (end == m->kind || *end != '\0' || kind < 0 || kind >= spec->kind_count) {
      SDL_snprintf(m->error, sizeof(m->error), i18n("%s kind must be from 0 to %d."),
                   spec->name, spec->kind_count - 1);
      return;
    }
    SDL_snprintf(item, sizeof(item), "%s:%ld", spec->name, kind);
  } else {
    SDL_strlcpy(item, spec->name, sizeof(item));
  }
  size_t used = strlen(m->effect_list), length = strlen(item);
  if (used + (used ? 1 : 0) + length >= sizeof(m->effect_list)) {
    SDL_strlcpy(m->error, i18n("Effect list is full."), sizeof(m->error));
    return;
  }
  if (used) SDL_strlcat(m->effect_list, ",", sizeof(m->effect_list));
  SDL_strlcat(m->effect_list, item, sizeof(m->effect_list));
  m->error[0] = '\0';
}

static SDL_Rect close_geometry(const MenuLayout *l) {
  int width = l->width / 3;
  int max_width = (int)ceilf(90 * l->scale);
  if (width > max_width) width = max_width;
  SDL_Rect rect = {l->x + l->width - width, l->y, width, l->row_h};
  return rect;
}

static SDL_Rect apply_geometry(const MenuLayout *l) {
  SDL_Rect rect = close_geometry(l);
  rect.x -= rect.w;
  return rect;
}

static bool contains(const SDL_Rect *rect, float x, float y) {
  return rect->w > 0 && rect->h > 0 && x >= rect->x && x < rect->x + rect->w &&
         y >= rect->y && y < rect->y + rect->h;
}

static void update_text_input_area(MenuState *m) {
  if (!m->editing || !m->window || !renderer) return;
  MenuLayout l = menu_layout(m);
  int y = l.body_y + row_top(&l, m->focus) - m->scroll;
  SDL_Rect area;
  if (has_stepper(m->focus)) {
    area = step_geometry(&l, m->focus, y).value;
  } else {
    area = (SDL_Rect){l.x + l.width * 43 / 100, y,
                      l.width - l.width * 43 / 100, l.heights[m->focus]};
  }
  SDL_Rect body = {l.x, l.body_y, l.width, l.body_h};
  SDL_Rect visible;
  if (!SDL_GetRectIntersection(&area, &body, &visible)) return;
  float x1, y1, x2, y2;
  if (!SDL_RenderCoordinatesToWindow(renderer, (float)visible.x, (float)visible.y, &x1, &y1) ||
      !SDL_RenderCoordinatesToWindow(renderer, (float)(visible.x + visible.w),
                                     (float)(visible.y + visible.h), &x2, &y2)) {
    log_failure(m, LOG_COORDINATES, "converting text input coordinates");
    return;
  }
  SDL_Rect window_area = {(int)floorf(x1), (int)floorf(y1),
                         (int)ceilf(x2) - (int)floorf(x1), (int)ceilf(y2) - (int)floorf(y1)};
  if (!m->text_area_set || memcmp(&window_area, &m->text_area, sizeof(window_area)) != 0) {
    if (!SDL_SetTextInputArea(m->window, &window_area, 0))
      log_failure(m, LOG_TEXT_AREA, "setting text input area");
    else {
      m->text_area = window_area;
      m->text_area_set = true;
    }
  }
}

static bool *toggle(MenuState *m, int row) {
  switch (row) {
    case ROW_SHUFFLE: return &m->shuffle;
    case ROW_FULLSCREEN: return &m->fullscreen;
    case ROW_CUSTOM_TIMING: return &m->custom_timing;
    case ROW_AMPM: return &m->ampm;
    case ROW_LEADINGZERO: return &m->leadingzero;
    case ROW_FLIP: return &m->flip;
    case ROW_CLOCK: return &m->clock;
    case ROW_DATE: return &m->date;
    case ROW_INFO: return &m->info;
    case ROW_INFO_DESC: return &m->info_desc;
    case ROW_INFO_NEXT: return &m->info_next;
    default: return NULL;
  }
}

/* A direct shortcut key: toggles apply immediately (the parent applies the
   settings on any menu event); action rows return their action like a click.
   Returns true when the key was consumed. */
static bool shortcut_key(MenuState *m, SDL_Keycode key, MenuAction *action) {
  *action = MENU_ACTION_NONE;
  /* SDL reports letter keys as uppercase keycodes regardless of Shift. */
  for (size_t i = 0; i < sizeof(row_keys) / sizeof(row_keys[0]); i++) {
    if (row_keys[i].key != key) continue;
    int row = row_keys[i].row;
    change_focus(m, row);
    bool *value = toggle(m, row);
    if (value) {
      *value = !*value;
      m->error[0] = '\0';
    } else {
      switch (row) {
        case ROW_PLAY_SELECTED: *action = MENU_ACTION_PLAY_SELECTED; break;
        case ROW_PLAY_ALL: *action = MENU_ACTION_PLAY_ALL; break;
        case ROW_PLAY_LIST: *action = MENU_ACTION_PLAY_LIST; break;
        case ROW_SCHEDULED: *action = MENU_ACTION_RESET_SCHEDULED; break;
        case ROW_SCENE_PREV: *action = MENU_ACTION_SCENE_PREV; break;
        case ROW_SCENE_NEXT: *action = MENU_ACTION_SCENE_NEXT; break;
        default: break;
      }
    }
    return true;
  }
  return false;
}

static MenuAction activate(MenuState *m, int direction) {
  size_t capacity;
  if (m->focus == ROW_EFFECT) {
    step_effect(m, direction);
  } else if (field(m, m->focus, &capacity)) {
    start_edit(m);
  } else {
    bool *value = toggle(m, m->focus);
    if (value) {
      *value = !*value;
      m->error[0] = '\0';
    } else {
      switch (m->focus) {
        case ROW_PLAY_ALL: return MENU_ACTION_PLAY_ALL;
        case ROW_PLAY_SELECTED: return MENU_ACTION_PLAY_SELECTED;
        case ROW_PLAY_LIST: return MENU_ACTION_PLAY_LIST;
        case ROW_ADD_KIND: add_to_list(m, false); break;
        case ROW_ADD_ALL: add_to_list(m, true); break;
        case ROW_CLEAR_LIST: m->effect_list[0] = '\0'; m->error[0] = '\0'; break;
        case ROW_RANDOM_SEED: m->seed[0] = '\0'; m->error[0] = '\0'; break;
        case ROW_SCHEDULED: return MENU_ACTION_RESET_SCHEDULED;
        case ROW_SCENE_PREV: return MENU_ACTION_SCENE_PREV;
        case ROW_SCENE_NEXT: return MENU_ACTION_SCENE_NEXT;
        case ROW_APPLY: return MENU_ACTION_APPLY_SETTINGS;
        case ROW_QUIT: return MENU_ACTION_QUIT;
      }
    }
  }
  return MENU_ACTION_NONE;
}

static size_t previous_char(const char *text, size_t pos) {
  if (pos == 0) return 0;
  --pos;
  while (pos > 0 && ((unsigned char)text[pos] & 0xc0) == 0x80) --pos;
  return pos;
}

static size_t next_char(const char *text, size_t pos) {
  if (!text[pos]) return pos;
  ++pos;
  while (text[pos] && ((unsigned char)text[pos] & 0xc0) == 0x80) ++pos;
  return pos;
}

static void delete_selection(MenuState *m, char *text) {
  if (m->select_all) {
    text[0] = '\0';
    m->cursor = 0;
    m->select_all = false;
  }
}

/* The horizontally scrolled window of a text field: the bytes [start, end)
   drawn around the cursor, and the pixel width of [start, cursor) — where the
   caret sits. Shared by draw_field() and the click-to-caret hit test so the
   two always agree. Widths come from TTF_GetStringSize, the same measurement
   the renderer uses. */
static void field_window(MenuState *m, const char *value, size_t len, size_t cursor,
                         float width, size_t *start_out, size_t *end_out, int *caret_x) {
  size_t start = cursor;
  int measured = 0;
  /* Limit rendered bytes as well as width to avoid enormous textures. */
  while (start > 0 && cursor - start < 128) {
    size_t prev = previous_char(value, start);
    int w = 0;
    if (!TTF_GetStringSize(m->ui_font, value + prev, cursor - prev, &w, NULL)) {
      log_failure(m, LOG_TEXT_SIZE, "measuring field text");
      break;
    }
    if (w > width - 8) break;
    start = prev;
    measured = w;
  }
  size_t end = cursor;
  while (end < len && end - start < 128) end = next_char(value, end);
  *start_out = start;
  *end_out = end;
  *caret_x = measured;
}

/* Standard click-to-place-caret: map a click's x within the field to the
   nearest character boundary of the currently visible text, snapping to
   whichever side of a glyph the click landed on. Returns the byte offset. */
static size_t caret_from_click(MenuState *m, const char *value, size_t start, size_t end,
                               float text_x, float click_x) {
  float target = click_x - text_x;
  if (target <= 0) return start;
  size_t pos = start;
  int left_w = 0;
  while (pos < end) {
    size_t next = next_char(value, pos);
    int w = 0;
    if (!TTF_GetStringSize(m->ui_font, value + pos, next - pos, &w, NULL)) {
      log_failure(m, LOG_TEXT_SIZE, "measuring field text");
      break;
    }
    if (target < left_w + w / 2.0f) return pos;
    left_w += w;
    pos = next;
  }
  return pos;
}

/* Put the caret where the user clicked inside an editable field. Uses the
   same text origin and visible window as menu_render()/draw_field(), so the
   caret lands under the pointer. A click past the visible text goes to the
   end of the field, the standard text-box behavior. */
static void place_caret(MenuState *m, const MenuLayout *l, int row, int row_y, float click_x) {
  size_t capacity;
  char *text = field(m, row, &capacity);
  if (!text || !m->ui_font) return;
  text[capacity - 1] = '\0';
  float text_x;
  float width;
  if (has_stepper(row)) {
    StepGeometry g = step_geometry(l, row, row_y);
    text_x = (float)(g.value.x + l->padding / 2);
    width = (float)(g.value.w - l->padding);
  } else {
    int value_x = l->x + (l->width * 43) / 100;
    text_x = (float)value_x;
    width = (float)(l->x + l->width - l->padding - value_x);
  }
  if (width <= 0) return;
  size_t len = strlen(text);
  /* Click in the empty space after the text: caret to the end, the standard
     text-box behavior. */
  int text_w = 0;
  if (TTF_GetStringSize(m->ui_font, text, len, &text_w, NULL) &&
      click_x > text_x + text_w) {
    m->cursor = len;
    m->select_all = false;
    return;
  }
  size_t start, end;
  int caret_x;
  field_window(m, text, len, m->cursor, width, &start, &end, &caret_x);
  m->cursor = caret_from_click(m, text, start, end, text_x, click_x);
  m->select_all = false;
}

void menu_init(MenuState *m, SDL_Window *window) {
  if (!m) return;
  memset(m, 0, sizeof(*m));
  m->window = window;
  SDL_strlcpy(m->kind, "0", sizeof(m->kind));
  SDL_strlcpy(m->pause, "4", sizeof(m->pause));
  SDL_strlcpy(m->time, "0", sizeof(m->time));
  SDL_strlcpy(m->scale, "1", sizeof(m->scale));
  SDL_strlcpy(m->resolution, "1024x768", sizeof(m->resolution));
  m->flip = m->clock = m->date = true;
  m->info_desc = m->info_next = true;
}

void menu_destroy(MenuState *m) {
  if (!m) return;
  stop_edit(m);
  invalidate_cache(m);
  if (m->ui_font) TTF_CloseFont(m->ui_font);
  m->ui_font = NULL;
  m->font_attempted = false;
  m->font_size = 0;
  m->touch_active = false;
  m->fling_velocity = 0;
}

static MenuAction click(MenuState *m, float x, float y) {
  MenuLayout l = menu_layout(m);
  clamp_scroll(m, &l);
  SDL_Rect close = close_geometry(&l);
  if (contains(&close, x, y)) {
    stop_edit(m);
    return MENU_ACTION_CLOSE;
  }
  SDL_Rect apply = apply_geometry(&l);
  if (contains(&apply, x, y)) {
    stop_edit(m);
    return MENU_ACTION_APPLY_SETTINGS;
  }
  if (x < l.x || x >= l.x + l.width || y < l.body_y || y >= l.body_y + l.body_h)
    return MENU_ACTION_NONE;
  int position = (int)y - l.body_y + m->scroll;
  int row = 0;
  while (row < ROW_COUNT && position >= row_top(&l, row) + row_height(&l, row)) ++row;
  if (row >= ROW_COUNT) return MENU_ACTION_NONE;
  int row_y = l.body_y + row_top(&l, row) - m->scroll;
  if (has_stepper(row) || row == ROW_EFFECT) {
    StepGeometry g = step_geometry(&l, row, row_y);
    int step = contains(&g.minus, x, y) ? -1 : contains(&g.plus, x, y) ? 1 :
               contains(&g.minus_fast, x, y) ? -10 : contains(&g.plus_fast, x, y) ? 10 : 0;
    bool value = contains(&g.value, x, y);
    if (step || value) {
      change_focus(m, row);
      if (row == ROW_EFFECT) step_effect(m, step ? step : 1);
      else if (step) step_field(m, row, step);
      else {
        start_edit(m);
        if (m->editing) place_caret(m, &l, row, row_y, x);
      }
    }
    return MENU_ACTION_NONE;
  }
  /* A plain text field (the Effect list): clicking it starts editing with the
     caret where the click landed, like a standard text box. */
  size_t capacity;
  if (field(m, row, &capacity)) {
    change_focus(m, row);
    start_edit(m);
    if (m->editing) place_caret(m, &l, row, row_y, x);
    return MENU_ACTION_NONE;
  }
  change_focus(m, row);
  return activate(m, x < l.x + l.width * 0.5f ? -1 : 1);
}

MenuAction menu_handle_event(MenuState *m, const SDL_Event *event) {
  if (!m || !event) return MENU_ACTION_NONE;
  MenuLayout l = menu_layout(m);
  clamp_scroll(m, &l);
  if (event->type == SDL_EVENT_KEY_DOWN) {
    SDL_Keycode key = event->key.key;
    /* SDLK_AC_BACK is Android's back button, delivered as a key because
       SDL_HINT_ANDROID_TRAP_BACK_BUTTON is set in main(). While the menu is
       up it must close the menu, not fall through to the app's quit path. */
    if (key == SDLK_ESCAPE || key == SDLK_SPACE || key == SDLK_AC_BACK) {
      stop_edit(m);
      return MENU_ACTION_CLOSE;
    }
    stop_fling(m);
    if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN) {
      m->scroll += key == SDLK_PAGEUP ? -l.body_h : l.body_h;
      clamp_scroll(m, &l);
      return MENU_ACTION_NONE;
    }
    if (key == SDLK_TAB && m->editing && m->focus == ROW_LIST) {
      // Shell-style completion inside the effect-list field.
      size_t capacity;
      char *text = field(m, m->focus, &capacity);
      if (text) {
        text[capacity - 1] = '\0';
        if (m->cursor > strlen(text)) m->cursor = strlen(text);
        m->select_all = false;
        complete_tab(m, text, capacity, (event->key.mod & SDL_KMOD_SHIFT) != 0);
      }
      return MENU_ACTION_NONE;
    }
    if (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_TAB) {
      int dir = key == SDLK_UP || (key == SDLK_TAB && (event->key.mod & SDL_KMOD_SHIFT)) ? -1 : 1;
      change_focus(m, (m->focus + dir + ROW_COUNT) % ROW_COUNT);
      return MENU_ACTION_NONE;
    }
    if (m->editing) {
      size_t capacity;
      char *text = field(m, m->focus, &capacity);
      if (!text) { stop_edit(m); return MENU_ACTION_NONE; }
      text[capacity - 1] = '\0';
      size_t len = strlen(text);
      if (m->cursor > len) m->cursor = len;
      if (key != SDLK_TAB) complete_reset(m);
      if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        stop_edit(m);
      } else if (key == SDLK_A && (event->key.mod & SDL_KMOD_CTRL)) {
        m->select_all = true;
      } else if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_HOME || key == SDLK_END) {
        if (key == SDLK_LEFT) m->cursor = previous_char(text, m->cursor);
        if (key == SDLK_RIGHT) m->cursor = next_char(text, m->cursor);
        if (key == SDLK_HOME) m->cursor = 0;
        if (key == SDLK_END) m->cursor = len;
        m->select_all = false;
      } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
        if (m->select_all) delete_selection(m, text);
        else {
          size_t start = key == SDLK_BACKSPACE ? previous_char(text, m->cursor) : m->cursor;
          size_t end = key == SDLK_DELETE ? next_char(text, m->cursor) : m->cursor;
          memmove(text + start, text + end, len - end + 1);
          m->cursor = start;
        }
        m->error[0] = '\0';
      }
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
      return activate(m, 1);
    } else if (key == SDLK_LEFT || key == SDLK_RIGHT) {
      int dir = key == SDLK_LEFT ? -1 : 1;
      if (has_stepper(m->focus))
        step_field(m, m->focus, m->focus == ROW_KIND && (event->key.mod & SDL_KMOD_SHIFT) ? dir * 10 : dir);
      else if (m->focus == ROW_EFFECT || toggle(m, m->focus)) return activate(m, dir);
    } else if (!(event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI))) {
      MenuAction action;
      if (shortcut_key(m, key, &action)) return action;
    }
  } else if (event->type == SDL_EVENT_TEXT_INPUT && m->editing && event->text.text) {
    size_t capacity;
    char *text = field(m, m->focus, &capacity);
    if (text) {
      complete_reset(m);
      text[capacity - 1] = '\0';
      size_t len = strlen(text), added = strlen(event->text.text);
      if (m->cursor > len) m->cursor = len;
      if (m->select_all) { delete_selection(m, text); len = 0; }
      if (added && added <= capacity - len - 1) {
        memmove(text + m->cursor + added, text + m->cursor, len - m->cursor + 1);
        memcpy(text + m->cursor, event->text.text, added);
        m->cursor += added;
        m->error[0] = '\0';
      }
    }
  } else if (event->type == SDL_EVENT_MOUSE_WHEEL && event->wheel.which != SDL_TOUCH_MOUSEID) {
    stop_fling(m);
    float delta = event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event->wheel.y : event->wheel.y;
    if (delta > 10) delta = 10;
    if (delta < -10) delta = -10;
    m->scroll -= (int)(delta * l.row_h * 3);
    clamp_scroll(m, &l);
  } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_LEFT &&
             event->button.which != SDL_TOUCH_MOUSEID && renderer) {
    stop_fling(m);
    SDL_Event converted = *event;
    if (SDL_ConvertEventToRenderCoordinates(renderer, &converted))
      return click(m, converted.button.x, converted.button.y);
    log_failure(m, LOG_COORDINATES, "converting mouse coordinates");
  } else if ((event->type == SDL_EVENT_FINGER_DOWN || event->type == SDL_EVENT_FINGER_MOTION ||
              event->type == SDL_EVENT_FINGER_UP || event->type == SDL_EVENT_FINGER_CANCELED) && renderer) {
    SDL_Event converted = *event;
    if (!SDL_ConvertEventToRenderCoordinates(renderer, &converted)) {
      log_failure(m, LOG_COORDINATES, "converting touch coordinates");
      return MENU_ACTION_NONE;
    }
    if (event->type == SDL_EVENT_FINGER_DOWN && !m->touch_active) {
      stop_fling(m);
      m->touch_active = true;
      m->touch_dragged = false;
      m->touch_finger = event->tfinger.fingerID;
      m->touch_x = converted.tfinger.x;
      m->touch_y = m->touch_start_y = converted.tfinger.y;
      m->touch_scroll_remainder = 0;
      m->fling_velocity = 0;  // catching a moving list stops it, like Android
      m->touch_sample_count = 0;
    } else if (m->touch_active && event->tfinger.fingerID == m->touch_finger) {
      if (event->type == SDL_EVENT_FINGER_MOTION) {
        bool was_dragged = m->touch_dragged;
        if (fabsf(converted.tfinger.y - m->touch_start_y) > 8 * l.scale ||
            fabsf(converted.tfinger.x - m->touch_x) > 8 * l.scale)
          m->touch_dragged = true;
        if (m->touch_dragged) {
          float delta = (was_dragged ? m->touch_y : m->touch_start_y) - converted.tfinger.y +
                        m->touch_scroll_remainder;
          int pixels = (int)delta;
          m->touch_scroll_remainder = delta - pixels;
          m->scroll += pixels;
          clamp_scroll(m, &l);
          // Keep a short history of (time, y) samples for the fling velocity.
          Uint64 now = SDL_GetTicks();
          if (m->touch_sample_count == 8) {
            for (int s = 0; s < 7; s++) {
              m->touch_sample_ticks[s] = m->touch_sample_ticks[s + 1];
              m->touch_sample_y[s] = m->touch_sample_y[s + 1];
            }
            m->touch_sample_count = 7;
          }
          m->touch_sample_ticks[m->touch_sample_count] = now;
          m->touch_sample_y[m->touch_sample_count] = converted.tfinger.y;
          m->touch_sample_count++;
        }
        m->touch_y = converted.tfinger.y;
      } else {
        bool tap = event->type == SDL_EVENT_FINGER_UP && !m->touch_dragged &&
                   fabsf(converted.tfinger.x - m->touch_x) <= 8 * l.scale &&
                   fabsf(converted.tfinger.y - m->touch_start_y) <= 8 * l.scale;
        m->touch_active = false;
        if (tap) return click(m, converted.tfinger.x, converted.tfinger.y);
        // Fling: velocity from the samples of the last ~100 ms of the drag.
        // A finger that paused before lifting has near-zero velocity, so the
        // list does not jump when you stop and let go.
        if (event->type == SDL_EVENT_FINGER_UP && m->touch_dragged &&
            m->touch_sample_count >= 2) {
          Uint64 now = SDL_GetTicks();
          int newest = m->touch_sample_count - 1;
          int oldest = newest;
          while (oldest > 0 && now - m->touch_sample_ticks[oldest - 1] <= 100) oldest--;
          Uint64 dt_ms = m->touch_sample_ticks[newest] - m->touch_sample_ticks[oldest];
          if (dt_ms >= 10 && now - m->touch_sample_ticks[newest] <= 60) {
            float dy = m->touch_sample_y[oldest] - m->touch_sample_y[newest];
            float v = dy * 1000.0f / (float)dt_ms;
            // Cap like Android's ViewConfiguration maximum fling velocity.
            float cap = 8000.0f * l.scale;
            if (v > cap) v = cap;
            if (v < -cap) v = -cap;
            m->fling_velocity = v;
            m->fling_remainder = 0;
            m->fling_last_ticks = now;
          }
        }
      }
    }
  }
  return MENU_ACTION_NONE;
}

static void set_clip(MenuState *m, const SDL_Rect *clip) {
  if (!SDL_SetRenderClipRect(renderer, clip)) log_failure(m, LOG_CLIP, "setting render clip");
}

static void fill(MenuState *m, float x, float y, float w, float h, SDL_Color c) {
  if (w <= 0 || h <= 0) return;
  if (!SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a))
    log_failure(m, LOG_DRAW_COLOR, "setting draw color");
  SDL_FRect r = {x, y, w, h};
  if (!SDL_RenderFillRect(renderer, &r)) log_failure(m, LOG_DRAW_FILL, "drawing rectangle");
}

static void invalidate_cache(MenuState *m) {
  for (int i = 0; i < m->cache_count; i++) {
    if (m->cache[i].texture) SDL_DestroyTexture(m->cache[i].texture);
  }
  m->cache_count = 0;
  m->layout_cache_key.valid = false;
}

/* Text keys are hashed: effect descriptions reach ~2 KB, too long to store.
   A 32-bit CRC collision would need tens of thousands of distinct cached
   strings; the cache holds 256, so the risk is negligible here. */
static Uint32 text_hash(const char *text) {
  return SDL_crc32(0, text, strlen(text));
}

static SDL_Texture *cache_lookup(MenuState *m, Uint32 hash, SDL_Color color, int wrap_width, int *w, int *h) {
  for (int i = 0; i < m->cache_count; i++) {
    if (m->cache[i].font_size == m->font_size &&
        m->cache[i].wrap_width == wrap_width &&
        m->cache[i].color.r == color.r && m->cache[i].color.g == color.g &&
        m->cache[i].color.b == color.b && m->cache[i].color.a == color.a &&
        m->cache[i].hash == hash) {
      *w = m->cache[i].w;
      *h = m->cache[i].h;
      return m->cache[i].texture;
    }
  }
  return NULL;
}

static void cache_insert(MenuState *m, Uint32 hash, SDL_Color color, int wrap_width,
                         SDL_Texture *texture, int w, int h) {
  enum { CACHE_MAX = (int)(sizeof(m->cache) / sizeof(m->cache[0])) };
  if (m->cache_count >= CACHE_MAX) {
    /* Evict oldest entry */
    SDL_DestroyTexture(m->cache[0].texture);
    memmove(&m->cache[0], &m->cache[1], sizeof(m->cache[0]) * (CACHE_MAX - 1));
    m->cache_count = CACHE_MAX - 1;
  }
  int i = m->cache_count++;
  m->cache[i].hash = hash;
  m->cache[i].color = color;
  m->cache[i].font_size = m->font_size;
  m->cache[i].wrap_width = wrap_width;
  m->cache[i].texture = texture;
  m->cache[i].w = w;
  m->cache[i].h = h;
}

static void text_at(MenuState *m, TTF_Font *font, const char *text, float x, float y, SDL_Color color) {
  if (!font || !text || !*text) return;
  int w, h;
  Uint32 hash = text_hash(text);
  SDL_Texture *texture = cache_lookup(m, hash, color, 0, &w, &h);
  if (!texture) {
    SDL_Surface *surface = TTF_RenderText_Blended(font, text, 0, color);
    if (!surface) {
      log_failure(m, LOG_TEXT_SURFACE, "rendering text");
      return;
    }
    texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (!texture) {
      log_failure(m, LOG_TEXTURE_CREATE, "creating text texture");
      SDL_DestroySurface(surface);
      return;
    }
    w = surface->w;
    h = surface->h;
    cache_insert(m, hash, color, 0, texture, w, h);
    SDL_DestroySurface(surface);
  }
  SDL_FRect dst = {x, y, (float)w, (float)h};
  if (!SDL_RenderTexture(renderer, texture, NULL, &dst))
    log_failure(m, LOG_TEXTURE_RENDER, "drawing text texture");
}

static void wrapped_text_at(MenuState *m, TTF_Font *font, const char *text, float x, float y,
                            int width, SDL_Color color) {
  if (!font || !text || !*text || width <= 0) return;
  int w, h;
  Uint32 hash = text_hash(text);
  SDL_Texture *texture = cache_lookup(m, hash, color, width, &w, &h);
  if (!texture) {
    SDL_Surface *surface = TTF_RenderText_Blended_Wrapped(font, text, 0, color, width);
    if (!surface) {
      log_failure(m, LOG_TEXT_WRAPPED, "rendering wrapped text");
      return;
    }
    texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (!texture) {
      log_failure(m, LOG_TEXTURE_CREATE, "creating text texture");
      SDL_DestroySurface(surface);
      return;
    }
    w = surface->w;
    h = surface->h;
    cache_insert(m, hash, color, width, texture, w, h);
    SDL_DestroySurface(surface);
  }
  SDL_FRect dst = {x, y, (float)w, (float)h};
  if (!SDL_RenderTexture(renderer, texture, NULL, &dst))
    log_failure(m, LOG_TEXTURE_RENDER, "drawing text texture");
}

static void ensure_font(MenuState *m, int size) {
  if (!m->ui_font && !m->font_attempted) {
    m->font_attempted = true;
    if (font_date) {
      m->ui_font = TTF_CopyFont(font_date);
      if (!m->ui_font) log_failure(m, LOG_FONT_COPY, "copying date font");
    }
#ifdef DATE_FONT_PRIMARY_PATH
    if (!m->ui_font) {
      m->ui_font = TTF_OpenFont(DATE_FONT_PRIMARY_PATH, (float)size);
      if (!m->ui_font) log_failure(m, LOG_FONT_PRIMARY, "opening primary menu font");
    }
#endif
#ifdef DATE_FONT_PATH
    if (!m->ui_font) {
      m->ui_font = TTF_OpenFont(DATE_FONT_PATH, (float)size);
      if (!m->ui_font) log_failure(m, LOG_FONT_DATE, "opening fallback date font");
    }
#endif
    if (!m->ui_font) {
      m->ui_font = TTF_OpenFont("assets/Audiowide-Regular.ttf", (float)size);
      if (!m->ui_font) log_failure(m, LOG_FONT_BUNDLED, "opening bundled menu font");
    }
    /* A freshly loaded font invalidates anything measured or rendered with
       the previous (absent) one, including the cached layout. */
    invalidate_cache(m);
  }
  if (m->ui_font && m->font_size != size) {
    if (TTF_SetFontSize(m->ui_font, (float)size)) {
      m->font_size = size;
      invalidate_cache(m);
    } else log_failure(m, LOG_FONT_SIZE, "sizing menu font");
  }
}

static const char *row_label(int row) {
  static const char *labels[ROW_COUNT] = {NULL};
  static bool initialized = false;
  if (!initialized) {
    labels[ROW_EFFECT] = i18n("Effect");
    labels[ROW_KIND] = i18n("Kind");
    labels[ROW_PAUSE] = i18n("Pause (s)");
    labels[ROW_TIME] = i18n("Time (s)");
    labels[ROW_CUSTOM_TIMING] = i18n("Custom time/pause");
    labels[ROW_PLAY_SELECTED] = i18n("Play selected kind");
    labels[ROW_PLAY_ALL] = i18n("Play all kinds");
    labels[ROW_DETAIL] = i18n("Details");
    labels[ROW_LIST] = i18n("Effect list");
    labels[ROW_LIST_HINT] = "";
    labels[ROW_ADD_KIND] = i18n("Add kind to list");
    labels[ROW_ADD_ALL] = i18n("Add all kinds to list");
    labels[ROW_PLAY_LIST] = i18n("Play list");
    labels[ROW_CLEAR_LIST] = i18n("Clear list");
    labels[ROW_SEED] = i18n("Seed");
    labels[ROW_RANDOM_SEED] = i18n("Use random seed");
    labels[ROW_SCALE] = i18n("Scale");
    labels[ROW_RESOLUTION] = i18n("Resolution");
    labels[ROW_SHUFFLE] = i18n("Shuffle");
    labels[ROW_FULLSCREEN] = i18n("Fullscreen");
    labels[ROW_AMPM] = i18n("AM/PM");
    labels[ROW_LEADINGZERO] = i18n("Leading zero");
    labels[ROW_FLIP] = i18n("Flip");
    labels[ROW_CLOCK] = i18n("Clock");
    labels[ROW_DATE] = i18n("Date");
    labels[ROW_INFO] = i18n("Info");
    labels[ROW_INFO_DESC] = i18n("Info descriptions");
    labels[ROW_INFO_NEXT] = i18n("Info next event");
    labels[ROW_ACTION_HINT] = "";
    labels[ROW_SCHEDULED] = i18n("Normal scheduled mode");
    labels[ROW_SCENE_PREV] = i18n("Previous scene");
    labels[ROW_SCENE_NEXT] = i18n("Next scene");
    labels[ROW_APPLY] = i18n("Apply settings");
    labels[ROW_QUIT] = i18n("Quit");
    initialized = true;
  }
  return labels[row];
}

static bool action_row(int row) {
  return row == ROW_PLAY_SELECTED || row == ROW_PLAY_ALL || row == ROW_ADD_KIND ||
         row == ROW_ADD_ALL || row == ROW_PLAY_LIST || row == ROW_CLEAR_LIST || row == ROW_RANDOM_SEED ||
         row == ROW_SCHEDULED || row == ROW_SCENE_PREV || row == ROW_SCENE_NEXT ||
         row == ROW_APPLY || row == ROW_QUIT;
}

static void draw_field(MenuState *m, int row, const char *value, float x, float y, float width,
                       const SDL_Rect *body, SDL_Color color) {
  if (width <= 0) return;
  SDL_Rect clip = {(int)x, (int)y, (int)width, m->font_size + 8};
  if (clip.w <= 0 || clip.h <= 0) return;
  SDL_Rect visible_clip;
  if (!SDL_GetRectIntersection(&clip, body, &visible_clip)) return;
  set_clip(m, &visible_clip);
  size_t len = strlen(value), cursor = row == m->focus && m->editing ? m->cursor : len;
  if (cursor > len) cursor = len;
  size_t start, end;
  int measured;
  field_window(m, value, len, cursor, width, &start, &end, &measured);
  char visible[133];
  size_t n = end - start;
  if (n >= sizeof(visible)) n = sizeof(visible) - 1;
  memcpy(visible, value + start, n);
  visible[n] = '\0';
  if (row == m->focus && m->editing && m->select_all)
    fill(m, x, y, width, (float)(m->font_size + 5), (SDL_Color){55, 85, 125, 255});
  text_at(m, m->ui_font, visible, x, y, color);
  if (row == m->focus && m->editing)
    fill(m, x + measured, y, 1, (float)(m->font_size + 4), color);
}

static void draw_button(MenuState *m, const SDL_Rect *rect, const char *label, SDL_Color color,
                        const SDL_Rect *body, int padding) {
  if (rect->w <= 0 || rect->h <= 0) return;
  int inset = padding / 4;
  fill(m, (float)(rect->x + inset), (float)(rect->y + inset),
       (float)(rect->w - 2 * inset), (float)(rect->h - 2 * inset), color);
  SDL_Rect clip;
  if (SDL_GetRectIntersection(rect, body, &clip)) {
    set_clip(m, &clip);
    int text_w = 0, text_h = 0;
    if (!TTF_GetStringSize(m->ui_font, label, 0, &text_w, &text_h))
      log_failure(m, LOG_TEXT_SIZE, "measuring button text");
    text_at(m, m->ui_font, label, (float)(rect->x + (rect->w - text_w) / 2),
            (float)(rect->y + (rect->h - text_h) / 2), (SDL_Color){230, 235, 245, 255});
    set_clip(m, body);
  }
}

void menu_render(MenuState *m) {
  if (!m) return;
  if (!renderer) {
    Uint64 bit = (Uint64)1 << LOG_NO_RENDERER;
    if (!(m->logged_failures & bit)) {
      bool colored = diagnostic_color_enabled();
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%sMenu: no renderer available%s",
                   colored ? "\033[31m" : "", colored ? "\033[0m" : "");
      m->logged_failures |= bit;
    }
    return;
  }
  MenuLayout l = menu_layout(m);
  if (m->editing && (m->layout_w != l.w || m->layout_h != l.h ||
                     m->layout_body_y != l.body_y || m->layout_body_h != l.body_h))
    reveal_focus(m, &l);
  m->layout_w = l.w;
  m->layout_h = l.h;
  m->layout_body_y = l.body_y;
  m->layout_body_h = l.body_h;
  // The fling coast: advance once per rendered frame while the finger is up.
  // Standard constant deceleration (2000 px/s², typical for iOS/Android),
  // stopping at either edge — no bounce, lists clamp.
  if (!m->touch_active && m->fling_velocity != 0) {
    Uint64 now = SDL_GetTicks();
    Uint64 dt_ms = now - m->fling_last_ticks;
    if (dt_ms > 100) dt_ms = 100;  // a stalled frame must not teleport the list
    m->fling_last_ticks = now;
    float dt_s = (float)dt_ms / 1000.0f;
    float decel = 2000.0f;  // pixels/second²
    float dv = decel * dt_s;  // change in velocity this frame
    if (fabsf(m->fling_velocity) <= dv) {
      m->fling_velocity = 0;  // velocity too small, stop immediately
      m->fling_remainder = 0;
    } else {
      float sign = m->fling_velocity > 0 ? 1.0f : -1.0f;
      m->fling_velocity -= sign * dv;
      // Distance = average velocity * time = (v0 + v1) / 2 * dt
      float avg_v = (m->fling_velocity + sign * dv) / 2.0f;
      float dist = avg_v * dt_s + m->fling_remainder;
      int pixels = (int)dist;
      m->fling_remainder = dist - pixels;
      int before = m->scroll;
      m->scroll += pixels;
      clamp_scroll(m, &l);
      if (m->scroll == before) {
        m->fling_velocity = 0;  // hit the edge, stop immediately
        m->fling_remainder = 0;
      }
    }
  }
  clamp_scroll(m, &l);
  if (m->editing) update_text_input_area(m);
  Uint8 r = 0, g = 0, b = 0, a = 255;
  SDL_BlendMode blend = SDL_BLENDMODE_NONE;
  SDL_Rect old_clip = {0, 0, 0, 0};
  bool clipped = SDL_RenderClipEnabled(renderer);
  if (!SDL_GetRenderClipRect(renderer, &old_clip) ||
      !SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a) ||
      !SDL_GetRenderDrawBlendMode(renderer, &blend))
    log_failure(m, LOG_RENDER_STATE, "reading renderer state");
  set_clip(m, NULL);
  if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND))
    log_failure(m, LOG_BLEND, "setting blend mode");
  fill(m, 0, 0, (float)l.w, (float)l.h, (SDL_Color){0, 0, 0, 210});
  fill(m, (float)l.x, (float)l.y, (float)l.width, (float)l.height, (SDL_Color){20, 24, 36, 245});
  SDL_Color white = {230, 235, 245, 255}, muted = {165, 181, 202, 255};
  SDL_Color error = {255, 150, 140, 255};
  if (m->ui_font) {
    SDL_Rect head = {l.x, l.y, l.width, l.body_y - l.y};
    set_clip(m, &head);
    SDL_Rect close = close_geometry(&l);
    SDL_Rect apply = apply_geometry(&l);
    SDL_Rect title_clip = {head.x, l.y, apply.x - head.x, close.h};
    if (title_clip.w > 0 && title_clip.h > 0) {
      set_clip(m, &title_clip);
      float title_y = (float)(l.y + (l.row_h - l.font_size) / 2);
      text_at(m, m->ui_font, i18n("GLUQLO"), (float)(l.x + l.padding), title_y, white);
      /* The version rides beside the title in muted text; it is clipped away
         on narrow layouts rather than crowding the Apply button. */
      int title_w = 0;
      if (!TTF_GetStringSize(m->ui_font, i18n("GLUQLO"), 0, &title_w, NULL))
        log_failure(m, LOG_TEXT_SIZE, "measuring menu title");
      text_at(m, m->ui_font, "v" GLUQLO_VERSION,
              (float)(l.x + l.padding + title_w + l.padding / 2), title_y, muted);
    }
    set_clip(m, &head);
    /* Apply flashes bright for ~350 ms after a successful apply, then fades
       back to its resting teal — the press visibly did something. */
    SDL_Color apply_col = {38, 77, 91, 255};
    if (m->apply_flash_ticks) {
      Uint64 age = SDL_GetTicks() - m->apply_flash_ticks;
      if (age < 350) {
        double k = 1.0 - (double)age / 350.0;
        apply_col.r = (Uint8)(38 + (120 - 38) * k);
        apply_col.g = (Uint8)(77 + (220 - 77) * k);
        apply_col.b = (Uint8)(91 + (160 - 91) * k);
      }
    }
    fill(m, (float)apply.x, (float)apply.y, (float)apply.w, (float)apply.h, apply_col);
    fill(m, (float)close.x, (float)close.y, (float)close.w, (float)close.h,
         (SDL_Color){72, 83, 104, 255});
    SDL_Rect apply_clip;
    if (SDL_GetRectIntersection(&head, &apply, &apply_clip)) {
      set_clip(m, &apply_clip);
      text_at(m, m->ui_font, i18n("Apply"), (float)(apply.x + l.padding / 2),
              (float)(apply.y + (apply.h - l.font_size) / 2), white);
    }
    SDL_Rect close_clip;
    if (SDL_GetRectIntersection(&head, &close, &close_clip)) {
      set_clip(m, &close_clip);
      text_at(m, m->ui_font, i18n("Close"), (float)(close.x + l.padding / 2),
              (float)(close.y + (close.h - l.font_size) / 2), white);
    }
    set_clip(m, &head);
    int message_y = l.y + close.h + l.padding / 2;
    if (m->error[0])
      wrapped_text_at(m, m->ui_font, m->error, (float)(l.x + l.padding), (float)message_y,
                      l.width - 2 * l.padding, error);
    else
      text_at(m, m->ui_font,
              l.stacked ? i18n("Tap a value to edit")
                        : i18n("Arrows / Enter   |   [key] shortcuts apply at once   |   Space or Esc: close"),
              (float)(l.x + l.padding), (float)message_y, muted);
    SDL_Rect body = {l.x, l.body_y, l.width, l.body_h};
    for (int row = 0; row < ROW_COUNT; ++row) {
      int y = l.body_y + row_top(&l, row) - m->scroll;
      int height = row_height(&l, row);
      if (y + height <= l.body_y || y >= l.body_y + l.body_h) continue;
      set_clip(m, &body);
      if (row == m->focus)
        fill(m, (float)(l.x + 2), (float)y, (float)(l.width - 4), (float)(height - 2),
             (SDL_Color){48, 62, 82, 255});
      else if (action_row(row))
        fill(m, (float)(l.x + 2), (float)y, (float)(l.width - 4), (float)(height - 2),
             (SDL_Color){32, 57, 75, 255});
      if (row == ROW_DETAIL) {
        DetailText detail;
        detail_text(m, &detail);
        float x = (float)(l.x + l.padding);
        int wrap_width = l.width > 2 * l.padding ? l.width - 2 * l.padding : 1;
        text_at(m, m->ui_font, i18n("Details:"), x, (float)(y + 3), muted);
        float detail_y = (float)(y + l.font_size + l.padding / 2);
        wrapped_text_at(m, m->ui_font, detail.name, x, detail_y, wrap_width, white);
        detail_y += wrapped_height(m, detail.name, wrap_width);
        wrapped_text_at(m, m->ui_font, detail.description, x, detail_y, wrap_width, white);
        continue;
      }
      if (row == ROW_LIST_HINT || row == ROW_ACTION_HINT) {
        int wrap_width = l.width > 2 * l.padding ? l.width - 2 * l.padding : 1;
        wrapped_text_at(m, m->ui_font, row == ROW_LIST_HINT ? LIST_HINT : ACTION_HINT,
                        (float)(l.x + l.padding), (float)(y + l.padding / 2), wrap_width, muted);
        continue;
      }
      int value_x = l.x + (l.width * 43) / 100;
      bool stepped = has_stepper(row) || row == ROW_EFFECT;
      bool stacked = l.stacked && stepped;
      float ty = (float)(y + ((stacked ? l.label_h : l.row_h) - l.font_size) / 2);
      SDL_Rect label_clip = {l.x + l.padding / 2, l.body_y, value_x - l.x - l.padding, l.body_h};
      if (action_row(row) || stacked) label_clip.w = l.width - l.padding;
      if (label_clip.w > 0) {
        set_clip(m, &label_clip);
        char kind_label[48];
        const char *label = row_label(row);
        const EffectSpec *spec = selected_effect(m);
        if (row == ROW_KIND && spec && spec->kind_count > 0) {
          SDL_snprintf(kind_label, sizeof(kind_label), i18n("Kind (0-%d)"), spec->kind_count - 1);
          label = kind_label;
        }
        text_at(m, m->ui_font, label, (float)(l.x + l.padding), ty,
                row == m->focus || action_row(row) ? white : muted);
        const RowKey *key = row_key(row);
        if (key && !stacked) {
          char hint[16];
          SDL_snprintf(hint, sizeof(hint), "[%s]", key->hint);
          int hint_w = 0;
          if (TTF_GetStringSize(m->ui_font, hint, 0, &hint_w, NULL))
            text_at(m, m->ui_font, hint,
                    (float)(l.x + l.width - l.padding - hint_w), ty, muted);
        }
      }
      if (action_row(row)) continue;
      set_clip(m, &body);
      char value[512] = "";
      const EffectSpec *spec = selected_effect(m);
      size_t capacity;
      char *editable = field(m, row, &capacity);
      bool *on = toggle(m, row);
      if (row == ROW_EFFECT)
        SDL_strlcpy(value, spec ? spec->name : i18n("(none)"), sizeof(value));
      else if (on) {
        SDL_Rect toggle_rect = {value_x, y, l.x + l.width - value_x, l.row_h};
        char toggle_label[24];
        const RowKey *key = row_key(row);
        if (key)
          SDL_snprintf(toggle_label, sizeof(toggle_label), "%s  [%s]", *on ? i18n("ON") : i18n("OFF"), key->hint);
        else
          SDL_strlcpy(toggle_label, *on ? i18n("ON") : i18n("OFF"), sizeof(toggle_label));
        draw_button(m, &toggle_rect, toggle_label,
                    *on ? (SDL_Color){38, 90, 92, 255} : (SDL_Color){55, 68, 89, 255},
                    &body, l.padding);
        continue;
      }
      StepGeometry geometry = {};
      if (stepped) {
        geometry = step_geometry(&l, row, y);
        if (row != ROW_KIND || (spec && spec->kind_count > 0)) {
          SDL_Color button_color = {65, 78, 99, 255};
          SDL_Color fast_color = {55, 68, 89, 255};
          draw_button(m, &geometry.minus, "-", button_color, &body, l.padding);
          draw_button(m, &geometry.plus, "+", button_color, &body, l.padding);
          draw_button(m, &geometry.minus_fast, "-10", fast_color, &body, l.padding);
          draw_button(m, &geometry.plus_fast, "+10", fast_color, &body, l.padding);
        }
        value_x = geometry.value.x + l.padding / 2;
        ty = (float)(geometry.value.y + (geometry.value.h - l.font_size) / 2);
      }
      if (editable) {
        editable[capacity - 1] = '\0';
        int end_x = stepped ? geometry.value.x + geometry.value.w - l.padding / 2
                            : l.x + l.width - l.padding;
        SDL_Rect field_rect = stepped ? geometry.value
                                     : (SDL_Rect){value_x, y, l.x + l.width - value_x, l.row_h};
        fill(m, (float)(field_rect.x + l.padding / 4), (float)(field_rect.y + l.padding / 4),
             (float)(field_rect.w - l.padding / 2), (float)(field_rect.h - l.padding / 2),
             (SDL_Color){35, 44, 60, 255});
        const char *display = editable;
        bool editing = m->editing && m->focus == row;
        if (row == ROW_SEED && !editable[0] && !editing) {
          display = i18n("random");
        } else if ((row == ROW_TIME || row == ROW_PAUSE) && !m->custom_timing && !editing) {
          /* Custom time/pause is off: show what will actually be used. */
          display = row == ROW_TIME ? i18n("default") : "4";
        } else if (row == ROW_TIME && !editing) {
          char *end = NULL;
          double seconds = strtod(editable, &end);
          if (end != editable && *end == '\0' && seconds == 0) display = i18n("default");
        }
        draw_field(m, row, display, (float)value_x, ty, (float)(end_x - value_x),
                   &body, white);
      } else {
        int end_x = stepped ? geometry.value.x + geometry.value.w - l.padding / 2
                            : l.x + l.width - l.padding / 2;
        SDL_Rect value_clip = {value_x, l.body_y, end_x - value_x, l.body_h};
        if (value_clip.w > 0) {
          set_clip(m, &value_clip);
          text_at(m, m->ui_font, value, (float)value_x, ty, white);
        }
      }
    }
    set_clip(m, NULL);
    if (l.footer_h)
      text_at(m, m->ui_font, l.stacked ? i18n("Swipe to scroll") : i18n("PgUp/Dn / wheel / swipe: scroll"),
              (float)(l.x + l.padding), (float)(l.y + l.height - l.footer_h + l.padding / 2), muted);
  }
  set_clip(m, clipped ? &old_clip : NULL);
  if (!SDL_SetRenderDrawBlendMode(renderer, blend)) log_failure(m, LOG_BLEND, "restoring blend mode");
  if (!SDL_SetRenderDrawColor(renderer, r, g, b, a)) log_failure(m, LOG_DRAW_COLOR, "restoring draw color");
}
