#ifndef GLUQLO_H
#define GLUQLO_H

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
#define FISH_NEW_KINDS 23  // restored at the v1.2.4 release; the glide rework shipped
#define RETRO_NEW_KINDS 9  // kinds 9-10 (Bozo's Night Out + The Taxi Home) new since v1.2.6
#define MOON_NEW_KINDS 0   // the whole moon gallery is new since v1.2.5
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
