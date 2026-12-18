#include "trees_internal.h"

/*
 * Trees gallery: whole-screen tree scenes. Kinds 0-4 are 2D scenes (trees_2d.c) and
 * kinds 5-9 are 3D scenes (trees_3d.c). New kinds are appended so existing kind
 * numbers never move.
 */

Uint32 trees_kind_duration_ms(int kind) {
  (void)kind;
  return 60000;
}

void render_trees_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed) {
  if (kind < 0 || kind >= TREES_GALLERY_KIND_COUNT) return;
  if (kind < TREES_2D_KIND_COUNT) {
    trees_2d_scene(surface, kind, phase, scale, fade, seed);
  } else {
    trees_3d_scene(surface, kind - TREES_2D_KIND_COUNT, phase, scale, fade, seed);
  }
}
