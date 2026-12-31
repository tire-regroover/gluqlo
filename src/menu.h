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
  MENU_ACTION_SCENE_PREV,
  MENU_ACTION_SCENE_NEXT,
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
  bool info_desc, info_next;
  /* Off: Apply/Play use each scene's default length and the standard 4 s
     pause; the pause/time boxes are ignored. Editing or stepping either
     box turns it on. */
  bool custom_timing;
  char error[512];
  /* Apply feedback: ticks when Apply settings last succeeded; the button
     flashes bright for a moment so the press visibly did something. */
  Uint64 apply_flash_ticks;

  /* Private UI state; initialize and release through the functions below. */
  SDL_Window *window;
  TTF_Font *ui_font;
  int font_size, focus, scroll;
  size_t cursor;
  /* Tab completion in the effect-list field: the token being completed and
     the candidate ring (repeated Tab cycles, any other edit resets it). */
  size_t complete_start, complete_index, complete_count;
  char complete_prefix[128];
  const char *complete_matches[64];
  bool complete_cycling;
  Uint64 logged_failures;
  bool font_attempted, editing, select_all;
  bool touch_active, touch_dragged;
  bool text_area_set;
  SDL_FingerID touch_finger;
  float touch_x, touch_y, touch_start_y;
  float touch_scroll_remainder;
  /* Fling: velocity sampled over the last ~100 ms of the drag, then a
     constant-deceleration coast (2000 px/s²) after finger-up, like an
     Android list. */
  float fling_velocity;      /* pixels per second, sign = scroll direction */
  float fling_remainder;
  Uint64 fling_last_ticks;   /* last frame the coast was advanced */
  Uint64 touch_sample_ticks[8];
  float touch_sample_y[8];
  int touch_sample_count;
  int layout_w, layout_h, layout_body_y, layout_body_h;
  SDL_Rect text_area;
  
  /* Texture cache: avoid creating/destroying GPU textures every frame.
     Keys are hashed (SDL_crc32) because descriptions can exceed 2 KB. */
  struct {
    Uint32 hash;
    SDL_Color color;
    int font_size;
    int wrap_width;  /* 0 for non-wrapped text */
    SDL_Texture *texture;
    int w, h;
  } cache[256];
  int cache_count;

  /* Layout cache: avoid recalculating expensive text measurements every frame.
     Keyed by everything menu_layout() reads; invalidated on font (re)load. */
  struct {
    int w, h;  /* screen dimensions when cached */
    int font_size;
    float scale;
    SDL_Rect safe;
    size_t effect_index;
    char kind[32];
    char error[512];
    bool valid;
  } layout_cache_key;
  struct {
    int w, h, x, y, width, height, body_y, body_h, row_h, font_size;
    int padding, label_h, footer_h;
    bool stacked, split_kind;
    float scale;
    int heights[34], offsets[35];  /* room for ROW_COUNT (34) rows */
  } layout_cache;
} MenuState;

/* Call on opening, then populate controls from the application's state.
   The parent routes events to the menu while it is open and handles actions.
   CLOSE is also returned for space/escape or the visible Close button;
   other actions do not close the menu.
   Left/right or -/+ buttons choose presets; Enter edits the value.
   Kind also supports -10/+10 and Shift+left/right.
   Details wrap and can be scrolled with Page Up/Down, wheel or swipe; a fast
   swipe flings the list with momentum (the coast advances inside menu_render,
   once per drawn frame). Android's back button (SDLK_AC_BACK) closes the menu
   like Escape.
   Rendering failures are logged through SDL; they do not return actions. */
void menu_init(MenuState *menu, SDL_Window *window);
MenuAction menu_handle_event(MenuState *menu, const SDL_Event *event);
/* Call after drawing the scene and before SDL_RenderPresent(). */
void menu_render(MenuState *menu);
void menu_destroy(MenuState *menu);

#endif
