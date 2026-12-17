#include "scene_gallery.h"
#include "gfx_primitives.h"

/*
 * Retro gallery: whole-screen homages to classic games, drawn as one scene per
 * kind. Kinds 0 and 1 are reference scenes in the older Amiga EHB-palette
 * style — The Faery Tale Adventure island and the Twilight Approach to Tambry
 * — kept as a base to build from and likely to be removed eventually. Kind 2
 * begins the going-forward style: a warm storybook palette, dithered shading
 * and a chunky low-res play area over a fine high-res text bar. Later kinds
 * are appended at the end so existing kind numbers never move.
 *
 * Scenes are pure functions of (kind, phase, scale, fade, seed) like the other
 * galleries, so the offscreen harnesses and -sweep work unchanged.
 */

enum { RETRO_FAERY_TALE = 0, RETRO_TAMBRY = 1, RETRO_CINEMATIC = 2 };
#define RETRO_KIND_COUNT 3

/* Length of one retro kind in milliseconds. The two reference scenes run for
   40 s, the scripted cinematic plays its scripted 15 s length, and kinds added
   later default to the retro type length until they get an entry here. */
Uint32 retro_kind_duration_ms(int kind) {
  static const Uint32 durations[] = {40000, 40000, 15000};
  int count = (int)(sizeof(durations) / sizeof(durations[0]));
  if (kind < 0 || kind >= count) return 90000;
  return durations[kind];
}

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
 * Kind 1: The Twilight Approach to Tambry — a reference scene in the older
 * EHB-palette style. An oblique diamond-tile world fills the whole screen: the
 * hero walks toward the coastal town of Tambry while the sun sets and the
 * greens darken. New scenes start from kind 2's storybook style instead.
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

// The Twilight Approach to Tambry: the oblique world fills the whole screen.
static void draw_retro_tambry(RenderTarget *surface, Uint32 phase, int scale, double fade,
                              Uint32 seed) {
  int w = surface->w, h = surface->h;
  double time = phase / 1000.0;

  // The whole screen is the gameplay view.
  int world_h = h;

  // Sunset: the scene starts in daylight and settles into dusk over its run.
  // The greens shift to darker, murkier variations of the same hues.
  double day_t = fmod(time / 75.0, 1.0);
  double sunset = smooth_step(0.0, 0.75, day_t);
  double night = smooth_step(0.75, 1.0, day_t);
  double shade = 1.0 - 0.45 * sunset;

  // The world stands still: the ground is a fixed field and the hero walks
  // across it. Nothing scrolls.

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
  // The oblique ground: a diamond grid of 16x32 tiles below the shore. Tile
  // centres sit on a lattice with alternate rows offset half a tile, drawn
  // back to front. A grass-coloured base fills the whole ground area first, so
  // the gaps between diamond corners never show the background through, and
  // the sand shore is drawn over it afterwards. The grass keeps one hue with
  // subtle variation, so the sunset shift reads as the whole field darkening
  // together.
  double tile_w = scale / 14.0;
  double tile_h = tile_w / 2.0;
  if (tile_w < 10) {
    tile_w = 10;
    tile_h = 5;
  }
  Uint8 base_r, base_g, base_b;
  retro_ehb(22, shade * 0.95, &base_r, &base_g, &base_b);
  boxRGBA(surface, 0, water_bottom, w - 1, h - 1, base_r, base_g, base_b,
          (Uint8)(255.0 * fade));
  // The shore: a strip of sand between water and grass, over the base fill.
  boxRGBA(surface, 0, water_bottom, w - 1, sand_bottom - 1, (Uint8)(216 * shade),
          (Uint8)(188 * shade), (Uint8)(128 * shade), (Uint8)(255.0 * fade));
  double row_h = tile_h / 2.0;  // rows every half tile height, alternating offset
  int rows_needed = (world_h - sand_bottom) / (int)row_h + 4;
  int cols_needed = w / (int)tile_w + 3;
  for (int row = 0; row < rows_needed; row++) {
    double wy = sand_bottom + row * row_h + row_h / 2;
    int wrow = row;
    double offset = (wrow & 1) ? tile_w / 2.0 : 0.0;
    double wy_world = wrow * row_h;
    for (int col = -1; col < cols_needed; col++) {
      double wx = col * tile_w + offset;
      double wx_world = col * tile_w + offset;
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
  // centre-left, with a gentle bob, over the still ground.
  double walk = smooth_step(0.0, 0.85, fmod(time / 90.0, 1.0));
  double hero_x = w * (0.78 - 0.4 * walk);
  double hero_y = world_h * (0.72 - 0.06 * walk);
  tambry_hero(surface, hero_x, hero_y, scale * 0.065, -1, time * 7.0, shade, fade);

  // Sunset light: a warm wash over the world that strengthens as the sun sets,
  // then a dimming blue as night kicks in.
  boxRGBA(surface, 0, 0, w - 1, world_h - 1, 200, 120, 60, (Uint8)(38.0 * sunset * fade));
  boxRGBA(surface, 0, 0, w - 1, world_h - 1, 20, 24, 70, (Uint8)(70.0 * night * fade));
}

/*
 * Kind 2: The Hero Arrives at Tambry at Dusk — a scripted cinematic in the
 * going-forward art style, built the way an Amiga game actually drew its
 * screen: a CPU-side 320x200 framebuffer of indexed palette colours, uploaded
 * each frame and stretched to the window with nearest-neighbour scaling. Warm
 * earth tones, 2x2 dithered shading, no gradients, no anti-aliasing, no 3D.
 *
 * One continuous scrolling shot of about 15 s, four beats:
 *
 *   0-4 s   the camera scrolls southeast over a grass field; the knight walks
 *           a dirt path; the sky band swaps pale blue for amber; a pond
 *           ripples on the left.
 *   4-8 s   three thatched cottages appear ahead; the text bar reads "The hero
 *           approaches the town of Tambry."
 *   8-12 s  the hero reaches the nearest door; it opens; a villager steps out;
 *           the bar reads "The road to the castle is closed. The goblins have
 *           taken the bridge."
 *  12-15 s  the hero turns north; the sky is deep indigo; windows flicker
 *           warm yellow; the bar reads "The hero sets out to find another
 *           way."
 *
 * Text lives only in the bottom 20-px bar, drawn from a hardcoded 5x7 bitmap
 * font. Lighting is a palette swap, not per-pixel interpolation.
 */

// The 320x200 logical screen.
enum { CINE_W = 320, CINE_H = 200 };
// The bottom text bar and the top sky band, in logical pixels.
enum { CINE_BAR_H = 20, CINE_SKY_H = 20 };
// The play area between them.
enum { CINE_PLAY_H = CINE_H - CINE_BAR_H };

// The 64-colour palette: warm earth tones — ochre, muted green, amber, indigo,
// straw, stone grey. Every pixel on screen indexes into this table.
static Uint32 cine_palette[64];
enum {
  CP_BLACK, CP_WHITE, CP_OUTLINE, CP_OUTLINE_SOFT,
  CP_SKY_DAY, CP_SKY_DAY_LOW, CP_SKY_AMBER, CP_SKY_AMBER_LOW,
  CP_SKY_INDIGO, CP_SKY_INDIGO_LOW,
  CP_GRASS_LIT, CP_GRASS_MID, CP_GRASS_DARK, CP_GRASS_SHADOW,
  CP_PATH, CP_PATH_DARK, CP_PATH_EDGE,
  CP_WATER, CP_WATER_LIT, CP_WATER_DARK,
  CP_THATCH, CP_THATCH_LIT, CP_THATCH_DARK,
  CP_WALL, CP_WALL_LIT, CP_WALL_DARK,
  CP_WOOD, CP_WOOD_DARK, CP_DOOR,
  CP_WINDOW_DAY, CP_WINDOW_GLOW, CP_WINDOW_GLOW_DIM,
  CP_MAIL, CP_MAIL_LIT, CP_TABARD, CP_PLUME,
  CP_SKIN, CP_SKIN_DARK, CP_HAIR,
  CP_STONE, CP_STONE_DARK,
  CP_TEXT, CP_TEXT_DIM, CP_BAR_BG, CP_BAR_EDGE, CP_BAR_EDGE_DARK,
  CP_COUNT
};

static void cine_build_palette(void) {
  static const Uint8 rgb[CP_COUNT][3] = {
      {16, 12, 10},    {238, 230, 210}, {42, 30, 24},    {66, 50, 40},
      {126, 168, 208}, {168, 190, 186}, {216, 138, 62},  {238, 172, 88},
      {52, 44, 88},    {84, 66, 104},
      {124, 156, 78},  {104, 134, 66},  {82, 108, 54},   {58, 80, 42},
      {188, 158, 110}, {152, 124, 86},  {118, 94, 66},
      {86, 128, 152},  {172, 206, 216}, {58, 88, 108},
      {196, 158, 88},  {222, 186, 110}, {148, 112, 60},
      {214, 186, 140}, {234, 210, 164}, {168, 140, 100},
      {116, 78, 46},   {88, 58, 34},    {96, 64, 38},
      {188, 168, 120}, {255, 220, 120}, {196, 164, 92},
      {150, 152, 158}, {186, 188, 192}, {172, 120, 70},  {142, 62, 52},
      {226, 186, 148}, {196, 152, 116}, {110, 78, 48},
      {148, 146, 140}, {112, 110, 106},
      {238, 230, 210}, {168, 158, 140}, {58, 42, 32},    {140, 112, 76}, {84, 64, 44},
  };
  for (int i = 0; i < CP_COUNT; i++) {
    /* SDL_PIXELFORMAT_RGBA8888 reads the uint32 as (R<<24)|(G<<16)|(B<<8)|A. */
    cine_palette[i] = ((Uint32)rgb[i][0] << 24) | ((Uint32)rgb[i][1] << 16) |
                      ((Uint32)rgb[i][2] << 8) | 0xffu;
  }
}

// The framebuffer: one uint32_t RGBA8888 pixel per logical screen pixel.
static Uint32 cine_framebuffer[CINE_W * CINE_H];

static inline void cine_put(int x, int y, int index) {
  if (x < 0 || x >= CINE_W || y < 0 || y >= CINE_H) return;
  cine_framebuffer[y * CINE_W + x] = cine_palette[index];
}

static inline void cine_fill(int x, int y, int w, int h, int index) {
  for (int dy = 0; dy < h; dy++) {
    for (int dx = 0; dx < w; dx++) cine_put(x + dx, y + dy, index);
  }
}

// 2x2 dithering between two palette indices: a checkerboard of the two
// colours, the Amiga way to shade without gradients. `amount` 0..1 picks how
// much of colour b mixes in.
static void cine_dither(int x, int y, int w, int h, int a, int b, double amount) {
  int threshold = (int)(amount * 4.0 + 0.5);
  for (int dy = 0; dy < h; dy++) {
    for (int dx = 0; dx < w; dx++) {
      int phase = ((x + dx) & 1) + ((y + dy) & 1) * 2;  // 0..3
      cine_put(x + dx, y + dy, phase < threshold ? b : a);
    }
  }
}

// The 5x7 bitmap font, ASCII 32-127. Each glyph is 7 bytes, one per row, the
// low 5 bits being the pixel columns.
static const Uint8 cine_font[96][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},  // space
    {0x04, 0x04, 0x04, 0x04, 0x00, 0x04, 0x00},  // !
    {0x0A, 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00},  // "
    {0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A},  // #
    {0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04},  // $
    {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13},  // %
    {0x06, 0x09, 0x09, 0x06, 0x15, 0x12, 0x0D},  // &
    {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00},  // '
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02},  // (
    {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},  // )
    {0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00},  // *
    {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00},  // +
    {0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08},  // ,
    {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00},  // -
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C},  // .
    {0x01, 0x02, 0x04, 0x04, 0x08, 0x10, 0x10},  // /
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},  // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},  // 1
    {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F},  // 2
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},  // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},  // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},  // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},  // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},  // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},  // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},  // 9
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00},  // :
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08},  // ;
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02},  // <
    {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00},  // =
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08},  // >
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04},  // ?
    {0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0F},  // @
    {0x04, 0x0A, 0x11, 0x11, 0x1F, 0x11, 0x11},  // A
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},  // B
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},  // C
    {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C},  // D
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},  // E
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},  // F
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x13, 0x0F},  // G
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  // H
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},  // I
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},  // J
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},  // K
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},  // L
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},  // M
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},  // N
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},  // O
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},  // P
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},  // Q
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},  // R
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},  // S
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},  // T
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},  // U
    {0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04, 0x04},  // V
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11},  // W
    {0x11, 0x0A, 0x04, 0x04, 0x04, 0x0A, 0x11},  // X
    {0x11, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04},  // Y
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},  // Z
    {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E},  // [
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},  // backslash
    {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E},  // ]
    {0x04, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00},  // ^
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F},  // _
    {0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00},  // `
    {0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F},  // a
    {0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x1E},  // b
    {0x00, 0x00, 0x0F, 0x10, 0x10, 0x10, 0x0F},  // c
    {0x01, 0x01, 0x07, 0x09, 0x09, 0x09, 0x07},  // d
    {0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E},  // e
    {0x02, 0x04, 0x1E, 0x04, 0x04, 0x04, 0x0E},  // f
    {0x00, 0x00, 0x0F, 0x09, 0x09, 0x0F, 0x01,},  // g
    {0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x11},  // h
    {0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E},  // i
    {0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C},  // j
    {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},  // k
    {0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},  // l
    {0x00, 0x00, 0x1B, 0x15, 0x15, 0x15, 0x15},  // m
    {0x00, 0x00, 0x1E, 0x11, 0x11, 0x11, 0x11},  // n
    {0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E},  // o
    {0x00, 0x00, 0x1E, 0x11, 0x11, 0x1E, 0x10},  // p
    {0x00, 0x00, 0x07, 0x09, 0x09, 0x07, 0x01},  // q
    {0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10},  // r
    {0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E},  // s
    {0x08, 0x08, 0x1F, 0x08, 0x08, 0x08, 0x06},  // t
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D},  // u
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04},  // v
    {0x00, 0x00, 0x11, 0x15, 0x15, 0x1B, 0x11},  // w
    {0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11},  // x
    {0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E},  // y
    {0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F},  // z
    {0x06, 0x04, 0x04, 0x08, 0x04, 0x04, 0x06},  // {
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},  // |
    {0x0C, 0x04, 0x04, 0x02, 0x04, 0x04, 0x0C},  // }
    {0x00, 0x00, 0x08, 0x15, 0x02, 0x00, 0x00},  // ~
};

// Draw one glyph of the bitmap font at logical pixel (x, y).
static void cine_glyph(int x, int y, char ch, int colour) {
  if (ch < 32 || ch > 126) ch = '?';
  const Uint8 *rows = cine_font[ch - 32];
  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < 5; col++) {
      if (rows[row] & (0x10 >> col)) cine_put(x + col, y + row, colour);
    }
  }
}

// The knight: a 16x32 sprite drawn pixel-by-pixel from a small index map.
// `frame` picks the walk pose, `dir` mirrors it, `palette` remaps the colours
// for the dusk light.
static void cine_knight(int x, int y, int dir, int frame, const int *palette) {
  // Sprite map: 16 wide, 32 tall. 0 = transparent, otherwise a palette slot.
  // M = mail, T = tabard, S = skin, H = helmet/plume, O = outline, W = weapon.
  enum { _ = 0, O = 1, M = 2, L = 3, T = 4, S = 5, H = 6, W = 7 };
  static const Uint8 map[2][32][16] = {
      {  // frame 0: legs together
          {0, 0, 0, 0, 0, 0, 0, H, H, H, 0, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, H, H, H, H, H, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, H, O, O, O, H, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, H, O, S, O, H, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, O, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, O, M, M, M, M, M, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, M, M, M, M, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, O, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, O, O, O, O, 0, O, O, O, O, 0, 0, 0},
          {0, 0, 0, 0, O, O, O, O, 0, O, O, O, O, 0, 0, 0},
          {0, 0, 0, 0, O, O, O, O, 0, O, O, O, O, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
      },
      {  // frame 1: mid-stride
          {0, 0, 0, 0, 0, 0, 0, H, H, H, 0, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, H, H, H, H, H, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, H, O, O, O, H, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, H, O, S, O, H, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, O, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, O, M, M, M, M, M, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, T, T, T, T, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, O, M, M, M, M, M, M, M, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, O, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, 0, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, 0, 0, O, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, 0, 0, O, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, 0, 0, O, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, 0, 0, 0, O, O, 0, 0},
          {0, 0, 0, 0, 0, O, O, 0, 0, 0, 0, 0, O, O, 0, 0},
          {0, 0, 0, 0, O, O, O, O, 0, 0, 0, 0, O, O, O, 0},
          {0, 0, 0, 0, O, O, O, O, 0, 0, 0, 0, O, O, O, 0},
          {0, 0, 0, 0, O, O, O, O, 0, 0, 0, 0, O, O, O, 0},
          {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
      },
  };
  for (int row = 0; row < 32; row++) {
    for (int col = 0; col < 16; col++) {
      int slot = map[frame][row][dir > 0 ? col : 15 - col];
      if (!slot) continue;
      static const int slots[] = {0, CP_OUTLINE, CP_MAIL, CP_MAIL_LIT, CP_TABARD,
                                  CP_SKIN, CP_PLUME, CP_MAIL};
      cine_put(x + col, y + row, palette ? palette[slots[slot]] : slots[slot]);
    }
  }
}

// The villager: a 12x24 sprite, tunic and hair, one arm raised in greeting.
static void cine_villager(int x, int y, int dir, double t) {
  enum { _ = 0, O = 1, U = 2, S = 3, H = 4 };
  static const Uint8 map[24][12] = {
      {0, 0, 0, 0, 0, H, H, H, 0, 0, 0, 0},
      {0, 0, 0, 0, H, H, H, H, H, 0, 0, 0},
      {0, 0, 0, 0, H, O, O, O, H, 0, 0, 0},
      {0, 0, 0, 0, H, O, S, O, H, 0, 0, 0},
      {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0},
      {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0},
      {0, 0, 0, O, O, O, O, O, O, O, 0, 0},
      {0, 0, O, U, U, U, U, U, U, O, 0, 0},
      {0, 0, O, U, U, U, U, U, U, O, 0, 0},
      {0, 0, O, U, U, U, U, U, U, O, 0, 0},
      {0, 0, O, U, U, U, U, U, U, O, 0, 0},
      {0, 0, O, U, U, U, U, U, U, O, 0, 0},
      {0, 0, 0, O, U, U, U, U, O, 0, 0, 0},
      {0, 0, 0, O, O, O, O, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, 0, O, O, 0, 0, O, O, 0, 0, 0},
      {0, 0, O, O, O, O, 0, O, O, O, O, 0},
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  };
  static const int slots[] = {0, CP_OUTLINE, CP_PATH, CP_SKIN, CP_HAIR};
  int wave = (int)(t * 2.0) & 1;  // the greeting arm bobs
  for (int row = 0; row < 24; row++) {
    for (int col = 0; col < 12; col++) {
      int c = dir > 0 ? col : 11 - col;
      int slot = map[row][c];
      if (!slot) continue;
      if (wave && row >= 6 && row <= 9 && c >= 9) continue;  // arm up: skip low pose
      cine_put(x + col, y + row, slots[slot]);
    }
  }
}

// A thatched cottage: flat top-down roof, angled walls, a door that opens and
// windows that glow. All indices, all dithered shading.
static void cine_cottage(int x, int y, int w, int h, int door_open, int window_glow) {
  // Walls: lit face with a dithered shadow toward the base.
  cine_fill(x, y, w, h, CP_WALL);
  cine_dither(x, y + h * 2 / 3, w, h / 3, CP_WALL, CP_WALL_DARK, 0.5);
  // Wall outline.
  for (int dx = 0; dx < w; dx++) {
    cine_put(x + dx, y, CP_OUTLINE);
    cine_put(x + dx, y + h - 1, CP_OUTLINE);
  }
  for (int dy = 0; dy < h; dy++) {
    cine_put(x, y + dy, CP_OUTLINE);
    cine_put(x + w - 1, y + dy, CP_OUTLINE);
  }
  // Timber beams.
  cine_fill(x, y + h / 2, w, 1, CP_WOOD);
  cine_fill(x + w * 3 / 10, y, 1, h, CP_WOOD);
  // Roof: a flat straw rhombus overhanging the walls, drawn top-down.
  int roof_h = h * 3 / 5;
  int overhang = 3;
  for (int row = 0; row < roof_h; row++) {
    int inset = row * (w / 2 + overhang) / roof_h;
    int rx0 = x - overhang + inset, rx1 = x + w + overhang - inset;
    cine_fill(rx0, y - roof_h + row, rx1 - rx0, 1, row < roof_h / 2 ? CP_THATCH_LIT : CP_THATCH);
    // Thatch texture: darker strokes every few columns.
    for (int dx = rx0; dx < rx1; dx += 4) cine_put(dx, y - roof_h + row, CP_THATCH_DARK);
  }
  // Roof outline.
  for (int row = 0; row < roof_h; row++) {
    int inset = row * (w / 2 + overhang) / roof_h;
    cine_put(x - overhang + inset, y - roof_h + row, CP_OUTLINE);
    cine_put(x + w + overhang - inset, y - roof_h + row, CP_OUTLINE);
  }
  cine_fill(x - overhang, y - 1, w + overhang * 2, 1, CP_OUTLINE);
  // Door: closed is planks; open shows a dark interior with the door swung out.
  int dw = w / 4, dh = h * 3 / 5;
  int dx0 = x + w / 2 - dw / 2, dy0 = y + h - dh;
  if (door_open) {
    cine_fill(dx0, dy0, dw, dh, CP_OUTLINE_SOFT);
    cine_fill(dx0 + dw, dy0, dw / 2, dh, CP_WOOD);
    for (int dy = 0; dy < dh; dy++) cine_put(dx0 + dw, dy0 + dy, CP_OUTLINE);
  } else {
    cine_fill(dx0, dy0, dw, dh, CP_DOOR);
    for (int dy = 0; dy < dh; dy += 3) cine_fill(dx0, dy0 + dy, dw, 1, CP_WOOD_DARK);
  }
  for (int dy = 0; dy < dh; dy++) {
    cine_put(dx0, dy0 + dy, CP_OUTLINE);
    cine_put(dx0 + dw - 1, dy0 + dy, CP_OUTLINE);
  }
  // Windows: dark by day, warm glow with a 2-frame flicker at night.
  int ww = w / 6, wh = h / 4;
  for (int side = 0; side < 2; side++) {
    int wx = side ? x + w - ww - 2 : x + 2;
    int wy = y + h / 5;
    cine_fill(wx, wy, ww, wh, window_glow ? CP_WINDOW_GLOW : CP_WINDOW_DAY);
    if (window_glow) {
      // Flicker: dim a corner of the glow on alternate frames.
      if ((int)(SDL_GetTicks() / 250.0) & 1) {
        cine_fill(wx + ww / 2, wy + wh / 2, ww / 2, wh / 2, CP_WINDOW_GLOW_DIM);
      }
    }
    for (int dy = 0; dy < wh; dy++) {
      cine_put(wx, wy + dy, CP_OUTLINE);
      cine_put(wx + ww - 1, wy + dy, CP_OUTLINE);
    }
    for (int dx = 0; dx < ww; dx++) {
      cine_put(wx + dx, wy, CP_OUTLINE);
      cine_put(wx + dx, wy + wh - 1, CP_OUTLINE);
    }
  }
}

// A tree: outlined trunk, a dithered round canopy.
static void cine_tree(int x, int y, int size) {
  int r = size / 2;
  int cy = y - size - r / 2;
  // Trunk.
  cine_fill(x - 1, y - size, 3, size, CP_WOOD);
  cine_put(x - 2, y - 1, CP_OUTLINE);
  cine_put(x + 2, y - 1, CP_OUTLINE);
  // Canopy: a filled circle of dithered green with an outline ring.
  for (int dy = -r; dy <= r; dy++) {
    for (int dx = -r; dx <= r; dx++) {
      int d2 = dx * dx + dy * dy;
      if (d2 > r * r) continue;
      int edge = d2 > (r - 1) * (r - 1);
      if (edge) {
        cine_put(x + dx, cy + dy, CP_OUTLINE);
      } else {
        cine_put(x + dx, cy + dy, ((x + dx) & 1) == ((cy + dy) & 1) ? CP_GRASS_LIT : CP_GRASS_MID);
      }
    }
  }
}

// The sky band: horizontal stripes of two adjacent palette entries, dithered
// at the boundaries. The palette indices swap with the light, so the whole
// band shifts at once.
static void cine_draw_sky(int light) {
  // light 0: day, 1: amber, 2: indigo. Two entries per level: top, low.
  static const int tops[3] = {CP_SKY_DAY, CP_SKY_AMBER, CP_SKY_INDIGO};
  static const int lows[3] = {CP_SKY_DAY_LOW, CP_SKY_AMBER_LOW, CP_SKY_INDIGO_LOW};
  int top = tops[light], low = lows[light];
  int bands = 5;
  for (int band = 0; band < bands; band++) {
    int y0 = band * CINE_SKY_H / bands, y1 = (band + 1) * CINE_SKY_H / bands;
    double amount = (double)band / (bands - 1);
    cine_dither(0, y0, CINE_W, y1 - y0, top, low, amount);
  }
}

// The ground: a diamond grid of 16x16 tiles in oblique projection, scrolling
// with the camera. Lit top faces, dithered bottom faces.
static void cine_draw_ground(int cam_x, int cam_y, int light) {
  (void)light;
  int ground_y0 = CINE_SKY_H + 10;  // below the water band
  // Base fill so tile gaps never show the sky.
  cine_fill(0, ground_y0, CINE_W, CINE_PLAY_H - ground_y0, CP_GRASS_MID);
  int tile = 16;
  int rows = (CINE_PLAY_H - ground_y0) / (tile / 2) + 3;
  int cols = CINE_W / tile + 2;
  for (int row = 0; row < rows; row++) {
    int wy = ground_y0 + row * (tile / 2) - (cam_y % (tile / 2));
    int wrow = cam_y / (tile / 2) + row;
    int offset = (wrow & 1) ? tile / 2 : 0;
    for (int col = -1; col < cols; col++) {
      int wx = col * tile - (cam_x % (tile * 2)) + offset;
      int midx = wx + tile / 2;
      int top = wy - tile / 4, midy = wy;
      // Lit top half.
      for (int dy = 0; dy < tile / 4; dy++) {
        int span = (dy + 1) * tile / 2 / (tile / 4);
        cine_fill(midx - span / 2, top + dy, span, 1, CP_GRASS_LIT);
      }
      // Bottom half: a 2x2 dither of lit and dark, so the lattice reads as
      // texture rather than a harlequin zigzag.
      for (int dy = 0; dy < tile / 4; dy++) {
        int span = tile - (dy + 1) * tile / 2 / (tile / 4);
        cine_dither(midx - span / 2, midy + dy, span, 1, CP_GRASS_LIT, CP_GRASS_DARK, 0.5);
      }
    }
  }
}

// The dirt path: a winding band of path-coloured diamonds across the field.
static void cine_draw_path(int cam_x, int cam_y) {
  int ground_y0 = CINE_SKY_H + 10;
  for (int step = 0; step < 80; step++) {
    double u = step / 80.0;
    int px = (int)(u * CINE_W * 2.2 - cam_x * 0.8);
    int py = ground_y0 + (int)((CINE_PLAY_H - ground_y0) * (0.42 + 0.26 * sin(u * 5.0 + 1.1)));
    if (px < -24 || px > CINE_W + 24) continue;
    int half = 7;
    for (int dy = -half / 2; dy <= half / 2; dy++) {
      int span = half - abs(dy);
      cine_fill(px - span / 2, py + dy, span, 1, CP_PATH);
    }
    cine_fill(px - 1, py + 1, 3, 2, CP_PATH_DARK);
  }
}

// The pond on the left: a water patch with a 2-frame ripple.
static void cine_draw_pond(int cam_x, int cam_y, int frame) {
  int ground_y0 = CINE_SKY_H + 10;
  int px = (int)(CINE_W * 0.18 - cam_x * 0.8);
  int py = ground_y0 + (CINE_PLAY_H - ground_y0) / 2;
  int rx = 22, ry = 9;
  if (px < -rx * 2 || px > CINE_W + rx) return;
  for (int dy = -ry; dy <= ry; dy++) {
    int span = (int)(rx * sqrt(1.0 - (double)dy * dy / (ry * ry)));
    cine_fill(px - span, py + dy, span * 2, 1, CP_WATER);
  }
  // Outline.
  for (int dy = -ry; dy <= ry; dy++) {
    int span = (int)(rx * sqrt(1.0 - (double)dy * dy / (ry * ry)));
    cine_put(px - span, py + dy, CP_OUTLINE);
    cine_put(px + span, py + dy, CP_OUTLINE);
  }
  // 2-frame ripple: two expanding highlight rings that swap.
  for (int ring = 0; ring < 2; ring++) {
    int rr = (frame ? 4 + ring * 3 : 2 + ring * 3);
    for (int a = 0; a < 360; a += 15) {
      int dx = (int)(cos(a * SCENE_PI / 180.0) * rr * 2);
      int dy = (int)(sin(a * SCENE_PI / 180.0) * rr / 2);
      cine_put(px + dx, py + dy, CP_WATER_LIT);
    }
  }
}

// The text bar: a dark strip with a white monospace message, typed out. Long
// messages wrap onto a second line at the last space that fits.
static void cine_draw_text_bar(double beat_time, const char *message) {
  int y0 = CINE_H - CINE_BAR_H;
  cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_BAR_BG);
  cine_fill(0, y0, CINE_W, 1, CP_BAR_EDGE);
  cine_fill(0, CINE_H - 1, CINE_W, 1, CP_BAR_EDGE_DARK);
  int len = (int)strlen(message);
  int shown = (int)(beat_time * 20.0);
  if (shown > len) shown = len;
  // Find the wrap point: the last space before the line fills.
  int max_chars = (CINE_W - 8) / 6;
  int wrap = len;
  if (len > max_chars) {
    wrap = max_chars;
    while (wrap > 0 && message[wrap] != ' ') wrap--;
    if (wrap == 0) wrap = max_chars;
  }
  int line1 = shown < wrap ? shown : wrap;
  int x = 4, y = y0 + 3;
  for (int i = 0; i < line1; i++) {
    cine_glyph(x, y, message[i], CP_TEXT);
    x += 6;
  }
  if (shown > wrap && wrap < len) {
    x = 4;
    int y2 = y + 9;
    for (int i = wrap + 1; i < shown; i++) {
      cine_glyph(x, y2, message[i], CP_TEXT);
      x += 6;
    }
    y = y2;
  }
  // A blinking block cursor at the type point.
  if (shown < len && ((int)(beat_time * 3.0) & 1)) {
    cine_fill(x, y, 5, 7, CP_TEXT);
  }
}

// The scripted cinematic: one continuous scrolling shot, four beats, 15 s.
static void draw_retro_cinematic(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                 Uint32 seed) {
  (void)scale;
  (void)seed;
  double time = phase / 1000.0;
  if (time > 15.0) time = fmod(time, 15.0);  // the cinematic loops

  cine_build_palette();

  // Beat clock: 0-4 field, 4-8 village arrival, 8-12 door, 12-15 departure.
  int beat = time < 4.0 ? 0 : time < 8.0 ? 1 : time < 12.0 ? 2 : 3;

  // Global lighting: the sky palette swaps day -> amber -> indigo. Grass and
  // walls darken through the same swap.
  int light = beat == 0 ? (time < 2.0 ? 0 : 1) : beat == 1 ? 1 : 2;
  // A dusk remap for the sprites: darker versions of the day colours.
  int dusk_map[CP_COUNT];
  for (int i = 0; i < CP_COUNT; i++) dusk_map[i] = i;
  dusk_map[CP_MAIL] = CP_STONE;
  dusk_map[CP_MAIL_LIT] = CP_STONE_DARK;
  dusk_map[CP_TABARD] = CP_THATCH_DARK;
  dusk_map[CP_SKIN] = CP_SKIN_DARK;
  dusk_map[CP_GRASS_LIT] = CP_GRASS_MID;
  dusk_map[CP_GRASS_MID] = CP_GRASS_DARK;
  dusk_map[CP_GRASS_DARK] = CP_GRASS_SHADOW;
  const int *sprite_map = light == 2 ? dusk_map : NULL;

  // The camera scrolls southeast the whole shot.
  int cam_x = (int)(time * 14.0);
  int cam_y = (int)(time * 7.0);

  cine_draw_sky(light);

  // The coast: a water band below the sky.
  int water_y0 = CINE_SKY_H, water_h = 10;
  cine_fill(0, water_y0, CINE_W, water_h, CP_WATER);
  int ripple_frame = (int)(time * 2.0) & 1;
  for (int dash = 0; dash < 14; dash++) {
    unsigned int hash = fx_hash(seed, 500 + dash);
    int dx = (int)((hash % CINE_W) + (ripple_frame ? 3 : 0)) % CINE_W;
    int dy = water_y0 + 2 + (hash >> 8) % (water_h - 4 > 1 ? water_h - 4 : 1);
    cine_fill(dx, dy, 5, 1, CP_WATER_LIT);
  }

  cine_draw_ground(cam_x, cam_y, light);
  cine_draw_path(cam_x, cam_y);
  cine_draw_pond(cam_x, cam_y, ripple_frame);

  // The village sits ahead along the path; it enters the frame during beat 2.
  int village_x = (int)(CINE_W * 1.25);
  for (int house = 0; house < 3; house++) {
    int hx = village_x + house * 44 - cam_x;
    int hy = CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * (52 + house * 10) / 100;
    if (hx < -60 || hx > CINE_W + 60) continue;
    int door_open = beat >= 2 && house == 0 && time >= 9.0;
    int window_glow = beat >= 3 || (beat == 2 && time >= 10.0);
    cine_cottage(hx, hy, 40, 26, door_open, window_glow);
  }
  // Scattered trees, fixed in the world.
  for (int tree = 0; tree < 10; tree++) {
    unsigned int hash = fx_hash(seed, 3000 + tree);
    int tx = (int)((hash % 2000) / 1000.0 * CINE_W * 2.0 - cam_x * 0.9);
    int ty = CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * (40 + (hash >> 10) % 40) / 100;
    if (tx < -24 || tx > CINE_W + 24) continue;
    cine_tree(tx, ty, 14);
  }

  // The knight walks the path. During beats 2-3 he stands at the cottage door;
  // in beat 4 he turns north (up the screen).
  int knight_x, knight_y, knight_dir = 1, knight_frame;
  if (beat == 0) {
    knight_x = (int)(CINE_W * 0.30 + time * 10.0);
    knight_y = CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * 62 / 100;
    knight_frame = (int)(time * 4.0) & 1;
  } else if (beat == 1) {
    knight_x = CINE_W * 52 / 100;
    knight_y = CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * 66 / 100;
    knight_frame = 0;
  } else if (beat == 2) {
    knight_x = village_x - cam_x - 26;
    knight_y = CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * 60 / 100;
    knight_dir = -1;
    knight_frame = 0;
  } else {
    knight_x = village_x - cam_x - 26;
    knight_y = CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * (60 - (int)((time - 12.0) * 3)) / 100;
    knight_frame = (int)(time * 4.0) & 1;
  }
  // A tinted shadow under the knight: a darker grass tone, offset southeast,
  // longer as the light falls.
  int shadow_len = 10 + (light == 2 ? 6 : light == 1 ? 3 : 0);
  for (int dx = -6; dx < shadow_len; dx++) {
    for (int dy = 0; dy < 3; dy++) {
      if (abs(dy) * 2 + abs(dx) / 2 > 4) continue;
      cine_put(knight_x + 8 + dx, knight_y + 30 + dy, CP_GRASS_SHADOW);
    }
  }
  cine_knight(knight_x, knight_y - 32, knight_dir, knight_frame, sprite_map);

  // The villager steps out of the open door during beat 3.
  if (beat == 2 && time >= 9.5) {
    cine_villager(village_x - cam_x + 6, CINE_SKY_H + 10 + (CINE_PLAY_H - CINE_SKY_H - 10) * 56 / 100 - 24, -1, time);
  }

  // The text bar message per beat.
  const char *message;
  if (beat == 0) {
    message = "";
  } else if (beat == 1) {
    message = "The hero approaches the town of Tambry.";
  } else if (beat == 2) {
    message = "The road to the castle is closed. The goblins have taken the bridge.";
  } else {
    message = "The hero sets out to find another way.";
  }
  double beat_start = beat == 0 ? 0.0 : beat == 1 ? 4.0 : beat == 2 ? 8.0 : 12.0;
  cine_draw_text_bar(time - beat_start, message);

  // ---- Upload the framebuffer and stretch it over the play area ------------
  // The logical 320x200 screen maps onto the whole surface; the text bar sits
  // in its bottom 20 logical rows.
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureColorMod(tex, (Uint8)(255.0 * fade), (Uint8)(255.0 * fade),
                         (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

void render_retro_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed) {
  if (kind < 0 || kind >= RETRO_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;
  if (kind == RETRO_FAERY_TALE) {
    draw_retro_faery_tale(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_TAMBRY) {
    draw_retro_tambry(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_CINEMATIC) {
    draw_retro_cinematic(surface, phase, scale, fade, seed);
  }
}
