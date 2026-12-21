// Offscreen test for the menu fling, Android back-button handling, and
// click-to-place-caret in text fields.
// Links src/menu.c plus the scene modules it needs (not gluqlo.c/clock_render.c,
// which own main()). Drives synthetic SDL finger/key/mouse events through
// menu_handle_event() and advances the fling coast with menu_render(),
// asserting the observable MenuState.
//
// The fling under test is l-space's shared implementation (3322711 sampling,
// f24ad8d coast): velocity is sampled over the last ~100 ms of the drag
// (SDL_GetTicks at event time), and the constant-deceleration coast
// (2000 px/s²) advances inside menu_render(), once per drawn frame.
// There is no menu_tick().
//
// Build+run: dev/tools/test_menu_fling.sh
#include "menu.h"
#include "scene_core.h"
#include "effect_info.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Globals normally defined in gluqlo.c (see dev/tools/draw_backdrop.cpp).
bool twentyfourh = true, leadingzero = false, fullscreen = false, animate = true;
bool anykeyclose = false, show_clock = true, show_date = true;
bool info_descriptions = true, info_next_event = true;
int past_h = -1, past_m = -1, width = 1024, height = 768;
bool profile_rendering = false, show_effect_info = false;
TTF_Font *font_time = NULL, *font_mode = NULL, *font_date = NULL;
const SDL_Color FONT_COLOR = {0xda, 0xda, 0xe2, 255};
const SDL_Color DATE_COLOR = {0xb9, 0xc6, 0xdf, 255};
const SDL_Color BACKGROUND_COLOR = {0x12, 0x14, 0x1d, 255};
const SDL_Color CARD_BORDER_COLOR = {0x37, 0x3d, 0x4e, 255};
SDL_Renderer *renderer = NULL;
static RenderTarget screen_target = {NULL, 1024, 768};
RenderTarget *screen = &screen_target;
void render_application_overlay(void) {}

static int failures = 0;
#define CHECK(cond, ...) do { \
  if (!(cond)) { ++failures; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
  else { printf("ok: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static SDL_Event finger_event(Uint32 type, float x, float y) {
  SDL_Event e;
  SDL_zero(e);
  e.type = type;
  e.tfinger.touchID = 1;
  e.tfinger.fingerID = 7;
  e.tfinger.x = x;
  e.tfinger.y = y;
  e.tfinger.timestamp = SDL_GetTicksNS();
  return e;
}

static SDL_Event key_event(SDL_Keycode key) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_EVENT_KEY_DOWN;
  e.key.key = key;
  return e;
}

static SDL_Event mouse_click(float x, float y) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  e.button.button = SDL_BUTTON_LEFT;
  e.button.which = 1;  // a real mouse, not SDL_TOUCH_MOUSEID
  e.button.x = x;
  e.button.y = y;
  return e;
}

// One drawn frame: menu_render() advances the fling coast internally.
static void frame(MenuState *m) {
  SDL_Delay(16);
  menu_render(m);
}

// A fast upward swipe: y=0.8 -> 0.3 (384 px) in ~100 ms of real time, so the
// sampler sees ~3840 px/s. Leaves the finger up and the list coasting.
static void fast_swipe(MenuState *m) {
  SDL_Event down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.8f);
  menu_handle_event(m, &down);
  for (int i = 1; i <= 10; ++i) {
    SDL_Delay(10);
    SDL_Event move = finger_event(SDL_EVENT_FINGER_MOTION, 0.5f, 0.8f - 0.05f * i);
    menu_handle_event(m, &move);
  }
  SDL_Event up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.3f);
  menu_handle_event(m, &up);
}

int main(void) {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 2;
  }
  if (!TTF_Init()) {
    fprintf(stderr, "TTF_Init: %s\n", SDL_GetError());
    return 2;
  }
  SDL_Window *window = SDL_CreateWindow("menu-fling-test", 1024, 768, 0);
  renderer = window ? SDL_CreateRenderer(window, NULL) : NULL;
  if (!renderer) {
    fprintf(stderr, "no renderer: %s\n", SDL_GetError());
    return 2;
  }
  screen_target.renderer = renderer;

  MenuState m;
  menu_init(&m, window);

  // --- back button closes the menu (the reported bug) ---
  SDL_Event back = key_event(SDLK_AC_BACK);
  CHECK(menu_handle_event(&m, &back) == MENU_ACTION_CLOSE, "AC_BACK returns MENU_ACTION_CLOSE");
  SDL_Event esc = key_event(SDLK_ESCAPE);
  CHECK(menu_handle_event(&m, &esc) == MENU_ACTION_CLOSE, "ESCAPE still closes");
  SDL_Event space = key_event(SDLK_SPACE);
  CHECK(menu_handle_event(&m, &space) == MENU_ACTION_CLOSE, "SPACE still closes");

  // --- fast upward swipe flings the list ---
  menu_init(&m, window);
  SDL_Event down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.8f);
  menu_handle_event(&m, &down);
  CHECK(m.touch_active, "finger down starts touch");
  for (int i = 1; i <= 10; ++i) {
    SDL_Delay(10);
    SDL_Event move = finger_event(SDL_EVENT_FINGER_MOTION, 0.5f, 0.8f - 0.05f * i);
    menu_handle_event(&m, &move);
  }
  CHECK(m.touch_dragged, "swipe registers as drag");
  CHECK(m.scroll > 0, "drag scrolled the list (scroll=%d)", m.scroll);
  CHECK(m.touch_sample_count >= 2, "drag kept velocity samples (n=%d)", m.touch_sample_count);
  int scroll_at_release = m.scroll;
  SDL_Event up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.3f);
  CHECK(menu_handle_event(&m, &up) == MENU_ACTION_NONE, "fling release is not a tap");
  CHECK(!m.touch_active, "touch ended");
  CHECK(m.fling_velocity > 500, "release left fling velocity (%.0f px/s)", m.fling_velocity);

  // Let the fling coast through drawn frames; it must move further and stop.
  bool moved = false, stopped = false;
  for (int f = 0; f < 300 && !stopped; ++f) {
    frame(&m);
    if (m.scroll > scroll_at_release) moved = true;
    if (m.fling_velocity == 0) stopped = true;
  }
  CHECK(moved, "fling coasted past the release point (scroll=%d)", m.scroll);
  CHECK(stopped, "fling stopped on its own");
  CHECK(m.fling_velocity == 0, "velocity zero after stop");

  // --- slow drag then a pause before release must NOT fling ---
  menu_init(&m, window);
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.8f);
  menu_handle_event(&m, &down);
  for (int i = 1; i <= 10; ++i) {
    SDL_Delay(30);
    SDL_Event move = finger_event(SDL_EVENT_FINGER_MOTION, 0.5f, 0.8f - 0.02f * i);
    menu_handle_event(&m, &move);
  }
  // Finger rests 300 ms before lifting: the newest sample is stale (>60 ms).
  SDL_Delay(300);
  up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.6f);
  menu_handle_event(&m, &up);
  CHECK(m.fling_velocity == 0, "rested finger does not fling (v=%.0f)", m.fling_velocity);

  // --- tap still activates a row (toggle) and does not fling ---
  menu_init(&m, window);
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.5f);
  menu_handle_event(&m, &down);
  SDL_Delay(50);
  up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.5f);
  menu_handle_event(&m, &up);
  CHECK(!m.touch_active && m.fling_velocity == 0, "tap leaves no fling");

  // --- info display toggles: defaults on, tapping the row flips them ---
  menu_init(&m, window);
  CHECK(m.info_desc && m.info_next, "info desc/next default to on");
  frame(&m);
  // Scan clicks down the label column (left of the 43% value column): a click
  // on a toggle row flips it immediately. The info toggles sit below the fold,
  // so page down between scans. Row order/heights are menu-internal.
  int desc_y = -1, next_y = -1;
  for (int page = 0; page < 6 && (desc_y < 0 || next_y < 0); ++page) {
    for (int y = 100; y < 768 && (desc_y < 0 || next_y < 0); y += 8) {
      menu_init(&m, window);
      frame(&m);
      for (int p = 0; p < page; ++p) {
        SDL_Event pg = key_event(SDLK_PAGEDOWN);
        menu_handle_event(&m, &pg);
      }
      SDL_Event c = mouse_click(100.0f, (float)y);
      menu_handle_event(&m, &c);
      if (!m.info_desc && desc_y < 0) desc_y = page * 10000 + y;
      if (!m.info_next && next_y < 0) next_y = page * 10000 + y;
    }
  }
  CHECK(desc_y >= 0, "found Info descriptions toggle by clicking (page=%d y=%d)", desc_y / 10000, desc_y % 10000);
  CHECK(next_y >= 0, "found Info next event toggle by clicking (page=%d y=%d)", next_y / 10000, next_y % 10000);
  if (desc_y >= 0) {
    menu_init(&m, window);
    frame(&m);
    for (int p = 0; p < desc_y / 10000; ++p) {
      SDL_Event pg = key_event(SDLK_PAGEDOWN);
      menu_handle_event(&m, &pg);
    }
    SDL_Event c = mouse_click(100.0f, (float)(desc_y % 10000));
    menu_handle_event(&m, &c);
    CHECK(!m.info_desc, "tap on Info descriptions turns it off");
    menu_handle_event(&m, &c);
    CHECK(m.info_desc, "second tap turns it back on");
    // Keyboard: Enter on the focused toggle row flips it too.
    SDL_Event enter = key_event(SDLK_RETURN);
    menu_handle_event(&m, &enter);
    CHECK(!m.info_desc, "Enter on the focused toggle flips it");
  }

  // --- a new touch grabs a moving fling (catch-to-stop) ---
  menu_init(&m, window);
  fast_swipe(&m);
  CHECK(m.fling_velocity > 0, "fling running before grab");
  SDL_Delay(30);
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.5f);
  menu_handle_event(&m, &down);
  CHECK(m.fling_velocity == 0, "new finger down stops the fling");
  CHECK(m.touch_sample_count == 0, "grab resets the velocity samples");

  // --- keyboard also stops a fling ---
  m.fling_velocity = 1000;  // simulate a coast
  m.fling_last_ticks = SDL_GetTicks();
  SDL_Event pgdn = key_event(SDLK_PAGEDOWN);
  menu_handle_event(&m, &pgdn);
  CHECK(m.fling_velocity == 0, "key press stops the fling");

  // --- fling clamps at the bottom edge ---
  menu_init(&m, window);
  m.fling_velocity = 8000;
  m.fling_last_ticks = SDL_GetTicks();
  for (int f = 0; f < 300 && m.fling_velocity != 0; ++f) frame(&m);
  CHECK(m.fling_velocity == 0, "edge fling terminates");
  // scroll must be within bounds: another frame must not move it further
  int s = m.scroll;
  frame(&m);
  CHECK(m.scroll == s, "scroll stays clamped after edge stop");

  // --- click-to-place-caret in the Effect list ---
  // Render once so the font exists and the layout caches are populated, then
  // find the Effect list row by scanning clicks down the value column until
  // one starts text editing (the row order/heights are menu-internal).
  menu_init(&m, window);
  SDL_strlcpy(m.effect_list, "life:0-3,fractal:23", sizeof(m.effect_list));
  frame(&m);
  CHECK(m.ui_font != NULL, "menu font loaded for caret test");
  float value_x = 1024 * 0.60f;  // inside the value column (starts at 43%)
  int list_y = -1;
  for (int y = 100; y < 768 && list_y < 0; y += 8) {
    menu_init(&m, window);
    SDL_strlcpy(m.effect_list, "life:0-3,fractal:23", sizeof(m.effect_list));
    frame(&m);
    SDL_Event c = mouse_click(value_x, (float)y);
    menu_handle_event(&m, &c);
    if (m.editing && strcmp(m.effect_list, "life:0-3,fractal:23") == 0 &&
        m.cursor <= strlen(m.effect_list)) {
      // Confirm it is the list row: typing must edit effect_list.
      SDL_Event t;
      SDL_zero(t);
      t.type = SDL_EVENT_TEXT_INPUT;
      t.text.text = "X";
      menu_handle_event(&m, &t);
      if (strchr(m.effect_list, 'X')) list_y = y;
    }
  }
  CHECK(list_y >= 0, "found the Effect list row by clicking (y=%d)", list_y);
  if (list_y >= 0) {
    // Click near the left edge of the value column: caret must NOT be at end.
    menu_init(&m, window);
    SDL_strlcpy(m.effect_list, "life:0-3,fractal:23", sizeof(m.effect_list));
    frame(&m);
    // Derive the field origin from the layout rule (margin = ceil(8*scale),
    // value column at 43% of the inner width), not a hardcoded guess.
    float scale = SDL_GetWindowDisplayScale(window);
    float margin = ceilf(8 * scale);
    float field_x = margin + (1024 - 2 * margin) * 43 / 100;
    SDL_Event c = mouse_click(field_x + 1, (float)list_y);
    menu_handle_event(&m, &c);
    CHECK(m.editing, "click on Effect list starts editing");
    CHECK(m.cursor == 0, "click at field start puts caret at 0 (cursor=%zu)", m.cursor);
    // Typing now inserts at the caret, not at the end.
    SDL_Event t;
    SDL_zero(t);
    t.type = SDL_EVENT_TEXT_INPUT;
    t.text.text = "Z";
    menu_handle_event(&m, &t);
    CHECK(m.effect_list[0] == 'Z', "typing inserts at the clicked position (%s)", m.effect_list);
    // Click far past the text: caret goes to the end (standard text box).
    c = mouse_click(1024 - 20, (float)list_y);
    menu_handle_event(&m, &c);
    CHECK(m.cursor == strlen(m.effect_list), "click past text puts caret at end (cursor=%zu)", m.cursor);
    // Click in the middle: caret strictly between 0 and len.
    int mid_w = 0;
    TTF_GetStringSize(m.ui_font, "Zlife:0-3,", strlen("Zlife:0-3,"), &mid_w, NULL);
    c = mouse_click(field_x + (float)mid_w, (float)list_y);
    menu_handle_event(&m, &c);
    CHECK(m.cursor > 0 && m.cursor < strlen(m.effect_list),
          "mid-text click places caret inside (cursor=%zu)", m.cursor);
  }

  menu_destroy(&m);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL PASS\n", failures);
  return failures ? 1 : 0;
}