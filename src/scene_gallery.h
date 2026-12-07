#ifndef GLUQLO_SCENE_GALLERY_H
#define GLUQLO_SCENE_GALLERY_H

#include "gluqlo.h"

void render_fractal_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                            Uint32 seed);
void render_demoscene_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale,
                              double fade, Uint32 seed);
void render_life_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed);

#endif
