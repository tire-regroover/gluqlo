#ifndef GLUQLO_TREES_INTERNAL_H
#define GLUQLO_TREES_INTERNAL_H

#include "scene_gallery.h"
#include "gfx_primitives.h"

/* One tree scene per call, a pure function of (index, phase, scale, fade, seed).
   index counts from 0 within its own file: trees kind N is 2D index N for N 0-4 and
   3D index N-5 for N 5-9. The scene paints the whole surface (sky included), fading
   in and out with `fade` (0..1) as an alpha over whatever is already drawn. */
void trees_2d_scene(RenderTarget *surface, int index, Uint32 phase, int scale, double fade,
                    Uint32 seed);
void trees_3d_scene(RenderTarget *surface, int index, Uint32 phase, int scale, double fade,
                    Uint32 seed);

#endif
