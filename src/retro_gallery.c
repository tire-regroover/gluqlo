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
 * going-forward art style: warm storybook palette, dithered shading, no
 * gradients, no anti-aliasing, no 3D. One continuous scrolling shot of about
 * 15 s, split into four beats:
 *
 *   0-4 s   the camera scrolls southeast over a grass field; the knight walks
 *           a dirt path; the sky shifts pale blue to deep amber; a pond
 *           ripples on the left.
 *   4-8 s   the path curves to three thatched cottages; the hero stops; the
 *           text bar reads "The hero approaches the town of Tambry." and the
 *           cursor hovers over the Look icon.
 *   8-12 s  the hero reaches the nearest door; it opens; a villager steps out;
 *           dialogue types out character by character: "The road to the castle
 *           is closed. The goblins have taken the bridge."
 *  12-15 s  the hero turns north; the camera follows; the sky is deep indigo;
 *           windows flicker warm yellow; the bar reads "The hero sets out to
 *           find another way."
 *
 * The play area is the chunky low-res half; the text bar below is drawn at a
 * finer scale, the Amiga dual-resolution split. Text never enters the play
 * area. Lighting is a global palette shift, not per-pixel.
 */

// The storybook palette: warm hues picked from the Amiga's 4096-colour space,
// addressed by role so the global dusk shift can retint everything at once.
enum {
  BOOK_SKY_TOP,     // zenith
  BOOK_SKY_LOW,     // horizon haze
  BOOK_GRASS_LIT,   // sunlit grass
  BOOK_GRASS_DARK,  // shaded grass
  BOOK_PATH,        // dirt path
  BOOK_PATH_DARK,   // path edge
  BOOK_WATER,       // pond and coast
  BOOK_WATER_LIT,   // ripple highlight
  BOOK_THATCH,      // straw roof
  BOOK_THATCH_DARK, // straw shadow
  BOOK_WALL,        // cottage wall
  BOOK_WALL_DARK,   // wall shadow
  BOOK_WOOD,        // door, trunks, beams
  BOOK_OUTLINE,     // the thick dark sprite outline
  BOOK_WINDOW,      // warm window glow
  BOOK_COUNT
};

// Each role holds a day colour and a dusk colour; `shift` (0..1) blends them,
// which is the whole "global palette swap" lighting model.
static void book_colour(int role, double shift, Uint8 *r, Uint8 *g, Uint8 *b) {
  static const Uint8 day[BOOK_COUNT][3] = {
      {122, 168, 218},  // sky top: pale blue
      {196, 208, 196},  // horizon haze
      {148, 178, 96},   // sunlit grass
      {104, 138, 70},   // shaded grass
      {186, 156, 108},  // dirt path
      {148, 120, 82},   // path edge
      {88, 140, 168},   // water
      {168, 208, 222},  // ripple highlight
      {208, 172, 96},   // thatch
      {164, 128, 66},   // thatch shadow
      {222, 196, 148},  // wall
      {178, 148, 104},  // wall shadow
      {122, 84, 52},    // wood
      {52, 38, 30},     // outline
      {255, 214, 120},  // window
  };
  static const Uint8 dusk[BOOK_COUNT][3] = {
      {58, 52, 96},     // sky top: deep indigo
      {214, 128, 62},   // horizon: deep amber
      {84, 104, 62},    // grass, murkier
      {58, 76, 48},     // shaded grass
      {140, 110, 82},   // path
      {106, 84, 62},    // path edge
      {52, 78, 110},    // water
      {120, 150, 170},  // ripple highlight
      {158, 120, 66},   // thatch
      {118, 88, 48},    // thatch shadow
      {172, 142, 104},  // wall
      {128, 102, 72},   // wall shadow
      {92, 62, 40},     // wood
      {34, 26, 24},     // outline
      {255, 226, 140},  // window
  };
  if (role < 0 || role >= BOOK_COUNT) role = 0;
  if (shift < 0.0) shift = 0.0;
  if (shift > 1.0) shift = 1.0;
  *r = (Uint8)(day[role][0] + (dusk[role][0] - day[role][0]) * shift);
  *g = (Uint8)(day[role][1] + (dusk[role][1] - day[role][1]) * shift);
  *b = (Uint8)(day[role][2] + (dusk[role][2] - day[role][2]) * shift);
}

// Ordered dithering between two palette entries: a 4x4 Bayer pattern decides
// per block which of the two colours a pixel gets. No gradients, no blending —
// the Amiga way to shade with a fixed palette.
static void book_dither(RenderTarget *surface, int x, int y, int w, int h, int role_a, int role_b,
                        double amount, double shift, double fade) {
  static const Uint8 bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  if (w <= 0 || h <= 0) return;
  int block = 2;
  Uint8 ra, ga, ba, rb, gb, bb;
  book_colour(role_a, shift, &ra, &ga, &ba);
  book_colour(role_b, shift, &rb, &gb, &bb);
  for (int by = 0; by < h; by += block) {
    for (int bx = 0; bx < w; bx += block) {
      int px = x + bx, py = y + by;
      if (px >= surface->w || py >= surface->h) continue;
      int pw = bx + block <= w ? block : w - bx;
      int ph = by + block <= h ? block : h - by;
      Uint8 use_a = bayer[(py / block) & 3][(px / block) & 3] < (Uint8)(amount * 16.0);
      Uint8 r = use_a ? ra : rb, g = use_a ? ga : gb, b = use_a ? ba : bb;
      boxRGBA(surface, px, py, px + pw - 1, py + ph - 1, r, g, b, (Uint8)(255.0 * fade));
    }
  }
}

// A thick dark outline around a rect, the hand-drawn sprite look.
static void book_outline_rect(RenderTarget *surface, int x0, int y0, int x1, int y1, double shift,
                              double fade) {
  Uint8 r, g, b;
  book_colour(BOOK_OUTLINE, shift, &r, &g, &b);
  rectangleRGBA(surface, x0, y0, x1, y1, r, g, b, (Uint8)(255.0 * fade));
}

// The knight: a 16x32-style sprite with a thick outline, a small shield and a
// 2-frame walk cycle. `frame` picks the leg pose.
static void book_knight(RenderTarget *surface, double cx, double ground_y, double size, int dir,
                        double step, double shift, double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  Uint8 or_, og, ob;
  book_colour(BOOK_OUTLINE, shift, &or_, &og, &ob);
  int frame = (int)(step * 2.0) & 1;
  double bob = frame ? size * 0.04 : 0.0;
  double leg = frame ? size * 0.16 : -size * 0.10;
  int body_w = (int)(size * 0.30), body_h = (int)(size * 0.42);
  int x0 = (int)(cx - body_w / 2), x1 = (int)(cx + body_w / 2);
  int y0 = (int)(ground_y - size * 0.95 - bob), y1 = (int)(ground_y - size * 0.42 - bob);
  // Legs.
  thickLineRGBA(surface, (int)(cx - size * 0.08), y1, (int)(cx - size * 0.08 + leg),
                (int)ground_y, 3, or_, og, ob, a);
  thickLineRGBA(surface, (int)(cx + size * 0.08), y1, (int)(cx + size * 0.08 - leg),
                (int)ground_y, 3, or_, og, ob, a);
  // Body: steel mail with a warm tunic tabard.
  Uint8 mr, mg, mb;
  book_colour(BOOK_WALL, shift, &mr, &mg, &mb);
  boxRGBA(surface, x0, y0, x1, y1, mr, mg, mb, a);
  book_outline_rect(surface, x0, y0, x1, y1, shift, fade);
  Uint8 tr, tg, tb;
  book_colour(BOOK_THATCH, shift, &tr, &tg, &tb);
  boxRGBA(surface, (int)(cx - body_w * 0.18), y0, (int)(cx + body_w * 0.18), y1, tr, tg, tb, a);
  // Head with helmet.
  int hr = (int)(size * 0.16) + 1;
  filledCircleRGBA(surface, (int)cx, (int)(y0 - hr), hr, mr, mg, mb, a);
  circleRGBA(surface, (int)cx, (int)(y0 - hr), hr, or_, og, ob, a);
  // Plume.
  thickLineRGBA(surface, (int)cx, (int)(y0 - hr * 2), (int)(cx - dir * size * 0.06),
                (int)(y0 - hr * 2.6), 2, tr, tg, tb, a);
  // Shield on the leading side: small, round, outlined.
  int sx = (int)(cx + dir * size * 0.30), sy = (int)(y0 + body_h * 0.45);
  filledCircleRGBA(surface, sx, sy, (int)(size * 0.16) + 1, tr, tg, tb, a);
  circleRGBA(surface, sx, sy, (int)(size * 0.16) + 1, or_, og, ob, a);
  filledCircleRGBA(surface, sx, sy, (int)(size * 0.06) + 1, mr, mg, mb, a);
  // Sword on the trailing side.
  thickLineRGBA(surface, (int)(cx - dir * size * 0.28), (int)(y0 + body_h * 0.2),
                (int)(cx - dir * size * 0.34), (int)(y0 - body_h * 0.5), 2, mr, mg, mb, a);
}

// A villager: smaller than the knight, tunic, no armour, 2-frame idle sway.
static void book_villager(RenderTarget *surface, double cx, double ground_y, double size, int dir,
                          double t, double shift, double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  Uint8 or_, og, ob;
  book_colour(BOOK_OUTLINE, shift, &or_, &og, &ob);
  double sway = sin(t * 3.0) * size * 0.03;
  int body_w = (int)(size * 0.24), body_h = (int)(size * 0.34);
  int x0 = (int)(cx - body_w / 2 + sway), x1 = (int)(cx + body_w / 2 + sway);
  int y0 = (int)(ground_y - size * 0.78), y1 = (int)(ground_y - size * 0.40);
  Uint8 tr, tg, tb;
  book_colour(BOOK_PATH, shift, &tr, &tg, &tb);
  boxRGBA(surface, x0, y0, x1, y1, tr, tg, tb, a);
  book_outline_rect(surface, x0, y0, x1, y1, shift, fade);
  // Legs.
  thickLineRGBA(surface, (int)(cx - size * 0.05), y1, (int)(cx - size * 0.05), (int)ground_y, 2,
                or_, og, ob, a);
  thickLineRGBA(surface, (int)(cx + size * 0.05), y1, (int)(cx + size * 0.05), (int)ground_y, 2,
                or_, og, ob, a);
  // Head.
  int hr = (int)(size * 0.12) + 1;
  Uint8 sr, sg, sb;
  book_colour(BOOK_THATCH, shift, &sr, &sg, &sb);
  filledCircleRGBA(surface, (int)(cx + sway), (int)(y0 - hr), hr, sr, sg, sb, a);
  circleRGBA(surface, (int)(cx + sway), (int)(y0 - hr), hr, or_, og, ob, a);
  // One arm raised in greeting, on the leading side.
  thickLineRGBA(surface, (int)(x1 + sway), (int)(y0 + body_h * 0.3),
                (int)(x1 + dir * size * 0.14), (int)(y0 - body_h * 0.2), 2, or_, og, ob, a);
}

// A thatched cottage in the storybook style: outlined walls, a straw roof with
// dithered shading, a door that can stand open, and windows that can glow.
static void book_cottage(RenderTarget *surface, double cx, double ground_y, double size,
                         double shift, double fade, Uint32 hash, int door_open, int window_glow) {
  Uint8 a = (Uint8)(255.0 * fade);
  double wall_h = size * 0.52, roof_h = size * 0.40, half_w = size * 0.60;
  int wl = (int)(cx - half_w), wr = (int)(cx + half_w);
  int wt = (int)(ground_y - wall_h), wb = (int)ground_y;
  // Walls with dithered shading: lit face, dithered toward the shadow colour.
  book_dither(surface, wl, wt, wr - wl, wb - wt, BOOK_WALL, BOOK_WALL_DARK, 0.35, shift, fade);
  book_outline_rect(surface, wl, wt, wr, wb, shift, fade);
  // Timber beams.
  Uint8 wr2, wg2, wb2;
  book_colour(BOOK_WOOD, shift, &wr2, &wg2, &wb2);
  thickLineRGBA(surface, wl, wt + (wb - wt) / 2, wr, wt + (wb - wt) / 2, 2, wr2, wg2, wb2, a);
  thickLineRGBA(surface, (int)(cx - half_w * 0.3), wt, (int)(cx - half_w * 0.3), wb, 2, wr2, wg2,
                wb2, a);
  // Roof: a thatched triangle with dithered texture strokes.
  Uint8 thr, thg, thb;
  book_colour(BOOK_THATCH, shift, &thr, &thg, &thb);
  filledTrigonRGBA(surface, wl - 3, wt, wr + 3, wt, (int)cx, (int)(wt - roof_h), thr, thg, thb, a);
  Uint8 tdr, tdg, tdb;
  book_colour(BOOK_THATCH_DARK, shift, &tdr, &tdg, &tdb);
  for (int stroke = 0; stroke < 8; stroke++) {
    double f = (stroke + 0.5) / 8.0;
    int sx = (int)(wl - 3 + f * (wr - wl + 6));
    int sy_top = (int)(wt - roof_h + f * roof_h * 0.9);
    lineRGBA(surface, sx, sy_top, sx, wt, tdr, tdg, tdb, a);
  }
  Uint8 or_, og, ob;
  book_colour(BOOK_OUTLINE, shift, &or_, &og, &ob);
  thickLineRGBA(surface, wl - 3, wt, (int)cx, (int)(wt - roof_h), 2, or_, og, ob, a);
  thickLineRGBA(surface, wr + 3, wt, (int)cx, (int)(wt - roof_h), 2, or_, og, ob, a);
  // Door: closed is a plank rectangle; open shows a dark interior with the
  // door swung to one side (2-frame animation).
  int dw = (int)(size * 0.16), dh = (int)(wall_h * 0.62);
  int dx0 = (int)(cx - dw / 2), dx1 = (int)(cx + dw / 2);
  int dy0 = wb - dh, dy1 = wb;
  if (door_open) {
    boxRGBA(surface, dx0, dy0, dx1, dy1, 30, 22, 18, a);
    filledTrigonRGBA(surface, dx1, dy0, dx1 + dw / 2, dy0 - 2, dx1 + dw / 2, dy1, wr2, wg2, wb2, a);
    lineRGBA(surface, dx1, dy0, dx1 + dw / 2, dy1, or_, og, ob, a);
  } else {
    boxRGBA(surface, dx0, dy0, dx1, dy1, wr2, wg2, wb2, a);
  }
  book_outline_rect(surface, dx0, dy0, dx1, dy1, shift, fade);
  // Windows: warm glow with a 2-frame flicker when lit.
  for (int side = -1; side <= 1; side += 2) {
    int wx0 = (int)(cx + side * half_w * 0.62 - size * 0.07);
    int wx1 = wx0 + (int)(size * 0.14);
    int wy0 = wt + (int)(wall_h * 0.22), wy1 = wy0 + (int)(wall_h * 0.30);
    if (window_glow) {
      Uint8 gr, gg, gb;
      book_colour(BOOK_WINDOW, shift, &gr, &gg, &gb);
      boxRGBA(surface, wx0, wy0, wx1, wy1, gr, gg, gb, a);
    } else {
      book_dither(surface, wx0, wy0, wx1 - wx0, wy1 - wy0, BOOK_WOOD, BOOK_OUTLINE, 0.5, shift,
                  fade);
    }
    book_outline_rect(surface, wx0, wy0, wx1, wy1, shift, fade);
  }
  (void)hash;
}

// A tree in the storybook style: outlined trunk, a dithered canopy blob.
static void book_tree(RenderTarget *surface, double cx, double ground_y, double size, double shift,
                      double fade) {
  Uint8 a = (Uint8)(255.0 * fade);
  Uint8 wr, wg, wb;
  book_colour(BOOK_WOOD, shift, &wr, &wg, &wb);
  thickLineRGBA(surface, (int)cx, (int)ground_y, (int)cx, (int)(ground_y - size * 0.5), 3, wr, wg,
                wb, a);
  int cr = (int)(size * 0.40) + 1;
  int cy = (int)(ground_y - size * 0.78);
  book_dither(surface, (int)(cx - cr), cy - cr, cr * 2, cr * 2, BOOK_GRASS_LIT, BOOK_GRASS_DARK,
              0.55, shift, fade);
  // Round the dithered square off with corner patches of the dark tone.
  Uint8 dr, dg, db;
  book_colour(BOOK_GRASS_DARK, shift, &dr, &dg, &db);
  int patch = cr / 2;
  filledCircleRGBA(surface, (int)(cx - cr + patch / 2), cy - cr + patch / 2, patch, dr, dg, db, a);
  filledCircleRGBA(surface, (int)(cx + cr - patch / 2), cy - cr + patch / 2, patch, dr, dg, db, a);
  filledCircleRGBA(surface, (int)(cx - cr + patch / 2), cy + cr - patch / 2, patch, dr, dg, db, a);
  filledCircleRGBA(surface, (int)(cx + cr - patch / 2), cy + cr - patch / 2, patch, dr, dg, db, a);
  Uint8 or_, og, ob;
  book_colour(BOOK_OUTLINE, shift, &or_, &og, &ob);
  circleRGBA(surface, (int)cx, cy, cr, or_, og, ob, a);
}

// The high-res text bar: a sunken status window with a typewriter message, a
// row of icon buttons (Look/Talk/Magic/Items) and the mouse cursor.
static void book_text_bar(RenderTarget *surface, int bar_y, int bar_h, double time, double shift,
                          double fade, const char *message, int cursor_icon) {
  int w = surface->w;
  Uint8 a = (Uint8)(255.0 * fade);
  // Bar background: dark walnut, finer texture than the play area.
  Uint8 wr, wg, wb;
  book_colour(BOOK_WOOD, shift, &wr, &wg, &wb);
  boxRGBA(surface, 0, bar_y, w - 1, bar_y + bar_h - 1, (Uint8)(wr * 0.55), (Uint8)(wg * 0.55),
          (Uint8)(wb * 0.55), a);
  boxRGBA(surface, 0, bar_y, w - 1, bar_y + 1, (Uint8)(wr * 0.9), (Uint8)(wg * 0.9),
          (Uint8)(wb * 0.9), a);
  boxRGBA(surface, 0, bar_y + bar_h - 2, w - 1, bar_y + bar_h - 1, 20, 14, 10, a);
  int pad = bar_h / 8;
  if (pad < 2) pad = 2;
  int panel_top = bar_y + pad, panel_bottom = bar_y + bar_h - pad;
  int panel_h = panel_bottom - panel_top;

  // Status window: a sunken panel with the typed message.
  int status_l = pad, status_r = (int)(w * 0.62);
  boxRGBA(surface, status_l, panel_top, status_r, panel_bottom, 24, 18, 14, a);
  rectangleRGBA(surface, status_l, panel_top, status_r, panel_bottom, 150, 118, 78, a);
  rectangleRGBA(surface, status_l + 1, panel_top + 1, status_r - 1, panel_bottom - 1, 60, 46, 32,
                a);
  // A fine 3x5 bitmap font, smaller than the old status line because the
  // messages are longer. Uppercase only.
  static const char *glyphs[26] = {
      "11110100011000111111100011000110001",  // A
      "11110100011000111110100011000111110",  // B
      "11110100001000010000100001000111110",  // C
      "11110100011000110001100011000111110",  // D
      "11111100001111011100100001000011111",  // E
      "11111100001111011100100001000010000",  // F
      "11110100001000010111100011000111111",  // G
      "10001100011000111111100011000110001",  // H
      "11100001000010000100001000010001110",  // I
      "00111000100001000010000100100100110",  // J
      "10010101001100011000010100011010001",  // K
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
  int cell = panel_h / 18;
  if (cell < 1) cell = 1;
  int glyph_w = cell * 4;
  int msg_len = (int)strlen(message);
  // Characters appear one by one; a block cursor blinks at the type point.
  int shown = (int)(time * 18.0);
  if (shown > msg_len) shown = msg_len;
  int text_x = status_l + pad;
  for (int i = 0; i < shown; i++) {
    char ch = message[i];
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch == ' ') {
      text_x += glyph_w;
      continue;
    }
    if (ch == '.') {
      boxRGBA(surface, text_x, panel_bottom - cell * 2, text_x + cell - 1,
              panel_bottom - cell - 1, 226, 208, 168, a);
      text_x += glyph_w;
      continue;
    }
    if (ch < 'A' || ch > 'Z') {
      text_x += glyph_w;
      continue;
    }
    const char *bits = glyphs[ch - 'A'];
    for (int row = 0; row < 7; row++) {
      for (int col = 0; col < 5; col++) {
        if (bits[row * 5 + col] != '1') continue;
        int px = text_x + col * cell * 4 / 5, py = panel_top + 2 + row * cell;
        if (px + cell > status_r - 2 || py + cell > panel_bottom - 2) continue;
        boxRGBA(surface, px, py, px + cell - 1, py + cell - 1, 226, 208, 168, a);
      }
    }
    text_x += glyph_w;
  }
  if (shown < msg_len && (int)(time * 3.0) & 1) {
    boxRGBA(surface, text_x, panel_top + 2, text_x + cell, panel_top + 2 + cell * 7, 226, 208, 168,
            a);
  }

  // Icon buttons on the right: Look (eye), Talk (bubble), Magic (star), Items
  // (pouch). The cursor hovers over `cursor_icon` (-1 for none).
  static const char *icon_names[4] = {"LOOK", "TALK", "MAGIC", "ITEMS"};
  int btn_l = (int)(w * 0.65), btn_r = w - pad;
  int btn_w = (btn_r - btn_l - 3 * pad) / 4;
  for (int btn = 0; btn < 4; btn++) {
    int bx = btn_l + btn * (btn_w + pad);
    int by0 = panel_top, by1 = panel_bottom;
    boxRGBA(surface, bx, by0, bx + btn_w, by1, 40, 30, 22, a);
    rectangleRGBA(surface, bx, by0, bx + btn_w, by1, 150, 118, 78, a);
    int bcx = bx + btn_w / 2, bcy = (by0 + by1) / 2 - cell / 2;
    int br = panel_h / 5;
    if (btn == 0) {
      // Look: an eye.
      filledEllipseRGBA(surface, bcx, bcy, br, br * 2 / 3, 190, 200, 170, a);
      filledCircleRGBA(surface, bcx, bcy, br / 3, 40, 34, 60, a);
      filledCircleRGBA(surface, bcx + br / 6, bcy - br / 6, br / 8, 240, 240, 240, a);
    } else if (btn == 1) {
      // Talk: a speech bubble.
      filledEllipseRGBA(surface, bcx, bcy - br / 5, br, br * 2 / 3, 226, 190, 120, a);
      filledTrigonRGBA(surface, bcx - br / 3, bcy + br / 4, bcx + br / 6, bcy + br / 4,
                       bcx - br / 4, bcy + br / 2, 226, 190, 120, a);
    } else if (btn == 2) {
      // Magic: a four-point star.
      for (int ray = 0; ray < 4; ray++) {
        double ang = ray * SCENE_PI / 2.0 + time * 0.6;
        thickLineRGBA(surface, bcx, bcy, (int)(bcx + cos(ang) * br), (int)(bcy + sin(ang) * br), 2,
                      180, 170, 230, a);
      }
      filledCircleRGBA(surface, bcx, bcy, br / 4, 250, 240, 180, a);
    } else {
      // Items: a pouch.
      filledEllipseRGBA(surface, bcx, bcy, br * 2 / 3, br * 3 / 4, 150, 110, 70, a);
      thickLineRGBA(surface, bcx - br / 3, bcy - br / 2, bcx + br / 3, bcy - br / 2, 2, 90, 66, 44,
                    a);
    }
    rectangleRGBA(surface, bx, by0, bx + btn_w, by1, 150, 118, 78, a);
    (void)icon_names;
  }

  // The mouse cursor: a classic pointer arrow over the chosen icon.
  if (cursor_icon >= 0 && cursor_icon < 4) {
    int cx_ = btn_l + cursor_icon * (btn_w + pad) + btn_w / 2 + btn_w / 6;
    int cy_ = panel_bottom;
    int ch_ = bar_h * 30 / 100;
    filledTrigonRGBA(surface, cx_, cy_, cx_, cy_ - ch_, cx_ + ch_ / 2, cy_ - ch_ / 2, 250, 250,
                     250, a);
    Uint8 or_, og, ob;
    book_colour(BOOK_OUTLINE, shift, &or_, &og, &ob);
    lineRGBA(surface, cx_, cy_, cx_, cy_ - ch_, or_, og, ob, a);
    lineRGBA(surface, cx_, cy_, cx_ + ch_ / 2, cy_ - ch_ / 2, or_, og, ob, a);
    lineRGBA(surface, cx_, cy_ - ch_, cx_ + ch_ / 2, cy_ - ch_ / 2, or_, og, ob, a);
  }
}

// The scripted cinematic: one continuous scrolling shot, four beats, 15 s.
static void draw_retro_cinematic(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                 Uint32 seed) {
  int w = surface->w, h = surface->h;
  double time = phase / 1000.0;
  if (time > 15.0) time = fmod(time, 15.0);  // the cinematic loops

  // Dual resolution: the play area is the chunky top half, the text bar the
  // fine bottom strip.
  int bar_h = h / 5;
  int world_h = h - bar_h;
  // The play area is drawn at low resolution and scaled up, so everything in
  // it is chunky by construction.
  int lo_w = 320, lo_h = 200;
  if (lo_h > world_h) lo_h = world_h;
  int lo_scale = world_h / lo_h;
  if (lo_scale < 1) lo_scale = 1;
  lo_w = w / lo_scale;
  lo_h = world_h / lo_scale;

  // Beat clock: 0-4 field, 4-8 village arrival, 8-12 door, 12-15 departure.
  double beat = time < 4.0 ? 0.0 : time < 8.0 ? 1.0 : time < 12.0 ? 2.0 : 3.0;

  // Global lighting: the palette shifts from day to dusk across the shot,
  // reaching full indigo by beat 4.
  double shift = smooth_step(0.0, 14.0, time);

  // The camera scrolls southeast the whole shot: world position of the
  // screen's top-left corner, in low-res pixels.
  double cam_x = time * 14.0;
  double cam_y = time * 7.0;

  // ---- The play area, drawn into a low-res surface then scaled up ----------
  SDL_Surface *lo_surf = SDL_CreateSurface(lo_w, lo_h, SDL_PIXELFORMAT_RGBA8888);
  if (!lo_surf) return;
  SDL_Renderer *lo_renderer = SDL_CreateSoftwareRenderer(lo_surf);
  RenderTarget lo_rt = {lo_renderer, lo_w, lo_h};

  // Sky band: the top of the play area, dithered from zenith to horizon.
  int sky_h = lo_h * 22 / 100;
  for (int band = 0; band < 6; band++) {
    int y0 = band * sky_h / 6, y1 = (band + 1) * sky_h / 6;
    double amount = 0.15 + band * 0.14;
    book_dither(&lo_rt, 0, y0, lo_w, y1 - y0, BOOK_SKY_LOW, BOOK_SKY_TOP, amount, shift, fade);
  }
  // The sun sinking: a plain disc, half hidden by the horizon.
  int sun_r = lo_h / 22;
  int sun_x = lo_w * 78 / 100, sun_y = sky_h;
  Uint8 sr, sg, sb;
  book_colour(BOOK_WINDOW, shift, &sr, &sg, &sb);
  filledCircleRGBA(&lo_rt, sun_x, sun_y, sun_r, sr, sg, sb, (Uint8)(255.0 * fade));
  Uint8 or_, og, ob;
  book_colour(BOOK_OUTLINE, shift, &or_, &og, &ob);
  circleRGBA(&lo_rt, sun_x, sun_y, sun_r, or_, og, ob, (Uint8)(255.0 * fade));

  // The coast: a water band below the sky, then the grass field.
  int water_h = lo_h * 10 / 100;
  Uint8 wr, wg, wb;
  book_colour(BOOK_WATER, shift, &wr, &wg, &wb);
  boxRGBA(&lo_rt, 0, sky_h, lo_w - 1, sky_h + water_h - 1, wr, wg, wb, (Uint8)(255.0 * fade));
  // A 2-frame ripple animation on the water: two rows of highlight dashes
  // that swap every half second.
  Uint8 hr, hg, hb;
  book_colour(BOOK_WATER_LIT, shift, &hr, &hg, &hb);
  int ripple_frame = (int)(time * 2.0) & 1;
  for (int dash = 0; dash < 10; dash++) {
    unsigned int hash = fx_hash(seed, 500 + dash);
    int dx = (int)((hash % lo_w) + (ripple_frame ? 3 : 0)) % lo_w;
    int dy = sky_h + 2 + (hash >> 8) % (water_h - 4 > 1 ? water_h - 4 : 1);
    boxRGBA(&lo_rt, dx, dy, dx + 4, dy, hr, hg, hb, (Uint8)(255.0 * fade));
  }

  // The grass field: dithered tiles in a diamond grid, scrolling with the
  // camera. The whole ground moves as one, so the scroll reads as camera work.
  double tile_w = 16.0, tile_h = 16.0;  // low-res tile size
  int ground_y0 = sky_h + water_h;
  Uint8 gr, gg, gb;
  book_colour(BOOK_GRASS_LIT, shift, &gr, &gg, &gb);
  boxRGBA(&lo_rt, 0, ground_y0, lo_w - 1, lo_h - 1, gr, gg, gb, (Uint8)(255.0 * fade));
  int cols = (int)(lo_w / tile_w) + 2;
  int rows = (int)((lo_h - ground_y0) / (tile_h / 2)) + 3;
  Uint8 dr, dg, db;
  book_colour(BOOK_GRASS_DARK, shift, &dr, &dg, &db);
  for (int row = 0; row < rows; row++) {
    double wy = ground_y0 + row * tile_h / 2.0 - fmod(cam_y, tile_h / 2.0);
    int wrow = (int)(cam_y / (tile_h / 2.0)) + row;
    double offset = (wrow & 1) ? tile_w / 2.0 : 0.0;
    for (int col = -1; col < cols; col++) {
      double wx = col * tile_w - fmod(cam_x, tile_w * 2.0) + offset;
      // Diamond tile: a subtle checker of the two grass tones, dithered at the
      // corners so the lattice reads as texture, never as a harlequin zigzag.
      int left = (int)wx, right = (int)(wx + tile_w);
      int top = (int)(wy - tile_h / 4.0), bottom = (int)(wy + tile_h / 4.0);
      int midx = (int)(wx + tile_w / 2), midy = (int)wy;
      filledTrigonRGBA(&lo_rt, left, midy, midx, top, midx, midy, gr, gg, gb,
                       (Uint8)(255.0 * fade));
      filledTrigonRGBA(&lo_rt, right, midy, midx, top, midx, midy, gr, gg, gb,
                       (Uint8)(255.0 * fade));
      filledTrigonRGBA(&lo_rt, left, midy, midx, bottom, midx, midy, dr, dg, db,
                       (Uint8)(255.0 * fade));
      filledTrigonRGBA(&lo_rt, right, midy, midx, bottom, midx, midy, dr, dg, db,
                       (Uint8)(255.0 * fade));
      // Soften the seam: a one-pixel dither line along the lit/dark boundary.
      if (tile_h >= 8) {
        lineRGBA(&lo_rt, left, midy, midx, bottom, (Uint8)((gr + dr) / 2), (Uint8)((gg + dg) / 2),
                 (Uint8)((gb + db) / 2), (Uint8)(255.0 * fade));
        lineRGBA(&lo_rt, right, midy, midx, bottom, (Uint8)((gr + dr) / 2), (Uint8)((gg + dg) / 2),
                 (Uint8)((gb + db) / 2), (Uint8)(255.0 * fade));
      }
    }
  }

  // The dirt path: a winding band across the field, scrolling with the camera.
  // Drawn as a series of path-coloured diamonds along a curve.
  Uint8 pr, pg, pb;
  book_colour(BOOK_PATH, shift, &pr, &pg, &pb);
  Uint8 pdr, pdg, pdb;
  book_colour(BOOK_PATH_DARK, shift, &pdr, &pdg, &pdb);
  for (int step = 0; step < 60; step++) {
    double u = step / 60.0;
    double px = u * lo_w * 1.6 - cam_x * 0.6;
    double py = ground_y0 + (lo_h - ground_y0) * (0.35 + 0.3 * sin(u * 4.0 + 1.2)) -
                fmod(cam_y, tile_h / 2.0) + cam_y * 0.0;
    if (px < -tile_w || px > lo_w + tile_w) continue;
    int half = (int)(tile_w * 0.42);
    filledEllipseRGBA(&lo_rt, (int)px, (int)py, half, half / 2, pr, pg, pb, (Uint8)(255.0 * fade));
    filledEllipseRGBA(&lo_rt, (int)(px + half / 3), (int)(py + half / 4), half / 3, half / 6, pdr,
                      pdg, pdb, (Uint8)(255.0 * fade));
  }

  // The pond on the left: a rounded water patch with the same 2-frame ripple.
  double pond_x = lo_w * 0.16 - fmod(cam_x, lo_w * 0.9);
  double pond_y = ground_y0 + (lo_h - ground_y0) * 0.45;
  if (pond_x > -lo_w * 0.2 && pond_x < lo_w * 0.5) {
    int prx = (int)pond_x, pry = (int)pond_y, prr = lo_h / 14;
    filledEllipseRGBA(&lo_rt, prx, pry, prr * 2, prr, wr, wg, wb, (Uint8)(255.0 * fade));
    circleRGBA(&lo_rt, prx, pry, prr * 2, or_, og, ob, (Uint8)(255.0 * fade));
    for (int ring = 0; ring < 2; ring++) {
      int rr = prr * (ripple_frame ? 2 + ring : 1 + ring) / 2;
      ellipseRGBA(&lo_rt, prx, pry, rr * 2, rr, hr, hg, hb, (Uint8)(200.0 * fade));
    }
  }

  // World objects: cottages and trees live at fixed world positions; the
  // camera scroll carries them across the screen.
  // The village sits ahead along the path; it enters the frame during beat 2.
  double village_world_x = lo_w * 1.15;
  for (int house = 0; house < 3; house++) {
    double hx = village_world_x + house * tile_w * 2.2 - cam_x;
    double hy = ground_y0 + (lo_h - ground_y0) * (0.52 + house * 0.10);
    if (hx < -tile_w * 3 || hx > lo_w + tile_w * 3) continue;
    int door_open = beat >= 2 && house == 0 && time >= 9.0;
    int window_glow = beat >= 3 || (beat == 2 && time >= 10.0);
    book_cottage(&lo_rt, hx, hy, tile_h * 2.4, shift, fade, seed + house, door_open, window_glow);
  }
  // Scattered trees, fixed in the world.
  for (int tree = 0; tree < 8; tree++) {
    unsigned int hash = fx_hash(seed, 3000 + tree);
    double tx = (hash % 2000) / 1000.0 * lo_w * 1.8 - cam_x * 0.9;
    double ty = ground_y0 + (lo_h - ground_y0) * (0.4 + ((hash >> 10) % 100) / 250.0);
    if (tx < -tile_w * 2 || tx > lo_w + tile_w * 2) continue;
    book_tree(&lo_rt, tx, ty, tile_h * 1.8, shift, fade);
  }

  // The knight walks the path. During beats 2-3 he stands at the cottage door;
  // in beat 4 he turns north (up the screen) and the camera follows.
  double knight_x, knight_y;
  int knight_dir = 1;
  double knight_step = time * 6.0;
  if (beat == 0) {
    knight_x = lo_w * 0.30 + time * 10.0;
    knight_y = ground_y0 + (lo_h - ground_y0) * 0.62;
  } else if (beat == 1) {
    // He stops at the village edge.
    knight_x = lo_w * 0.52;
    knight_y = ground_y0 + (lo_h - ground_y0) * 0.66;
    knight_step = 0.0;
  } else if (beat == 2) {
    // At the nearest cottage door, facing it.
    knight_x = village_world_x - cam_x - tile_w * 1.6;
    knight_y = ground_y0 + (lo_h - ground_y0) * 0.60;
    knight_dir = -1;
    knight_step = 0.0;
  } else {
    // Turned north, walking up the screen as the camera follows.
    knight_x = village_world_x - cam_x - tile_w * 1.6;
    knight_y = ground_y0 + (lo_h - ground_y0) * (0.60 - (time - 12.0) * 0.05);
    knight_step = time * 6.0;
  }
  // A tinted shadow under the knight, longer as the light falls.
  int shadow_len = (int)(tile_w * (0.5 + shift * 0.8));
  Uint8 shr, shg, shb;
  book_colour(BOOK_GRASS_DARK, shift, &shr, &shg, &shb);
  filledEllipseRGBA(&lo_rt, (int)(knight_x + shadow_len / 3), (int)(knight_y + 1), shadow_len / 2,
                    lo_h / 90 + 1, shr, shg, shb, (Uint8)(150.0 * fade));
  book_knight(&lo_rt, knight_x, knight_y, tile_h * 2.0, knight_dir, knight_step, shift, fade);

  // The villager steps out of the open door during beat 3.
  if (beat == 2 && time >= 9.5) {
    double vx = village_world_x - cam_x + tile_w * 0.4;
    double vy = ground_y0 + (lo_h - ground_y0) * 0.58;
    book_villager(&lo_rt, vx, vy, tile_h * 1.7, -1, time, shift, fade);
  }

  // ---- Scale the low-res play area up onto the real surface ----------------
  // The software renderer buffers its draws; flush them into the surface
  // before it is read.
  SDL_RenderPresent(lo_renderer);
  // Nearest-neighbour scaling, the way the Amiga stretched its low-res play
  // field: one low-res pixel becomes a solid lo_scale x lo_scale block.
  if (getenv("CINE_DEBUG")) SDL_SaveBMP(lo_surf, "/tmp/cine_lo.bmp");
  const SDL_PixelFormatDetails *lo_fmt = SDL_GetPixelFormatDetails(lo_surf->format);
  SDL_Texture *lo_tex = SDL_CreateTextureFromSurface(surface->renderer, lo_surf);
  SDL_DestroySurface(lo_surf);
  if (!lo_tex) {
    SDL_DestroyRenderer(lo_renderer);
    return;
  }
  SDL_SetTextureScaleMode(lo_tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(lo_tex, SDL_BLENDMODE_NONE);
  // The fade is applied by modulating the texture's colour toward black.
  SDL_SetTextureColorMod(lo_tex, (Uint8)(255.0 * fade), (Uint8)(255.0 * fade),
                         (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)lo_w, (float)lo_h};
  SDL_FRect dst_f = {0, 0, (float)w, (float)world_h};
  SDL_RenderTexture(surface->renderer, lo_tex, &src_f, &dst_f);
  SDL_DestroyTexture(lo_tex);
  SDL_DestroyRenderer(lo_renderer);
  (void)lo_fmt;

  // ---- The high-res text bar ------------------------------------------------
  const char *message;
  int cursor_icon;
  if (beat == 0) {
    message = "";
    cursor_icon = -1;
  } else if (beat == 1) {
    message = "The hero approaches the town of Tambry.";
    cursor_icon = 0;  // Look
  } else if (beat == 2) {
    message = "The road to the castle is closed. The goblins have taken the bridge.";
    cursor_icon = 1;  // Talk
  } else {
    message = "The hero sets out to find another way.";
    cursor_icon = -1;
  }
  // The message timer restarts with each beat, so the text types out fresh.
  double beat_start = beat == 0 ? 0.0 : beat == 1 ? 4.0 : beat == 2 ? 8.0 : 12.0;
  book_text_bar(surface, world_h, bar_h, time - beat_start, shift, fade, message, cursor_icon);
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
