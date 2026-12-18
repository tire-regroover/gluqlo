#define main gluqlo_application_main
#include "../../src/gluqlo.c"
#undef main

#include <assert.h>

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
  window = SDL_CreateWindow("menu test", 320, 240, SDL_WINDOW_RESIZABLE);
  assert(window);
  renderer = SDL_CreateRenderer(window, NULL);
  assert(renderer);
  screen->renderer = renderer;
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
  menu.focus = 0;
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = 250;
  input.button.y = 80;
  menu_handle_event(&menu, &input);
  assert(menu.effect_index == 1);
  input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = 1;
  input.tfinger.x = 0.92f;
  input.tfinger.y = 0.46f;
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
  input.key.key = SDLK_RETURN;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_PLAY_ALL);
  input = {};
  input.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  input.button.windowID = SDL_GetWindowID(window);
  input.button.button = SDL_BUTTON_LEFT;
  input.button.x = 100;
  input.button.y = 141;
  assert(menu_handle_event(&menu, &input) == MENU_ACTION_PLAY_ALL);
  input = {};
  input.type = SDL_EVENT_FINGER_DOWN;
  input.tfinger.windowID = SDL_GetWindowID(window);
  input.tfinger.fingerID = 2;
  input.tfinger.x = 0.31f;
  input.tfinger.y = 0.59f;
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
