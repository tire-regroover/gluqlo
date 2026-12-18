#include "trees_internal.h"

void trees_3d_scene(RenderTarget *surface, int index, Uint32 phase, int scale, double fade,
                    Uint32 seed) {
  (void)index;
  (void)phase;
  (void)scale;
  (void)seed;
  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 20, 30, 50, (Uint8)(255.0 * fade));
}
