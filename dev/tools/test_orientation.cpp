// Offscreen test for the smooth orientation transition.
// Links the real clock_render.c (with the gluqlo.c globals stubbed here) and
// drives a landscape -> portrait window resize through the same calls the
// main loop makes: orientation_transition_begin(), layout_clock(),
// render_clock(). Asserts the crossfade is active after the resize, produces
// intermediate blended frames, and terminates on its own.
//
// Build+run: dev/tools/test_orientation.sh
#include "clock_render.h"
#include "scene_core.h"
#include "backdrop.h"
#include "effect_info.h"
#include "ships_battles.h"

#include <stdio.h>

// Globals normally defined in gluqlo.c.
bool twentyfourh = true, leadingzero = false, fullscreen = false, animate = true;
bool anykeyclose = false, show_clock = true, show_date = true;
bool date_user_toggled = false;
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
  if (!(cond)) { ++failures; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } \
  else { printf("ok: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

// Mean absolute difference between two readbacks, 0..255 scale.
static double frame_diff(SDL_Surface *a, SDL_Surface *b) {
  if (!a || !b || a->w != b->w || a->h != b->h) return 255;
  const Uint8 *pa = (const Uint8 *)a->pixels, *pb = (const Uint8 *)b->pixels;
  double sum = 0;
  size_t n = (size_t)a->h * a->pitch;
  for (size_t i = 0; i < n; ++i) sum += abs((int)pa[i] - (int)pb[i]);
  return sum / n;
}

int main(void) {
  if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 2; }
  if (!TTF_Init()) { fprintf(stderr, "TTF_Init: %s\n", SDL_GetError()); return 2; }
  SDL_Window *window = SDL_CreateWindow("orientation-test", 1024, 768, SDL_WINDOW_RESIZABLE);
  renderer = window ? SDL_CreateRenderer(window, "software") : NULL;
  if (!renderer) { fprintf(stderr, "no renderer: %s\n", SDL_GetError()); return 2; }
  screen_target.renderer = renderer;

  // First landscape frame, with capture armed (what the main loop does at startup).
  orientation_transition_arm();
  layout_clock(1.0);
  render_clock(20, 19, false);
  SDL_Surface *land = SDL_RenderReadPixels(renderer, NULL);
  CHECK(land && land->w == 1024 && land->h == 768, "landscape frame rendered");

  // Rotate: portrait. Same order as the main loop's resize case.
  SDL_SetWindowSize(window, 768, 1024);
  SDL_SyncWindow(window);
  orientation_transition_begin();
  layout_clock(1.0);
  CHECK(orientation_transition_active(), "transition active right after resize");
  render_clock(20, 19, true);
  SDL_Surface *mid1 = SDL_RenderReadPixels(renderer, NULL);
  CHECK(mid1 && mid1->w == 768 && mid1->h == 1024, "first fade frame at new size");

  // Mid-fade frame must differ from both the pure new layout and the pure old
  // letterbox: it is a blend. Capture the pure new layout by ending the fade.
  SDL_Delay(120);
  render_clock(20, 19, true);
  SDL_Surface *mid2 = SDL_RenderReadPixels(renderer, NULL);
  CHECK(orientation_transition_active(), "still fading at ~120 ms");
  CHECK(frame_diff(mid1, mid2) > 0.5, "fade progresses between frames (diff=%.2f)", frame_diff(mid1, mid2));

  // Let it finish.
  SDL_Delay(250);
  render_clock(20, 19, true);
  CHECK(!orientation_transition_active(), "transition finished after ~370 ms");
  SDL_Surface *final = SDL_RenderReadPixels(renderer, NULL);
  CHECK(frame_diff(mid2, final) > 0.5, "final frame differs from mid-fade (diff=%.2f)", frame_diff(mid2, final));

  // A second rotation back to landscape must also fade (snapshot kept fresh
  // during the fade by the re-arm in render_clock).
  SDL_SetWindowSize(window, 1024, 768);
  SDL_SyncWindow(window);
  orientation_transition_begin();
  layout_clock(1.0);
  CHECK(orientation_transition_active(), "second rotation also fades");
  render_clock(20, 19, true);
  SDL_Delay(350);
  render_clock(20, 19, true);
  CHECK(!orientation_transition_active(), "second fade finished");

  // Pause drops the snapshot; a resize while paused switches instantly.
  orientation_transition_pause();
  SDL_SetWindowSize(window, 768, 1024);
  SDL_SyncWindow(window);
  orientation_transition_begin();
  layout_clock(1.0);
  CHECK(!orientation_transition_active(), "paused: no fade, instant switch");
  render_clock(20, 19, true);

  // Re-arm and rotate once more to confirm recovery.
  orientation_transition_arm();
  render_clock(20, 19, true);
  SDL_SetWindowSize(window, 1024, 768);
  SDL_SyncWindow(window);
  orientation_transition_begin();
  layout_clock(1.0);
  CHECK(orientation_transition_active(), "re-armed capture fades again");
  SDL_Delay(350);
  render_clock(20, 19, true);
  CHECK(!orientation_transition_active(), "recovery fade finished");

  // Menu open suspends capture: a resize while suspended switches instantly
  // (no snapshot), and resume re-arms so the next rotation fades again.
  orientation_transition_arm();
  render_clock(20, 19, true);
  orientation_transition_suspend();
  render_clock(20, 19, true);  // would capture if not suspended
  SDL_SetWindowSize(window, 768, 1024);
  SDL_SyncWindow(window);
  orientation_transition_begin();
  layout_clock(1.0);
  CHECK(!orientation_transition_active(), "suspended (menu open): instant switch");
  render_clock(20, 19, true);
  orientation_transition_resume();
  render_clock(20, 19, true);  // fresh snapshot after resume
  SDL_SetWindowSize(window, 1024, 768);
  SDL_SyncWindow(window);
  orientation_transition_begin();
  layout_clock(1.0);
  CHECK(orientation_transition_active(), "resumed (menu closed): fades again");
  SDL_Delay(350);
  render_clock(20, 19, true);
  CHECK(!orientation_transition_active(), "post-resume fade finished");

  SDL_DestroySurface(land); SDL_DestroySurface(mid1);
  SDL_DestroySurface(mid2); SDL_DestroySurface(final);
  orientation_transition_end();
  destroy_clock_caches();
  if (date_texture_cache) SDL_DestroyTexture(date_texture_cache);
  TTF_CloseFont(font_time); TTF_CloseFont(font_mode); TTF_CloseFont(font_date);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  printf(failures ? "\n%d FAILURE(S)\n" : "\nALL PASS\n", failures);
  return failures ? 1 : 0;
}
