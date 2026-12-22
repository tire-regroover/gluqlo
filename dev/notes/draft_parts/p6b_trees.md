## 6b. Tree scenes

_Trees: 10 kinds (0–9)._

Whole-screen tree scenes on a 300 s cycle, 60 s each (`trees_kind_duration_ms()`), behind the flip
cards with the date line kept; bird flocks hide while one shows. Each scene is a pure function of
(kind, phase, scale, fade, seed), so the offscreen harness and `-effect trees:N` work unchanged.
Kinds 0–4 are 2D (`src/trees_2d.c`); kinds 5–9 are 3D (`src/trees_3d.c`), drawn by a small software
3D pipeline in that file — perspective camera, z-buffered shaded cylinders and triangles,
depth-sorted foliage sprites, ray-cast ground, fog — into a buffer of at most 720 px on the long
side, uploaded as one texture. `src/trees_gallery.c` dispatches.