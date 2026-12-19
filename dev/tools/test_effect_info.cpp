#define main gluqlo_application_main
#include "../../src/gluqlo.c"
#undef main
#include "../../src/menu.c"

#include <assert.h>

static void check_touch_geometry(int width, int height, float scale, int safe_x = 0, int safe_y = 0) {
  SDL_Rect safe = {safe_x, safe_y, width, height};
  MenuLayout layout = {};
  layout.scale = scale;
  layout_metrics(&layout, &safe);
  int minimum = (int)ceilf(48 * scale);
  SDL_Rect close = close_geometry(&layout);
  SDL_Rect apply = apply_geometry(&layout);
  assert(close.w >= minimum && close.h >= minimum);
  assert(apply.w >= minimum && apply.h >= minimum);
  assert(close.y == safe.y && apply.y == safe.y);
  assert(!SDL_HasRectIntersection(&close, &apply));
  int rows[] = {ROW_EFFECT, ROW_KIND, ROW_TIME};
  for (int row : rows) {
    StepGeometry g = step_geometry(&layout, row, safe.y);
    SDL_Rect buttons[] = {g.minus, g.plus, g.value, g.minus_fast, g.plus_fast};
    int count = row == ROW_KIND ? 5 : 3;
    for (int i = 0; i < count; i++) {
      assert(buttons[i].w >= minimum && buttons[i].h >= minimum);
      assert(buttons[i].x >= safe.x && buttons[i].x + buttons[i].w <= safe.x + safe.w);
      assert(buttons[i].y >= safe.y && buttons[i].y + buttons[i].h <= safe.y + safe.h);
      for (int j = 0; j < i; j++) assert(!SDL_HasRectIntersection(&buttons[i], &buttons[j]));
    }
  }
}

static MenuAction touch_rect(MenuState *state, const SDL_Rect *rect, SDL_FingerID finger) {
  SDL_Event input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = finger;
  input.tfinger.x = (float)(rect->x + rect->w / 2) / screen->w;
  input.tfinger.y = (float)(rect->y + rect->h / 2) / screen->h;
  menu_handle_event(state, &input);
  input.type = SDL_EVENT_FINGER_UP;
  return menu_handle_event(state, &input);
}

static void check_touch_screen(int width, int height, bool split_kind) {
  assert(SDL_SetWindowSize(window, width, height));
  assert(SDL_SyncWindow(window));
  layout_clock(1);
  assert(screen->w == width && screen->h == height);
  MenuState state;
  menu_init(&state, window);
  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == &EFFECT_HILL_EVENT) state.effect_index = i;
  change_focus(&state, ROW_KIND);
  MenuLayout layout = menu_layout(&state);
  assert(layout.split_kind == split_kind);
  int y = layout.body_y + row_top(&layout, ROW_KIND) - state.scroll;
  StepGeometry g = step_geometry(&layout, ROW_KIND, y);
  touch_rect(&state, &g.plus_fast, 41);
  assert(strcmp(state.kind, "10") == 0);
  touch_rect(&state, &g.minus, 42);
  assert(strcmp(state.kind, "9") == 0);
  touch_rect(&state, &g.value, 43);
  assert(state.editing && state.text_area_set);
  SDL_Rect text_area;
  assert(SDL_GetTextInputArea(window, &text_area, NULL));
  assert(text_area.w > 0 && text_area.h > 0);
  assert(SDL_SetWindowSize(window, width, height - 80));
  assert(SDL_SyncWindow(window));
  layout_clock(1);
  menu_render(&state);
  assert(SDL_GetTextInputArea(window, &text_area, NULL));
  assert(text_area.y >= 0 && text_area.y + text_area.h <= height - 80);
  assert(SDL_SetWindowSize(window, width, height));
  assert(SDL_SyncWindow(window));
  layout_clock(1);
  menu_render(&state);
  SDL_Event input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_RETURN;
  menu_handle_event(&state, &input);
  assert(!state.editing);

  state.scroll = 0;
  layout = menu_layout(&state);
  input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = 44;
  input.tfinger.x = 0.5f;
  input.tfinger.y = (float)(layout.body_y + layout.body_h * 4 / 5) / screen->h;
  menu_handle_event(&state, &input);
  input.type = SDL_EVENT_FINGER_MOTION;
  input.tfinger.y = (float)(layout.body_y + layout.body_h / 5) / screen->h;
  menu_handle_event(&state, &input);
  input.type = SDL_EVENT_FINGER_UP;
  assert(menu_handle_event(&state, &input) == MENU_ACTION_NONE);
  assert(state.scroll > 0);

  change_focus(&state, ROW_INFO);
  layout = menu_layout(&state);
  SDL_Rect toggle = {layout.x, layout.body_y + row_top(&layout, ROW_INFO) - state.scroll,
                     layout.width, row_height(&layout, ROW_INFO)};
  touch_rect(&state, &toggle, 45);
  assert(state.info);
  SDL_Rect apply = apply_geometry(&layout), close = close_geometry(&layout);
  assert(touch_rect(&state, &apply, 46) == MENU_ACTION_APPLY_SETTINGS);
  assert(touch_rect(&state, &close, 47) == MENU_ACTION_CLOSE);
  menu_render(&state);
  menu_destroy(&state);
}

static void check_insect_scenes() {
  const EffectSpec *spec = find_effect("insects");
  assert(spec && spec->kind_count == INSECT_EVENT_KINDS);
  ItemList list = {NULL, 0, 0};
  assert(parse_effect_list("insects", &list) && list.count == INSECT_EVENT_KINDS);
  for (int kind = 0; kind < spec->kind_count; kind++) {
    assert(list.items[kind].spec == spec && list.items[kind].kind == kind);
  }
  free(list.items);

  SDL_Surface *surface = SDL_CreateSurface(640, 480, SDL_PIXELFORMAT_RGBA8888);
  assert(surface);
  SDL_Renderer *software = SDL_CreateSoftwareRenderer(surface);
  assert(software);
  RenderTarget target = {software, 640, 480};
  for (int kind = 0; kind < spec->kind_count; kind++) {
    SequenceItem item = {spec, kind};
    set_event_sequence(&item, 1, 0, 0, false, 1);
    observe_effects_begin(true);
    assert(SDL_SetRenderDrawColor(software, 0, 0, 0, 255));
    assert(SDL_RenderClear(software));
    render_insect_event(&target, 10000, 480);
    assert(SDL_RenderPresent(software));
    size_t count;
    const RunningEffect *effects = observed_effects(&count);
    bool found = false;
    for (size_t i = 0; i < count; i++) {
      if (effects[i].spec == spec) {
        assert(effects[i].kind == kind);
        found = true;
      }
    }
    assert(found);
    int colored = 0;
    for (int y = 0; y < surface->h; y++) {
      for (int x = 0; x < surface->w; x++) {
        Uint8 r, g, b, a;
        assert(SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &a));
        if (r || g || b) colored++;
      }
    }
    assert(colored > 20);
    if (kind >= 9) {
      SDL_Surface *earlier = SDL_DuplicateSurface(surface);
      assert(earlier);
      assert(SDL_SetRenderDrawColor(software, 0, 0, 0, 255));
      assert(SDL_RenderClear(software));
      render_insect_event(&target, 14000, 480);
      assert(SDL_RenderPresent(software));
      int changed = 0;
      for (int y = 0; y < surface->h; y++) {
        for (int x = 0; x < surface->w; x++) {
          Uint8 r1, g1, b1, a1, r2, g2, b2, a2;
          assert(SDL_ReadSurfacePixel(earlier, x, y, &r1, &g1, &b1, &a1));
          assert(SDL_ReadSurfacePixel(surface, x, y, &r2, &g2, &b2, &a2));
          if (r1 != r2 || g1 != g2 || b1 != b2) changed++;
        }
      }
      assert(changed > 20);
      SDL_DestroySurface(earlier);
    }
  }
  clear_event_sequence();
  observe_effects_begin(false);
  SDL_DestroyRenderer(software);
  SDL_DestroySurface(surface);
}

int main() {
  Uint32 parsed;
  assert(parse_uint32("4294967295", &parsed) && parsed == UINT32_MAX);
  assert(!parse_uint32("4294967296", &parsed));
  assert(!parse_uint32("-1", &parsed));
  for (size_t i = 0; i < effect_count; i++) {
    const EffectSpec *spec = effect_table[i];
    int first = spec->kind_count ? 0 : -1;
    int end = spec->kind_count ? spec->kind_count : 0;
    for (int kind = first; kind < end; kind++) {
      assert(strcmp(effect_kind_name(spec, kind), "Unknown kind") != 0);
      assert(strcmp(effect_kind_description(spec, kind), "No description available.") != 0);
    }
  }

  const EffectSpec *fractal = find_effect("fractal");
  assert(fractal);
  SequenceItem item = {fractal, 23};
  set_event_sequence(&item, 1, 1000, 1000, false, 1);
  observe_effects_begin(true);
  EffectWindow effect_window_state;
  assert(effect_window(fractal, 500, &effect_window_state));
  assert(effect_kind(fractal, 0) == 23);
  size_t count;
  const RunningEffect *effects = observed_effects(&count);
  bool found = false;
  for (size_t i = 0; i < count; i++) {
    if (effects[i].spec == fractal) {
      found = true;
      assert(effects[i].kind == 23);
      assert(effects[i].window.phase == 500);
      assert(strcmp(effect_kind_name(fractal, effects[i].kind), "Dendrite Julia set") == 0);
    }
  }
  assert(found);
  observe_effects_begin(true);
  assert(!effect_window(fractal, 1500, &effect_window_state));
  effects = observed_effects(&count);
  for (size_t i = 0; i < count; i++) assert(!effects[i].spec);
  configure_event_sequence(0, 2000, false, 1);
  observe_effects_begin(true);
  assert(effect_window(fractal, 1500, &effect_window_state));
  assert(effect_window_state.duration == 2000);
  clear_event_sequence();
  assert(!event_sequence_active());
  assert(!forced_effect);
  assert(forced_kind == -1);

  assert(SDL_Init(SDL_INIT_VIDEO));
  assert(TTF_Init());
  check_insect_scenes();
  window = SDL_CreateWindow("menu test", 320, 240, SDL_WINDOW_RESIZABLE);
  assert(window);
  renderer = SDL_CreateRenderer(window, NULL);
  assert(renderer);
  screen->renderer = renderer;
  check_touch_geometry(320, 568, 1);
  check_touch_geometry(568, 320, 1);
  check_touch_geometry(240, 480, 1);
  check_touch_geometry(640, 1136, 2);
  check_touch_geometry(480, 960, 2);
  check_touch_geometry(1136, 640, 2);
  check_touch_geometry(288, 500, 1, 16, 24);
  check_touch_geometry(1024, 768, 1);
  check_touch_screen(320, 568, false);
  check_touch_screen(568, 320, false);
  check_touch_screen(240, 480, true);
  assert(SDL_SetWindowSize(window, 320, 240));
  assert(SDL_SyncWindow(window));
  layout_clock(1);
  menu_init(&menu, window);
  menu_render(&menu);
  assert(menu.ui_font);
  menu_destroy(&menu);
  menu_render(&menu);
  assert(menu.ui_font);
  SDL_Event input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_DOWN;
  menu_handle_event(&menu, &input);
  input.key.key = SDLK_RIGHT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "1") == 0);
  input.key.key = SDLK_SPACE;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_CLOSE);
  change_focus(&menu, ROW_EFFECT);
  MenuLayout layout = menu_layout(&menu);
  int row_y = layout.body_y + row_top(&layout, ROW_EFFECT) - menu.scroll;
  StepGeometry geometry = step_geometry(&layout, ROW_EFFECT, row_y);
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = (float)(geometry.plus.x + geometry.plus.w / 2);
  input.button.y = (float)(geometry.plus.y + geometry.plus.h / 2);
  menu_handle_event(&menu, &input);
  assert(menu.effect_index == 1);
  change_focus(&menu, ROW_KIND);
  layout = menu_layout(&menu);
  row_y = layout.body_y + row_top(&layout, ROW_KIND) - menu.scroll;
  geometry = step_geometry(&layout, ROW_KIND, row_y);
  input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = 1;
  input.tfinger.x = (float)(geometry.plus.x + geometry.plus.w / 2) / screen->w;
  input.tfinger.y = (float)(geometry.plus.y + geometry.plus.h / 2) / screen->h;
  menu_handle_event(&menu, &input);
  input.type = SDL_EVENT_FINGER_UP;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "1") == 0);
  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == &EFFECT_HILL_EVENT) menu.effect_index = i;
  SDL_strlcpy(menu.kind, "0", sizeof(menu.kind));
  input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_LEFT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "310") == 0);
  input.key.key = SDLK_RIGHT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "0") == 0);
  input.key.key = SDLK_DOWN;
  menu_handle_event(&menu, &input);
  menu_handle_event(&menu, &input);
  menu_handle_event(&menu, &input);
  menu_handle_event(&menu, &input);
  input.key.key = SDLK_RETURN;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_PLAY_ALL);
  layout = menu_layout(&menu);
  int play_all_y = layout.body_y + row_top(&layout, ROW_PLAY_ALL) - menu.scroll + layout.row_h / 2;
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = 100;
  input.button.y = (float)play_all_y;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_PLAY_ALL);
  input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = 2;
  input.tfinger.x = 0.31f;
  input.tfinger.y = (float)play_all_y / screen->h;
  menu_handle_event(&menu, &input);
  input.type = SDL_EVENT_FINGER_UP;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_PLAY_ALL);
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = 290;
  input.button.y = 10;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_CLOSE);
  SDL_strlcpy(menu.resolution, "320x240", sizeof(menu.resolution));
  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == fractal) menu.effect_index = i;
  SDL_strlcpy(menu.kind, "23", sizeof(menu.kind));
  menu.info = true;
  double scale = 1;
  bool seed_given = false, done = false;
  Uint32 seed = 0, pause = 4000, limit = 0;
  menu_open = true;
  assert(handle_menu_action(MENU_ACTION_PLAY_SELECTED, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(event_sequence_active() && forced_effect == fractal && forced_kind == 23);
  assert(scene_time() < 1000 && show_effect_info && !menu_open);
  SDL_strlcpy(menu.effect_list, "fractal:999", sizeof(menu.effect_list));
  assert(handle_menu_action(MENU_ACTION_PLAY_LIST, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(strstr(menu.error, "fractal takes kinds from 0 to 55"));
  assert(forced_effect == fractal && forced_kind == 23);
  SDL_strlcpy(menu.effect_list, "fractal:23-24", sizeof(menu.effect_list));
  SDL_strlcpy(menu.time, "1", sizeof(menu.time));
  SDL_strlcpy(menu.pause, "0", sizeof(menu.pause));
  menu.ampm = true;
  menu.flip = false;
  assert(handle_menu_action(MENU_ACTION_PLAY_LIST, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(!twentyfourh && !animate && event_sequence_active());
  assert(effect_window(fractal, 1500, &effect_window_state));
  assert(forced_kind == 24);
  SDL_strlcpy(menu.kind, "invalid", sizeof(menu.kind));
  assert(handle_menu_action(MENU_ACTION_PLAY_ALL, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(effect_window(fractal, 0, &effect_window_state) && forced_kind == 0);
  assert(effect_window(fractal, 1000, &effect_window_state) && forced_kind == 1);
  assert(effect_window(fractal, 55000, &effect_window_state) && forced_kind == 55);
  assert(effect_window(fractal, 56000, &effect_window_state) && forced_kind == 0);
  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == &EFFECT_SCREEN_FADE) menu.effect_index = i;
  assert(handle_menu_action(MENU_ACTION_PLAY_ALL, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(effect_window(&EFFECT_SCREEN_FADE, 0, &effect_window_state) && forced_kind == -1);
  assert(handle_menu_action(MENU_ACTION_RESET_SCHEDULED, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(!event_sequence_active());
  menu_destroy(&menu);
  menu_init(&menu, window);
  change_focus(&menu, ROW_PAUSE);
  input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_RIGHT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.pause, "5") == 0);
  input.key.key = SDLK_RETURN;
  menu_handle_event(&menu, &input);
  input.key.key = SDLK_A;
  input.key.mod = SDL_KMOD_CTRL;
  menu_handle_event(&menu, &input);
  input = {};
  input.type = SDL_EVENT_TEXT_INPUT;
  input.text.text = "3.25";
  menu_handle_event(&menu, &input);
  input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_RETURN;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.pause, "3.25") == 0);
  input.key.key = SDLK_RIGHT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.pause, "4") == 0);
  input.key.key = SDLK_LEFT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.pause, "2") == 0);
  SDL_strlcpy(menu.pause, "bad", sizeof(menu.pause));
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.pause, "bad") == 0 && menu.error[0]);
  SDL_strlcpy(menu.pause, "4", sizeof(menu.pause));
  menu.error[0] = '\0';

  change_focus(&menu, ROW_TIME);
  layout = menu_layout(&menu);
  row_y = layout.body_y + row_top(&layout, ROW_TIME) - menu.scroll;
  geometry = step_geometry(&layout, ROW_TIME, row_y);
  int control_y = geometry.plus.y + geometry.plus.h / 2;
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = (float)(geometry.plus.x + geometry.plus.w / 2);
  input.button.y = (float)control_y;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.time, "0.1") == 0);
  input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = 3;
  input.tfinger.x = (float)(geometry.plus.x + geometry.plus.w / 2) / screen->w;
  input.tfinger.y = (float)control_y / screen->h;
  menu_handle_event(&menu, &input);
  input.type = SDL_EVENT_FINGER_UP;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.time, "0.25") == 0);

  input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_RIGHT;
  change_focus(&menu, ROW_SCALE);
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.scale, "1.25") == 0);
  change_focus(&menu, ROW_RESOLUTION);
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.resolution, "1280x720") == 0);
  change_focus(&menu, ROW_SEED);
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.seed, "0") == 0);
  input.key.key = SDLK_LEFT;
  menu_handle_event(&menu, &input);
  assert(menu.seed[0] == '\0');
  SDL_strlcpy(menu.seed, "123456", sizeof(menu.seed));
  change_focus(&menu, ROW_RANDOM_SEED);
  input.key.key = SDLK_RETURN;
  menu_handle_event(&menu, &input);
  assert(menu.seed[0] == '\0');

  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == &EFFECT_HILL_EVENT) menu.effect_index = i;
  change_focus(&menu, ROW_KIND);
  input.key.key = SDLK_RIGHT;
  input.key.mod = SDL_KMOD_SHIFT;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "10") == 0);
  input.key.mod = SDL_KMOD_NONE;
  layout = menu_layout(&menu);
  row_y = layout.body_y + row_top(&layout, ROW_KIND) - menu.scroll;
  geometry = step_geometry(&layout, ROW_KIND, row_y);
  control_y = geometry.plus_fast.y + geometry.plus_fast.h / 2;
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = (float)(geometry.plus_fast.x + geometry.plus_fast.w / 2);
  input.button.y = (float)control_y;
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "20") == 0);
  SDL_strlcpy(menu.kind, "bad", sizeof(menu.kind));
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.kind, "bad") == 0 && menu.error[0]);
  menu.error[0] = '\0';

  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == fractal) menu.effect_index = i;
  SDL_strlcpy(menu.kind, "23", sizeof(menu.kind));
  input = {};
  input.type = SDL_EVENT_KEY_DOWN;
  input.key.key = SDLK_RETURN;
  change_focus(&menu, ROW_ADD_KIND);
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.effect_list, "fractal:23") == 0);
  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == &EFFECT_HILL_EVENT) menu.effect_index = i;
  change_focus(&menu, ROW_ADD_ALL);
  menu_handle_event(&menu, &input);
  assert(strcmp(menu.effect_list, "fractal:23,hill_event") == 0);
  ItemList built = {NULL, 0, 0};
  assert(parse_effect_list(menu.effect_list, &built) && built.count == 312);
  free(built.items);
  memset(menu.effect_list, 'x', sizeof(menu.effect_list) - 1);
  menu.effect_list[sizeof(menu.effect_list) - 1] = '\0';
  menu_handle_event(&menu, &input);
  assert(menu.error[0] && strlen(menu.effect_list) == sizeof(menu.effect_list) - 1);
  change_focus(&menu, ROW_CLEAR_LIST);
  menu_handle_event(&menu, &input);
  assert(!menu.effect_list[0] && !menu.error[0]);
  layout = menu_layout(&menu);
  SDL_Rect apply = apply_geometry(&layout);
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = (float)(apply.x + apply.w / 2);
  input.button.y = (float)(apply.y + apply.h / 2);
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_APPLY_SETTINGS);
  SDL_strlcpy(menu.resolution, "320x240", sizeof(menu.resolution));
  assert(handle_menu_action(MENU_ACTION_APPLY_SETTINGS, 0, &scale, &seed_given, &seed,
                            &pause, &limit, &done));
  assert(pause == 4000 && limit == 250 && scale == 1.25 && !seed_given);
  menu_destroy(&menu);
  effect_info_shutdown();
  destroy_clock_caches();
  if (date_texture_cache) SDL_DestroyTexture(date_texture_cache);
  TTF_CloseFont(font_time);
  TTF_CloseFont(font_mode);
  TTF_CloseFont(font_date);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  return 0;
}
