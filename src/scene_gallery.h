#ifndef GLUQLO_SCENE_GALLERY_H
#define GLUQLO_SCENE_GALLERY_H

#include "gluqlo.h"

enum {
  LIFE_RULE_KIND_COUNT = 20,  /* kinds 0-19: rule variations */
  LIFE_SEED_KIND_COUNT = 7,   /* kinds 20-26: seed patterns */
  LIFE_EXTRA_FIRST = LIFE_RULE_KIND_COUNT + LIFE_SEED_KIND_COUNT,  /* 27 */
  LIFE_EXTRA_RULE_KIND_COUNT = 10,  /* kinds 27-36: more rule variations, appended */
  LIFE_LATE_SEED_FIRST = LIFE_EXTRA_FIRST + LIFE_EXTRA_RULE_KIND_COUNT, /* 37 */
  LIFE_LATE_SEED_KIND_COUNT = 2,  /* kinds 37-38: famous seeds, appended */
  LIFE_B2S_FIRST = LIFE_LATE_SEED_FIRST + LIFE_LATE_SEED_KIND_COUNT, /* 39 */
  LIFE_B2S_SEED_KIND_COUNT = 6,  /* kinds 39-44: seeds of the B2/S (Seeds) rule */
  LIFE_MIRROR_FIRST = LIFE_B2S_FIRST + LIFE_B2S_SEED_KIND_COUNT, /* 45 */
  LIFE_MIRROR_SEED_KIND_COUNT = 16, /* kinds 45-60: famous patterns in other two-state rules */
  LIFE_LIB_FIRST = LIFE_MIRROR_FIRST + LIFE_MIRROR_SEED_KIND_COUNT, /* 61 */
  LIFE_LIB_SEED_KIND_COUNT = 25, /* kinds 61-85: famous Conway-rule patterns from all.zip */
  LIFE_TILED_FIRST = LIFE_LIB_FIRST + LIFE_LIB_SEED_KIND_COUNT, /* 86 */
  LIFE_TILED_KIND_COUNT = 11, /* kinds 86-96: tiled copies of the curated rule kinds, appended */
  LIFE_LIB2_FIRST = LIFE_TILED_FIRST + LIFE_TILED_KIND_COUNT, /* 97 */
  LIFE_LIB2_SEED_KIND_COUNT = 30, /* kinds 97-126: 30 more Conway patterns from all.zip, appended */
  LIFE_TILED2_FIRST = LIFE_LIB2_FIRST + LIFE_LIB2_SEED_KIND_COUNT, /* 127 */
  LIFE_TILED2_KIND_COUNT = 14, /* kinds 127-140: tiled copies of the tile-safe lib2 patterns */
  LIFE_LIB3_FIRST = LIFE_TILED2_FIRST + LIFE_TILED2_KIND_COUNT, /* 141 */
  LIFE_LIB3_SEED_KIND_COUNT = 300, /* kinds 141-440: 300 more verified Conway patterns from all.zip */
  LIFE_TILED3_FIRST = LIFE_LIB3_FIRST + LIFE_LIB3_SEED_KIND_COUNT, /* 441 */
  LIFE_TILED3_KIND_COUNT = 138, /* kinds 441-578: tiled copies of the tile-safe lib3 patterns */
  LIFE_GALLERY_KIND_COUNT = LIFE_TILED3_FIRST + LIFE_TILED3_KIND_COUNT,
  DEMOSCENE_GALLERY_KIND_COUNT = 26, /* line-art gallery, shown as demoscene kinds 32-57 */
  FRACTAL_KIND_COUNT = 56, /* fractal effect kinds 0-55 */
  RETRO_GALLERY_KIND_COUNT = 13, /* retro effect kinds: classic game scenes, appended */
  TREES_2D_KIND_COUNT = 5,      /* trees kinds 0-4: 2D scenes */
  TREES_3D_KIND_COUNT = 5,      /* trees kinds 5-9: 3D scenes */
  TREES_GALLERY_KIND_COUNT = TREES_2D_KIND_COUNT + TREES_3D_KIND_COUNT,
  FISH_GALLERY_KIND_COUNT = 26, /* fish kinds 0-25: whole-screen underwater scenes */
  MOON_GALLERY_KIND_COUNT = 12  /* moon kinds 0-11: whole-screen night scenes */
};

void render_fractal_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                            Uint32 seed);
void render_demoscene_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale,
                              double fade, Uint32 seed);
void render_life_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed);
void render_retro_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed);
void render_trees_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed);
void render_fish_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed);
/* Procedural per-pixel materials for the fish scenes: kinds 0-2, 5, 6, 8, 9,
   11, 13-15, 19, 20, 23/24. The painted kinds (3, 4, 7, 10, 12, 16-18, 21)
   and the whimsical 22 stay vector by request. Returns false to fall back to
   the vector renderer on unsupported kinds or texture-allocation failure. */
bool render_fish_photo_scene(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                             Uint32 seed);
void render_moon_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed);
/* Length of one trees kind in milliseconds. */
Uint32 life_kind_duration_ms(int kind);
Uint32 trees_kind_duration_ms(int kind);
/* Length of one fish kind in milliseconds; kinds without an entry get the fish type length. */
Uint32 fish_kind_duration_ms(int kind);
/* Length of one moon kind in milliseconds; kinds without an entry get the moon type length. */
Uint32 moon_kind_duration_ms(int kind);
/* Length of one retro kind in milliseconds; kinds without an entry get the retro type length. */
Uint32 retro_kind_duration_ms(int kind);

#endif
