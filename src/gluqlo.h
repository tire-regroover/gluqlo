#ifndef GLUQLO_H
#define GLUQLO_H

// The app version, shown by -version, at the top of -help, and in the menu
// header. The Makefile overrides this with `git describe` when building from a
// checkout, so between releases it reads e.g. "1.2.8-11-g609009b" (11 commits
// past v1.2.8, commit 609009b; "-dirty" with uncommitted edits). This fallback
// is what tarball/no-git builds show — bump it when a release ships.
#ifndef GLUQLO_VERSION
#define GLUQLO_VERSION "1.3.1"
#endif

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RARE_SKY_KINDS 326
#define RARE_SKY_CLASSIC_KINDS 23  // kinds below this use the four classic sky objects
#define HILL_EVENT_KINDS 321       // things that happen on the hills (see render_hill_event)
// Internal: first kind added since the last release, for the private -unreleased
// test flag. Move these up to the new counts when a release ships.
// v1.2.4 "Clockwork Jollo" shipped everything: sky 0-325, hill 0-320, fish 0-22, retro 0-8.
#define RARE_SKY_NEW_KINDS RARE_SKY_KINDS
#define HILL_EVENT_NEW_KINDS HILL_EVENT_KINDS
#define LIFE_NEW_KINDS 97  // kinds 97-126 (30 more Conway patterns) new since v1.2.9
#define FISH_NEW_KINDS FISH_GALLERY_KIND_COUNT  // v1.2.9: fish 23-25 (cucumbers, painted angler) shipped
#define RETRO_NEW_KINDS RETRO_GALLERY_KIND_COUNT  // v1.2.9 shipped retro 9-12 (Bozo x2, Pelham, Pipe Dream)
#define MOON_NEW_KINDS MOON_GALLERY_KIND_COUNT  // v1.2.9: the whole moon gallery shipped (v1.2.5+)
// Existing kinds CHANGED since the last release (not new additions). -new plays
// these plus the -unreleased ranges. Append "effect:kind" items as work lands;
// clear the string when a release ships. v1.2.9 shipped the fish:20,23 changes.
#define CHANGED_KINDS_SINCE_RELEASE ""
// What the LAST release shipped, i.e. the first kind added since the release
// BEFORE it. -new falls back to these right after a release, when nothing is
// new/changed yet, so it shows the previous release's novelties instead of
// erroring. Update these at release time: copy the *_NEW_KINDS values here
// before moving *_NEW_KINDS up to the new counts. v1.2.9 shipped retro 9-12
// (Bozo's Night Out + The Taxi Home, Pelham 1-2-3, Pipe Dream) and the fish
// 20/23 changes; sky/hill/fish/moon had no new kinds, so their prev markers
// equal their counts.
#define RARE_SKY_PREV_NEW_KINDS RARE_SKY_KINDS
#define HILL_EVENT_PREV_NEW_KINDS HILL_EVENT_KINDS
#define LIFE_PREV_NEW_KINDS LIFE_GALLERY_KIND_COUNT  // v1.2.9: no new life kinds then
#define FISH_PREV_NEW_KINDS FISH_GALLERY_KIND_COUNT
#define RETRO_PREV_NEW_KINDS 9
#define MOON_PREV_NEW_KINDS 0
// Changed kinds the last release shipped (same fallback). v1.2.9: fish 20, 23.
#define CHANGED_KINDS_PREV_RELEASE "fish:20,23"
/* Intruder-alert retro kinds. Signal-only: never picked by the normal
   schedule. SIGUSR1 fires the red alert (which steps down to orange after
   three minutes); SIGUSR2 fires the orange alert directly. */
enum {
  RETRO_INTRUDERS_ALERT_KIND = 5,     // red INTRUDERS DETECTED
  RETRO_INTRUDERS_ORANGE_KIND = 6,    // orange INTRUDER ALERT
  RETRO_INTRUDERS_CRITICAL_KIND = 8   // last of the alert family (5-8)
};
#define SCENE_PI 3.14159265359
#define SCENE_TAU 6.28318530718

static inline bool localtime_safe(const time_t *value, struct tm *result) {
#ifdef _WIN32
  return localtime_s(result, value) == 0;
#else
  return localtime_r(value, result) != NULL;
#endif
}

enum { RIDGE_FAR, RIDGE_MIDDLE, RIDGE_NEAR };

// SDL3 RenderTarget abstraction: keeps existing draw functions clean and lets
// both the main GPU renderer and offscreen software harnesses share one path.
typedef struct {
  SDL_Renderer *renderer;
  int w;
  int h;
} RenderTarget;

// Global renderer & clock state shared across modules
extern SDL_Renderer *renderer;
extern RenderTarget *screen;
extern TTF_Font *font_time;
extern TTF_Font *font_mode;
extern TTF_Font *font_date;
extern const SDL_Color FONT_COLOR;
extern const SDL_Color DATE_COLOR;
extern const SDL_Color BACKGROUND_COLOR;
extern const SDL_Color CARD_BORDER_COLOR;

// Noise / math / terrain helpers (defined in src/scene_core.c)
double hash_noise(int x, int y, Uint32 seed);
double smooth_noise(double x, double y, Uint32 seed);
Uint8 blend_channel(Uint8 from, Uint8 to, double amount);
double smooth_step(double edge0, double edge1, double value);
double ridge_height(int layer, double nx);

// Shared utility helpers
unsigned int fx_hash(unsigned int a, unsigned int b);
Uint8 weapon_alpha(double alpha);
void weapon_glow(RenderTarget *surface, double x, double y, double radius, const Uint8 color[3],
                 double alpha);
double ground_y(RenderTarget *surface, int layer, double x);

#endif
