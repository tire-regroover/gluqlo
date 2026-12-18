#include "menu.h"
#include "diagnostics.h"
#include "scene_core.h"
#include "effect_info.h"

enum {
  ROW_EFFECT, ROW_KIND, ROW_PAUSE, ROW_TIME, ROW_PLAY_SELECTED, ROW_PLAY_ALL,
  ROW_DETAIL, ROW_LIST, ROW_LIST_HINT, ROW_ADD_KIND, ROW_ADD_ALL, ROW_PLAY_LIST,
  ROW_CLEAR_LIST, ROW_SEED, ROW_RANDOM_SEED, ROW_SCALE, ROW_RESOLUTION, ROW_SHUFFLE, ROW_FULLSCREEN,
  ROW_AMPM, ROW_LEADINGZERO, ROW_FLIP, ROW_CLOCK, ROW_DATE, ROW_INFO, ROW_ACTION_HINT,
  ROW_SCHEDULED, ROW_APPLY, ROW_QUIT,
  ROW_COUNT
};

typedef struct {
  int w, h, x, y, width, body_y, body_h, row_h, font_size;
  int heights[ROW_COUNT], offsets[ROW_COUNT + 1];
} MenuLayout;

static const char *const LIST_HINT =
    "Add the selected kind or all kinds below, or enter a list such as life:0-3,fractal:23.";
static const char *const ACTION_HINT =
    "Changes take effect when Apply settings, Play all kinds, Play selected, Play list, or Normal scheduled mode is selected.";

enum {
  LOG_FONT_COPY, LOG_FONT_PRIMARY, LOG_FONT_DATE, LOG_FONT_BUNDLED, LOG_FONT_SIZE,
  LOG_TEXT_SIZE, LOG_TEXT_SURFACE, LOG_TEXT_WRAPPED, LOG_TEXTURE_CREATE,
  LOG_TEXTURE_RENDER, LOG_DRAW_COLOR, LOG_DRAW_FILL, LOG_CLIP, LOG_BLEND,
  LOG_RENDER_STATE, LOG_COORDINATES, LOG_TEXT_INPUT, LOG_NO_RENDERER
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
static const EffectSpec *selected_effect(const MenuState *m);

typedef struct {
  const char *name;
  const char *description;
  char fallback[80];
} DetailText;

static void detail_text(const MenuState *m, DetailText *detail) {
  memset(detail, 0, sizeof(*detail));
  const EffectSpec *spec = selected_effect(m);
  if (!spec) {
    detail->name = "No effect selected";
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
      SDL_snprintf(detail->fallback, sizeof(detail->fallback), "Enter a kind from 0 to %d",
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

static MenuLayout menu_layout(MenuState *m) {
  MenuLayout l;
  l.w = screen && screen->w > 0 ? screen->w : 1;
  l.h = screen && screen->h > 0 ? screen->h : 1;
  int margin = clamp_int(l.w / 30, 0, 24);
  if (2 * margin >= l.w) margin = 0;
  l.x = margin;
  l.y = 0;
  l.width = l.w - 2 * margin;
  l.row_h = clamp_int(l.w / 24, 30, 42);
  l.font_size = clamp_int(l.w / 45, 12, 19);
  ensure_font(m, l.font_size);
  DetailText detail;
  detail_text(m, &detail);
  int wrap_width = l.width > 16 ? l.width - 16 : 1;
  int detail_h = l.font_size + 12 + wrapped_height(m, detail.name, wrap_width) +
                 wrapped_height(m, detail.description, wrap_width);
  for (int row = 0; row < ROW_COUNT; ++row) l.heights[row] = l.row_h;
  if (detail_h > l.row_h) l.heights[ROW_DETAIL] = detail_h;
  int list_hint_h = wrapped_height(m, LIST_HINT, wrap_width) + 10;
  int action_hint_h = wrapped_height(m, ACTION_HINT, wrap_width) + 10;
  if (list_hint_h > l.row_h) l.heights[ROW_LIST_HINT] = list_hint_h;
  if (action_hint_h > l.row_h) l.heights[ROW_ACTION_HINT] = action_hint_h;
  l.offsets[0] = 0;
  for (int row = 0; row < ROW_COUNT; ++row)
    l.offsets[row + 1] = l.offsets[row] + l.heights[row];
  int header = l.h >= 120 ? 66 : l.h / 3;
  if (m->error[0] && l.h >= 120) {
    int needed = 38 + wrapped_height(m, m->error, wrap_width);
    if (needed > header) header = needed;
    if (header > l.h / 2) header = l.h / 2;
  }
  int footer = l.h >= 120 ? 26 : 0;
  l.body_y = header;
  l.body_h = l.h - header - footer;
  if (l.body_h < 1) l.body_h = 1;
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

static void stop_edit(MenuState *m) {
  if (m->editing && m->window && !SDL_StopTextInput(m->window))
    log_failure(m, LOG_TEXT_INPUT, "stopping text input");
  m->editing = false;
  m->select_all = false;
}

static void start_edit(MenuState *m) {
  size_t capacity;
  char *text = field(m, m->focus, &capacity);
  const EffectSpec *spec = selected_effect(m);
  if (!text || (m->focus == ROW_KIND && (!spec || spec->kind_count == 0))) return;
  text[capacity - 1] = '\0';
  m->cursor = strlen(text);
  m->editing = true;
  m->select_all = false;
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
    SDL_snprintf(m->error, sizeof(m->error), "%s kind must be from 0 to %d.",
                 spec->name, spec->kind_count - 1);
    return;
  }
  kind = (kind + amount % spec->kind_count + spec->kind_count) % spec->kind_count;
  SDL_snprintf(m->kind, sizeof(m->kind), "%ld", kind);
  m->error[0] = '\0';
}

static void step_geometry(const MenuLayout *l, bool fast, int *minus_x, int *plus_x, int *button_w) {
  int left = l->x + l->width * 43 / 100;
  int available = l->x + l->width - left;
  int width = available / (fast ? 6 : 3);
  if (width > l->row_h) width = l->row_h;
  if (width < 1) width = 1;
  *minus_x = left;
  *plus_x = l->x + l->width - width;
  *button_w = width;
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
    SDL_strlcpy(m->error, "Enter a valid value before choosing a preset.", sizeof(m->error));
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
    step_preset(m, m->pause, sizeof(m->pause), pauses, sizeof(pauses) / sizeof(pauses[0]),
                0, 3600, true, direction);
  } else if (row == ROW_TIME) {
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
      SDL_strlcpy(m->error, "Seed must be an integer from 0 to 4294967295.", sizeof(m->error));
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
      SDL_strlcpy(m->error, "Resolution must be WxH, from 1 to 16384 pixels.", sizeof(m->error));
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

static void add_to_list(MenuState *m, bool all) {
  const EffectSpec *spec = selected_effect(m);
  if (!spec) {
    SDL_strlcpy(m->error, "Select an effect.", sizeof(m->error));
    return;
  }
  char item[128];
  if (!all && spec->kind_count) {
    char *end = NULL;
    long kind = strtol(m->kind, &end, 10);
    if (end == m->kind || *end != '\0' || kind < 0 || kind >= spec->kind_count) {
      SDL_snprintf(m->error, sizeof(m->error), "%s kind must be from 0 to %d.",
                   spec->name, spec->kind_count - 1);
      return;
    }
    SDL_snprintf(item, sizeof(item), "%s:%ld", spec->name, kind);
  } else {
    SDL_strlcpy(item, spec->name, sizeof(item));
  }
  size_t used = strlen(m->effect_list), length = strlen(item);
  if (used + (used ? 1 : 0) + length >= sizeof(m->effect_list)) {
    SDL_strlcpy(m->error, "Effect list is full.", sizeof(m->error));
    return;
  }
  if (used) SDL_strlcat(m->effect_list, ",", sizeof(m->effect_list));
  SDL_strlcat(m->effect_list, item, sizeof(m->effect_list));
  m->error[0] = '\0';
}

static SDL_Rect close_geometry(const MenuLayout *l) {
  int width = l->width / 3;
  if (width > 90) width = 90;
  int height = l->body_y < 30 ? l->body_y : 30;
  SDL_Rect rect = {l->x + l->width - width, 0, width, height};
  return rect;
}

static SDL_Rect apply_geometry(const MenuLayout *l) {
  SDL_Rect rect = close_geometry(l);
  rect.x -= rect.w;
  return rect;
}

static bool *toggle(MenuState *m, int row) {
  switch (row) {
    case ROW_SHUFFLE: return &m->shuffle;
    case ROW_FULLSCREEN: return &m->fullscreen;
    case ROW_AMPM: return &m->ampm;
    case ROW_LEADINGZERO: return &m->leadingzero;
    case ROW_FLIP: return &m->flip;
    case ROW_CLOCK: return &m->clock;
    case ROW_DATE: return &m->date;
    case ROW_INFO: return &m->info;
    default: return NULL;
  }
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
}

void menu_destroy(MenuState *m) {
  if (!m) return;
  stop_edit(m);
  if (m->ui_font) TTF_CloseFont(m->ui_font);
  m->ui_font = NULL;
  m->font_attempted = false;
  m->font_size = 0;
  m->touch_active = false;
}

static MenuAction click(MenuState *m, float x, float y) {
  MenuLayout l = menu_layout(m);
  clamp_scroll(m, &l);
  SDL_Rect close = close_geometry(&l);
  if (x >= close.x && x < close.x + close.w && y >= close.y && y < close.y + close.h) {
    stop_edit(m);
    return MENU_ACTION_CLOSE;
  }
  SDL_Rect apply = apply_geometry(&l);
  if (x >= apply.x && x < apply.x + apply.w && y >= apply.y && y < apply.y + apply.h) {
    stop_edit(m);
    return MENU_ACTION_APPLY_SETTINGS;
  }
  if (x < l.x || x >= l.x + l.width || y < l.body_y || y >= l.body_y + l.body_h)
    return MENU_ACTION_NONE;
  int position = (int)y - l.body_y + m->scroll;
  int row = 0;
  while (row < ROW_COUNT && position >= row_top(&l, row) + row_height(&l, row)) ++row;
  if (row >= ROW_COUNT) return MENU_ACTION_NONE;
  if (has_stepper(row)) {
    int minus_x, plus_x, button_w;
    bool fast = row == ROW_KIND;
    step_geometry(&l, fast, &minus_x, &plus_x, &button_w);
    if ((x >= minus_x && x < minus_x + button_w) ||
        (x >= plus_x && x < plus_x + button_w)) {
      change_focus(m, row);
      step_field(m, row, x < plus_x ? -1 : 1);
      return MENU_ACTION_NONE;
    }
    if (fast && ((x >= minus_x + button_w && x < minus_x + 2 * button_w) ||
                 (x >= plus_x - button_w && x < plus_x))) {
      change_focus(m, row);
      step_field(m, row, x < plus_x - button_w ? -10 : 10);
      return MENU_ACTION_NONE;
    }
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
    if (key == SDLK_ESCAPE || key == SDLK_SPACE) {
      stop_edit(m);
      return MENU_ACTION_CLOSE;
    }
    if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN) {
      m->scroll += key == SDLK_PAGEUP ? -l.body_h : l.body_h;
      clamp_scroll(m, &l);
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
    }
  } else if (event->type == SDL_EVENT_TEXT_INPUT && m->editing && event->text.text) {
    size_t capacity;
    char *text = field(m, m->focus, &capacity);
    if (text) {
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
    float delta = event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event->wheel.y : event->wheel.y;
    if (delta > 10) delta = 10;
    if (delta < -10) delta = -10;
    m->scroll -= (int)(delta * l.row_h * 3);
    clamp_scroll(m, &l);
  } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_LEFT &&
             event->button.which != SDL_TOUCH_MOUSEID && renderer) {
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
      m->touch_active = true;
      m->touch_dragged = false;
      m->touch_finger = event->tfinger.fingerID;
      m->touch_x = converted.tfinger.x;
      m->touch_y = m->touch_start_y = converted.tfinger.y;
    } else if (m->touch_active && event->tfinger.fingerID == m->touch_finger) {
      if (event->type == SDL_EVENT_FINGER_MOTION) {
        if (fabsf(converted.tfinger.y - m->touch_start_y) > 8) m->touch_dragged = true;
        if (m->touch_dragged) {
          m->scroll += (int)(m->touch_y - converted.tfinger.y);
          clamp_scroll(m, &l);
        }
        m->touch_y = converted.tfinger.y;
      } else {
        bool tap = event->type == SDL_EVENT_FINGER_UP && !m->touch_dragged;
        m->touch_active = false;
        if (tap) return click(m, converted.tfinger.x, converted.tfinger.y);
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

static void text_at(MenuState *m, TTF_Font *font, const char *text, float x, float y, SDL_Color color) {
  if (!font || !text || !*text) return;
  SDL_Surface *surface = TTF_RenderText_Blended(font, text, 0, color);
  if (!surface) {
    log_failure(m, LOG_TEXT_SURFACE, "rendering text");
    return;
  }
  SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
  if (texture) {
    SDL_FRect dst = {x, y, (float)surface->w, (float)surface->h};
    if (!SDL_RenderTexture(renderer, texture, NULL, &dst))
      log_failure(m, LOG_TEXTURE_RENDER, "drawing text texture");
    SDL_DestroyTexture(texture);
  } else log_failure(m, LOG_TEXTURE_CREATE, "creating text texture");
  SDL_DestroySurface(surface);
}

static void wrapped_text_at(MenuState *m, TTF_Font *font, const char *text, float x, float y,
                            int width, SDL_Color color) {
  if (!font || !text || !*text || width <= 0) return;
  SDL_Surface *surface = TTF_RenderText_Blended_Wrapped(font, text, 0, color, width);
  if (!surface) {
    log_failure(m, LOG_TEXT_WRAPPED, "rendering wrapped text");
    return;
  }
  SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
  if (texture) {
    SDL_FRect dst = {x, y, (float)surface->w, (float)surface->h};
    if (!SDL_RenderTexture(renderer, texture, NULL, &dst))
      log_failure(m, LOG_TEXTURE_RENDER, "drawing text texture");
    SDL_DestroyTexture(texture);
  } else log_failure(m, LOG_TEXTURE_CREATE, "creating text texture");
  SDL_DestroySurface(surface);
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
  }
  if (m->ui_font && m->font_size != size) {
    if (TTF_SetFontSize(m->ui_font, (float)size)) m->font_size = size;
    else log_failure(m, LOG_FONT_SIZE, "sizing menu font");
  }
}

static const char *row_label(int row) {
  static const char *labels[ROW_COUNT] = {
    "Effect", "Kind", "Pause (s)", "Time (s)", "Play selected kind",
    "Play all kinds", "Details", "Effect list", "", "Add kind to list", "Add all kinds to list",
    "Play list", "Clear list", "Seed", "Use random seed", "Scale", "Resolution",
    "Shuffle", "Fullscreen", "AM/PM", "Leading zero", "Flip", "Clock", "Date", "Info", "",
    "Normal scheduled mode", "Apply settings", "Quit"
  };
  return labels[row];
}

static bool action_row(int row) {
  return row == ROW_PLAY_SELECTED || row == ROW_PLAY_ALL || row == ROW_ADD_KIND ||
         row == ROW_ADD_ALL || row == ROW_PLAY_LIST || row == ROW_CLEAR_LIST || row == ROW_RANDOM_SEED ||
         row == ROW_SCHEDULED || row == ROW_APPLY || row == ROW_QUIT;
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
  clamp_scroll(m, &l);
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
  fill(m, (float)l.x, 0, (float)l.width, (float)l.h, (SDL_Color){20, 24, 36, 245});
  SDL_Color white = {230, 235, 245, 255}, muted = {165, 181, 202, 255};
  SDL_Color error = {255, 150, 140, 255};
  if (m->ui_font) {
    SDL_Rect head = {l.x + 5, 0, l.width > 10 ? l.width - 10 : 0, l.body_y};
    set_clip(m, &head);
    SDL_Rect close = close_geometry(&l);
    SDL_Rect apply = apply_geometry(&l);
    SDL_Rect title_clip = {head.x, 0, apply.x - head.x, close.h};
    if (title_clip.w > 0 && title_clip.h > 0) {
      set_clip(m, &title_clip);
      text_at(m, m->ui_font, "GLUQLO MENU", (float)(l.x + 8), 3, white);
    }
    set_clip(m, &head);
    fill(m, (float)apply.x, (float)apply.y, (float)apply.w, (float)apply.h,
         (SDL_Color){38, 77, 91, 255});
    fill(m, (float)close.x, (float)close.y, (float)close.w, (float)close.h,
         (SDL_Color){72, 83, 104, 255});
    SDL_Rect apply_clip;
    if (SDL_GetRectIntersection(&head, &apply, &apply_clip)) {
      set_clip(m, &apply_clip);
      text_at(m, m->ui_font, "Apply", (float)(apply.x + 5), (float)(apply.y + 4), white);
    }
    SDL_Rect close_clip;
    if (SDL_GetRectIntersection(&head, &close, &close_clip)) {
      set_clip(m, &close_clip);
      text_at(m, m->ui_font, "Close", (float)(close.x + 5), (float)(close.y + 4), white);
    }
    set_clip(m, &head);
    int message_y = l.font_size + 9;
    if (message_y < close.h + 3) message_y = close.h + 3;
    if (m->error[0])
      wrapped_text_at(m, m->ui_font, m->error, (float)(l.x + 8), (float)message_y,
                      l.width - 16, error);
    else
      text_at(m, m->ui_font, "Arrows / Enter   |   Space or Esc: close",
              (float)(l.x + 8), (float)message_y, muted);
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
        float x = (float)(l.x + 7);
        int wrap_width = l.width > 16 ? l.width - 16 : 1;
        text_at(m, m->ui_font, "Details:", x, (float)(y + 3), muted);
        float detail_y = (float)(y + l.font_size + 8);
        wrapped_text_at(m, m->ui_font, detail.name, x, detail_y, wrap_width, white);
        detail_y += wrapped_height(m, detail.name, wrap_width);
        wrapped_text_at(m, m->ui_font, detail.description, x, detail_y, wrap_width, white);
        continue;
      }
      if (row == ROW_LIST_HINT || row == ROW_ACTION_HINT) {
        int wrap_width = l.width > 16 ? l.width - 16 : 1;
        wrapped_text_at(m, m->ui_font, row == ROW_LIST_HINT ? LIST_HINT : ACTION_HINT,
                        (float)(l.x + 7), (float)(y + 5), wrap_width, muted);
        continue;
      }
      int value_x = l.x + (l.width * 43) / 100;
      float ty = (float)(y + (l.row_h - l.font_size) / 2 - 2);
      SDL_Rect label_clip = {l.x + 5, l.body_y, value_x - l.x - 8, l.body_h};
      if (action_row(row)) label_clip.w = l.width - 10;
      if (label_clip.w > 0) {
        set_clip(m, &label_clip);
        char kind_label[48];
        const char *label = row_label(row);
        const EffectSpec *spec = selected_effect(m);
        if (row == ROW_KIND && spec && spec->kind_count > 0) {
          SDL_snprintf(kind_label, sizeof(kind_label), "Kind (0-%d)", spec->kind_count - 1);
          label = kind_label;
        }
        text_at(m, m->ui_font, label, (float)(l.x + 7), ty,
                row == m->focus || action_row(row) ? white : muted);
      }
      if (action_row(row)) continue;
      set_clip(m, &body);
      char value[512] = "";
      const EffectSpec *spec = selected_effect(m);
      size_t capacity;
      char *editable = field(m, row, &capacity);
      bool *on = toggle(m, row);
      if (row == ROW_EFFECT)
        SDL_snprintf(value, sizeof(value), "< %s >", spec ? spec->name : "(none)");
      else if (on) SDL_strlcpy(value, *on ? "[ON]" : "[OFF]", sizeof(value));
      if (editable) {
        editable[capacity - 1] = '\0';
        int end_x = l.x + l.width - 8;
        if (has_stepper(row)) {
          int minus_x, plus_x, button_w;
          bool fast = row == ROW_KIND;
          step_geometry(&l, fast, &minus_x, &plus_x, &button_w);
          if (!fast || (spec && spec->kind_count > 0)) {
            fill(m, (float)minus_x, (float)(y + 2), (float)button_w, (float)(l.row_h - 5),
                 (SDL_Color){65, 78, 99, 255});
            fill(m, (float)plus_x, (float)(y + 2), (float)button_w, (float)(l.row_h - 5),
                 (SDL_Color){65, 78, 99, 255});
            text_at(m, m->ui_font, "-", (float)(minus_x + button_w / 3), ty, white);
            text_at(m, m->ui_font, "+", (float)(plus_x + button_w / 3), ty, white);
            if (fast) {
              fill(m, (float)(minus_x + button_w), (float)(y + 2), (float)button_w,
                   (float)(l.row_h - 5), (SDL_Color){55, 68, 89, 255});
              fill(m, (float)(plus_x - button_w), (float)(y + 2), (float)button_w,
                   (float)(l.row_h - 5), (SDL_Color){55, 68, 89, 255});
              text_at(m, m->ui_font, "-10", (float)(minus_x + button_w + 2), ty, white);
              text_at(m, m->ui_font, "+10", (float)(plus_x - button_w + 2), ty, white);
            }
          }
          value_x = minus_x + (fast ? 2 : 1) * button_w + 3;
          end_x = plus_x - (fast ? button_w : 0) - 3;
        }
        const char *display = editable;
        bool editing = m->editing && m->focus == row;
        if (row == ROW_SEED && !editable[0] && !editing) {
          display = "random";
        } else if (row == ROW_TIME && !editing) {
          char *end = NULL;
          double seconds = strtod(editable, &end);
          if (end != editable && *end == '\0' && seconds == 0) display = "default";
        }
        draw_field(m, row, display, (float)value_x, ty, (float)(end_x - value_x),
                   &body, white);
      } else {
        SDL_Rect value_clip = {value_x, l.body_y, l.x + l.width - value_x - 5, l.body_h};
        if (value_clip.w > 0) {
          set_clip(m, &value_clip);
          text_at(m, m->ui_font, value, (float)value_x, ty, white);
        }
      }
    }
    set_clip(m, NULL);
    if (l.h >= 120)
      text_at(m, m->ui_font, "PgUp/Dn / wheel / swipe: scroll",
              (float)(l.x + 7), (float)(l.h - 23), muted);
  }
  set_clip(m, clipped ? &old_clip : NULL);
  if (!SDL_SetRenderDrawBlendMode(renderer, blend)) log_failure(m, LOG_BLEND, "restoring blend mode");
  if (!SDL_SetRenderDrawColor(renderer, r, g, b, a)) log_failure(m, LOG_DRAW_COLOR, "restoring draw color");
}
