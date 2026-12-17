#include "scene_gallery.h"
#include "gfx_primitives.h"

/*
 * Retro gallery: whole-screen homages to classic games, drawn as one scene per
 * kind. Kinds 0 and 1 are reference scenes in the older Amiga EHB-palette
 * style — The Faery Tale Adventure island and the Twilight Approach to Tambry
 * — kept as a base to build from and likely to be removed eventually. Kind 2
 * begins the going-forward style: a CPU-side 320x200 indexed framebuffer,
 * dithered shading and a palette matched to the real game's screenshots in
 * dev/captures/faery/. Later kinds are appended at the end so existing kind
 * numbers never move.
 *
 * Scenes are pure functions of (kind, phase, scale, fade, seed) like the other
 * galleries, so the offscreen harnesses and -sweep work unchanged.
 */

enum { RETRO_FAERY_TALE = 0, RETRO_TAMBRY = 1, RETRO_CINEMATIC = 2 };
#define RETRO_KIND_COUNT 3

/* Length of one retro kind in milliseconds. The two reference scenes run for
   40 s, the scripted cinematic plays its scripted 90 s length, and kinds added
   later default to the retro type length until they get an entry here. */
Uint32 retro_kind_duration_ms(int kind) {
  static const Uint32 durations[] = {40000, 40000, 90000};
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
      // Keep the interior dry: land is floored toward the centre so noise dips
      // there can no longer open an inland lake. Water is confined to the rim,
      // where the mask falls away.
      double floor = (edge - 0.55) * 1.4;
      if (floor > 0.0 && e < floor) e = floor;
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
 * greens darken. New scenes start from kind 2's framebuffer style instead.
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

  // The hero wanders the whole field on a slow figure-eight rather than trudging
  // once across the bottom: he roams wide and up into the visible grass on either
  // side of the clock cards, dipping behind them now and then. The walk cycle
  // follows his actual motion, so he faces where he is going.
  double roam = time * 0.05;  // one big loop every ~125 s
  double ax = sin(roam * SCENE_TAU);
  double ay = sin(roam * SCENE_TAU * 2.0 + 0.7);
  double hero_x = w * (0.5 + 0.34 * ax);
  double hero_y = world_h * (0.62 + 0.18 * ay);  // grass spans 0.27..1.0
  double hero_dir = cos(roam * SCENE_TAU) >= 0 ? 1 : -1;
  tambry_hero(surface, hero_x, hero_y, scale * 0.065, hero_dir, time * 7.0, shade, fade);

  // Sunset light: a warm wash over the world that strengthens as the sun sets,
  // then a dimming blue as night kicks in.
  boxRGBA(surface, 0, 0, w - 1, world_h - 1, 200, 120, 60, (Uint8)(38.0 * sunset * fade));
  boxRGBA(surface, 0, 0, w - 1, world_h - 1, 20, 24, 70, (Uint8)(70.0 * night * fade));
}

/*
 * Kind 2: The Hero Arrives at Tambry at Dusk — a scripted cinematic in the
 * going-forward art style, built the way an Amiga game actually drew its
 * screen: a CPU-side 320x200 framebuffer of indexed palette colours, uploaded
 * each frame and stretched to the window with nearest-neighbour scaling. The
 * palette is matched to the real game's screenshots: vivid speckled grass,
 * thatch, red-tile and slate roofs, stone grey and parchment tan, with 2x2
 * dithered shading, no gradients, no anti-aliasing, no 3D.
 *
 * One continuous shot down a straight cobbled road of about 90 s, six beats,
 * narrated to the player as "you":
 *
 *   0-14 s   morning: you walk out of your home village of Tambry, whose
 *            crowded cottages line the road and the lane; the sky is pale blue.
 *  14-28 s   you follow the old stone road north; trees line the verges, the
 *            smoke of the roadside cottages drifts up, and you cross a creek on
 *            a plank bridge; the sky warms.
 *  28-44 s   you walk the last few steps off the road and stop to chat: you
 *            stand planted at the cottage door facing the waving villager; the
 *            bar reads "The road to the castle is closed. The goblins have
 *            taken the bridge."
 *  44-60 s   the second exchange: ""Then you must find another way north." The
 *            villager points the way." You stay planted, idle-frame.
 *  60-76 s   you turn back to the road and walk on past a felled-log
 *            barricade blocking the north road, its crossed-planks sign
 *            leaning on the cobbles; the sky deepens to indigo, the windows of
 *            the cottages glow and a castle silhouette rises on the horizon.
 *  76-90 s   out into the night: stars appear, the field darkens, and the bar
 *            reads "Somewhere to the north, past the dark water, the goblins
 *            wait."
 *
 * Props appear the instant their whole silhouette fits on the ground, fully
 * formed right on the horizon. Buildings clip at the top of the water band
 * (CINE_POP_Y) so they appear high on the horizon; trees clip a few rows lower
 * (CINE_POP_Y_T) so their crowns clear the water. Nothing intrudes into the
 * sky, and props are not culled
 * until they have slid entirely behind the bottom bar, so they move off the
 * bottom of the screen rather than vanishing partway down it.
 * There is deliberate variety: three tree silhouettes (round broadleaf, tiered
 * fir, stately elm) and three building styles (cream thatch cottage, red-tiled
 * townhouse, grey slate stone building), cycled along the route. Trees stand in
 * fixed outer lanes at a depth spacing greater than a tree's height, and
 * cottages in inner bands at a depth spacing greater than their height, so
 * trees never touch trees and cottages never touch cottages; cottages draw
 * after trees so a building hides foliage behind it.
 *
 * The world is dressed: a scenic creek crosses the road on a plank bridge, and
 * the verges carry rocks, shrubs, tree stumps, mud patches, wildflower clusters
 * and grass tufts on a fixed lattice, with a bee buzzing past by day. The
 * horizon is softened by a dithered haze band and a pale shore strip.
 *
 * The bottom bar is laid out like the reference screens: a parchment text panel,
 * a two-column grid of blue and green verb buttons, and a stone compass rose.
 * The compass needle is live: it turns with the
 * heading the hero faces (north along the road, east at the door, sweeping back
 * as he leaves). Text lives only in the parchment panel, drawn from a hardcoded
 * 5x7 bitmap font. Lighting is a palette swap, not per-pixel interpolation.
 */

// The 320x200 logical screen, plus the bottom text bar and the top sky band in
// logical pixels. The bar is tall enough to hold the parchment panel, the
// action-button grid and the stone compass rose, like the reference
// screens. CINE_POP_Y is the line buildings pop in at and clip against, and
// CINE_POP_Y_T the line trees use. Buildings reach the very top of the sky band
// so they straddle the horizon; trees pop a little lower so their crowns clear
// the top of the sky. One enum so the derived play-area height can
// subtract from these.
enum {
  CINE_W = 320, CINE_H = 200, CINE_BAR_H = 44, CINE_SKY_H = 20, CINE_POP_Y = 2,
  CINE_POP_Y_T = 12
};
// The play area between them.
enum { CINE_PLAY_H = CINE_H - CINE_BAR_H };

// The 64-colour palette, matched to the reference screenshots: vivid grass
// green with light speckle, straw roofs, grey stone, parchment UI. Every
// pixel on screen indexes into this table.
static Uint32 cine_palette[96];
enum {
  CP_BLACK, CP_WHITE, CP_OUTLINE, CP_OUTLINE_SOFT,
  CP_SKY_DAY, CP_SKY_DAY_LOW, CP_SKY_AMBER, CP_SKY_AMBER_LOW,
  CP_SKY_INDIGO, CP_SKY_INDIGO_LOW,
  CP_GRASS, CP_GRASS_SPECK, CP_GRASS_DARK, CP_GRASS_SHADOW,
  CP_PATH, CP_PATH_DARK, CP_PATH_EDGE,
  CP_WATER, CP_WATER_LIT, CP_WATER_DARK,
  CP_ROOF, CP_ROOF_LIT, CP_ROOF_DARK, CP_ROOF_LINE,
  CP_ROOF_RED, CP_ROOF_RED_LIT, CP_ROOF_RED_DARK,
  CP_WALL, CP_WALL_LIT, CP_WALL_DARK,
  CP_WOOD, CP_WOOD_DARK, CP_DOOR,
  CP_WINDOW_DAY, CP_WINDOW_GLOW, CP_WINDOW_GLOW_DIM,
  CP_SHIRT, CP_SHIRT_DARK, CP_PANTS, CP_BOOTS,
  CP_SKIN, CP_SKIN_DARK, CP_HAIR,
  CP_STONE, CP_STONE_LIT, CP_STONE_DARK, CP_STONE_FAR,
  CP_TEXT, CP_TEXT_DIM, CP_PARCH, CP_PARCH_EDGE, CP_PARCH_SHADOW,
  CP_FLOWER_RED, CP_FLOWER_YELLOW, CP_FLOWER_BLUE, CP_FLOWER_PINK, CP_BEE_GOLD,
  CP_MENU_BLUE, CP_MENU_GREEN, CP_MENU_TEXT,
  CP_CASTLE_NEAR, CP_CASTLE_MID, CP_CASTLE_FAR, CP_CASTLE_TRIM,
  CP_SUN, CP_SUN_CORE, CP_MOON, CP_WORM, CP_CAT,
  CP_COUNT
};

static void cine_build_palette(void) {
  static const Uint8 rgb[CP_COUNT][3] = {
      {16, 12, 10},    {238, 230, 210}, {40, 28, 22},    {70, 52, 42},
      {126, 168, 208}, {168, 190, 186}, {216, 138, 62},  {238, 172, 88},
      {52, 44, 88},    {84, 66, 104},
      {36, 168, 44},   {88, 208, 96},   {24, 120, 32},   {16, 84, 24},
      {168, 120, 72},  {128, 88, 52},   {96, 64, 38},
      {70, 120, 160},  {150, 200, 220}, {44, 76, 100},
      {224, 188, 132}, {240, 212, 160}, {140, 84, 44},  {176, 124, 68},
      {176, 74, 56},   {212, 104, 78},  {120, 46, 36},
      {226, 196, 148}, {244, 220, 176}, {176, 144, 104},
      {116, 78, 46},   {88, 58, 34},    {96, 64, 38},
      {188, 168, 120}, {255, 224, 120}, {196, 164, 92},
      {208, 56, 40},   {160, 40, 30},   {88, 88, 96},    {224, 128, 40},
      {226, 186, 148}, {196, 152, 116}, {40, 28, 24},
      {148, 146, 140}, {188, 186, 180}, {104, 102, 98}, {64, 62, 62},
      {40, 28, 22},    {120, 108, 92},  {232, 214, 178}, {188, 148, 96}, {148, 108, 64},
      {226, 84, 96},  {246, 220, 90},   {110, 140, 236}, {240, 150, 190}, {246, 196, 60},
      {40, 72, 200},   {40, 152, 72},   {255, 255, 255},
      {96, 94, 92}, {62, 60, 64},    {32, 30, 38},     {120, 118, 114},
      {255, 210, 70}, {255, 244, 170}, {238, 226, 166}, {240, 150, 170}, {46, 44, 54},
  };
  for (int i = 0; i < CP_COUNT; i++) {
    /* SDL_PIXELFORMAT_RGBA8888 reads the uint32 as (R<<24)|(G<<16)|(B<<8)|A. */
    cine_palette[i] = ((Uint32)rgb[i][0] << 24) | ((Uint32)rgb[i][1] << 16) |
                      ((Uint32)rgb[i][2] << 8) | 0xffu;
  }
}

// The framebuffer: one uint32_t RGBA8888 pixel per logical screen pixel.
static Uint32 cine_framebuffer[CINE_W * CINE_H];

// A horizontal clip line: while drawing world props this is set to the pop-in
// line, so trees and cottages appear fully formed just above the horizon and
// their tops never intrude into the sky. 0 means no clip.
static int cine_clip_y0 = 0;

static inline void cine_put(int x, int y, int index) {
  if (x < 0 || x >= CINE_W || y < 0 || y >= CINE_H || y < cine_clip_y0) return;
  cine_framebuffer[y * CINE_W + x] = cine_palette[index];
}

static inline void cine_fill(int x, int y, int w, int h, int index) {
  for (int dy = 0; dy < h; dy++) {
    for (int dx = 0; dx < w; dx++) cine_put(x + dx, y + dy, index);
  }
}

// True if a prop standing at world depth d (its feet row) and spanning screen
// columns x0..x1 would be planted in one of the two rivers, so it can be
// skipped. The creek (depth 110) runs the whole width; the north moat (depth
// 470) runs only the road, so off-road props may sit beside it.
static int cine_in_river(double d, int x0, int x1) {
  (void)x0; (void)x1;
  double dc = d - 110.0;
  if (dc > -9.0 && dc < 9.0) return 1;
  double dm = d - 470.0;
  if (dm > -10.0 && dm < 10.0) return 1;  // the moat spans the whole width too
  return 0;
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

// The cinematic's UI face: the original hand-placed 5x7 bitmap, ASCII 32-127,
// restored verbatim (messed-up g and y and all). cine_glyph() renders it at 3x
// and filters it down into the 6x7 cell, so the type fits the panel better.
#include "../dev/tools/cine_font_5x7.inc"

// Draw one glyph of the original 5x7 face at logical pixel (x, y), crisp as
// designed. ASCII 32-127, low 5 bits = columns, 0x10 = leftmost.
static void cine_glyph(int x, int y, char ch, int colour) {
  if (ch < 32 || ch > 126) ch = '?';
  const Uint8 *rows = cine_font[ch - 32];
  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < 5; col++) {
      if (rows[row] & (0x10 >> col)) cine_put(x + col, y + row, colour);
    }
  }
}

// The hero: a front-view figure like the reference sprite — red tunic, dark
// hair, grey trousers, tan boots, and a short sword at his side. 12x24, two
// walk frames.
static void cine_hero(int x, int y, int frame, const int *palette) {
  // O = outline, H = hair, S = skin, R = shirt, P = pants, B = boots.
  enum { _ = 0, O = 1, H = 2, S = 3, R = 4, P = 5, B = 6 };
  static const Uint8 frames[2][24][12] = {
      {
          {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, O, H, H, H, O, 0, 0, 0},
          {0, 0, 0, 0, O, H, H, H, O, 0, 0, 0},
          {0, 0, 0, 0, O, H, S, S, O, 0, 0, 0},
          {0, 0, 0, 0, O, S, S, S, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, S, S, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, O, O, R, R, R, O, O, 0, 0},
          {0, 0, O, R, R, R, R, R, R, R, O, 0},
          {0, 0, O, R, R, R, R, R, R, R, O, 0},
          {0, 0, O, S, R, R, R, R, R, S, O, 0},
          {0, 0, 0, O, S, R, R, R, S, O, 0, 0},
          {0, 0, 0, 0, O, R, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, O, R, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, O, R, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, O, P, O, 0, 0},
          {0, 0, 0, 0, 0, O, P, O, P, O, 0, 0},
          {0, 0, 0, 0, 0, O, P, O, P, O, 0, 0},
          {0, 0, 0, 0, 0, O, P, O, P, O, 0, 0},
          {0, 0, 0, 0, 0, O, B, O, B, O, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, O, O, 0, 0},
      },
      {
          {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, 0, O, H, H, H, O, 0, 0, 0},
          {0, 0, 0, 0, O, H, H, H, O, 0, 0, 0},
          {0, 0, 0, 0, O, H, S, S, O, 0, 0, 0},
          {0, 0, 0, 0, O, S, S, S, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, S, S, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0},
          {0, 0, 0, O, O, R, R, R, O, O, 0, 0},
          {0, 0, O, R, R, R, R, R, R, R, O, 0},
          {0, 0, O, R, R, R, R, R, R, R, O, 0},
          {0, 0, O, S, R, R, R, R, R, S, O, 0},
          {0, 0, 0, O, S, R, R, R, S, O, 0, 0},
          {0, 0, 0, 0, O, R, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, O, R, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, O, R, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, R, R, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, P, P, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, B, B, O, 0, 0, 0},
          {0, 0, 0, 0, 0, O, O, O, O, O, 0, 0},
      },
  };
  static const int slots[] = {0, CP_OUTLINE, CP_HAIR, CP_SKIN, CP_SHIRT, CP_PANTS, CP_BOOTS};
  for (int row = 0; row < 24; row++) {
    for (int col = 0; col < 12; col++) {
      int slot = frames[frame][row][col];
      if (!slot) continue;
      cine_put(x + col, y + row, palette ? palette[slots[slot]] : slots[slot]);
    }
  }
  // A black belt at the waist, one row of the tunic plus the hips, with a
  // small brass buckle at the centre like the sword guard.
  cine_fill(x + 5, y + 14, 3, 1, CP_BLACK);
  cine_fill(x + 6, y + 15, 2, 1, CP_BLACK);
  cine_put(x + 6, y + 14, palette ? palette[CP_WINDOW_GLOW] : CP_WINDOW_GLOW);
  // The sword he carries point-down at his left side. A wide brass crossguard,
  // a pommel and a two-pixel steel blade with a bright edge and a dark back are
  // what make it read as a weapon rather than a walking stick. Drawn after the
  // body so it sits out from him, and outlined so it separates from the grass.
  int gold = palette ? palette[CP_WINDOW_GLOW] : CP_WINDOW_GLOW;
  int steel = palette ? palette[CP_WHITE] : CP_WHITE;
  int back = palette ? palette[CP_STONE] : CP_STONE;
  int gripc = palette ? palette[CP_WOOD] : CP_WOOD;
  int sx = x + 12;  // hangs just off his left side
  // Pommel, grip and the guard plate under the grip.
  cine_put(sx, y + 6, gold);
  cine_put(sx, y + 7, gripc);
  cine_put(sx, y + 8, gripc);
  // Crossguard: a broad brass bar with dark tips, the clearest sword signal.
  for (int c = sx - 2; c <= sx + 2; c++) cine_put(c, y + 9, gold);
  cine_put(sx - 2, y + 9, CP_OUTLINE);
  cine_put(sx + 2, y + 9, CP_OUTLINE);
  // Blade: two pixels wide, a bright steel edge and a shaded back, tapering to
  // a point, with a dark outline on the outer side.
  for (int i = 0; i < 9; i++) {
    int by = y + 10 + i;
    cine_put(sx, by, steel);
    cine_put(sx + 1, by, back);
    cine_put(sx + 2, by, CP_OUTLINE);
  }
  // The point: the blade narrows to one bright pixel, then an outline tip.
  cine_put(sx, y + 19, steel);
  cine_put(sx + 1, y + 19, CP_OUTLINE);
  cine_put(sx, y + 20, CP_OUTLINE);
}

// The villager: a smaller figure in a tan tunic, one arm raised in greeting.
static void cine_villager(int x, int y, double t) {
  // O = outline, H = hair, S = skin, U = tunic, P = pants, B = boots.
  enum { _ = 0, O = 1, H = 2, S = 3, U = 4, P = 5, B = 6 };
  static const Uint8 map[20][10] = {
      {0, 0, 0, 0, O, O, O, 0, 0, 0},
      {0, 0, 0, O, H, H, H, O, 0, 0},
      {0, 0, 0, O, H, S, S, O, 0, 0},
      {0, 0, 0, 0, O, S, S, O, 0, 0},
      {0, 0, 0, 0, O, O, O, 0, 0, 0},
      {0, 0, O, O, U, U, U, O, O, 0},
      {0, O, U, U, U, U, U, U, O, 0},
      {0, O, U, U, U, U, U, U, O, 0},
      {0, O, U, O, U, U, U, O, O, 0},
      {0, O, S, O, U, U, U, O, S, 0},
      {0, 0, O, O, O, U, U, O, O, 0},
      {0, 0, 0, O, P, P, P, P, O, 0},
      {0, 0, 0, O, P, P, P, P, O, 0},
      {0, 0, 0, O, P, O, O, P, O, 0},
      {0, 0, 0, O, P, O, O, P, O, 0},
      {0, 0, 0, O, P, O, O, P, O, 0},
      {0, 0, O, B, B, O, B, B, O, 0},
      {0, 0, O, O, O, O, O, O, O, 0},
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  };
  static const int slots[] = {0, CP_OUTLINE, CP_HAIR, CP_SKIN, CP_PATH, CP_PANTS, CP_BOOTS};
  int wave = (int)(t * 2.0) & 1;  // the greeting arm bobs
  for (int row = 0; row < 20; row++) {
    for (int col = 0; col < 10; col++) {
      int slot = map[row][col];
      if (!slot) continue;
      // The raised arm: skip the low left-arm pixels on wave frames and raise it.
      if (wave && row >= 6 && row <= 9 && col <= 2) continue;
      cine_put(x + col, y + row, slots[slot]);
    }
  }
  if (wave) {
    // The arm up: a sleeve of tunic with a skin hand at the top, waving.
    cine_put(x + 1, y + 6, CP_PATH);
    cine_put(x + 1, y + 5, CP_PATH);
    cine_put(x + 1, y + 4, CP_SKIN);  // hand
    cine_put(x, y + 4, CP_SKIN);
    cine_put(x, y + 3, CP_SKIN);
  }
}

// A cottage in the reference style. The roof is a big flat rectangle seen from
// above; below it the front slope is a stack of horizontal rows, and the wall
// shows only as a thin strip with the door. `style` picks the look: 0 is the
// cream thatched waffle cottage of the road scenes, 1 a red-tiled townhouse
// with vertical tile ribs (like the city of Marhe), and 2 a taller stone
// building with a flat grey slate roof and two rows of windows. When smoke is
// set, a chimney puffs a thin column of grey that drifts up and fades.
static void cine_cottage(int x, int y, int w, int h, int door_open, int window_glow, int smoke,
                         int style) {
  // The waffle roof takes most of the footprint; a short shingle slope and a
  // thin wall fill the rest.
  int roof_h = style == 2 ? h * 3 / 8 : h * 5 / 8;
  int shingle_h = style == 2 ? h * 1 / 8 : h * 2 / 8;
  int wall_h = h - roof_h - shingle_h;
  // Roof colours per style.
  int rbase = style == 1 ? CP_ROOF_RED : style == 2 ? CP_STONE : CP_ROOF;
  int rline = style == 1 ? CP_ROOF_RED_DARK : style == 2 ? CP_STONE_DARK : CP_ROOF_LINE;
  int rlit = style == 1 ? CP_ROOF_RED_LIT : style == 2 ? CP_STONE_LIT : CP_ROOF_LIT;
  int rdark = style == 1 ? CP_ROOF_RED_DARK : style == 2 ? CP_STONE_DARK : CP_ROOF_DARK;
  // Back ridge: a dark bar along the top edge of the roof.
  cine_fill(x, y, 2 + w - 2, 2, rdark);
  // Roof field.
  cine_fill(x, y + 2, w, roof_h - 2, rbase);
  if (style == 1) {
    // Red tiles: vertical ribs every 4 px and two horizontal course lines.
    for (int px = 0; px < w; px += 4) cine_fill(x + px, y + 2, 1, roof_h - 2, rline);
    for (int py = 4; py < roof_h; py += 7) cine_fill(x, y + py, w, 1, rline);
    for (int px = 2; px < w; px += 4) cine_put(x + px, y + 3, rlit);
  } else if (style == 2) {
    // Slate: a sparse grid of large grey flags.
    for (int py = 2; py < roof_h; py += 9) cine_fill(x, y + py, w, 1, rline);
    for (int px = 0; px < w; px += 11) cine_fill(x + px, y + 2, 1, roof_h - 2, rline);
    for (int py = 3; py < roof_h; py += 9)
      for (int px = 1; px < w; px += 11) cine_put(x + px, y + py, rlit);
  } else {
    // Thatch waffle: brown lines every 7 px across and 6 px down.
    for (int py = 2; py < roof_h; py += 6) cine_fill(x, y + py, w, 1, rline);
    for (int px = 0; px < w; px += 7) cine_fill(x + px, y + 2, 1, roof_h - 2, rline);
    for (int py = 3; py < roof_h; py += 6)
      for (int px = 1; px < w; px += 7) cine_put(x + px, y + py, rlit);
  }
  // Front slope: stacked rows of dark tiles/shingles, each row offset so they
  // read as overlapping.
  int sy = y + roof_h;
  for (int row = 0; row < shingle_h; row++) {
    cine_fill(x, sy + row, w, 1, rdark);
    int off = (row & 1) ? 2 : 0;
    for (int px = off; px < w; px += 4) cine_fill(x + px, sy + row, 2, 1, rline);
  }
  // Roof outline.
  for (int dx = 0; dx < w; dx++) {
    cine_put(x + dx, y, CP_OUTLINE);
    cine_put(x + dx, sy + shingle_h - 1, CP_OUTLINE);
  }
  for (int dy = 0; dy < roof_h + shingle_h; dy++) {
    cine_put(x, y + dy, CP_OUTLINE);
    cine_put(x + w - 1, y + dy, CP_OUTLINE);
  }
  // Front wall strip: plaster with a timber beam along its top. The stone
  // building uses a grey wall and no beam.
  int wy = sy + shingle_h;
  cine_fill(x, wy, w, wall_h, style == 2 ? CP_STONE : CP_WALL);
  if (style != 2) cine_fill(x, wy, w, 1, CP_WOOD);
  // Door: closed is planks; open shows a dark interior with the door swung out.
  int dw = w / 4, dh = wall_h;
  int dx0 = x + w / 2 - dw / 2, dy0 = wy;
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
  // Windows: dark by day, warm glow with a 2-frame flicker at night. The stone
  // building carries two rows of them, the cottages one.
  int ww = w / 6, wh = style == 2 ? wall_h / 4 : wall_h * 2 / 3;
  int rows = style == 2 ? 2 : 1;
  for (int row = 0; row < rows; row++) {
    for (int side = 0; side < 2; side++) {
      int wx = side ? x + w - ww - 2 : x + 2;
      int wyy = style == 2 ? wy + 2 + row * (wh + 2) : wy + (wall_h - wh) / 2;
      cine_fill(wx, wyy, ww, wh, window_glow ? CP_WINDOW_GLOW : CP_WINDOW_DAY);
      if (window_glow && ((int)(SDL_GetTicks() / 250.0) & 1)) {
        cine_fill(wx + ww / 2, wyy + wh / 2, ww / 2, wh / 2, CP_WINDOW_GLOW_DIM);
      }
      for (int dy = 0; dy < wh; dy++) {
        cine_put(wx, wyy + dy, CP_OUTLINE);
        cine_put(wx + ww - 1, wyy + dy, CP_OUTLINE);
      }
      for (int dx = 0; dx < ww; dx++) {
        cine_put(wx + dx, wyy, CP_OUTLINE);
        cine_put(wx + dx, wyy + wh - 1, CP_OUTLINE);
      }
    }
  }
  // Chimney on the back-left of the roof, puffing a column of smoke that rises,
  // sways in the wind and fades out. The plume is animated: the sway phase and
  // the puff spacing advance with the clock, so the column visibly wobbles and
  // billows rather than standing still. The smoke rides with the cottage and
  // slides off the bottom of the screen behind the bar.
  if (smoke) {
    int chx = x + 6, chy = y + 1;
    cine_fill(chx, chy - 5, 4, 6, CP_WALL_DARK);
    cine_fill(chx, chy - 5, 4, 1, CP_STONE_LIT);
    unsigned int ft = SDL_GetTicks() / 160u;
    for (int puff = 0; puff < 8; puff++) {
      int age = (int)((ft + puff) % 8u);
      // Rise, with the older puffs spreading; a wind sway that travels up the
      // plume and shifts phase as the clock advances.
      int rise = age * 2 + age / 5;
      int sway = (int)(sin((ft + puff) * 0.9) * (1.0 + age * 0.4));
      int px = chx + 2 + age / 3 + sway;
      int py = chy - 6 - rise;
      int col = age < 3 ? CP_STONE_LIT : age < 5 ? CP_STONE : CP_STONE_DARK;
      cine_put(px, py, col);
      if (age < 5) cine_put(px + 1, py, col);
      if (age >= 2 && age < 5) cine_put(px, py - 1, col);
    }
  }
}

// A duck: a little white waterfowl sitting on the water. One clean silhouette -
// a rounded hull with a flat bottom on the waterline, a raised back (tail) and a
// slender neck up to a domed head with a broad orange bill. No legs, no nubs, no
// wake marks below the surface; it simply floats.
static void cine_duck(int x, int y, int frame) {
  int body = CP_WHITE, bill = CP_BOOTS;
  (void)frame;
  // Hull: an ellipse-ish body, flat along the waterline (bottom row y-1).
  // Height per column, tallest at the middle, tapering to the tail and breast.
  static const int prof[10] = {2, 3, 3, 3, 3, 3, 3, 3, 2, 1};  // x+0..x+9
  for (int dx = 0; dx < 10; dx++) cine_fill(x + dx, y - prof[dx], 1, prof[dx], body);
  // Tail: the back-left corner lifts one more row so it reads as a cocked tail.
  cine_put(x, y - 3, body);
  // Neck and head at the front (right), above the breast.
  cine_fill(x + 8, y - 5, 2, 3, body);  // neck
  cine_fill(x + 8, y - 7, 3, 3, body);  // domed head
  cine_put(x + 9, y - 6, CP_OUTLINE);   // eye
  cine_fill(x + 11, y - 6, 2, 2, bill); // broad flat bill
}

// A cat, sitting up outside a door: an upright body, a head with two pointed
// ears, two bright eyes, and a tail curling up behind it. Black with a faint
// lighter rim so its silhouette reads, in the reference outlined style.
static void cine_cat(int x, int y) {
  int fur = CP_CAT, rim = CP_STONE_DARK, dark = CP_BLACK;
  // Body: a small rounded sitting haunch on the ground (base row y).
  for (int dy = -5; dy <= 0; dy++) {
    int span = dy < -3 ? 2 : 3;
    cine_fill(x - span, y + dy, span * 2 + 1, 1, fur);
    if (dy <= -3) {
      cine_put(x - span, y + dy, rim);  // rim light on the shoulders
      cine_put(x + span, y + dy, rim);
    }
  }
  // Head above the body, with two ears.
  cine_fill(x - 2, y - 9, 5, 4, fur);
  cine_fill(x - 2, y - 9, 5, 1, rim);  // crown highlight
  cine_put(x - 2, y - 10, fur);  // left ear
  cine_put(x + 2, y - 10, fur);  // right ear
  cine_put(x - 3, y - 11, fur);
  cine_put(x + 3, y - 11, fur);
  // Eyes and a hint of a nose.
  cine_put(x - 1, y - 8, CP_WINDOW_GLOW);
  cine_put(x + 1, y - 8, CP_WINDOW_GLOW);
  cine_put(x, y - 7, dark);
  // Tail curling up along the back.
  cine_put(x - 4, y - 1, dark);
  cine_put(x - 4, y - 2, fur);
  cine_put(x - 5, y - 3, fur);
  cine_put(x - 5, y - 4, rim);
  // A thin dark line under it so it sits on the ground.
  for (int dx = -3; dx <= 3; dx++) cine_put(x + dx, y + 1, CP_OUTLINE);
}

// The scenic creek: a water band the road crosses on a plank bridge, at a fixed
// world depth. The water shimmers with a 2-frame dash pattern and its banks are
// mud. Drawn before the road so the bridge (cine_draw_bridge) can lie on top.
static void cine_draw_creek(int cam_y, int light, int frame) {
  int creek_d = 110;             // world depth of the crossing
  int wy = CINE_SKY_H + 10 + (int)(-cam_y - creek_d);
  if (wy < CINE_SKY_H + 4 || wy > CINE_H + 10) return;
  int water = light == 2 ? CP_WATER_DARK : CP_WATER;
  int lit = light == 2 ? CP_STONE : CP_WATER_LIT;
  // A still outer shore first: a steady mud band that does not ride the wobble,
  // framing the moving water inside it.
  cine_fill(0, wy - 8, CINE_W, 3, CP_PATH_DARK);
  cine_fill(0, wy + 6, CINE_W, 3, CP_PATH_DARK);
  // Mud banks above and below, then the water band with a wavy edge.
  for (int dx = 0; dx < CINE_W; dx++) {
    int wob = (int)(sin(dx * 0.11 + frame) * 1.6);
    int top = wy - 5 + wob, bot = wy + 5 - wob;
    cine_fill(dx, top - 2, 1, 2, CP_PATH);
    cine_fill(dx, bot, 1, 2, CP_PATH);
    cine_fill(dx, top, 1, bot - top, water);
    cine_put(dx, top, CP_OUTLINE);
    cine_put(dx, bot - 1, CP_OUTLINE);
    if (dx % 9 == frame) cine_fill(dx, wy - 1, 4, 1, lit);  // shimmer dashes
    if (dx % 13 == 1 - frame) cine_fill(dx, wy + 2, 3, 1, lit);
  }
  // A duck floats down the creek, drifting slowly with the current. It rides
  // the surface (no paddle, no bob) and takes about a minute to cross.
  {
    int dt = (int)(SDL_GetTicks() / 1000u);
    int duck_x = 30 + dt % (CINE_W - 60);
    cine_duck(duck_x, wy + 1, frame);
  }
}

// The plank bridge over the creek, drawn after the road so it covers it: brown
// planks across the road width with darker seams and two stubby rail posts.
static void cine_draw_bridge(int cam_y, int light) {
  int creek_d = 110;
  int wy = CINE_SKY_H + 10 + (int)(-cam_y - creek_d);
  if (wy < CINE_SKY_H + 4 || wy > CINE_H + 10) return;
  int sx = CINE_W / 2;
  int deck = light == 2 ? CP_WOOD_DARK : CP_WOOD;
  cine_fill(sx - 24, wy - 7, 48, 14, deck);
  for (int px = sx - 24; px < sx + 24; px += 4)
    for (int py = 0; py < 14; py++) cine_put(px, wy - 7 + py, CP_WOOD_DARK);
  cine_fill(sx - 24, wy - 8, 48, 1, CP_OUTLINE);
  cine_fill(sx - 24, wy + 7, 48, 1, CP_OUTLINE);
  // Rail posts at the corners.
  for (int side = -1; side <= 1; side += 2) {
    cine_fill(sx + side * 22 - 1, wy - 13, 3, 6, CP_WOOD);
    cine_put(sx + side * 22 - 1, wy - 14, CP_OUTLINE);
    cine_put(sx + side * 22 + 1, wy - 14, CP_OUTLINE);
  }
}

// The north bridge over the moat (depth 470), drawn as one unit so it can be
// slotted into the back-to-front prop sort: a dark river across the whole screen
// with a still outer shore, a stone bridge deck on the road, a felled-log
// barricade and two goblins holding the line.
static void cine_draw_moat(double scroll, int light, double time, int beat, int night) {
  int ground_y0 = CINE_SKY_H + 10;
  int road_cx = CINE_W / 2;
  int by = ground_y0 + (int)(scroll - 470.0);
  if (beat < 4 || by <= CINE_SKY_H + 6 || by >= CINE_H) return;
  int bx = road_cx;
  cine_fill(0, by - 9, CINE_W, 3, CP_PATH_DARK);
  cine_fill(0, by + 7, CINE_W, 3, CP_PATH_DARK);
  int mw = night ? CP_WATER_DARK : CP_WATER;
  int mlit = night ? CP_STONE : CP_WATER_LIT;
  for (int mx = 0; mx < CINE_W; mx++) {
    int wob = (int)(sin(mx * 0.13 + time * 2.0) * 1.4);
    int top = by - 5 + wob, bot = by + 6 - wob;
    cine_fill(mx, top - 2, 1, 2, CP_PATH);
    cine_fill(mx, bot, 1, 2, CP_PATH);
    cine_fill(mx, top, 1, bot - top, mw);
    cine_put(mx, top, CP_OUTLINE);
    cine_put(mx, bot - 1, CP_OUTLINE);
    if (mx % 9 == ((int)(time * 2.0) & 1)) cine_fill(mx, by - 1, 4, 1, mlit);
  }
  // The stone bridge deck spanning the road, arched supports below.
  cine_fill(bx - 26, by - 3, 52, 6, CP_STONE);
  cine_fill(bx - 26, by - 3, 52, 1, CP_STONE_LIT);
  cine_fill(bx - 26, by + 2, 52, 1, CP_STONE_DARK);
  for (int ax = -20; ax <= 20; ax += 10)
    for (int ay = 3; ay < 7; ay++)
      if ((ax % 10) * (ax % 10) + (ay - 7) * (ay - 7) * 4 < 18)
        cine_put(bx + ax, by + ay, CP_STONE_DARK);
  for (int px2 = -24; px2 <= 24; px2 += 8) cine_fill(bx + px2, by - 6, 2, 4, CP_STONE);
  // The barricade across the deck: two crossed logs, dark with lit tops.
  for (int dx = -18; dx <= 18; dx++) {
    int ly = by - 7 + abs(dx) / 8;
    cine_fill(bx + dx, ly, 1, 3, CP_WOOD);
    cine_put(bx + dx, ly, CP_WOOD_DARK);
  }
  for (int dx = -16; dx <= 16; dx++) {
    int ly = by - 3 - abs(dx) / 9;
    cine_fill(bx + dx, ly, 1, 2, CP_WOOD);
  }
  // Two goblins on the bridge, green and hunched, holding the line.
  for (int s = -1; s <= 1; s += 2) {
    int gx = bx + s * 11, gy = by - 13;
    for (int dy = 0; dy < 7; dy++)
      for (int dxx = -2; dxx <= 2; dxx++)
        if (abs(dxx) + dy / 2 < 3) cine_put(gx + dxx, gy + dy, CP_GRASS_DARK);
    cine_put(gx - 3, gy + 1, CP_GRASS_DARK);  // pointed ears
    cine_put(gx + 3, gy + 1, CP_GRASS_DARK);
    cine_put(gx, gy + 2, CP_FLOWER_RED);      // eye glint
    cine_put(gx + s * 3, gy + 5, CP_WOOD);    // a little club
  }
}

// Ground clutter: rocks, shrubs, stumps, dirt patches and wildflowers, placed on
// a fixed world lattice so they never stack on each other, kept off the road.
// Small enough that trees and buildings never touch them either.
static void cine_draw_clutter(int cam_y, int light, double time, Uint32 seed) {
  int ground_y0 = CINE_SKY_H + 10;
  int road_cx = CINE_W / 2;
  for (int k = 0; k < 40; k++) {
    unsigned int h = fx_hash(seed, 4100 + k);
    double cd = -40.0 + (k * 23.0) + (double)(h % 9);  // lattice, 23 px apart
    int feet = ground_y0 + (int)(-cam_y - cd);
    if (feet < ground_y0 || feet >= CINE_H) continue;  // ride off the bottom
    // Alternate lanes left and right of the road, clear of the curbs.
    int lane = (int)((h >> 9) % 3u);
    int off = 30 + lane * 14 + (int)((h >> 14) % 6u);
    int cx = (k & 1) ? road_cx + off : road_cx - off;
    if (cx < 4 || cx > CINE_W - 5) continue;
    if (cine_in_river(cd, cx - 3, cx + 3)) continue;  // no clutter in the water
    int what = (int)((h >> 5) % 9u);
    (void)light;
    switch (what) {
      case 0: {  // rock cluster: a grey blob with a lit top
        for (int dy = -2; dy <= 1; dy++)
          for (int dx = -3; dx <= 3; dx++)
            if (dx * dx + dy * dy * 3 < 11) cine_put(cx + dx, feet + dy, CP_STONE);
        for (int dx = -2; dx <= 1; dx++) cine_put(cx + dx, feet - 2, CP_STONE_LIT);
        for (int dx = -3; dx <= 3; dx++) cine_put(cx + dx, feet + 1, CP_STONE_DARK);
      } break;
      case 1: {  // shrub: a low dark-green mound with speckle
        for (int dy = -4; dy <= 0; dy++)
          for (int dx = -4; dx <= 4; dx++)
            if ((dx * dx + dy * dy * 2) < 20)
              cine_put(cx + dx, feet + dy, (dx & 1) == (dy & 1) ? CP_GRASS_SPECK : CP_GRASS_DARK);
        for (int dx = -4; dx <= 4; dx++) cine_put(cx + dx, feet, CP_OUTLINE);
      } break;
      case 2: {  // tree stump: a short trunk with a lit ring on top
        cine_fill(cx - 2, feet - 4, 5, 4, CP_WOOD);
        cine_fill(cx - 2, feet - 5, 5, 1, CP_ROOF_LIT);
        cine_put(cx, feet - 5, CP_WOOD_DARK);
        cine_put(cx - 3, feet - 3, CP_OUTLINE);
        cine_put(cx + 2, feet - 3, CP_OUTLINE);
        cine_fill(cx - 2, feet - 1, 5, 1, CP_OUTLINE);
      } break;
      case 3: {  // dirt/mud patch: a dithered brown ellipse
        for (int dy = -1; dy <= 1; dy++)
          for (int dx = -5; dx <= 5; dx++)
            if (dx * dx + dy * dy * 12 < 30)
              cine_put(cx + dx, feet + dy, (dx + dy) & 1 ? CP_PATH : CP_PATH_DARK);
      } break;
      case 4: {  // wildflowers: a scatter of coloured heads on green stems
        static const int petal[4] = {CP_FLOWER_RED, CP_FLOWER_YELLOW, CP_FLOWER_BLUE,
                                     CP_FLOWER_PINK};
        for (int f = 0; f < 5; f++) {
          unsigned int h2 = fx_hash(h, f * 7u + 3u);
          int fx2 = cx - 4 + (int)(h2 % 9u);
          int fy = feet - 1 - (int)((h2 >> 8) % 3u);
          cine_put(fx2, fy + 1, CP_GRASS_DARK);  // stem
          cine_put(fx2, fy, petal[(h2 >> 16) % 4u]);
        }
      } break;
      case 5: {  // daisies: white heads with a gold centre on short stems
        for (int f = 0; f < 4; f++) {
          unsigned int h2 = fx_hash(h, f * 5u + 11u);
          int fx2 = cx - 3 + (int)(h2 % 7u);
          int fy = feet - 1 - (int)((h2 >> 8) % 2u);
          cine_put(fx2, fy + 1, CP_GRASS_DARK);  // stem
          cine_put(fx2, fy, CP_WHITE);
          cine_put(fx2, fy - 1, CP_WINDOW_GLOW);  // gold centre
        }
      } break;
      case 6: {  // tall weeds: thin seed-head stalks swaying a touch
        int sway = (int)(sin(time * 1.5 + cx) * 0.9);
        for (int s = -2; s <= 2; s += 2) {
          int top = feet - 4 - (int)((h >> (4 + s + 2)) & 1);
          for (int dy = feet - 1; dy >= top; dy--)
            cine_put(cx + s + (dy < top + 2 ? sway : 0), dy, CP_GRASS_DARK);
          cine_put(cx + s + sway, top, CP_PATH);  // seed head
        }
      } break;
      case 7: {  // a gold-and-blue flower cluster
        static const int petal[2] = {CP_BEE_GOLD, CP_FLOWER_BLUE};
        for (int f = 0; f < 4; f++) {
          unsigned int h2 = fx_hash(h, f * 3u + 29u);
          int fx2 = cx - 3 + (int)(h2 % 7u);
          int fy = feet - 1 - (int)((h2 >> 8) % 3u);
          cine_put(fx2, fy + 1, CP_GRASS_DARK);  // stem
          cine_put(fx2, fy, petal[f & 1]);
        }
      } break;
      case 8: {  // a worm rising from a hole in the grass
        for (int dx = -2; dx <= 2; dx++) cine_put(cx + dx, feet, CP_OUTLINE);  // hole mouth
        cine_fill(cx - 1, feet, 3, 1, CP_OUTLINE_SOFT);
        int wig = (int)(sin(time * 3.0 + cx) * 1.0);  // the worm wiggles
        cine_put(cx + wig, feet - 1, CP_WORM);
        cine_put(cx + wig, feet - 2, CP_WORM);
        cine_put(cx + wig - 1, feet - 2, CP_WORM);
        cine_put(cx + wig, feet - 3, CP_WORM);  // raised head
      } break;
      default: {  // grass tuft: three short blades
        cine_put(cx - 1, feet - 1, CP_GRASS_SPECK);
        cine_put(cx, feet - 2, CP_GRASS_SPECK);
        cine_put(cx + 1, feet - 1, CP_GRASS_SPECK);
      } break;
    }
  }
}

// A bee: one gold, black-headed bumble flies in from the right, buzzes once
// across the meadow by day heading left, and exits off the left edge - it
// travels fully off screen rather than vanishing, and does not loop back. Drawn
// after the props so a tree or cottage never hides it.
static void cine_draw_bees(int ground_y0, double time, int light) {
  if (light == 2) return;  // the bee sleeps at night
  // A single right-to-left pass from t=6 s to t=24 s. bx runs from just off the
  // right edge to just off the left edge so the bee enters and leaves cleanly.
  double bt = (time - 6.0) / 18.0;
  if (bt < 0.0 || bt > 1.0) return;
  int bx = (int)((double)CINE_W + 6 - bt * ((double)CINE_W + 20.0));
  int by = ground_y0 + 40 + (int)(sin(bt * 14.0) * 13.0 + sin(bt * 38.0) * 5.0);
  // Body: a 2x2 gold blob with a dark head (leading on the left) and a flapping
  // white wing.
  cine_fill(bx, by, 2, 2, CP_BEE_GOLD);
  cine_put(bx - 1, by, CP_BLACK);
  cine_put(bx - 1, by + 1, CP_BLACK);
  if (((int)(time * 16.0)) & 1) cine_put(bx + 2, by - 1, CP_WHITE);  // wing flash
}

// A tree. `kind` picks the silhouette: 0 a round broadleaf, 1 a tiered fir,
// 2 a stately elm with a broad shoulder. All are an outlined trunk with
// dithered green foliage and a shaded lower crown, the reference look.
static void cine_tree(int x, int y, int size, int kind) {
  int r = size / 2;
  // Trunk: brown with a dark outline down one side, visible under the crown.
  int trunk = kind == 1 ? size / 2 + 2 : size / 2;
  cine_fill(x - 1, y - trunk, 3, trunk, CP_WOOD);
  for (int dy = 0; dy < trunk; dy++) {
    cine_put(x - 2, y - trunk + dy, CP_OUTLINE);
    cine_put(x + 2, y - trunk + dy, CP_OUTLINE);
  }
  cine_put(x - 1, y, CP_OUTLINE);
  cine_put(x, y, CP_OUTLINE);
  cine_put(x + 1, y, CP_OUTLINE);
  // Foliage fill helper: dithered green with a dark outline ring, the lower
  // half of the crown shaded a tone darker so the tree has some volume.
#define CINE_LEAF(cx, cy, rr)                                            \
  for (int dy = -(rr); dy <= (rr); dy++) {                               \
    for (int dx = -(rr); dx <= (rr); dx++) {                             \
      int d2 = dx * dx + dy * dy;                                        \
      if (d2 > (rr) * (rr)) continue;                                    \
      int ex = (cx) + (dx), ey = (cy) + (dy);                            \
      if (d2 > ((rr) - 1) * ((rr) - 1)) {                                \
        cine_put(ex, ey, CP_OUTLINE);                                    \
      } else if (dy > 0 && d2 > ((rr) - 2) * ((rr) - 2)) {               \
        cine_put(ex, ey, CP_GRASS_DARK);                                 \
      } else {                                                           \
        cine_put(ex, ey, (ex & 1) == (ey & 1) ? CP_GRASS_SPECK : CP_GRASS); \
      }                                                                  \
    }                                                                    \
  }
  if (kind == 1) {
    // Fir: three stacked triangles, each wider than the one above, so the
    // silhouette reads as a conifer. Each tier is outlined and shaded.
    int fh = size + size / 2;  // total crown height
    int fb = size;             // half-span of the lowest tier
    int top = y - trunk - fh;
    for (int tier = 0; tier < 3; tier++) {
      int t_top = top + tier * (fh / 3);
      int t_h = fh / 3 + 3;
      int t_base = fb * (tier + 1) / 3;
      for (int dy = 0; dy < t_h; dy++) {
        int span = t_base * (dy + 1) / t_h;
        for (int dx = -span; dx <= span; dx++) {
          int ex = x + dx, ey = t_top + dy;
          int edge = (dx == -span || dx == span || dy == t_h - 1);
          if (edge) {
            cine_put(ex, ey, CP_OUTLINE);
          } else if (dy > t_h * 2 / 3) {
            cine_put(ex, ey, ((ex + ey) & 1) ? CP_GRASS_DARK : CP_GRASS);
          } else {
            cine_put(ex, ey, ((ex + ey) & 1) ? CP_GRASS : CP_GRASS_SPECK);
          }
        }
      }
    }
    cine_put(x, top - 1, CP_OUTLINE);  // spire tip
  } else if (kind == 2) {
    // Elm: a tall crown, narrow at the base and broad at the shoulder, drawn as
    // a superellipse blob with a lighter windward side. One clean silhouette
    // rather than a cluster of balls.
    int ch = size + size / 2;   // crown height
    int cw = size;               // crown half width at the shoulder
    int cy0 = y - trunk - ch;
    for (int dy = 0; dy < ch; dy++) {
      double u = (double)dy / (ch - 1);
      // Width profile: swells from the base, widest at two thirds, tucks in at
      // the top.
      double prof = 0.55 + 0.45 * sin(u * 3.14159 * 0.92);
      int span = (int)(cw * prof);
      for (int dx = -span; dx <= span; dx++) {
        int ex = x + dx, ey = cy0 + dy;
        int edge = (dx == -span || dx == span || dy == ch - 1 || dy == 0);
        if (edge) {
          cine_put(ex, ey, CP_OUTLINE);
        } else if (dx < -span / 3) {
          cine_put(ex, ey, (ex & 1) == (ey & 1) ? CP_GRASS : CP_GRASS_SPECK);
        } else if (dy > ch * 3 / 4) {
          cine_put(ex, ey, (ex & 1) == (ey & 1) ? CP_GRASS_DARK : CP_GRASS);
        } else {
          cine_put(ex, ey, (ex & 1) == (ey & 1) ? CP_GRASS_SPECK : CP_GRASS);
        }
      }
    }
  } else {
    // Round broadleaf.
    CINE_LEAF(x, y - trunk - r + 1, r);
  }
#undef CINE_LEAF
}

// Small village props that make Tambry look lived in: a split-rail fence, a
// stone well with a bucket, a hay cart and a haystack. All from the framebuffer
// palette, clipped to the horizon like the buildings.
static void cine_fence(int x, int y, int len) {
  for (int i = 0; i <= len; i += 6) {
    cine_fill(x + i, y - 6, 1, 6, CP_WOOD);
    cine_put(x + i, y - 7, CP_WOOD_DARK);
  }
  cine_fill(x, y - 5, len + 1, 1, CP_WOOD_DARK);
  cine_fill(x, y - 2, len + 1, 1, CP_WOOD);
}

static void cine_well(int x, int y) {
  cine_fill(x, y - 3, 9, 3, CP_STONE);
  cine_fill(x, y - 3, 9, 1, CP_STONE_LIT);
  cine_fill(x + 1, y - 4, 7, 1, CP_STONE_DARK);
  cine_fill(x + 1, y - 12, 1, 9, CP_WOOD);
  cine_fill(x + 7, y - 12, 1, 9, CP_WOOD);
  cine_fill(x, y - 13, 9, 1, CP_WOOD_DARK);
  cine_put(x + 4, y - 12, CP_WOOD_DARK);  // rope
  cine_fill(x + 3, y - 10, 3, 3, CP_WOOD);  // bucket
}

static void cine_cart(int x, int y) {
  cine_fill(x, y - 7, 13, 4, CP_WOOD);
  cine_fill(x, y - 7, 13, 1, CP_WOOD_DARK);
  cine_fill(x + 13, y - 8, 3, 1, CP_WOOD);  // shaft
  for (int s = 0; s < 2; s++) {
    int wx = x + 2 + s * 7;
    for (int dy = -2; dy <= 2; dy++)
      for (int dx = -2; dx <= 2; dx++)
        if (dx * dx + dy * dy <= 4) cine_put(wx + dx, y + dy, CP_WOOD_DARK);
    cine_put(wx, y, CP_STONE_LIT);  // hub
  }
}

static void cine_hay(int x, int y, int big) {
  int w = big ? 12 : 8, h = big ? 9 : 6;
  for (int dy = 0; dy < h; dy++) {
    int span = (int)(w * (1.0 - (double)dy / h) / 2.0) + 1;
    cine_fill(x - span, y - dy, span * 2, 1, dy > h - 3 ? CP_PATH : CP_ROOF);
  }
  for (int dx = -w / 2; dx <= w / 2; dx += 2) cine_put(x + dx, y - h, CP_PATH_DARK);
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

// The horizon: a pale haze fading down from the water band into the grass, plus
// a thin sandy shore strip, so the line where the world meets the sky reads as
// a distance rather than a hard cut. Dithered, never a gradient.
static void cine_draw_haze(int light) {
  int ground_y0 = CINE_SKY_H + 10;
  // Sandy shore: one row of pale sand half-mixed into the grass, so it reads as
  // a pale line rather than a hard cut.
  int sand = light == 2 ? CP_STONE : CP_ROOF_LIT;
  cine_dither(0, ground_y0, CINE_W, 1, CP_GRASS, sand, 0.5);
  // Haze: the grass pales toward the shore over the next five rows.
  int haze = light == 2 ? CP_SKY_INDIGO_LOW : light == 1 ? CP_SKY_AMBER_LOW : CP_SKY_DAY_LOW;
  for (int row = 0; row < 5; row++) {
    double amount = 0.45 * (5 - row) / 5.0;
    cine_dither(0, ground_y0 + 2 + row, CINE_W, 1, CP_GRASS, haze, amount);
  }
}

// The ground: vivid green with the reference's dense light-speckle dither,
// scrolling with the camera. The speckle is fixed in the world so it moves
// with the ground, not with the screen.
static void cine_draw_ground(int cam_x, int cam_y, int light) {
  int ground_y0 = CINE_SKY_H + 10;  // below the water band
  // The palette swap darkens the whole field at dusk and night.
  int base = light == 2 ? CP_GRASS_DARK : CP_GRASS;
  int speck = light == 2 ? CP_GRASS : CP_GRASS_SPECK;
  int dark = light == 2 ? CP_GRASS_SHADOW : CP_GRASS_DARK;
  cine_fill(0, ground_y0, CINE_W, CINE_PLAY_H - ground_y0, base);
  // Speckle: single lighter pixels scattered on a world-fixed lattice.
  for (int py = ground_y0; py < CINE_PLAY_H; py++) {
    int wy = py + cam_y;
    for (int px = 0; px < CINE_W; px++) {
      int wx = px + cam_x;
      // A cheap hash of the world position picks the speckle.
      unsigned int h = (unsigned int)(wx * 7 + wy * 13) * 2654435761u;
      if ((h >> 24) % 11 == 0) cine_put(px, py, speck);
      else if ((h >> 24) % 23 == 0) cine_put(px, py, dark);
    }
  }
}

// The road: a straight vertical band of dark-grey cobbles lined with light-grey
// stone curbs, exactly as in the reference (3120329). The road is a fixed world
// column; the camera scrolls along it in world y, so the cobbles stream toward
// the viewer as the hero walks. Stones are light-topped blobs with dark gaps.
static void cine_draw_path(int cam_x, int cam_y) {
  int ground_y0 = CINE_SKY_H + 10;
  int path_world_x = CINE_W / 2;  // the road runs down the centre of the world
  int sx = path_world_x - cam_x;
  int half = 20;                  // road half-width in logical pixels
  // Light-grey stone curbs on each edge, with a dark seam.
  for (int py = ground_y0; py < CINE_PLAY_H; py++) {
    int wy = py + cam_y;
    cine_put(sx - half - 2, py, CP_STONE_LIT);
    cine_put(sx - half - 1, py, CP_STONE);
    cine_put(sx + half + 1, py, CP_STONE);
    cine_put(sx + half + 2, py, CP_STONE_LIT);
    if (((wy % 6) + 6) % 6 == 0) {  // curb block joints
      cine_put(sx - half - 1, py, CP_STONE_DARK);
      cine_put(sx + half + 1, py, CP_STONE_DARK);
    }
  }
  // Road bed: dark grey, then cobblestones on top.
  cine_fill(sx - half, ground_y0, half * 2, CINE_PLAY_H - ground_y0, CP_STONE_DARK);
  // Cobblestones: rows every 4 world pixels, stones staggered across the width.
  for (int py = ground_y0; py < CINE_PLAY_H; py++) {
    int wy = py + cam_y;
    if (((wy % 4) + 4) % 4 != 0) continue;  // one stone row every 4 world px
    int row_off = (((wy / 4) & 1) ? 3 : 0);  // stagger alternate rows
    for (int bx = sx - half + row_off; bx < sx + half - 2; bx += 5) {
      unsigned int h = fx_hash((unsigned)(wy * 131 + bx), 91);
      int jx = bx + (int)(h % 2);
      // A rounded stone: 4 wide, lighter on top, dark underside.
      cine_fill(jx, py, 4, 2, CP_STONE);
      cine_put(jx + 1, py, CP_STONE_LIT);
      if (py + 2 < CINE_PLAY_H) cine_fill(jx, py + 2, 4, 1, CP_STONE_DARK);
    }
  }
}

// The message bar is drawn entirely with the 6x7 bitmap font above; no external
// typeface is loaded, so the offscreen harnesses and the app render identically.

// The UI bar, laid out like the reference screens: a parchment text panel on
// the left with a chunky dark border, a two-column grid of blue and green
// verb buttons in the middle, and a stone compass rose at the right edge. `heading` is which way the hero faces (0 = north up the road,
// 90 = east at the door), and the compass needle turns to point the way he goes.
static void cine_draw_text_bar(double beat_time, const char *message, double heading) {
  int y0 = CINE_H - CINE_BAR_H;
  // A solid stone frame behind the whole bar, so roadside props that have slid
  // down this far are hidden behind it instead of peeking through the gaps.
  cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_STONE_DARK);
  // --- action-button grid -------------------------------------------------
  // Five rows of two chunky buttons, the upper pairs blue and the lower pairs
  // green, exactly as the game arranges Objet/Magie, Parle/Achat, Jeu/Liste,
  // Prend/Voir, Util/Donne. Each button is framed in black with a lit top edge
  // and a shadowed bottom edge, and carries its word centred and outlined so it
  // reads unmistakably as a labelled key.
  static const char *labels[5][2] = {
      {"Item", "Magic"}, {"Talk", "Buy"}, {"Use", "Cast"}, {"Take", "Look"}, {"Give", "Help"},
  };
  int bx0 = 190, bw = 34, bh = 8, bgap = 2, vgap = 0;
  for (int row = 0; row < 5; row++) {
    for (int col = 0; col < 2; col++) {
      int bxx = bx0 + col * (bw + bgap);
      int byy = y0 + 2 + row * (bh + vgap);
      int fill = row < 3 ? CP_MENU_BLUE : CP_MENU_GREEN;
      cine_fill(bxx - 1, byy - 1, bw + 2, bh + 2, CP_BLACK);  // frame
      cine_fill(bxx, byy, bw, bh, fill);
      cine_fill(bxx, byy, bw, 1, CP_WHITE);   // lit top edge
      cine_fill(bxx, byy + bh - 1, bw, 1, CP_BLACK);  // shadowed bottom
      const char *lab = labels[row][col];
      int lw = 0;
      while (lab[lw]) lw++;
      int tx0 = bxx + (bw - (lw * 5)) / 2;  // centred, 5 px advance
      int ty0 = byy + (bh - 7) / 2;
      for (int i = 0; lab[i]; i++) {
        cine_glyph(tx0 + i * 5 + 1, ty0 + 1, lab[i], CP_BLACK);  // drop shadow
        cine_glyph(tx0 + i * 5, ty0, lab[i], CP_WHITE);
      }
    }
  }
  // --- date readout (replaces the compass rose) ---------------------------
  // The same format the main date line uses, minus the year: "%A, %d %B", set on
  // two lines at the right of the bar, drawn straight on the dark stone in a
  // light parchment ink (no plate behind it).
  (void)heading;
  int dx0 = 262, dwr = CINE_W - dx0;  // the right region the date is centred in
  static char dline[2][24];
  static int cached_yday = -1;
  time_t raw = time(NULL);
  struct tm tmn;
  if (localtime_safe(&raw, &tmn) && tmn.tm_yday != cached_yday) {
    cached_yday = tmn.tm_yday;
    strftime(dline[0], sizeof dline[0], "%A,", &tmn);
    strftime(dline[1], sizeof dline[1], "%d %B", &tmn);
  }
  int blk_h = 12 + 7;  // two lines: 12px leading plus the 7px glyph height
  int ipy = y0 + (CINE_BAR_H - blk_h) / 2;
  for (int ln = 0; ln < 2; ln++) {
    int len = 0;
    while (dline[ln][len]) len++;
    int sx = dx0 + (dwr - len * 5) / 2;  // centred in the region
    for (int i = 0; dline[ln][i]; i++) cine_glyph(sx + i * 5, ipy + ln * 12, dline[ln][i], CP_PARCH);
  }
  // --- parchment text panel ----------------------------------------------
  int pw = 188;
  cine_fill(0, y0, pw, CINE_BAR_H, CP_PARCH);
  // Chunky dark border with notched corners.
  cine_fill(0, y0, pw, 2, CP_PARCH_EDGE);
  cine_fill(0, y0 + CINE_BAR_H - 2, pw, 2, CP_PARCH_SHADOW);
  cine_fill(pw - 2, y0, 2, CINE_BAR_H, CP_PARCH_SHADOW);
  for (int py = y0 + 4; py < y0 + CINE_BAR_H - 4; py += 3) {
    cine_put(0, py, CP_PARCH_EDGE);
    cine_put(pw - 3, py, CP_PARCH_EDGE);
  }
  // The message: typed out, wrapped over three lines, drawn in the 5x7 face.
  // The advance is 5 px, so a line holds (pw - 14) / 5 characters and the wrap
  // breaks on whole words.
  const char *msg = message;
  int len = (int)strlen(msg);
  int shown = (int)(beat_time * 20.0);
  if (shown > len) shown = len;
  int per_line = (pw - 14) / 5;
  int wrap_at[3];
  int lines = 1, at = 0;
  while (at < len && lines < 3) {
    int end = at + per_line;
    if (end >= len) {
      end = len;
    } else {  // back off to a whole word
      int sp = end;
      while (sp > at && msg[sp - 1] != ' ') sp--;
      if (sp > at + 1) {
        end = sp;
      } else {
        end = at + per_line;  // a word longer than the line: break it
      }
    }
    wrap_at[lines - 1] = end;
    at = end;
    while (at < len && msg[at] == ' ') at++;  // leading spaces start the next line
    lines++;
  }
  wrap_at[lines - 1] = len;
  int ty = y0 + 2;
  for (int ln = 0; ln < lines; ln++) {
    int start = ln ? wrap_at[ln - 1] : 0;
    while (msg[start] == ' ') start++;
    int end = wrap_at[ln];
    int n = shown - start;
    if (n <= 0) break;
    if (n > end - start) n = end - start;
    int tx = 7;
    for (int i = 0; i < n; i++) {
      char c = msg[start + i];
      cine_glyph(tx, ty, c, CP_TEXT);
      // The original 5x7 'g' has no descender (its bowl ends at row 6). Draw a
      // small tail hook one row below, leaving the upper part untouched.
      if (c == 'g') {
        Uint8 tail = 0x0E;  // cols 1-3, a left-sweeping hook under the bowl
        for (int col = 0; col < 5; col++)
          if (tail & (0x10 >> col)) cine_put(tx + col, ty + 7, CP_TEXT);
      }
      tx += 5;
    }
    // The typing cursor: a block after the last revealed character, but only on
    // the line the reveal head is on (shown within this line) so finished
    // wrapped lines don't keep a stale second cursor.
    if (shown < len && shown <= end && ((int)(beat_time * 3.0) & 1))
      cine_fill(tx, ty, 5, 7, CP_TEXT);
    ty += 10;
  }
  // The status line along the bottom of the panel, like the game's stat row.
  const char *stats = "Brv:8 Lck:6 Knd:5 Vit:4 Wlth:12";
  for (int i = 0; stats[i]; i++) {
    cine_glyph(7 + i * 5, y0 + CINE_BAR_H - 9, stats[i], CP_PARCH_EDGE);
  }
}

// The scripted cinematic: one continuous shot down a straight cobbled road,
// six beats over 90 s. The camera tracks the road in depth (world y), so the
// cobbles and grass stream toward the viewer as the hero walks, and cottages,
// trees and rocks that flank the road pop up over the horizon and slide past.
// It holds at the village for the two dialogue beats, then moves on to night.
static void draw_retro_cinematic(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                 Uint32 seed) {
  (void)scale;
  double time = phase / 1000.0;
  if (time > 90.0) time = fmod(time, 90.0);  // the cinematic loops

  cine_build_palette();

  // Beat clock: 0-14 home village, 14-28 road + town appears, 28-44 arrival +
  // villager, 44-60 second exchange, 60-76 turn north, 76-90 out into night.
  // The day runs morning -> dusk across the scene.
  int beat = time < 14 ? 0 : time < 28 ? 1 : time < 44 ? 2 : time < 60 ? 3 : time < 76 ? 4 : 5;
  // Global lighting: the sky palette swaps morning -> day -> amber -> indigo.
  int light = time < 14 ? 0 : time < 28 ? 0 : time < 60 ? 1 : 2;
  int night = time >= 76;

  // Camera depth along the road. He walks at one steady pace from the first
  // frame, holds at the village door for the dialogue, then walks on.
  double scroll;
  if (time < 28.0) scroll = time * 9.0;
  else if (time < 60.0) scroll = 252.0;
  else scroll = 252.0 + (time - 60.0) * 9.0;
  int cam_y = -(int)scroll;  // ground texture streams toward the viewer

  int ground_y0 = CINE_SKY_H + 10;  // the horizon line
  int road_cx = CINE_W / 2;

  // A dusk remap for the sprites: darker versions of the day colours.
  int dusk_map[CP_COUNT];
  for (int i = 0; i < CP_COUNT; i++) dusk_map[i] = i;
  dusk_map[CP_SHIRT] = CP_SHIRT_DARK;
  dusk_map[CP_SKIN] = CP_SKIN_DARK;
  dusk_map[CP_GRASS] = CP_GRASS_DARK;
  dusk_map[CP_GRASS_SPECK] = CP_GRASS;
  dusk_map[CP_GRASS_DARK] = CP_GRASS_SHADOW;
  dusk_map[CP_STONE] = CP_STONE_DARK;
  dusk_map[CP_STONE_LIT] = CP_STONE;
  dusk_map[CP_ROOF] = CP_ROOF_DARK;
  dusk_map[CP_ROOF_LIT] = CP_ROOF;
  dusk_map[CP_WALL] = CP_WALL_DARK;
  const int *sprite_map = light == 2 ? dusk_map : NULL;

  cine_draw_sky(light);

  // The sky's light source: a sun through the day and amber dusk, a crescent
  // moon at night. Placed high, drifting a little with the clock.
  if (light < 2) {
    int sun_x = 250 + (int)(sin(time * 0.05) * 6.0), sun_y = 7;
    for (int dy = -4; dy <= 4; dy++)
      for (int dx = -4; dx <= 4; dx++)
        if (dx * dx + dy * dy <= 17) cine_put(sun_x + dx, sun_y + dy, CP_SUN);
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) cine_put(sun_x + dx, sun_y + dy, CP_SUN_CORE);
    // Short rays on the four cardinal points.
    cine_put(sun_x, sun_y - 6, CP_SUN);
    cine_put(sun_x, sun_y + 6, CP_SUN);
    cine_put(sun_x - 6, sun_y, CP_SUN);
    cine_put(sun_x + 6, sun_y, CP_SUN);
  } else {
    // A waxing crescent: a disc with a bite circle offset across it, leaving a
    // slim lit horn. The outer edge is picked out in a brighter tone and the
    // inner edge a shade darker, so the crescent has volume rather than reading
    // as a flat sliver; two faint craters sit on the lit band.
    int moon_x = 60 + (int)(sin(time * 0.05) * 5.0), moon_y = 9;
    const int R = 9, bx = 6, by = 0, br = 9;
    for (int dy = -R; dy <= R; dy++) {
      for (int dx = -R; dx <= R; dx++) {
        int d2 = dx * dx + dy * dy;
        if (d2 > R * R) continue;                           // outside the disc
        int ex = dx - bx, ey = dy - by;
        if (ex * ex + ey * ey <= br * br) continue;         // inside the bite
        int col = CP_MOON;
        if (d2 >= (R - 1) * (R - 1)) col = CP_SUN_CORE;    // bright warm outer rim
        else if (ex * ex + ey * ey <= (br + 1) * (br + 1)) col = CP_STONE;  // inner shade
        cine_put(moon_x + dx, moon_y + dy, col);
      }
    }
    // Faint craters on the lit crescent.
    cine_put(moon_x - 6, moon_y - 3, CP_STONE);
    cine_put(moon_x - 7, moon_y + 2, CP_STONE);
  }

  // Stars appear once night falls.
  if (night) {
    for (int k = 0; k < 26; k++) {
      unsigned int h = fx_hash(seed, 900 + k);
      int sx = (int)(h % CINE_W);
      int sy = (int)((h >> 10) % (CINE_SKY_H - 2));
      if (((int)(time * 2.0) + k) % 7 != 0) cine_put(sx, sy, CP_WHITE);
    }
  }

  // The coast: a water band below the sky, with a 2-frame ripple. It darkens
  // with the night like everything else.
  int water_y0 = CINE_SKY_H, water_h = 10;
  cine_fill(0, water_y0, CINE_W, water_h, light == 2 ? CP_WATER_DARK : CP_WATER);
  int ripple_frame = (int)(time * 2.0) & 1;
  for (int dash = 0; dash < 14; dash++) {
    unsigned int hash = fx_hash(seed, 500 + dash);
    int dx = (int)((hash % CINE_W) + (ripple_frame ? 3 : 0)) % CINE_W;
    int dy = water_y0 + 2 + (hash >> 8) % (water_h - 4 > 1 ? water_h - 4 : 1);
    cine_fill(dx, dy, 5, 1, CP_WATER_LIT);
  }
  // A distant castle on the horizon, revealed after the hero turns north. It
  // grows as he approaches: a keep flanked by two crenellated towers, a gate
  // house, fluttering flags and windows that light up at dusk. Ominous and
  // clearly the goal he is heading for.
  if (beat >= 4) {
    double near = (scroll - 252.0) / 270.0;  // 0 far -> ~1 near
    if (near < 0.0) near = 0.0;
    int cwx = (int)(30 + near * 54);   // keep width
    int chh = (int)(22 + near * 42);   // keep height
    int base = water_y0 + 3;           // sits on the horizon
    int ccx = road_cx + 34;
    // The castle is one solid stone colour that lightens as he comes nearer:
    // very dark far off on the horizon, then dark grey, then pale grey when he
    // is close to it. No dithering, no palette flip - just the tone switching.
    (void)night;
    int body = near > 0.85 ? CP_CASTLE_NEAR : near > 0.65 ? CP_CASTLE_MID : CP_CASTLE_FAR;
    int trim = near > 0.85 ? CP_CASTLE_TRIM : near > 0.65 ? CP_CASTLE_NEAR : CP_CASTLE_MID;
    // Keep.
    cine_fill(ccx - cwx / 2, base - chh, cwx, chh, body);
    for (int b = 0; b < cwx; b += 4) cine_put(ccx - cwx / 2 + b, base - chh - 1, trim);
    // Two flanking towers, taller, crenellated.
    for (int s = -1; s <= 1; s += 2) {
      int tw = cwx / 3 + 2, th = chh + (int)(8 + near * 16);
      int tx = s < 0 ? ccx - cwx / 2 - tw + 2 : ccx + cwx / 2 - 2;
      cine_fill(tx, base - th, tw, th, body);
      for (int b = 0; b < tw; b += 3) cine_put(tx + b, base - th - 1, trim);
      if (night) cine_put(tx + tw / 2, base - th + th / 2, CP_WINDOW_GLOW);
    }
    // Gatehouse: a black arch low at the centre.
    int gw = (int)(5 + near * 8), gh = (int)(7 + near * 12);
    cine_fill(ccx - gw / 2, base - gh, gw, gh, CP_BLACK);
    // Flags on the tower tops, a red pennant that ripples with the clock.
    unsigned int ft = SDL_GetTicks() / 200u;
    for (int s = -1; s <= 1; s += 2) {
      int fxp = s < 0 ? ccx - cwx / 2 - 1 : ccx + cwx / 2 + 1;
      int ftop = base - chh - (int)(8 + near * 16) - 5;
      for (int k = 0; k < 6; k++) cine_put(fxp, ftop + k, CP_WOOD_DARK);
      int wave = (ft & 1) ? 0 : 1;
      cine_put(fxp + 1, ftop + wave, CP_SHIRT);
      cine_put(fxp + 2, ftop + wave, CP_SHIRT);
      cine_put(fxp + 2, ftop + 1 + wave, CP_SHIRT_DARK);
    }
    // Keep windows glow at night.
    if (night) {
      for (int wy = 0; wy < 3; wy++)
        for (int wx = 0; wx < 3; wx++)
          cine_put(ccx - cwx / 4 + wx * (cwx / 4), base - chh + 4 + wy * (chh / 3),
                   CP_WINDOW_GLOW);
    }
  }

  cine_draw_ground(0, cam_y, light);
  cine_draw_haze(light);
  cine_draw_path(0, cam_y);
  cine_draw_clutter(cam_y, light, time, seed);

  // Roadside props stream by. A prop stays hidden until its whole silhouette
  // fits on the ground, then it pops in fully formed, its body straddling the
  // horizon (overlapping it), and slides down toward the viewer. Nothing is
  // ever partially revealed, so nothing "grows" out of the horizon: a prop
  // appears fully formed the instant it fits. Buildings clip at the sky line
  // (CINE_POP_Y) and appear high on the horizon; trees clip a few rows lower
  // (CINE_POP_Y_T) so their crowns do not crowd the sky. Props are not culled
  // until they have slid entirely behind the bottom bar, so they move off the
  // bottom of the screen rather than vanishing partway down it.
  // Trees and buildings are gathered into one list and drawn back to front by
  // their ground row, so whichever stands nearer the viewer correctly hides the
  // one behind it: a house never paints over a tree in front of it, and a tree
  // never floats over a house behind it. The list is drawn in two passes around
  // the hero (far items first, near items after him) for the same reason.
  struct Prop {
    int feet, x, y, w, h;
    int kind, style, is_tree, is_orchard;
    double d;
    int is_creek;
    int is_moat;
  } props_list[64];
  int nprops = 0;

  cine_clip_y0 = CINE_POP_Y_T;
  // The one tree that carries the apple varies per run: pick its side and index
  // from the seed so it is not always the same tree.
  int orchard_side = (int)(fx_hash(seed, 991u) % 2u) ? 1 : -1;
  int orchard_k = (int)(fx_hash(seed, 4471u) % 12u);  // 0..11, reliably on screen
  for (int side = -1; side <= 1; side += 2) {
    double tree_d = side < 0 ? -34.0 : -12.0;  // stagger the two verges
    for (int k = 0; k < 16; k++, tree_d += 46.0) {
      unsigned int th1 = fx_hash(seed, (unsigned)(k * 2 + (side > 0)));
      int kind = (int)(th1 % 3u);
      int orchard = side == orchard_side && k == orchard_k;
      if (orchard) kind = 0;  // the orchard tree is a broadleaf
      int size = kind == 1 ? 10 + (int)((th1 >> 8) % 5) : 12 + (int)((th1 >> 8) % 5);
      if (orchard && size < 16) size = 16;  // the apple only ripens in a big tree
      int th = size + size + 4;  // tallest canopy top above the feet
      int feet = ground_y0 + (int)(scroll - tree_d);
      int top = feet - th;
      if (top < CINE_POP_Y_T) continue;       // not fully in yet
      if (top >= CINE_H) continue;            // fully off the bottom
      int lane = (k % 2) ? 26 : 6;
      int tx = side < 0 ? lane : CINE_W - 1 - lane - size;
      if (cine_in_river(tree_d, tx, tx + size)) continue;  // never stand in the water
      if (nprops < 64) {
        props_list[nprops++] = (struct Prop){feet, tx, feet, size, th, kind, 0, 1, orchard, tree_d,
                                             0, 0};
      }
    }
  }
  cine_clip_y0 = CINE_POP_Y;  // buildings rise higher, to the sky line
  const int hero_feet_row = ground_y0 + 96;  // the hero's row, for depth ordering

  // The village lane: a cobbled side road branching off to the left between the
  // crowded houses, so the place reads as a settlement with streets, not a row
  // along one road. Drawn before the buildings so the houses stand on top of it.
  {
    int lane_d = -60;  // world depth of the junction
    int jy = ground_y0 + (int)(scroll - lane_d);
    if (jy > CINE_SKY_H && jy < CINE_PLAY_H + 30) {
      for (int step = 0; step < 4; step++) {
        int py = jy - step * 4;
        if (py < CINE_SKY_H) break;
        int x0 = road_cx - 25 - step * 12;
        if (x0 < 2) break;
        cine_fill(x0, py, 16, 4, CP_STONE_DARK);
        for (int bx = x0 + 1; bx < x0 + 15; bx += 4) {
          cine_fill(bx, py, 3, 3, CP_STONE);
          cine_put(bx, py, CP_STONE_LIT);
        }
      }
    }
  }

  // Village life: split-rail fences along the verges, a well, a cart by the door
  // cottage and haystacks at the farms, so Tambry reads as somewhere people
  // actually live. Drawn before the buildings so the houses rise in front of them.
  {
    struct {
      double d;
      int side, kind;
    } props[] = {
        {70, -1, 3},   // well
        {92, 1, 2},  {104, -1, 2}, {150, -1, 4},  // fences, cart
        {178, 1, 3},                                // well at the square
    };
    for (size_t p = 0; p < sizeof(props) / sizeof(props[0]); p++) {
      int feet = ground_y0 + (int)(scroll - props[p].d);
      if (feet < CINE_SKY_H + 14 || feet >= CINE_H) continue;
      int side = props[p].side;
      int base = side > 0 ? road_cx + 25 : road_cx - 25;
      if (cine_in_river(props[p].d, base - 16, base + 16)) continue;  // not in the water
      switch (props[p].kind) {
        case 2:
          cine_fence(side > 0 ? base : base - 16, feet, 16);
          break;
        case 3:
          cine_well(side > 0 ? base + 2 : base - 11, feet);
          break;
        case 4:
          cine_cart(side > 0 ? base + 2 : base - 15, feet);
          break;
        default:
          cine_hay(side > 0 ? base + 6 : base - 6, feet, props[p].kind == 5);
          break;
      }
    }
  }

  // Buildings: {depth, side, gap from road centre to the near edge, w, h, style}.
  // Depth maps one-to-one to screen rows, so same-side buildings are spaced by
  // more than their height (>=46) to guarantee no two ever overlap; the two sides
  // never share the road, and every gap keeps buildings clear of the tree lanes.
  // Style 0 is a thatch cottage, 1 a red-roofed townhouse, 2 a stone building.
  // Tambry is a real village: the first ten buildings crowd the road shoulder
  // from both sides through the opening beats, then the route thins out into
  // farmsteads. The door cottage (depth 156) reaches the hero's row exactly as
  // the camera holds, so he stands at its door.
  struct {
    double d;
    int side, gap, w, h, style;
  } blds[] = {
      {-120, -1, 44, 46, 38, 0}, {-120, 1, 46, 42, 34, 1},  // village gate pair
      {-78, -1, 52, 40, 34, 2},  {-74, 1, 42, 46, 38, 0},
      {-34, 1, 52, 38, 32, 2},   {-30, -1, 42, 44, 36, 1},  // crowded lane
      {8, 1, 42, 44, 36, 0},     {12, -1, 52, 40, 34, 2},
      {56, -1, 42, 44, 36, 0},   {60, 1, 52, 42, 34, 1},    // village street
      {104, -1, 46, 44, 36, 1},  {108, 1, 44, 42, 34, 0},
      {130, -1, 92, 36, 32, 1},  {130, 1, 92, 36, 32, 2},   // back row flanking the centre
      {150, -1, 44, 46, 38, 2},  {156, 1, 44, 50, 40, 0},   // the chat row: stone house + door cottage
      {178, -1, 92, 38, 34, 0},  {178, 1, 92, 38, 34, 1},   // back row flanking the centre
      {200, -1, 48, 40, 44, 2},  {202, 1, 46, 42, 34, 1},   // the last houses, at the meeting place
  };
  int nb = (int)(sizeof(blds) / sizeof(blds[0]));
  for (int b = 0; b < nb; b++) {
    int feet = ground_y0 + (int)(scroll - blds[b].d);
    int hy = feet - blds[b].h;
    if (hy < CINE_POP_Y) continue;  // not fully in yet
    if (hy >= CINE_H) continue;     // fully off the bottom
    int hx = blds[b].side > 0 ? road_cx + blds[b].gap : road_cx - blds[b].gap - blds[b].w;
    if (cine_in_river(blds[b].d, hx, hx + blds[b].w)) continue;  // no house in the river
    if (nprops < 64) {
      props_list[nprops++] = (struct Prop){feet, hx, hy, blds[b].w, blds[b].h, 0, blds[b].style,
                                           0, 0, blds[b].d, 0};
    }
  }

  // The creek (depth 110) enters the same sort as a full-width band, so trees
  // and cottages nearer than its bank are drawn over it and those behind it are
  // covered by it - the water never slashes across a trunk in front of it.
  {
    int creek_feet = ground_y0 + (int)(scroll - 110.0);
    if (creek_feet >= CINE_SKY_H && creek_feet < CINE_H && nprops < 64) {
      props_list[nprops++] = (struct Prop){creek_feet, 0, 0, CINE_W, 0, 0, 0, 0, 0, 110.0, 1, 0};
    }
  }

  // The moat (depth 470) joins the same sort once the hero turns north, so a
  // tree nearer than its bank is not slashed across by the water.
  {
    int moat_feet = ground_y0 + (int)(scroll - 470.0);
    if (beat >= 4 && moat_feet > CINE_SKY_H + 6 && moat_feet < CINE_H && nprops < 64) {
      props_list[nprops++] = (struct Prop){moat_feet, 0, 0, CINE_W, 0, 0, 0, 0, 0, 470.0, 0, 1};
    }
  }

  // Sort the gathered props back to front (smallest ground row first) so nearer
  // props are painted over the ones behind them.
  for (int i = 1; i < nprops; i++) {
    struct Prop key = props_list[i];
    int j = i - 1;
    while (j >= 0 && props_list[j].feet > key.feet) {
      props_list[j + 1] = props_list[j];
      j--;
    }
    props_list[j + 1] = key;
  }

  // Draw the far half (feet at or above the hero's row) before the hero. The
  // creek/bridge and moat are ground the hero walks over, so they always draw
  // here (before him) and never cover his legs.
  for (int i = 0; i < nprops; i++) {
    struct Prop *pr = &props_list[i];
    if (pr->is_creek) {
      cine_draw_creek(cam_y, light, ripple_frame);
      cine_draw_bridge(cam_y, light);
      continue;
    }
    if (pr->is_moat) {
      cine_draw_moat(scroll, light, time, beat, night);
      continue;
    }
    if (pr->feet > hero_feet_row) continue;  // nearer ones drawn after him
    cine_clip_y0 = pr->is_tree ? CINE_POP_Y_T : CINE_POP_Y;
    if (pr->is_tree) {
      cine_tree(pr->x + pr->w / 2, pr->feet, pr->w, pr->kind);
      if (pr->is_orchard) {
        int ax = pr->x + pr->w / 2 + 1, ay = pr->feet - pr->w - 4;
        cine_put(ax, ay - 1, CP_WOOD_DARK);       // stem
        cine_put(ax + 1, ay - 1, CP_GRASS_DARK);  // leaf
        cine_fill(ax, ay, 2, 3, CP_FLOWER_RED);   // fruit body
        cine_put(ax + 2, ay + 1, CP_FLOWER_RED);  // widen the shoulder
        cine_put(ax, ay + 2, CP_SHIRT_DARK);      // shaded underside
        cine_put(ax + 1, ay, CP_FLOWER_YELLOW);   // glint
      }
    } else {
      int is_door = pr->d == 156.0;
      int door_open = is_door && beat >= 2 && time >= 30.0;
      int window_glow = beat >= 4 || (beat >= 2 && time >= 36.0);
      cine_cottage(pr->x, pr->y, pr->w, pr->h, door_open, window_glow, 1, pr->style);
      if (pr->d == -78.0) cine_cat(pr->x + pr->w / 2 + 4, pr->feet);
    }
  }
  cine_clip_y0 = CINE_POP_Y;

  // Stop and chat: the two of them meet in the middle of the screen, on the
  // stone road. The hero steps to the centre of the cobbles; the villager comes
  // out of his house on the right and walks to meet him. They stand face to face
  // at the middle of the road for the exchange, then the villager turns for home
  // as the hero moves on.
  int hero_feet = hero_feet_row;
  int door_x = road_cx + 69;  // the door cottage's doorway, on the right
  int hero_meet = road_cx - 20, vill_meet = road_cx - 4;  // the pair, close together
  int road_x = road_cx - 6;
  int hero_x = road_x, vill_x = door_x;
  int hero_frame = (int)(time * 4.0) & 1;
  double heading = 0.0;
  int villager_on = time >= 28.0 && time < 63.0;
  if (time >= 28.0 && time < 31.0) {  // both walk to the centre
    double ct = (time - 28.0) / 3.0;
    hero_x = road_x + (int)(ct * (hero_meet - road_x));
    vill_x = door_x + (int)(ct * (vill_meet - door_x));
    heading = 90.0 * ct;
  } else if (time >= 31.0 && time < 60.0) {
    hero_x = hero_meet; hero_frame = 0; heading = 90.0; vill_x = vill_meet;
    // When he points the way north (beat 3), the villager steps back a pace.
    if (beat == 3) {
      double pt = time - 44.0;
      double back = pt < 1.0 ? pt : 1.0;
      vill_x = vill_meet + (int)(back * 3.0);
    }
  } else if (time >= 60.0 && time < 63.0) {  // villager heads home, hero faces north
    double ct = (time - 60.0) / 3.0;
    hero_x = hero_meet + (int)(ct * (road_x - hero_meet));
    vill_x = vill_meet + (int)(ct * (door_x - vill_meet));
    heading = 90.0 * (1.0 - ct);
  }
  // A tinted shadow hugging his feet.
  int shadow_len = 8 + (light == 2 ? 5 : light == 1 ? 3 : 0);
  for (int dx = -5; dx < shadow_len; dx++) {
    for (int dy = 0; dy < 2; dy++) {
      if (abs(dy) * 3 + abs(dx) / 2 > 4) continue;
      cine_put(hero_x + 5 + dx, hero_feet + dy, CP_OUTLINE);
    }
  }
  cine_hero(hero_x, hero_feet - 24, hero_frame, sprite_map);

  // The villager walks in from his door and back out of the scene. He keeps his
  // arm up waving/pointing for both his line (beat 2) and the beat where he
  // steps back and points the way north (beat 3).
  if (villager_on) {
    int vill_top = hero_feet - 22;  // sprite top; boots end at row 17 -> feet at vill_top+17
    cine_villager(vill_x, vill_top, (beat == 2 || beat == 3) ? time : 0.0);
    // A shadow right under the villager's boots, tracking him as he steps back.
    for (int dx = -2; dx <= 5; dx++) cine_put(vill_x + dx, vill_top + 18, CP_OUTLINE);
  }

  // Props nearer than the hero (their ground row is below his) are drawn after
  // him, so a house or tree he passes behind occludes him rather than the other
  // way round - he never appears to walk on top of a building.
  for (int i = 0; i < nprops; i++) {
    struct Prop *pr = &props_list[i];
    if (pr->is_creek || pr->is_moat) continue;  // ground bands already drawn
    if (pr->feet <= hero_feet_row) continue;  // the far half was drawn behind him
    cine_clip_y0 = pr->is_tree ? CINE_POP_Y_T : CINE_POP_Y;
    if (pr->is_tree) {
      cine_tree(pr->x + pr->w / 2, pr->feet, pr->w, pr->kind);
      if (pr->is_orchard) {
        int ax = pr->x + pr->w / 2 + 1, ay = pr->feet - pr->w - 4;
        cine_put(ax, ay - 1, CP_WOOD_DARK);       // stem
        cine_put(ax + 1, ay - 1, CP_GRASS_DARK);  // leaf
        cine_fill(ax, ay, 2, 3, CP_FLOWER_RED);   // fruit body
        cine_put(ax + 2, ay + 1, CP_FLOWER_RED);  // widen the shoulder
        cine_put(ax, ay + 2, CP_SHIRT_DARK);      // shaded underside
        cine_put(ax + 1, ay, CP_FLOWER_YELLOW);   // glint
      }
    } else {
      int is_door = pr->d == 156.0;
      int door_open = is_door && beat >= 2 && time >= 30.0;
      int window_glow = beat >= 4 || (beat >= 2 && time >= 36.0);
      cine_cottage(pr->x, pr->y, pr->w, pr->h, door_open, window_glow, 1, pr->style);
      if (pr->d == -78.0) cine_cat(pr->x + pr->w / 2 + 4, pr->feet);
    }
  }
  cine_clip_y0 = 0;

  // Bees buzz over the meadow, drawn last so a tree or cottage never hides them.
  cine_draw_bees(ground_y0, time, light);

  // The text bar message per beat.
  const char *message;
  double beat_start;
  switch (beat) {
    case 0:
      message = "You start your journey in your home village of Tambry. It is morning.";
      beat_start = 0.0;
      break;
    case 1:
      message = "You follow the old stone road north. The smoke of the town rises ahead.";
      beat_start = 14.0;
      break;
    case 2:
      message = "The road to the castle is closed. The goblins have taken the bridge.";
      beat_start = 28.0;
      break;
    case 3:
      message = "\"Then you must find another way north.\" The villager points the way.";
      beat_start = 44.0;
      break;
    case 4:
      message = "You turn north. The windows of Tambry glow behind you in the dusk.";
      beat_start = 60.0;
      break;
    default:
      message = "Somewhere to the north, past the dark water, the goblins wait.";
      beat_start = 76.0;
      break;
  }
  cine_draw_text_bar(time - beat_start, message, heading);

  // ---- Upload the framebuffer and stretch it over the play area ------------
  // The logical 320x200 screen maps onto the whole surface; the text bar sits
  // in its bottom 20 logical rows.
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  // Ease in and out by blending the whole frame over the backdrop at the
  // scheduler's fade, so the cinematic hands back to the landscape at its ends
  // rather than fading through black.
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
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
