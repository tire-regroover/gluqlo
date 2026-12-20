#ifndef GLUQLO_MENU_H
#define GLUQLO_MENU_H

#include "gluqlo.h"

typedef enum {
  MENU_ACTION_NONE,
  MENU_ACTION_CLOSE,
  MENU_ACTION_PLAY_SELECTED,
  MENU_ACTION_PLAY_ALL,
  MENU_ACTION_PLAY_LIST,
  MENU_ACTION_RESET_SCHEDULED,
  MENU_ACTION_APPLY_SETTINGS,
  MENU_ACTION_QUIT
} MenuAction;

/* Values are editable strings so the parent can validate them before applying.
   time "0" means no limit; an empty seed means a random seed. effect_index
   indexes effect_table; kind is ignored for effects without kinds.
   The parent owns validation and can write an explanation into error. */
typedef struct MenuState {
  size_t effect_index;
  char kind[32];
  char effect_list[2048];
  char pause[32];
  char time[32];
  char seed[32];
  char scale[32];
  char resolution[32];
  bool shuffle, fullscreen, ampm, leadingzero, flip, clock, date, info;
  char error[512];

  /* Private UI state; initialize and release through the functions below. */
  SDL_Window *window;
  TTF_Font *ui_font;
  int font_size, focus, scroll;
  size_t cursor;
  Uint64 logged_failures;
  bool font_attempted, editing, select_all;
  bool touch_active, touch_dragged;
  bool text_area_set;
  SDL_FingerID touch_finger;
  float touch_x, touch_y, touch_start_y;
  float touch_scroll_remainder;
  float fling_velocity, fling_scroll;
  Uint64 fling_time;
  int layout_w, layout_h, layout_body_y, layout_body_h;
  SDL_Rect text_area;
} MenuState;

/* Call on opening, then populate controls from the application's state.
   The parent routes events to the menu while it is open and handles actions.
   CLOSE is also returned for space/escape or the visible Close button;
   other actions do not close the menu.
   Left/right or -/+ buttons choose presets; Enter edits the value.
   Kind also supports -10/+10 and Shift+left/right.
   Details wrap and can be scrolled with Page Up/Down, wheel or swipe; a fast
   swipe flings the list with momentum. Android's back button (SDLK_AC_BACK)
   closes the menu like Escape.
   Rendering failures are logged through SDL; they do not return actions. */
void menu_init(MenuState *menu, SDL_Window *window);
MenuAction menu_handle_event(MenuState *menu, const SDL_Event *event);
/* Advance the fling animation. Call once per frame while the menu is open,
   before menu_render(). Returns true while the list is still moving, so the
   caller knows to keep drawing frames. */
bool menu_tick(MenuState *menu);
/* Call after drawing the scene and before SDL_RenderPresent(). */
void menu_render(MenuState *menu);
void menu_destroy(MenuState *menu);

#endif
