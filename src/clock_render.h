#ifndef GLUQLO_CLOCK_RENDER_H
#define GLUQLO_CLOCK_RENDER_H

#include "gluqlo.h"

extern bool twentyfourh;
extern bool leadingzero;
extern bool show_clock;
extern bool show_date;
extern bool date_user_toggled;
extern bool animate;
extern bool profile_rendering;
extern bool show_effect_info;
extern bool info_descriptions;
extern bool info_next_event;

extern int width;
extern int height;
extern SDL_Rect hourBackground;
extern SDL_Rect minBackground;
extern int past_h, past_m;

extern SDL_Texture *date_texture_cache;

void fill_rounded_box_b(SDL_Surface *dst, SDL_Rect *coords, int r, SDL_Color color, Uint8 alpha);
void destroy_clock_caches(void);
void layout_clock(double display_scale_factor);
void render_clock(int maxsteps, int step, bool ambient_frame);
void render_animation(void);
void render_application_overlay(void);

/* Smooth orientation/resize transition. orientation_transition_arm() enables
   frame snapshots (on Android every visible frame keeps a fresh one; call it
   on show/expose/restore and at startup). On a resize event call
   orientation_transition_begin() BEFORE layout_clock(): the snapshot is then
   letterboxed at the old aspect and fades out over the new layout for ~300 ms.
   While orientation_transition_active() is true the main loop should use
   SDL_WaitEventTimeout so frames keep coming. orientation_transition_pause()
   stops capture while the window is hidden; _end() frees the snapshot. */
void orientation_transition_arm(void);
void orientation_transition_pause(void);
void orientation_transition_begin(void);
bool orientation_transition_active(void);
void orientation_transition_end(void);
/* Suspend the per-frame orientation snapshot (Android: one full-screen
   SDL_RenderReadPixels + texture upload per frame, a GPU pipeline stall).
   The menu calls this while it is open: it needs 60 fps for drags/flings and
   covers the screen, so the rotation snapshot is worthless there. Closing the
   menu re-arms capture. A rotation with the menu open switches instantly. */
void orientation_transition_suspend(void);
void orientation_transition_resume(void);

#endif
