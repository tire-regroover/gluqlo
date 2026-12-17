#include "scene_gallery.h"
#include "gfx_primitives.h"

/*
 * Retro gallery: whole-screen homages to classic games, drawn as one scene per
 * kind. The first kind is The Faery Tale Adventure (MicroIllusions, 1987): a
 * top-down island of grass, forest, water and mountains with the hero walking
 * between locations, a day/night cycle, drifting clouds and a compass rose.
 * Later kinds are appended at the end so existing kind numbers never move.
 *
 * Scenes are pure functions of (kind, phase, scale, fade, seed) like the other
 * galleries, so the offscreen harnesses and -sweep work unchanged.
 */

enum { RETRO_FAERY_TALE = 0, RETRO_TAMBRY = 1 };
#define RETRO_KIND_COUNT 2

// The Amiga's 32-colour palette with extra-half-brite (EHB) shading: the game's
// world was built from these hues, so the scene keeps them.
static void retro_ehb(int index, double shade, Uint8 *r, Uint8 *g, Uint8 *b) {
  static const Uint8 base[32][3] = {
      {0, 0, 0},       {255, 255, 255}, {104, 225, 99},  {112, 246, 255},
      {136, 57, 255},  {255, 129, 137}, {255, 214, 99},  {255, 255, 178},
      {255, 66, 63},   {65, 65, 65},    {131, 131, 131}, {155, 254, 168},
      {56, 198, 172},  {252, 252, 252}, {160, 254, 254}, {214, 254, 254},
      {252, 252, 172}, {236, 0, 140},   {144, 80, 255},  {255, 0, 72},
      {0, 145, 145},   {0, 0, 255},     {0, 145, 0},     {145, 95, 0},
      {145, 0, 0},     {145, 145, 0},   {50, 128, 128},  {0, 80, 145},
      {0, 145, 145},   {145, 0, 145},   {145, 145, 145}, {0, 0, 145},
  };
  if (index < 0 || index > 31) index = 0;
  if (shade < 0.0) shade = 0.0;
  if (shade > 1.0) shade = 1.0;
  *r = (Uint8)(base[index][0] * shade);
  *g = (Uint8)(base[index][1] * shade);
  *b = (Uint8)(base[index][2] * shade);
}

// A block of the world grid, drawn as a solid tile with a one-pixel darker
// bottom-right edge, the way the game's chunky tiles read on a 320x200 screen.
static void retro_tile(RenderTarget *surface, int x, int y, int size, int colour, double shade,
                       double fade) {
  Uint8 r, g, b;
  retro_ehb(colour, shade, &r, &g, &b);
  int x2 = x + size - 1, y2 = y + size - 1;
  if (x2 >= surface->w) x2 = surface->w - 1;
  if (y2 >= surface->h) y2 = surface->h - 1;
  if (x > surface->w - 1 || y > surface->h - 1) return;
  boxRGBA(surface, x, y, x2, y2, r, g, b, (Uint8)(255.0 * fade));
  if (size >= 4) {
    retro_ehb(colour, shade * 0.72, &r, &g, &b);
    vlineRGBA(surface, x2, y, y2, r, g, b, (Uint8)(255.0 * fade));
    lineRGBA(surface, x, y2, x2, y2, r, g, b, (Uint8)(255.0 * fade));
  }
}

// The hero: a small figure with a white tunic, a sword at his side and a
// walking bob, drawn at tile scale like the game's sprite.
static void retro_hero(RenderTarget *surface, double cx, double cy, double size, int dir,
                       double step, double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  double bob = fabs(sin(step)) * size * 0.12;
  double leg = sin(step) * size * 0.22;
  // Legs
  thickLineRGBA(surface, (int)(cx - size * 0.14), (int)(cy - size * 0.3 - bob),
                (int)(cx - size * 0.14 + leg), (int)cy, 2, 40, 40, 90, a);
  thickLineRGBA(surface, (int)(cx + size * 0.14), (int)(cy - size * 0.3 - bob),
                (int)(cx + size * 0.14 - leg), (int)cy, 2, 40, 40, 90, a);
  // Tunic
  boxRGBA(surface, (int)(cx - size * 0.26), (int)(cy - size * 0.75 - bob),
          (int)(cx + size * 0.26), (int)(cy - size * 0.28 - bob), 236, 236, 172, a);
  // Belt
  boxRGBA(surface, (int)(cx - size * 0.26), (int)(cy - size * 0.5 - bob),
          (int)(cx + size * 0.26), (int)(cy - size * 0.42 - bob), 145, 95, 0, a);
  // Head
  filledCircleRGBA(surface, (int)cx, (int)(cy - size * 0.92 - bob), (int)(size * 0.2) + 1, 255,
                   214, 178, a);
  // Sword, on the leading side
  double sx = cx + dir * size * 0.34;
  thickLineRGBA(surface, (int)sx, (int)(cy - size * 0.62 - bob), (int)sx, (int)(cy - size * 0.1 - bob),
                2, 200, 200, 210, a);
  thickLineRGBA(surface, (int)(sx - dir * size * 0.1), (int)(cy - size * 0.5 - bob), (int)sx,
                (int)(cy - size * 0.5 - bob), 2, 145, 95, 0, a);
}

// A tree drawn as the game's two-tone sprite: a dark trunk and a blobby canopy
// with a lighter top-left highlight.
static void retro_tree(RenderTarget *surface, double cx, double base_y, double size, double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  thickLineRGBA(surface, (int)cx, (int)base_y, (int)cx, (int)(base_y - size * 0.55), 3, 90, 58, 30,
                a);
  filledCircleRGBA(surface, (int)cx, (int)(base_y - size * 0.85), (int)(size * 0.42) + 1, 0, 145, 0,
                   a);
  filledCircleRGBA(surface, (int)(cx - size * 0.18), (int)(base_y - size * 0.95),
                   (int)(size * 0.26) + 1, 0, 208, 0, a);
}

// A mountain drawn as a grey triangle with a white snow cap.
static void retro_mountain(RenderTarget *surface, double cx, double base_y, double size,
                           double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  filledTrigonRGBA(surface, (int)(cx - size * 0.8), (int)base_y, (int)(cx + size * 0.8), (int)base_y,
                   (int)cx, (int)(base_y - size * 1.3), 131, 131, 131, a);
  filledTrigonRGBA(surface, (int)(cx - size * 0.24), (int)(base_y - size * 0.95),
                   (int)(cx + size * 0.24), (int)(base_y - size * 0.95), (int)cx,
                   (int)(base_y - size * 1.3), 252, 252, 252, a);
}

// A house drawn as the game's little dwelling: walls, a red roof and a lit door.
static void retro_house(RenderTarget *surface, double cx, double base_y, double size, double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  boxRGBA(surface, (int)(cx - size * 0.5), (int)(base_y - size * 0.7), (int)(cx + size * 0.5),
          (int)base_y, 145, 145, 0, a);
  filledTrigonRGBA(surface, (int)(cx - size * 0.62), (int)(base_y - size * 0.7),
                   (int)(cx + size * 0.62), (int)(base_y - size * 0.7), (int)cx,
                   (int)(base_y - size * 1.15), 145, 0, 0, a);
  boxRGBA(surface, (int)(cx - size * 0.12), (int)(base_y - size * 0.4), (int)(cx + size * 0.12),
          (int)base_y, 90, 58, 30, a);
}

// The Faery Tale Adventure: a top-down island world. The hero walks a route
// between a village, a forest and the mountains while the day/night cycle
// shifts the palette and clouds drift over the world.
static void draw_retro_faery_tale(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                  Uint32 seed) {
  int w = surface->w, h = surface->h;
  double time = phase / 1000.0;

  // World grid: chunky tiles, about 48 across, like the game's 320x200 view.
  int tile = scale / 16;
  if (tile < 6) tile = 6;
  int cols = (w + tile - 1) / tile;
  int rows = (h + tile - 1) / tile;

  // Day/night cycle: one full cycle over the scene, with dawn and dusk tints.
  double day = fmod(time / 60.0, 1.0);
  double light = 0.62 + 0.38 * sin(day * SCENE_TAU - SCENE_PI / 2.0);
  double dusk = 0.0;
  if (day < 0.08) dusk = 1.0 - day / 0.08;
  if (day > 0.92) dusk = (day - 0.92) / 0.08;

  // Terrain: value noise over the grid decides water, grass, forest, sand and
  // mountains, seeded per run so each showing is a different island.
  for (int row = 0; row < rows; row++) {
    for (int col = 0; col < cols; col++) {
      double nx = col / (double)cols, ny = row / (double)rows;
      // Island mask: land fills most of the view, with water at the edges.
      double edge = fmin(fmin(nx, 1.0 - nx), fmin(ny, 1.0 - ny)) * 5.0;
      if (edge > 1.0) edge = 1.0;
      double e = smooth_noise(nx * 5.0 + (seed % 97) * 0.37, ny * 5.0 + (seed % 89) * 0.41,
                              4242 + seed % 1000) *
                 edge;
      double m = smooth_noise(nx * 3.1 + 11.0, ny * 3.1 + 7.0, 991 + seed % 500) * edge;
      int colour;
      double shade = light;
      if (e < 0.34) {
        colour = 21;  // deep water
        shade = light * (0.75 + 0.25 * e / 0.34);
      } else if (e < 0.40) {
        colour = 20;  // shallows
      } else if (e < 0.46) {
        colour = 25;  // sand
      } else if (m > 0.70) {
        colour = 10;  // mountain rock
      } else if (m > 0.62) {
        colour = 22;  // highland grass
        shade = light * 0.85;
      } else {
        colour = 22;  // grass
        shade = light * (0.9 + 0.2 * smooth_noise(nx * 9.0, ny * 9.0, 77 + seed % 300));
      }
      retro_tile(surface, col * tile, row * tile, tile, colour, shade, fade);
    }
  }

  // Forests and mountains as sprites on the grass, from the same noise fields.
  for (int i = 0; i < 46; i++) {
    unsigned int hash = fx_hash(seed, 3000 + i);
    double nx = (hash % 1000) / 1000.0;
    double ny = ((hash >> 10) % 1000) / 1000.0;
    double edge = fmin(fmin(nx, 1.0 - nx), fmin(ny, 1.0 - ny)) * 5.0;
    if (edge > 1.0) edge = 1.0;
    double e = smooth_noise(nx * 5.0 + (seed % 97) * 0.37, ny * 5.0 + (seed % 89) * 0.41,
                            4242 + seed % 1000) *
               edge;
    double m = smooth_noise(nx * 3.1 + 11.0, ny * 3.1 + 7.0, 991 + seed % 500) * edge;
    double x = nx * w, y = ny * h;
    if (e < 0.46) continue;  // only on land
    if (m > 0.70) {
      retro_mountain(surface, x, y, scale * 0.05, fade);
    } else if (m > 0.60) {
      retro_tree(surface, x, y, scale * 0.045, fade);
    }
  }

  // The village: a row of houses on a grassy patch, with a well.
  double village_nx = 0.22 + 0.1 * ((seed >> 4) % 3) / 2.0;
  double village_ny = 0.62;
  for (int house = 0; house < 4; house++) {
    double hx = (village_nx + house * 0.045) * w;
    double hy = (village_ny + (house % 2) * 0.05) * h;
    retro_house(surface, hx, hy, scale * 0.05, fade);
  }

  // The hero walks a loop between the village, the forest and the mountains.
  double route_t = fmod(time / 45.0, 1.0);
  // Waypoints in normalised world space: village -> forest -> mountains -> back.
  static const double wx[4] = {0.30, 0.55, 0.72, 0.45};
  static const double wy[4] = {0.64, 0.45, 0.30, 0.72};
  int seg = (int)(route_t * 4.0) % 4;
  double seg_t = route_t * 4.0 - (int)(route_t * 4.0);
  int next = (seg + 1) % 4;
  double hx = (wx[seg] + (wx[next] - wx[seg]) * seg_t) * w;
  double hy = (wy[seg] + (wy[next] - wy[seg]) * seg_t) * h;
  int dir = wx[next] > wx[seg] ? 1 : -1;
  retro_hero(surface, hx, hy, scale * 0.055, dir, time * 6.0, fade);

  // Clouds: a few soft white blobs drifting across the world, casting the
  // game's slow-moving weather.
  for (int cloud = 0; cloud < 3; cloud++) {
    unsigned int hash = fx_hash(seed, 7000 + cloud);
    double speed = 0.010 + (hash % 40) / 4000.0;
    double cx = fmod((hash % 1000) / 1000.0 + time * speed, 1.3) * w - w * 0.15;
    double cy = ((hash >> 10) % 1000) / 1000.0 * h * 0.7;
    double size = scale * (0.025 + (hash >> 20) % 30 / 1000.0);
    Uint8 a = (Uint8)(95.0 * fade);
    for (int blob = 0; blob < 3; blob++) {
      double bx = cx + blob * size * 0.7 - size * 0.5;
      double by = cy + ((blob * 37) % 11 - 5) * size * 0.08;
      filledCircleRGBA(surface, (int)bx, (int)by, (int)(size * (blob == 1 ? 0.55 : 0.4)) + 1, 252,
                       252, 252, a);
    }
  }

  // Night: a dark blue wash and a moon, with the village windows glowing.
  if (light < 0.75) {
    double night = (0.75 - light) / 0.75;
    boxRGBA(surface, 0, 0, w - 1, h - 1, 10, 10, 60, (Uint8)(95.0 * night * fade));
    double moon_x = w * 0.82, moon_y = h * 0.14;
    filledCircleRGBA(surface, (int)moon_x, (int)moon_y, scale / 22, 252, 252, 172,
                     (Uint8)(230.0 * night * fade));
    filledCircleRGBA(surface, (int)(moon_x - scale / 90.0), (int)(moon_y - scale / 90.0),
                     scale / 90 + 1, 214, 254, 254, (Uint8)(200.0 * night * fade));
    for (int house = 0; house < 4; house++) {
      double hx = (village_nx + house * 0.045) * w;
      double hy = (village_ny + (house % 2) * 0.05) * h;
      filledCircleRGBA(surface, (int)hx, (int)(hy - scale * 0.02), 2, 255, 214, 99,
                       (Uint8)(220.0 * night * fade));
    }
  }

  // Dusk/dawn tint over everything.
  if (dusk > 0.0) {
    boxRGBA(surface, 0, 0, w - 1, h - 1, 145, 60, 20, (Uint8)(70.0 * dusk * fade));
  }

  // Compass rose, top-left, like the game's corner compass.
  double rose_x = w * 0.06, rose_y = h * 0.08, rose_r = scale * 0.035;
  Uint8 a = (Uint8)(200.0 * fade);
  circleRGBA(surface, (int)rose_x, (int)rose_y, (int)rose_r, 252, 252, 252, a);
  filledTrigonRGBA(surface, (int)rose_x, (int)(rose_y - rose_r), (int)(rose_x - rose_r * 0.22),
                   (int)rose_y, (int)(rose_x + rose_r * 0.22), (int)rose_y, 255, 66, 63, a);
  filledTrigonRGBA(surface, (int)rose_x, (int)(rose_y + rose_r), (int)(rose_x - rose_r * 0.22),
                   (int)rose_y, (int)(rose_x + rose_r * 0.22), (int)rose_y, 252, 252, 252, a);
}

/*
 * Kind 1: The Twilight Approach to Tambry — the game's actual presentation.
 *
 * The screen is split into two horizontal bands, the hallmark of the Amiga
 * copper-list architecture: the top two thirds show the live gameplay area at
 * 320x200 low-res (64 colours), the bottom third is a static interface bar at
 * 640x200 high-res (16 more colours), 80 on screen at once.
 *
 * The world is a pseudo-isometric oblique view: the ground is a diamond grid
 * of 16x32 tiles, cottage roofs read top-down while their walls and the hero
 * are angled to the side. The hero walks toward the coastal town of Tambry as
 * the sun sets: the greens shift to darker murky hues, shadows are a
 * semi-transparent tint of the surface colour, and the coast shows animated
 * ripples. The interface bar carries a scrolling status line, the inventory,
 * a compass rose, Talk/Look/Magic buttons and a cursor hovering over Talk.
 */

// A thick black "toon" outline around a filled ellipse, the way the game's
// hand-drawn sprites read.
static void tambry_outlined_ellipse(RenderTarget *surface, int cx, int cy, int rx, int ry,
                                    Uint8 r, Uint8 g, Uint8 b, double fade) {
  filledEllipseRGBA(surface, cx, cy, rx, ry, r, g, b, (Uint8)(255.0 * fade));
  if (rx > 3 && ry > 3) {
    ellipseRGBA(surface, cx, cy, rx, ry, 20, 16, 12, (Uint8)(255.0 * fade));
  }
}

// A diamond ground tile in the oblique grid: a rhombus twice as wide as tall,
// with a darker south-east edge for depth.
static void tambry_diamond(RenderTarget *surface, double cx, double cy, double half_w,
                           double half_h, int colour, double shade, double fade) {
  Uint8 r, g, b;
  retro_ehb(colour, shade, &r, &g, &b);
  int left = (int)(cx - half_w), right = (int)(cx + half_w);
  int top = (int)(cy - half_h), bottom = (int)(cy + half_h);
  filledTrigonRGBA(surface, left, (int)cy, (int)cx, top, (int)cx, (int)cy, r, g, b,
                   (Uint8)(255.0 * fade));
  filledTrigonRGBA(surface, left, (int)cy, (int)cx, bottom, (int)cx, (int)cy, r, g, b,
                   (Uint8)(255.0 * fade));
  filledTrigonRGBA(surface, right, (int)cy, (int)cx, top, (int)cx, (int)cy, r, g, b,
                   (Uint8)(255.0 * fade));
  filledTrigonRGBA(surface, right, (int)cy, (int)cx, bottom, (int)cx, (int)cy, r, g, b,
                   (Uint8)(255.0 * fade));
  if (half_w > 5) {
    retro_ehb(colour, shade * 0.92, &r, &g, &b);
    lineRGBA(surface, (int)cx, bottom, right, (int)cy, r, g, b, (Uint8)(255.0 * fade));
  }
}

// A thatched cottage in the oblique view: the roof is a top-down rhombus with
// straw texture strokes, the walls are angled to the side with a dark doorway.
static void tambry_cottage(RenderTarget *surface, double cx, double ground_y, double size,
                           double shade, double fade, Uint32 hash) {
  Uint8 a = (Uint8)(255.0 * fade);
  double wall_h = size * 0.55;
  double roof_h = size * 0.42;
  double half_w = size * 0.62;

  // Walls, angled to the side: a front face and a shaded side face.
  int wl = (int)(cx - half_w), wr = (int)(cx + half_w * 0.35);
  int wt = (int)(ground_y - wall_h), wb = (int)ground_y;
  boxRGBA(surface, wl, wt, wr, wb, (Uint8)(210 * shade), (Uint8)(178 * shade),
          (Uint8)(128 * shade), a);
  // Side face, darker.
  filledTrigonRGBA(surface, wr, wt, (int)(cx + half_w), (int)(ground_y - wall_h * 0.72), wr, wb,
                   (Uint8)(150 * shade), (Uint8)(120 * shade), (Uint8)(84 * shade), a);
  filledTrigonRGBA(surface, wr, wt, (int)(cx + half_w), (int)(ground_y - wall_h * 0.72),
                   (int)(cx + half_w), (int)(ground_y - wall_h * 0.72 + wall_h * 0.28),
                   (Uint8)(150 * shade), (Uint8)(120 * shade), (Uint8)(84 * shade), a);
  // Wooden plank lines on the front wall.
  for (int plank = 1; plank < 4; plank++) {
    int py = wt + plank * (wb - wt) / 4;
    lineRGBA(surface, wl, py, wr, py, (Uint8)(168 * shade), (Uint8)(136 * shade),
             (Uint8)(96 * shade), a);
  }
  // Doorway.
  boxRGBA(surface, (int)(cx - size * 0.1), (int)(ground_y - wall_h * 0.55),
          (int)(cx + size * 0.1), wb, (Uint8)(74 * shade), (Uint8)(52 * shade),
          (Uint8)(34 * shade), a);

  // Roof, read top-down: a straw rhombus overhanging the walls, with texture
  // strokes running along the thatch.
  double roof_cy = wt - roof_h * 0.35;
  Uint8 rr, rg, rb;
  retro_ehb(23, shade * 0.95, &rr, &rg, &rb);  // straw brown
  filledTrigonRGBA(surface, (int)(cx - half_w * 1.25), (int)roof_cy, (int)cx,
                   (int)(roof_cy - roof_h), (int)cx, (int)roof_cy, rr, rg, rb, a);
  filledTrigonRGBA(surface, (int)(cx - half_w * 1.25), (int)roof_cy, (int)cx,
                   (int)(roof_cy + roof_h), (int)cx, (int)roof_cy, rr, rg, rb, a);
  filledTrigonRGBA(surface, (int)(cx + half_w * 1.25), (int)roof_cy, (int)cx,
                   (int)(roof_cy - roof_h), (int)cx, (int)roof_cy, (Uint8)(rr * 0.8),
                   (Uint8)(rg * 0.8), (Uint8)(rb * 0.8), a);
  filledTrigonRGBA(surface, (int)(cx + half_w * 1.25), (int)roof_cy, (int)cx,
                   (int)(roof_cy + roof_h), (int)cx, (int)roof_cy, (Uint8)(rr * 0.8),
                   (Uint8)(rg * 0.8), (Uint8)(rb * 0.8), a);
  // Thatch texture: short strokes along the roof slope.
  for (int stroke = 0; stroke < 7; stroke++) {
    double f = (stroke + 0.5) / 7.0;
    double sx = cx - half_w * 1.1 + f * half_w * 2.2;
    double sy = roof_cy + (hash >> (stroke % 8) & 3) - 1;
    lineRGBA(surface, (int)sx, (int)(sy - roof_h * 0.5), (int)sx, (int)(sy + roof_h * 0.5),
             (Uint8)(rr * 0.72), (Uint8)(rg * 0.72), (Uint8)(rb * 0.72), a);
  }
  // Ridge line.
  thickLineRGBA(surface, (int)(cx - half_w * 1.25), (int)roof_cy, (int)(cx + half_w * 1.25),
                (int)roof_cy, 2, (Uint8)(120 * shade), (Uint8)(92 * shade),
                (Uint8)(56 * shade), a);
}

// A tree in the oblique view: a side-on trunk with a blobby canopy and a
// semi-transparent shadow cast to the south-east.
static void tambry_tree(RenderTarget *surface, double cx, double ground_y, double size,
                        double shade, double fade, Uint32 hash) {
  Uint8 a = (Uint8)(255.0 * fade);
  // Shadow: a darker, semi-transparent tint of the grass, not solid black.
  filledEllipseRGBA(surface, (int)(cx + size * 0.3), (int)(ground_y + size * 0.06),
                    (int)(size * 0.55), (int)(size * 0.16), (Uint8)(30 * shade),
                    (Uint8)(72 * shade), (Uint8)(30 * shade), (Uint8)(110.0 * fade));
  thickLineRGBA(surface, (int)cx, (int)ground_y, (int)(cx - size * 0.05),
                (int)(ground_y - size * 0.7), (int)(size * 0.14) + 2, (Uint8)(96 * shade),
                (Uint8)(64 * shade), (Uint8)(38 * shade), a);
  // Canopy: three overlapping blobs, lighter on the sun side.
  Uint8 cr, cg, cb;
  retro_ehb(22, shade * 0.62, &cr, &cg, &cb);
  filledCircleRGBA(surface, (int)cx, (int)(ground_y - size * 0.95), (int)(size * 0.42) + 1, cr, cg,
                   cb, a);
  retro_ehb(22, shade * 0.85, &cr, &cg, &cb);
  filledCircleRGBA(surface, (int)(cx - size * 0.22), (int)(ground_y - size * 1.05),
                   (int)(size * 0.3) + 1, cr, cg, cb, a);
  filledCircleRGBA(surface, (int)(cx + size * 0.18), (int)(ground_y - size * 1.0),
                   (int)(size * 0.26) + 1, (Uint8)(cr * 0.85), (Uint8)(cg * 0.85),
                   (Uint8)(cb * 0.85), a);
  // Toon outline on the canopy silhouette.
  if (size > 8) {
    circleRGBA(surface, (int)cx, (int)(ground_y - size * 0.95), (int)(size * 0.42) + 1, 20, 16, 12,
               a);
  }
  (void)hash;
}

// The hero sprite with a thick black toon outline, angled to the side, walking.
static void tambry_hero(RenderTarget *surface, double cx, double cy, double size, int dir,
                        double step, double shade, double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  double bob = fabs(sin(step)) * size * 0.1;
  double leg = sin(step) * size * 0.24;
  double arm = sin(step + SCENE_PI) * size * 0.18;
  // Shadow: a semi-transparent tint of the ground, not solid black.
  filledEllipseRGBA(surface, (int)(cx + size * 0.2), (int)(cy + size * 0.05), (int)(size * 0.4),
                    (int)(size * 0.11), (Uint8)(30 * shade), (Uint8)(72 * shade),
                    (Uint8)(30 * shade), (Uint8)(120.0 * fade));
  // Legs, outlined.
  thickLineRGBA(surface, (int)(cx - size * 0.12), (int)(cy - size * 0.32 - bob),
                (int)(cx - size * 0.12 + leg), (int)cy, 3, (Uint8)(70 * shade),
                (Uint8)(58 * shade), (Uint8)(96 * shade), a);
  thickLineRGBA(surface, (int)(cx + size * 0.12), (int)(cy - size * 0.32 - bob),
                (int)(cx + size * 0.12 - leg), (int)cy, 3, (Uint8)(70 * shade),
                (Uint8)(58 * shade), (Uint8)(96 * shade), a);
  // Tunic: pale blue-grey with a belt, thick outline.
  tambry_outlined_ellipse(surface, (int)cx, (int)(cy - size * 0.52 - bob), (int)(size * 0.26),
                          (int)(size * 0.3), (Uint8)(196 * shade), (Uint8)(204 * shade),
                          (Uint8)(224 * shade), fade);
  boxRGBA(surface, (int)(cx - size * 0.24), (int)(cy - size * 0.46 - bob),
          (int)(cx + size * 0.24), (int)(cy - size * 0.4 - bob), (Uint8)(120 * shade),
          (Uint8)(84 * shade), (Uint8)(40 * shade), a);
  // Arms.
  thickLineRGBA(surface, (int)(cx - size * 0.2), (int)(cy - size * 0.62 - bob),
                (int)(cx - size * 0.26 + arm * 0.4), (int)(cy - size * 0.34 - bob), 2,
                (Uint8)(196 * shade), (Uint8)(204 * shade), (Uint8)(224 * shade), a);
  thickLineRGBA(surface, (int)(cx + size * 0.2), (int)(cy - size * 0.62 - bob),
                (int)(cx + size * 0.26 - arm * 0.4), (int)(cy - size * 0.34 - bob), 2,
                (Uint8)(196 * shade), (Uint8)(204 * shade), (Uint8)(224 * shade), a);
  // Head with hair, outlined.
  tambry_outlined_ellipse(surface, (int)cx, (int)(cy - size * 0.92 - bob), (int)(size * 0.17),
                          (int)(size * 0.19), (Uint8)(255 * shade), (Uint8)(218 * shade),
                          (Uint8)(180 * shade), fade);
  filledEllipseRGBA(surface, (int)(cx - dir * size * 0.04), (int)(cy - size * 0.98 - bob),
                    (int)(size * 0.16), (int)(size * 0.1), (Uint8)(150 * shade),
                    (Uint8)(96 * shade), (Uint8)(40 * shade), a);
  // Sword on the leading side, with a hilt.
  double sx = cx + dir * size * 0.36;
  thickLineRGBA(surface, (int)sx, (int)(cy - size * 0.66 - bob), (int)sx,
                (int)(cy - size * 0.12 - bob), 2, (Uint8)(210 * shade), (Uint8)(214 * shade),
                (Uint8)(224 * shade), a);
  thickLineRGBA(surface, (int)(sx - dir * size * 0.09), (int)(cy - size * 0.52 - bob), (int)sx,
                (int)(cy - size * 0.52 - bob), 2, (Uint8)(120 * shade), (Uint8)(84 * shade),
                (Uint8)(40 * shade), a);
}

// The high-resolution interface bar: status window with scrolling text, the
// inventory, a compass rose, Talk/Look/Magic buttons and the cursor on Talk.
static void tambry_interface(RenderTarget *surface, int bar_y, int bar_h, double time,
                             double fade) {
  int w = surface->w;
  Uint8 a = (Uint8)(255.0 * fade);
  // Bar background: warm wood panelling, brighter than the low-res world (the
  // high-res half of the palette).
  boxRGBA(surface, 0, bar_y, w - 1, bar_y + bar_h - 1, 96, 72, 48, a);
  boxRGBA(surface, 0, bar_y, w - 1, bar_y + 2, 140, 108, 72, a);
  boxRGBA(surface, 0, bar_y + bar_h - 3, w - 1, bar_y + bar_h - 1, 52, 38, 26, a);
  for (int grain = 0; grain < 12; grain++) {
    unsigned int hash = fx_hash(77u, grain);
    int gy = bar_y + 4 + (int)(hash % (unsigned)(bar_h - 8 > 1 ? bar_h - 8 : 1));
    lineRGBA(surface, 0, gy, w - 1, gy, 108, 82, 56, (Uint8)(110.0 * fade));
  }

  int pad = bar_h / 10;
  if (pad < 3) pad = 3;
  int panel_top = bar_y + pad, panel_bottom = bar_y + bar_h - pad;
  int panel_h = panel_bottom - panel_top;

  // Status window: a sunken panel with the scrolling status line.
  int status_l = pad, status_r = (int)(w * 0.46);
  boxRGBA(surface, status_l, panel_top, status_r, panel_bottom, 34, 26, 20, a);
  rectangleRGBA(surface, status_l, panel_top, status_r, panel_bottom, 150, 118, 78, a);
  rectangleRGBA(surface, status_l + 1, panel_top + 1, status_r - 1, panel_bottom - 1, 60, 46, 32,
                a);
  // The status text scrolls right to left through the window, wrapping. Each
  // glyph is a 5x7 cell of pixels, the way a bitmap font reads at high-res.
  static const char *status_text = "THE HERO APPROACHES THE TOWN OF TAMBRY   ";
  static const char *glyphs[26] = {
      "01110100011000111111100011000110001",  // A
      "11110100011000111110100011000111110",  // B
      "01110100011000010000100001000101110",  // C
      "11110100011000110001100011000111110",  // D
      "11111100001111011100100001000011111",  // E
      "11111100001111011100100001000010000",  // F
      "01110100011000010111100011000101111",  // G
      "10001100011000111111100011000110001",  // H
      "00100001000010000100001000010000100",  // I
      "00111000100001000010000100100100110",  // J
      "10001100101010011000101001001010001",  // K
      "10000100001000010000100001000011111",  // L
      "10001110111010110101100011000110001",  // M
      "10001110011010110011100011000110001",  // N
      "01110100011000110001100011000101110",  // O
      "11110100011000111110100001000010000",  // P
      "01110100011000110001101011001001101",  // Q
      "11110100011000111110101001001010001",  // R
      "01111100001000001110000010000111110",  // S
      "11111001000010000100001000010000100",  // T
      "10001100011000110001100011000101110",  // U
      "10001100011000110001100010101000100",  // V
      "10001100011000110101101011010101010",  // W
      "1000110001010100010000101000110001",   // X
      "10001100010101000100001000010000100",  // Y
      "11111000010001000100010001000011111",  // Z
  };
  int cell = panel_h / 24;
  if (cell < 2) cell = 2;
  int glyph_w = cell * 6;
  int text_len = (int)strlen(status_text);
  int text_w = text_len * glyph_w;
  int offset = (int)fmod(time * 24.0, (double)text_w);
  for (int i = 0; i < text_len; i++) {
    char ch = status_text[i];
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch < 'A' || ch > 'Z') continue;
    int gx = status_l - offset + i * glyph_w;
    if (gx + glyph_w <= status_l + 1 || gx >= status_r - 1) continue;
    const char *bits = glyphs[ch - 'A'];
    for (int row = 0; row < 7; row++) {
      for (int col = 0; col < 5; col++) {
        if (bits[row * 5 + col] != '1') continue;
        int px = gx + col * cell, py = panel_top + 3 + row * cell;
        if (px < status_l + 2 || px + cell > status_r - 1) continue;
        if (py + cell > panel_bottom - 2) continue;
        boxRGBA(surface, px, py, px + cell - 1, py + cell - 1, 226, 208, 168, a);
      }
    }
  }

  // Inventory: a panel with three item slots.
  int inv_l = (int)(w * 0.48), inv_r = (int)(w * 0.62);
  boxRGBA(surface, inv_l, panel_top, inv_r, panel_bottom, 34, 26, 20, a);
  rectangleRGBA(surface, inv_l, panel_top, inv_r, panel_bottom, 150, 118, 78, a);
  int slot_gap = pad / 2;
  int slot_w = (inv_r - inv_l - 4 * slot_gap) / 3;
  for (int slot = 0; slot < 3; slot++) {
    int sx = inv_l + slot_gap + slot * (slot_w + slot_gap);
    int st = panel_top + slot_gap, sb = panel_bottom - slot_gap;
    boxRGBA(surface, sx, st, sx + slot_w, sb, 58, 44, 30, a);
    rectangleRGBA(surface, sx, st, sx + slot_w, sb, 110, 86, 58, a);
    int scx = sx + slot_w / 2, scy = (st + sb) / 2;
    if (slot == 0) {
      // A sword in the first slot.
      thickLineRGBA(surface, scx, st + 3, scx, sb - 3, 2, 210, 214, 224, a);
      thickLineRGBA(surface, scx - slot_w / 4, scy, scx + slot_w / 4, scy, 2, 120, 84, 40, a);
    } else if (slot == 1) {
      // A key in the second.
      circleRGBA(surface, scx - slot_w / 5, scy, slot_w / 5, 220, 190, 90, a);
      thickLineRGBA(surface, scx, scy, sx + slot_w - 3, scy, 2, 220, 190, 90, a);
      thickLineRGBA(surface, sx + slot_w - 4, scy, sx + slot_w - 4, scy + 3, 2, 220, 190, 90, a);
    } else {
      // A bread roll in the third.
      tambry_outlined_ellipse(surface, scx, scy, slot_w / 3, panel_h / 5, 196, 150, 90, fade);
    }
  }

  // Compass rose: a dial with a slowly swinging needle.
  int comp_cx = (int)(w * 0.675), comp_cy = (panel_top + panel_bottom) / 2;
  int comp_r = panel_h * 38 / 100;
  if (comp_r < 6) comp_r = 6;
  filledCircleRGBA(surface, comp_cx, comp_cy, comp_r, 34, 26, 20, a);
  circleRGBA(surface, comp_cx, comp_cy, comp_r, 150, 118, 78, a);
  circleRGBA(surface, comp_cx, comp_cy, comp_r - 2, 90, 70, 48, a);
  double needle = sin(time * 0.4) * 0.6;
  filledTrigonRGBA(surface, (int)(comp_cx - sin(needle) * comp_r * 0.8),
                   (int)(comp_cy - cos(needle) * comp_r * 0.8),
                   (int)(comp_cx - cos(needle) * comp_r * 0.18),
                   (int)(comp_cy + sin(needle) * comp_r * 0.18),
                   (int)(comp_cx + cos(needle) * comp_r * 0.18),
                   (int)(comp_cy - sin(needle) * comp_r * 0.18), 226, 60, 50, a);
  filledCircleRGBA(surface, comp_cx, comp_cy, 2, 226, 208, 168, a);
  boxRGBA(surface, comp_cx - cell, comp_cy - comp_r + 2, comp_cx + cell - 1,
          comp_cy - comp_r + 2 + cell, 226, 208, 168, a);

  // Talk / Look / Magic buttons on the right, each an icon panel.
  static const Uint8 btn_cols[3][3] = {{226, 190, 120}, {140, 200, 140}, {150, 160, 230}};
  int btn_l = (int)(w * 0.74), btn_r = w - pad;
  int btn_w = (btn_r - btn_l - 2 * slot_gap) / 3;
  for (int btn = 0; btn < 3; btn++) {
    int bx = btn_l + btn * (btn_w + slot_gap);
    boxRGBA(surface, bx, panel_top, bx + btn_w, panel_bottom, 58, 44, 30, a);
    rectangleRGBA(surface, bx, panel_top, bx + btn_w, panel_bottom, 150, 118, 78, a);
    int bcx = bx + btn_w / 2, bcy = (panel_top + panel_bottom) / 2;
    int br = panel_h / 5;
    const Uint8 *bc = btn_cols[btn];
    if (btn == 0) {
      // Talk: a speech bubble.
      filledEllipseRGBA(surface, bcx, bcy - br / 5, br, br * 2 / 3, bc[0], bc[1], bc[2], a);
      filledTrigonRGBA(surface, bcx - br / 3, bcy + br / 4, bcx + br / 6, bcy + br / 4,
                       bcx - br / 4, bcy + br / 2, bc[0], bc[1], bc[2], a);
      lineRGBA(surface, bcx - br / 2, bcy - br / 3, bcx + br / 2, bcy - br / 3, 58, 44, 30, a);
      lineRGBA(surface, bcx - br / 2, bcy, bcx + br / 2, bcy, 58, 44, 30, a);
    } else if (btn == 1) {
      // Look: an eye.
      filledEllipseRGBA(surface, bcx, bcy, br, br * 2 / 3, bc[0], bc[1], bc[2], a);
      filledCircleRGBA(surface, bcx, bcy, br / 3, 40, 34, 60, a);
      filledCircleRGBA(surface, bcx + br / 6, bcy - br / 6, br / 8, 240, 240, 240, a);
    } else {
      // Magic: a starburst.
      for (int ray = 0; ray < 8; ray++) {
        double ang = ray * SCENE_TAU / 8.0 + time * 0.5;
        thickLineRGBA(surface, bcx, bcy, (int)(bcx + cos(ang) * br), (int)(bcy + sin(ang) * br), 2,
                      bc[0], bc[1], bc[2], a);
      }
      filledCircleRGBA(surface, bcx, bcy, br / 3, 250, 240, 180, a);
    }
  }

  // The mouse cursor hovers over the Talk button: a classic pointer arrow.
  int cursor_x = btn_l + btn_w / 2 + btn_w / 6;
  int cursor_y = panel_bottom;
  int cursor_h = bar_h * 28 / 100;
  filledTrigonRGBA(surface, cursor_x, cursor_y, cursor_x, cursor_y - cursor_h,
                   cursor_x + cursor_h / 2, cursor_y - cursor_h / 2, 250, 250, 250, a);
  lineRGBA(surface, cursor_x, cursor_y, cursor_x, cursor_y - cursor_h, 20, 16, 12, a);
  lineRGBA(surface, cursor_x, cursor_y, cursor_x + cursor_h / 2, cursor_y - cursor_h / 2, 20, 16,
           12, a);
  lineRGBA(surface, cursor_x, cursor_y - cursor_h, cursor_x + cursor_h / 2, cursor_y - cursor_h / 2,
           20, 16, 12, a);
}

// The Twilight Approach to Tambry: the game's dual-resolution presentation.
static void draw_retro_tambry(RenderTarget *surface, Uint32 phase, int scale, double fade,
                              Uint32 seed) {
  int w = surface->w, h = surface->h;
  double time = phase / 1000.0;

  // Split: the top two thirds are the low-res world, the bottom third the
  // high-res interface bar.
  int bar_h = h / 3;
  int world_h = h - bar_h;

  // Sunset: the scene starts in daylight and settles into dusk over its run.
  // The greens shift to darker, murkier variations of the same hues.
  double day_t = fmod(time / 75.0, 1.0);
  double sunset = smooth_step(0.0, 0.75, day_t);
  double night = smooth_step(0.75, 1.0, day_t);
  double shade = 1.0 - 0.45 * sunset;

  // The world scrolls smoothly as the hero walks toward Tambry: the camera
  // drifts east and slightly south, in the game's eight-direction manner.
  double scroll_x = fmod(time * 9.0, 4096.0);
  double scroll_y = time * 2.2;

  // Horizon bands: a sunset sky strip, then the deep blue of the coastal
  // water, then a sand shore, then the grass the hero walks on.
  int sky_h = world_h * 10 / 100;
  int water_bottom = world_h * 24 / 100;
  int sand_bottom = water_bottom + world_h * 3 / 100;
  for (int y = 0; y < sky_h; y++) {
    double f = y / (double)sky_h;
    // Day: pale blue into haze. Dusk: dusky blue into sunset orange.
    int top_r = (int)(90 + 70 * sunset), top_g = (int)(120 - 45 * sunset),
        top_b = (int)(170 - 55 * sunset);
    int hor_r = (int)(170 + 70 * sunset), hor_g = (int)(150 - 55 * sunset),
        hor_b = (int)(185 - 125 * sunset);
    lineRGBA(surface, 0, y, w - 1, y, (Uint8)(top_r + (hor_r - top_r) * f),
             (Uint8)(top_g + (hor_g - top_g) * f), (Uint8)(top_b + (hor_b - top_b) * f),
             (Uint8)(255.0 * fade));
  }
  // The setting sun, half hidden by the water it sinks into.
  double sun_x = w * 0.82;
  int sun_r = scale / 16;
  filledCircleRGBA(surface, (int)sun_x, sky_h, sun_r, 255, 170, 70, (Uint8)(230.0 * fade));
  filledCircleRGBA(surface, (int)sun_x, sky_h, sun_r * 3 / 5, 255, 220, 140,
                   (Uint8)(245.0 * fade));
  for (int ray = 0; ray < 10; ray++) {
    double ang = SCENE_PI + ray * SCENE_PI / 9.0 + time * 0.05;  // upper half only
    lineRGBA(surface, (int)(sun_x + cos(ang) * sun_r * 1.2), (int)(sky_h + sin(ang) * sun_r * 1.2),
             (int)(sun_x + cos(ang) * sun_r * 1.7), (int)(sky_h + sin(ang) * sun_r * 1.7), 255,
             190, 100, (Uint8)(110.0 * fade));
  }
  // The coast: deep blue water with animated ripples and rising bubbles.
  boxRGBA(surface, 0, sky_h, w - 1, water_bottom - 1, (Uint8)(16 * shade), (Uint8)(52 * shade),
          (Uint8)(110 * shade), (Uint8)(255.0 * fade));
  boxRGBA(surface, 0, water_bottom - scale / 48, w - 1, water_bottom - 1, (Uint8)(40 * shade),
          (Uint8)(96 * shade), (Uint8)(150 * shade), (Uint8)(255.0 * fade));
  for (int ripple = 0; ripple < 14; ripple++) {
    unsigned int hash = fx_hash(seed, 400 + ripple);
    double rx = fmod((hash % 1000) / 1000.0 + time * 0.02 * (1 + ripple % 3), 1.0) * w;
    int band = water_bottom - sky_h - 8;
    if (band < 4) band = 4;
    double ry = sky_h + 4 + (hash >> 10) % (unsigned)band;
    double rr = 2 + (hash >> 20) % 4;
    double pulse = 0.5 + 0.5 * sin(time * 2.0 + ripple * 1.7);
    ellipseRGBA(surface, (int)rx, (int)ry, (int)(rr * 2), (int)rr, 120, 190, 230,
                (Uint8)((60 + 70 * pulse) * fade));
    if (ripple % 3 == 0) {
      // A bubble rising and popping.
      double b = fmod(time * 0.35 + ripple / 14.0, 1.0);
      filledCircleRGBA(surface, (int)rx, (int)(ry - b * 8), 1 + (int)(b * 2), 190, 225, 245,
                       (Uint8)((150 - 120 * b) * fade));
    }
  }
  // The shore: a strip of sand between water and grass.
  boxRGBA(surface, 0, water_bottom, w - 1, sand_bottom - 1, (Uint8)(216 * shade),
          (Uint8)(188 * shade), (Uint8)(128 * shade), (Uint8)(255.0 * fade));

  // The oblique ground: a diamond grid of 16x32 tiles below the shore. Tile
  // centres sit on a lattice with alternate rows offset half a tile, drawn
  // back to front. The grass keeps one hue with subtle variation, so the
  // sunset shift reads as the whole field darkening together.
  double tile_w = scale / 14.0;
  double tile_h = tile_w / 2.0;
  if (tile_w < 10) {
    tile_w = 10;
    tile_h = 5;
  }
  double row_h = tile_h / 2.0;  // rows every half tile height, alternating offset
  double row_phase = fmod(scroll_y, row_h);
  int world_row0 = (int)floor(scroll_y / row_h);
  double col_phase = fmod(scroll_x, tile_w * 2.0);
  int rows_needed = (world_h - sand_bottom) / (int)row_h + 4;
  int cols_needed = w / (int)tile_w + 3;
  for (int row = 0; row < rows_needed; row++) {
    double wy = sand_bottom + row * row_h - row_phase + row_h / 2;
    int wrow = world_row0 + row;
    double offset = (wrow & 1) ? tile_w / 2.0 : 0.0;
    double wy_world = wrow * row_h;
    for (int col = -1; col < cols_needed; col++) {
      double wx = col * tile_w - col_phase + offset;
      double wx_world = col * tile_w + scroll_x + offset;
      double n = smooth_noise(wx_world / (tile_w * 7.0), wy_world / (tile_w * 7.0),
                              555 + seed % 700);
      // A gentle two-tone: alternate world rows read as the game's tile
      // texture, with subtle noise on top, so the field is textured but never
      // a harlequin checkerboard.
      double row_tone = (wrow & 1) ? 0.90 : 1.0;
      double tshade = shade * row_tone * (0.95 + 0.08 * n);
      tambry_diamond(surface, wx, wy, tile_w / 2, tile_h / 2, 22, tshade, fade);
    }
  }

  // Tambry ahead: a cluster of thatched cottages, growing slowly as the hero
  // approaches.
  double approach = 1.0 + 0.25 * smooth_step(0.0, 1.0, fmod(time / 90.0, 1.0));
  double town_cx = w * 0.34;
  double town_ground = world_h * 0.62;
  for (int house = 0; house < 5; house++) {
    unsigned int hash = fx_hash(seed, 900 + house);
    double hx = town_cx + ((int)(hash % 100) - 50) / 100.0 * w * 0.16 + house * tile_w * 1.4;
    double hy = town_ground + ((int)((hash >> 8) % 100) - 50) / 100.0 * world_h * 0.05 +
                (house % 2) * tile_h * 1.2;
    tambry_cottage(surface, hx, hy, scale * 0.05 * approach, shade, fade, hash);
  }

  // Scattered trees between the hero and the town, with soft shadows.
  for (int tree = 0; tree < 7; tree++) {
    unsigned int hash = fx_hash(seed, 1500 + tree);
    double tx = w * (0.1 + 0.8 * (hash % 1000) / 1000.0);
    double ty = world_h * (0.45 + 0.4 * ((hash >> 10) % 1000) / 1000.0);
    if (fabs(tx - town_cx) < w * 0.14) continue;  // keep the town clear
    tambry_tree(surface, tx, ty, scale * 0.05, shade, fade, hash);
  }

  // The hero walks toward the town: from the right of the screen toward the
  // centre-left, with a gentle bob. The camera scroll makes the ground move
  // under him.
  double walk = smooth_step(0.0, 0.85, fmod(time / 90.0, 1.0));
  double hero_x = w * (0.78 - 0.4 * walk);
  double hero_y = world_h * (0.72 - 0.06 * walk);
  tambry_hero(surface, hero_x, hero_y, scale * 0.065, -1, time * 7.0, shade, fade);

  // Sunset light: a warm wash over the world that strengthens as the sun sets,
  // then a dimming blue as night kicks in.
  boxRGBA(surface, 0, 0, w - 1, world_h - 1, 200, 120, 60, (Uint8)(38.0 * sunset * fade));
  boxRGBA(surface, 0, 0, w - 1, world_h - 1, 20, 24, 70, (Uint8)(70.0 * night * fade));

  // The interface bar across the bottom third, drawn last so it sits over
  // anything that strays into it.
  tambry_interface(surface, world_h, bar_h, time, fade);
}

void render_retro_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed) {
  if (kind < 0 || kind >= RETRO_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;
  if (kind == RETRO_FAERY_TALE) {
    draw_retro_faery_tale(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_TAMBRY) {
    draw_retro_tambry(surface, phase, scale, fade, seed);
  }
}
