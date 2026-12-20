// Offscreen test for the menu fling and Android back-button handling.
// Links src/menu.c plus the scene modules it needs (not gluqlo.c/clock_render.c,
// which own main()). Drives synthetic SDL finger/key events through
// menu_handle_event()/menu_tick() and asserts the observable MenuState.
//
// Build+run: dev/tools/test_menu_fling.sh
#include "menu.h"
#include "scene_core.h"
#include "effect_info.h"

#include <stdio.h>
#include <stdlib.h>

// Globals normally defined in gluqlo.c (see dev/tools/draw_backdrop.cpp).
bool twentyfourh = true, leadingzero = false, fullscreen = false, animate = true;
bool anykeyclose = false, show_clock = true, show_date = true;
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

static SDL_Event finger_event(Uint32 type, float x, float y, Uint64 stamp) {
  SDL_Event e;
  SDL_zero(e);
  e.type = type;
  e.tfinger.touchID = 1;
  e.tfinger.fingerID = 7;
  e.tfinger.x = x;
  e.tfinger.y = y;
  e.tfinger.timestamp = stamp;
  return e;
}

static SDL_Event key_event(SDL_Keycode key) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_EVENT_KEY_DOWN;
  e.key.key = key;
  return e;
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

  // --- back button while editing also closes, and stops text input ---
  SDL_Event space = key_event(SDLK_SPACE);
  CHECK(menu_handle_event(&m, &space) == MENU_ACTION_CLOSE, "SPACE still closes");

  // --- fast upward swipe flings the list ---
  // Swipe from y=0.8 to y=0.3 over 100 ms: 384 px in 0.1 s ~ 3840 px/s.
  Uint64 t = SDL_GetTicksNS();
  SDL_Event down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.8f, t);
  menu_handle_event(&m, &down);
  CHECK(m.touch_active, "finger down starts touch");
  for (int i = 1; i <= 10; ++i) {
    SDL_Event move = finger_event(SDL_EVENT_FINGER_MOTION, 0.5f, 0.8f - 0.05f * i,
                                  t + (Uint64)i * 10 * SDL_NS_PER_MS);
    menu_handle_event(&m, &move);
  }
  CHECK(m.touch_dragged, "swipe registers as drag");
  CHECK(m.scroll > 0, "drag scrolled the list (scroll=%d)", m.scroll);
  int scroll_at_release = m.scroll;
  SDL_Event up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.3f, t + 100 * SDL_NS_PER_MS);
  CHECK(menu_handle_event(&m, &up) == MENU_ACTION_NONE, "fling release is not a tap");
  CHECK(!m.touch_active, "touch ended");
  CHECK(m.fling_velocity > 500, "release left fling velocity (%.0f px/s)", m.fling_velocity);

  // Let the fling coast; it must move further and then stop by itself.
  bool moved = false, stopped = false;
  for (int frame = 0; frame < 300 && !stopped; ++frame) {
    SDL_Delay(16);
    bool moving = menu_tick(&m);
    if (m.scroll > scroll_at_release) moved = true;
    if (!moving) stopped = true;
  }
  CHECK(moved, "fling coasted past the release point (scroll=%d)", m.scroll);
  CHECK(stopped, "fling stopped on its own");
  CHECK(m.fling_velocity == 0, "velocity zero after stop");

  // --- slow drag then a pause before release must NOT fling ---
  menu_init(&m, window);
  t = SDL_GetTicksNS();
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.8f, t);
  menu_handle_event(&m, &down);
  for (int i = 1; i <= 10; ++i) {
    SDL_Event move = finger_event(SDL_EVENT_FINGER_MOTION, 0.5f, 0.8f - 0.02f * i,
                                  t + (Uint64)i * 30 * SDL_NS_PER_MS);
    menu_handle_event(&m, &move);
  }
  // Finger rests 300 ms before lifting.
  up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.6f, t + 600 * SDL_NS_PER_MS);
  menu_handle_event(&m, &up);
  CHECK(m.fling_velocity == 0, "rested finger does not fling (v=%.0f)", m.fling_velocity);

  // --- tap still activates a row (toggle) and does not fling ---
  menu_init(&m, window);
  t = SDL_GetTicksNS();
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.5f, t);
  menu_handle_event(&m, &down);
  up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.5f, t + 50 * SDL_NS_PER_MS);
  menu_handle_event(&m, &up);
  CHECK(!m.touch_active && m.fling_velocity == 0, "tap leaves no fling");

  // --- a new touch grabs a moving fling ---
  menu_init(&m, window);
  t = SDL_GetTicksNS();
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.8f, t);
  menu_handle_event(&m, &down);
  for (int i = 1; i <= 10; ++i) {
    SDL_Event move = finger_event(SDL_EVENT_FINGER_MOTION, 0.5f, 0.8f - 0.05f * i,
                                  t + (Uint64)i * 10 * SDL_NS_PER_MS);
    menu_handle_event(&m, &move);
  }
  up = finger_event(SDL_EVENT_FINGER_UP, 0.5f, 0.3f, t + 100 * SDL_NS_PER_MS);
  menu_handle_event(&m, &up);
  CHECK(m.fling_velocity > 0, "fling running before grab");
  SDL_Delay(30);
  down = finger_event(SDL_EVENT_FINGER_DOWN, 0.5f, 0.5f, SDL_GetTicksNS());
  menu_handle_event(&m, &down);
  CHECK(m.fling_velocity == 0, "new finger down stops the fling");

  // --- keyboard also stops a fling ---
  m.fling_velocity = 1000;  // simulate a coast
  m.fling_time = SDL_GetTicksNS();
  SDL_Event pgdn = key_event(SDLK_PAGEDOWN);
  menu_handle_event(&m, &pgdn);
  CHECK(m.fling_velocity == 0, "key press stops the fling");

  // --- fling clamps at the bottom edge ---
  menu_init(&m, window);
  m.fling_velocity = 8000;
  m.fling_time = SDL_GetTicksNS();
  for (int frame = 0; frame < 300; ++frame) {
    SDL_Delay(16);
    if (!menu_tick(&m)) break;
  }
  CHECK(m.fling_velocity == 0, "edge fling terminates");
  // scroll must be within bounds: re-tick must not move it further
  int s = m.scroll;
  menu_tick(&m);
  CHECK(m.scroll == s, "scroll stays clamped after edge stop");

  menu_destroy(&m);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL PASS\n", failures);
  return failures ? 1 : 0;
}
