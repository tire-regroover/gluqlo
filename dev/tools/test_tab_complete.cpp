// Headless probe for the menu's shell-style Tab completion (effect-list field).
// Drives menu_handle_event with synthetic key/text events, no window needed.
// Build/run: bash dev/tools/test_tab_complete.sh
#include "../../src/gluqlo.h"
#include "../../src/menu.h"
#include "../../src/scene_core.h"
#include "../../src/clock_render.h"

// App globals normally defined in gluqlo.c (excluded from this probe).
SDL_Renderer *renderer = NULL;
static RenderTarget probe_screen = {NULL, 1280, 800};
RenderTarget *screen = &probe_screen;
TTF_Font *font_time = NULL, *font_mode = NULL, *font_date = NULL;
const SDL_Color FONT_COLOR = {218, 218, 226, 255};
const SDL_Color DATE_COLOR = {185, 198, 223, 255};
const SDL_Color BACKGROUND_COLOR = {18, 20, 29, 255};
const SDL_Color CARD_BORDER_COLOR = {55, 61, 78, 255};
bool twentyfourh = false, leadingzero = false, show_clock = true, show_date = true;
bool animate = true, profile_rendering = false, show_effect_info = false;
bool info_descriptions = true, info_next_event = true;
int width = 1280, height = 800;
int past_h = -1, past_m = -1;
// hourBackground/minBackground/date_texture_cache live in clock_render.o.
void render_application_overlay(void) {}

static int failures = 0;

static void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

static void type_text(MenuState *m, const char *s) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_EVENT_TEXT_INPUT;
  // SDL3's text event carries a const pointer; the menu only reads it.
  e.text.text = const_cast<char *>(s);
  menu_handle_event(m, &e);
}

static void press(MenuState *m, SDL_Keycode key, SDL_Keymod mod = SDL_KMOD_NONE) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_EVENT_KEY_DOWN;
  e.key.key = key;
  e.key.mod = mod;
  menu_handle_event(m, &e);
}

// Focus the effect-list row and start editing it (Enter on the row).
static void edit_list(MenuState *m) {
  // ROW_LIST is row 7 in menu.c's private enum; walk Down from row 0.
  for (int i = 0; i < 7; i++) press(m, SDLK_DOWN);
  press(m, SDLK_RETURN);
}

int main(void) {
  if (!SDL_Init(0)) return 1;
  MenuState m;
  menu_init(&m, NULL);

  // Unique prefix completes fully: "ret" -> "retro".
  edit_list(&m);
  type_text(&m, "ret");
  press(&m, SDLK_TAB);
  check(strcmp(m.effect_list, "retro") == 0, "unique prefix ret -> retro");

  // Ambiguous prefix extends to the common prefix and lists candidates.
  press(&m, SDLK_A, SDL_KMOD_CTRL);
  type_text(&m, "f");
  press(&m, SDLK_TAB);
  bool common_ok = strncmp(m.effect_list, "f", 1) == 0 && m.error[0] != '\0';
  check(common_ok, "ambiguous f lists candidates in the hint line");
  printf("      f -> \"%s\"  candidates: %s\n", m.effect_list, m.error);

  // Repeated Tab cycles through the matches.
  char first[2048];
  SDL_strlcpy(first, m.effect_list, sizeof(first));
  press(&m, SDLK_TAB);
  check(strcmp(m.effect_list, first) != 0, "second Tab cycles to a candidate");
  printf("      cycle -> \"%s\"\n", m.effect_list);
  char second[2048];
  SDL_strlcpy(second, m.effect_list, sizeof(second));
  press(&m, SDLK_TAB);
  check(strcmp(m.effect_list, second) != 0, "third Tab advances the cycle");
  printf("      cycle -> \"%s\"\n", m.effect_list);
  // Shift+Tab cycles back to the previous candidate.
  press(&m, SDLK_TAB, SDL_KMOD_SHIFT);
  check(strcmp(m.effect_list, second) == 0, "Shift+Tab cycles backwards");

  // Typing resets the cycle: complete "fish" then ":1" kind completion.
  press(&m, SDLK_A, SDL_KMOD_CTRL);
  type_text(&m, "fish");
  press(&m, SDLK_TAB);
  check(strcmp(m.effect_list, "fish") == 0, "fish completes uniquely");
  type_text(&m, ":2");
  press(&m, SDLK_TAB);
  bool kind_ok = strncmp(m.effect_list, "fish:2", 6) == 0;
  check(kind_ok, "fish:2 + Tab stays/extends within fish kinds");
  printf("      kind -> \"%s\"\n", m.effect_list);

  // Comma tokens complete independently: "retro,fra" -> "retro,fractal".
  press(&m, SDLK_A, SDL_KMOD_CTRL);
  type_text(&m, "retro,fra");
  press(&m, SDLK_TAB);
  check(strcmp(m.effect_list, "retro,fractal") == 0, "second comma token completes");

  // Tab outside the list field still moves focus (no crash, no text change).
  press(&m, SDLK_RETURN);  // stop editing
  char before[2048];
  SDL_strlcpy(before, m.effect_list, sizeof(before));
  press(&m, SDLK_TAB);
  check(strcmp(m.effect_list, before) == 0, "Tab outside editing moves focus only");

  menu_destroy(&m);
  printf(failures ? "FAILED: %d\n" : "ALL PASS\n", failures);
  return failures ? 1 : 0;
}