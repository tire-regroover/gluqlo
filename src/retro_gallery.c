#include "scene_gallery.h"
#include "gfx_primitives.h"
#include "i18n.h"
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

/*
 * Retro gallery: whole-screen homages to classic games, drawn as one scene per
 * kind. Kinds 0 and 1 are reference scenes in the older Amiga EHB-palette
 * style - The Faery Tale Adventure island and the Twilight Approach to Tambry
 * - kept as a base to build from and likely to be removed eventually. Kind 2
 * begins the going-forward style: a CPU-side 320x200 indexed framebuffer,
 * dithered shading and a palette matched to the real game's screenshots in
 * dev/captures/faery/. Later kinds are appended at the end so existing kind
 * numbers never move.
 *
 * Scenes are pure functions of (kind, phase, scale, fade, seed) like the other
 * galleries, so the offscreen harnesses and -sweep work unchanged.
 */

enum {
  RETRO_FAERY_TALE = 0, RETRO_TAMBRY = 1, RETRO_CINEMATIC = 2, RETRO_CROSSROADS = 3,
  RETRO_JOKER_MONEY = 4, RETRO_INTRUDERS = 5,
  RETRO_INTRUDERS_AMBER = 6, RETRO_INTRUDERS_CAUTION = 7, RETRO_INTRUDERS_CRITICAL = 8,
  RETRO_BOZO = 9, RETRO_BOZO_TAXI = 10, RETRO_PELHAM = 11, RETRO_PIPE_DREAM = 12
};
#define RETRO_KIND_COUNT 13

/* Length of one retro kind in milliseconds. The two reference scenes run for
   40 s, the scripted cinematic plays its scripted 90 s length, and kinds added
   later default to the retro type length until they get an entry here. */
Uint32 retro_kind_duration_ms(int kind) {
  static const Uint32 durations[] = {40000, 40000, 90000, 90000, 90000, 180000,
                                     180000, 180000, 180000, 90000, 150000,
                                     90000, 90000};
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
 * Kind 1: The Twilight Approach to Tambry - a reference scene in the older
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
 * Kind 2: The Hero Arrives at Tambry at Dusk - a scripted cinematic in the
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
// the top of the sky. constexpr int, not an anonymous enum: newer g++ warns on
// enum<->float arithmetic (-Wdeprecated-enum-float-conversion), and the scroll
// math mixes these with doubles.
constexpr int CINE_W = 320, CINE_H = 200, CINE_BAR_H = 44, CINE_SKY_H = 20,
              CINE_POP_Y = 2, CINE_POP_Y_T = 12;
// The play area between them.
constexpr int CINE_PLAY_H = CINE_H - CINE_BAR_H;

// The 64-colour palette, matched to the reference screenshots: vivid grass
// green with light speckle, straw roofs, grey stone, parchment UI. Every
// pixel on screen indexes into this table. Kind 3 appends a block of
// wet-evening roles (rain, mud, puddles, the cloak, the pocket
// watch) after CP_CAT, so none of kind 2's rows ever move.
static Uint32 cine_palette[224];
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
  CP_RAIN, CP_RAIN_DIM, CP_CLOUD_HI, CP_CLOUD_MID, CP_CLOUD_LO,
  CP_MUD, CP_MUD_DARK, CP_MUD_LIT, CP_PUDDLE, CP_PUDDLE_LIT,
  CP_CLOAK, CP_CLOAK_DARK, CP_CLOAK_LIT, CP_HAIR_LONG,
  CP_LEATHER, CP_LEATHER_DARK, CP_BRASS, CP_PAPER, CP_GLASS,
  CP_BIRCH, CP_BIRCH_DARK, CP_THICKET, CP_WATCH_FACE, CP_LAMP,
  CP_WETGRASS, CP_WETGRASS_LIT, CP_WETGRASS_DARK,
  /* Kind 4 (joker_money) appends its Gotham-night roles after kind 3's block,
     so no earlier kind's rows ever move. */
  CP_GOTHAM_SKY, CP_GOTHAM_SKY_LOW, CP_GOTHAM_FAR, CP_GOTHAM_MID, CP_GOTHAM_NEAR,
  CP_GOTHAM_WIN, CP_GOTHAM_WIN_DIM, CP_BILL, CP_BILL_SHADE, CP_BILL_INK,
  CP_JOKER_HAIR, CP_JOKER_FACE, CP_JOKER_GRIN, CP_JOKER_SUIT, CP_JOKER_SHIRT,
  CP_SEARCHLIGHT, CP_PARADE_RED, CP_PARADE_GOLD,
  CP_BAT_GREY, CP_BAT_DARK, CP_BAT_CAPE, CP_BAT_SIGNAL,
  /* Kind 5 (intruders) appends its red-alert roles after kind 4's block, so
     no earlier kind's rows ever move. */
  CP_ALERT_BG, CP_ALERT_BG_LOW, CP_ALERT_GRID, CP_ALERT_RED, CP_ALERT_RED_HI,
  CP_ALERT_RED_DIM, CP_ALERT_BEAM, CP_ALERT_AMBER, CP_ALERT_PANEL, CP_ALERT_STEEL,
  /* Kinds 6-7 (lower-level intruder alerts) swap the red roles for yellow;
     they also get their own room tint so the scene never reads orange. */
  CP_ALERT_ORANGE, CP_ALERT_ORANGE_HI, CP_ALERT_ORANGE_DIM, CP_ALERT_ORANGE_BEAM,
  CP_ALERT_YBG, CP_ALERT_YBG_LOW, CP_ALERT_YGRID, CP_ALERT_YPANEL, CP_ALERT_YSTEEL,
  /* Kind 9 (bozo) appends the true C64 palette after kind 8's block, so no
     earlier kind's rows ever move. Values are the canonical VIC-II colours. */
  CP_C64_BLACK, CP_C64_WHITE, CP_C64_RED, CP_C64_CYAN,
  CP_C64_PURPLE, CP_C64_GREEN, CP_C64_BLUE, CP_C64_YELLOW,
  CP_C64_ORANGE, CP_C64_BROWN, CP_C64_LRED, CP_C64_DGREY,
  CP_C64_MGREY, CP_C64_LGREEN, CP_C64_LBLUE, CP_C64_LGREY,
  /* Kind 11 (pelham) appends its Factorio-rail + monochrome-film roles after
     kind 9's C64 block, so no earlier kind's rows ever move. Sampled from
     dev/captures/pelham/ (trailer still, desert close-up, loop shot, and the
     1974 press photo's grey ladder). */
  CP_RAIL_GRASS, CP_RAIL_GRASS_LIT, CP_RAIL_GRASS_DARK, CP_RAIL_DIRT, CP_RAIL_DIRT_DARK,
  CP_RAIL_BALLAST, CP_RAIL_BALLAST_LIT, CP_RAIL_SLEEPER, CP_RAIL_STEEL, CP_RAIL_STEEL_LIT,
  CP_RAIL_SAND, CP_RAIL_SAND_LIT, CP_RAIL_SAND_DARK, CP_RAIL_WATER, CP_RAIL_WATER_LIT,
  CP_RAIL_TREE_GRN, CP_RAIL_TREE_GRN_LIT, CP_RAIL_TREE_AUT, CP_RAIL_TREE_AUT_LIT, CP_RAIL_TREE_DARK,
  CP_RAIL_LOCO, CP_RAIL_LOCO_LIT, CP_RAIL_LOCO_DARK, CP_RAIL_CAB_RED, CP_RAIL_CAB_RED_LIT,
  CP_RAIL_WAGON, CP_RAIL_WAGON_LIT, CP_RAIL_WAGON_DARK, CP_RAIL_ROOF,
  CP_RAIL_POLE, CP_RAIL_POLE_DARK, CP_RAIL_WIRE, CP_RAIL_SIGNAL_G, CP_RAIL_SIGNAL_R,
  CP_RAIL_INS_PINK, CP_RAIL_INS_PURPLE, CP_RAIL_PLATE,
  CP_RAIL_ROAD, CP_RAIL_ROAD_DARK, CP_RAIL_ROAD_LIT,
  CP_PEL_BW0, CP_PEL_BW1, CP_PEL_BW2, CP_PEL_BW3, CP_PEL_BW4, CP_PEL_BW5,
  CP_PEL_NOSE, CP_PEL_BOARD, CP_PEL_BOARD_INK,
  /* Kind 12 (pipe dream) appends its Amiga puzzle roles after kind 11's
     block, so no earlier kind's rows ever move. The Assembly Line / Lucas
     Arts look: dark blue-grey board, cyan steel pipes, green ooze. */
  CP_PD_BG, CP_PD_BG_DARK, CP_PD_GRID, CP_PD_GRID_LIT,
  CP_PD_PIPE, CP_PD_PIPE_LIT, CP_PD_PIPE_DARK, CP_PD_PIPE_EDGE,
  CP_PD_OOZE, CP_PD_OOZE_LIT, CP_PD_OOZE_DARK,
  CP_PD_START, CP_PD_END, CP_PD_PANEL, CP_PD_PANEL_LIT, CP_PD_PANEL_DARK,
  CP_PD_TEXT, CP_PD_TEXT_DIM, CP_PD_WARN, CP_PD_GOOD, CP_PD_CURSOR,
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
      {198, 214, 232}, {150, 168, 190}, {96, 96, 122},  {72, 72, 98},   {54, 52, 76},
      {104, 82, 60},  {76, 58, 42},    {138, 112, 80},  {88, 104, 128}, {150, 172, 196},
      {98, 104, 86},  {62, 68, 54},    {132, 140, 116}, {86, 52, 36},
      {124, 84, 48},  {88, 58, 34},    {196, 154, 62},  {224, 214, 188}, {168, 190, 208},
      {196, 192, 182}, {56, 50, 46},   {30, 62, 36},    {238, 234, 220}, {250, 214, 120},
      {46, 92, 52},    {74, 128, 76},  {30, 66, 40},
      {18, 16, 38},    {44, 34, 66},   {30, 26, 52},    {40, 34, 66},    {22, 18, 36},
      {244, 208, 110}, {150, 128, 74}, {168, 200, 152}, {128, 160, 116}, {40, 62, 44},
      {52, 160, 72},   {232, 236, 224}, {196, 32, 48},  {96, 44, 140},   {232, 140, 40},
      {214, 224, 244}, {176, 40, 48},  {224, 184, 72},
      {120, 124, 140}, {52, 54, 66},   {20, 20, 30},    {244, 238, 200},
      {24, 2, 8},      {48, 4, 12},    {64, 8, 16},     {224, 0, 16},   {255, 24, 40},
      {136, 4, 16},    {255, 56, 72},  {255, 190, 80},  {16, 2, 6},     {92, 20, 30},
      {232, 184, 20},  {255, 224, 64}, {136, 104, 12},  {255, 236, 120},
      {22, 18, 4},     {44, 36, 8},    {60, 50, 14},    {14, 12, 4},     {104, 92, 36},
      /* Kind 9: the canonical C64 (VIC-II) palette. */
      {0, 0, 0},       {255, 255, 255}, {104, 55, 43},   {112, 164, 178},
      {111, 61, 134},  {88, 172, 77},   {64, 49, 141},   {191, 206, 114},
      {111, 78, 40},   {87, 66, 0},     {154, 103, 89},  {68, 68, 68},
      {108, 108, 108}, {154, 210, 132}, {108, 94, 181},  {149, 149, 149},
      /* Kind 11: rail-world roles sampled from dev/captures/pelham/ (muted
         olive grass, grey ballast, teal water, maroon loco with red cab,
         grey-brown wagons, tan catenary wire) plus the 1974 press photo's
         six-step monochrome ladder and its flesh tone. */
      {56, 48, 16},    {80, 64, 24},    {36, 32, 8},     {72, 48, 24},   {48, 32, 16},
      {72, 72, 72},    {96, 96, 96},    {48, 48, 48},    {120, 120, 120}, {168, 168, 168},
      {144, 96, 48},   {168, 120, 60},  {120, 80, 40},   {0, 96, 120},   {48, 148, 168},
      {48, 64, 16},    {80, 96, 32},    {96, 72, 24},    {128, 96, 40},  {24, 24, 0},
      {64, 24, 24},    {96, 40, 36},    {32, 12, 12},    {176, 40, 48},  {216, 72, 64},
      {72, 56, 44},    {104, 84, 68},   {40, 32, 24},    {88, 76, 64},
      {120, 72, 40},   {72, 44, 24},    {176, 128, 64},  {64, 208, 96},  {224, 48, 48},
      {216, 96, 160},  {128, 48, 160},  {176, 176, 184},
      {96, 96, 96},    {40, 40, 40},    {140, 140, 140},
      {26, 24, 22},    {64, 62, 58},    {104, 102, 98},  {148, 146, 140},
      {196, 194, 188}, {238, 236, 230},
      {214, 176, 152}, {232, 214, 178}, {40, 28, 22},
      /* Kind 12: Pipe Dream - dark blue-grey board, cyan steel pipes with a
         bright lit edge, toxic green ooze, amber start / red end markers,
         Workbench-grey side panel, white cursor. */
      {24, 28, 48},    {16, 18, 32},    {40, 48, 72},    {56, 66, 96},
      {96, 148, 176},  {140, 196, 220}, {56, 92, 116},   {32, 52, 68},
      {88, 196, 64},   {140, 232, 96},  {48, 128, 40},
      {224, 168, 48},  {216, 64, 56},   {88, 92, 108},   {120, 126, 144}, {56, 60, 72},
      {232, 236, 244}, {148, 156, 176}, {232, 120, 48},  {120, 224, 128}, {248, 248, 252},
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

// ---------------------------------------------------------------------------
// The cinematic's UI face: L-Space Cine 5x7, the hand-placed pixel design
// (messed-up g and y and all), carried IN THE BINARY as TrueType bytes.
// The font is generated pixel-exact from the original bitmap tables
// (dev/font/tools/gen_cine_ttf.py): 100 font units per bitmap pixel, so at
// 7 pt / an explicit 72 dpi with hinting off, one font pixel rasterizes to
// exactly one screen pixel. Each glyph is rasterized once, thresholded back
// into Uint8 row bytes, and cached; the text/wrap/typing pipeline below runs
// on those rows. The original tables live on in dev/font/src as the TEST
// ORACLE: make test (test_cine_ttf) compares every glyph of the embedded
// font against them, so a regenerated font that drifts fails the build.
// ---------------------------------------------------------------------------
#include "cine_ttf_data.inc"

// A bitmap face: glyph rows, cell size, and a codepoint->glyph resolver.
// The shared text helpers draw through whatever face is current, so a new
// scene can bring a whole new font (any cell size, any script) without
// touching the text/wrap/typing code.
typedef struct {
  int cell_w, cell_h;
  const Uint8 *(*rows)(int codepoint);  // NULL = no glyph (draws '?')
} CineFace;

// The accent codepoints the font covers beyond ASCII, in the font's order -
// the cache slots after the 95 ASCII glyphs. test_cine_ttf walks this same
// list against the oracle tables, so font and list cannot drift apart.
static const unsigned short cine_acc_code[] = {
    0x00E9, 0x00E8, 0x00EA, 0x00EB, 0x00E0, 0x00E2, 0x00E7,
    0x00EE, 0x00EF, 0x00F4, 0x00FB, 0x00F9, 0x00FC,
    0x00C9, 0x00C8, 0x00CA, 0x00C0, 0x00C2, 0x00C7,
    0x00CE, 0x00D4, 0x00DB, 0x0152, 0x0153, 0x00AB, 0x00BB,
};
#define CINE_ACC_COUNT (sizeof(cine_acc_code) / sizeof(cine_acc_code[0]))

// Rasterized glyph cache: ASCII 32-126 plus the accents above.
enum { CINE_TTF_GLYPHS = 95 + CINE_ACC_COUNT };
static Uint8 cine_ttf_rows[CINE_TTF_GLYPHS][7];
static bool cine_ttf_done[CINE_TTF_GLYPHS];
static TTF_Font *cine_ttf_font = NULL;

static int cine_ttf_slot(int cp) {
  if (cp >= 32 && cp <= 126) return cp - 32;
  for (size_t i = 0; i < CINE_ACC_COUNT; i++)
    if (cine_acc_code[i] == cp) return 95 + (int)i;
  return -1;
}

// Rebuild one glyph's row bytes from the embedded TTF. The glyph image is
// placed by its metrics (maxy = rows above the baseline, minx = left
// bearing), exactly the reconstruction dev/font/tools/verify_ttf_pixels.py
// proves against the oracle tables. The g's descender tail is baked into the
// font below the baseline; the cell stays 7 rows and the two text bars draw
// the tail themselves, so the tail row is simply not copied here.
//
// The off-grid guard stays: at the native size the ink box never exceeds the
// cell. A glyph that lands off the grid draws as '?' rather than shifted
// rows - with the DPI pinned and make test gating the font against the
// oracle, this can only fire on a genuinely broken rasterizer.
static bool cine_ttf_rasterize(int slot, int cp) {
  SDL_Color white = {255, 255, 255, 255};
  SDL_Surface *glyph = TTF_RenderGlyph_Blended(cine_ttf_font, (Uint32)cp, white);
  if (!glyph) return false;
  int minx = 0, maxx = 0, miny = 0, maxy = 0, adv = 0;
  TTF_GetGlyphMetrics(cine_ttf_font, (Uint32)cp, &minx, &maxx, &miny, &maxy, &adv);
  Uint8 rows[7] = {0, 0, 0, 0, 0, 0, 0};
  bool ok = true;
  // The g's tail row hangs one below the baseline, so maxy - miny <= 8.
  if (maxx - minx > 5 || maxy - miny > 8 || minx < 0 || maxy > 7) ok = false;
  if (ok && SDL_LockSurface(glyph)) {
    const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(glyph->format);
    // TTF_RenderGlyph_Blended returns a FULL-CELL surface: ascent rows above
    // the baseline plus the descender row, the glyph already at its cell
    // position with blank padding around it - not a tight ink box. Surface
    // row y IS cell row y; for the g the last row is the tail below the
    // baseline and falls outside the 7-row cell, which the bars draw.
    for (int y = 0; y < glyph->h; y++) {
      int row = y;
      if (row >= 7) continue;  // the g tail lives below the cell
      const Uint8 *src = (const Uint8 *)glyph->pixels + y * glyph->pitch;
      for (int x = 0; x < glyph->w; x++) {
        int col = x;
        Uint8 r, g, b, a;
        SDL_GetRGBA(*(const Uint32 *)(src + x * 4), fmt, NULL, &r, &g, &b, &a);
        if (a < 128) continue;  // blank advance padding is fine
        if (col >= 5) { ok = false; continue; }  // ink outside the cell: off-grid
        rows[row] |= (Uint8)(0x10 >> col);
      }
    }
    SDL_UnlockSurface(glyph);
  } else if (ok) {
    ok = false;
  }
  SDL_DestroySurface(glyph);
  if (ok) memcpy(cine_ttf_rows[slot], rows, 7);
  return ok;
}

static const Uint8 cine_empty_rows[7] = {0, 0, 0, 0, 0, 0, 0};

static const Uint8 *cine_ttf_face_rows(int cp) {
  if (cp == ' ') return cine_empty_rows;
  int slot = cine_ttf_slot(cp);
  if (slot < 0 || !cine_ttf_font) return NULL;  // outside the face: '?'
  if (!cine_ttf_done[slot]) {
    cine_ttf_done[slot] = true;
    if (!cine_ttf_rasterize(slot, cp)) return NULL;
  }
  return cine_ttf_rows[slot];
}

static const CineFace CINE_FACE_TTF = {5, 7, cine_ttf_face_rows};
static const CineFace *cine_face = &CINE_FACE_TTF;

// Open the embedded font once. The size is pinned to 7 px at an explicit
// 72 dpi - TTF_OpenFont alone can inherit a display-scale-dependent DPI on a
// real desktop, which rasterizes off the pixel grid and shifts every row.
// The ascent check confirms the grid before any glyph is drawn. SDL_ttf must
// be initialized first (the app does it at startup; offscreen harnesses that
// skip it get no text rather than a crash inside the library).
static void cine_select_face(void) {
  if (!cine_ttf_font && TTF_WasInit()) {
    SDL_IOStream *io = SDL_IOFromConstMem(cine_ttf_data, cine_ttf_data_len);
    if (!io) return;
    cine_ttf_font = TTF_OpenFontIO(io, true, 7.0f);
    if (!cine_ttf_font) return;
    TTF_SetFontHinting(cine_ttf_font, TTF_HINTING_NONE);
    if (!TTF_SetFontSizeDPI(cine_ttf_font, 7.0f, 72, 72) ||
        TTF_GetFontAscent(cine_ttf_font) != 7) {
      TTF_CloseFont(cine_ttf_font);
      cine_ttf_font = NULL;
    }
  }
}

// Decode one UTF-8 character at s into a codepoint; *len = bytes consumed.
// Invalid sequences consume one byte and decode to '?' so walking never stalls.
static int cine_char(const char *s, int *len) {
  unsigned char c = (unsigned char)s[0];
  if (c < 0x80) { *len = 1; return c; }
  if ((c & 0xE0) == 0xC0 && ((unsigned char)s[1] & 0xC0) == 0x80) {
    *len = 2;
    return ((c & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F);
  }
  if ((c & 0xF0) == 0xE0 && ((unsigned char)s[1] & 0xC0) == 0x80 &&
      ((unsigned char)s[2] & 0xC0) == 0x80) {
    *len = 3;
    return ((c & 0x0F) << 12) | (((unsigned char)s[1] & 0x3F) << 6) |
           ((unsigned char)s[2] & 0x3F);
  }
  *len = 1;
  return '?';
}

// The rows of a codepoint in the current face, falling back to '?'.
static const Uint8 *cine_rows(int cp) {
  const Uint8 *rows = cine_face->rows(cp);
  return rows ? rows : cine_face->rows('?');
}

// The used column range of a glyph (0 = leftmost of the cell).
static void cine_glyph_span_cp(int cp, int *lo, int *hi) {
  const Uint8 *rows = cine_rows(cp);
  int w = cine_face->cell_w, h = cine_face->cell_h;
  Uint8 any = 0;
  for (int row = 0; row < h; row++) any |= rows[row];
  Uint8 left = (Uint8)(1u << (w - 1));
  *lo = 0;
  *hi = w - 1;
  while (*lo < w - 1 && !(any & (left >> *lo))) (*lo)++;
  while (*hi > *lo && !(any & (left >> *hi))) (*hi)--;
}

static void cine_glyph_span(char ch, int *lo, int *hi) {
  cine_glyph_span_cp((unsigned char)ch, lo, hi);
}

// Draw one glyph of the current face at logical pixel (x, y), crisp as
// designed, trimmed of its blank left columns so x is where the ink starts.
static void cine_glyph_cp(int x, int y, int cp, int colour) {
  const Uint8 *rows = cine_rows(cp);
  int h = cine_face->cell_h;
  Uint8 left = (Uint8)(1u << (cine_face->cell_w - 1));
  int lo, hi;
  cine_glyph_span_cp(cp, &lo, &hi);
  for (int row = 0; row < h; row++) {
    for (int col = lo; col <= hi; col++) {
      if (rows[row] & (left >> col)) cine_put(x + col - lo, y + row, colour);
    }
  }
}

static void cine_glyph(int x, int y, char ch, int colour) {
  cine_glyph_cp(x, y, (unsigned char)ch, colour);
}

// Pixel advance of one codepoint: its inked width plus a 1 px gap, so narrow
// letters sit close without ever touching; a space stays 4 px so words still
// read as separate.
static int cine_adv_cp(int cp) {
  if (cp == ' ') return 4;
  int lo, hi;
  cine_glyph_span_cp(cp, &lo, &hi);
  return hi - lo + 2;
}

static int cine_adv(char ch) { return cine_adv_cp((unsigned char)ch); }

// UTF-8 aware width of the whole string (n < 0) or its first n characters.
static int cine_text_w_utf8(const char *s, int n) {
  int w = 0, count = 0;
  while (*s && (n < 0 || count < n)) {
    int len, cp = cine_char(s, &len);
    w += cine_adv_cp(cp);
    s += len;
    count++;
  }
  return w > 0 ? w - 1 : 0;
}

// Draw a UTF-8 string at (x, y) in the current face; returns the end x.
static int cine_text_utf8(int x, int y, const char *s, int colour) {
  int ax = x;
  while (*s) {
    int len, cp = cine_char(s, &len);
    cine_glyph_cp(ax, y, cp, colour);
    ax += cine_adv_cp(cp);
    s += len;
  }
  return ax;
}

// Decode a UTF-8 string into codepoints so the typing/wrapping loops can work
// per character. Returns the character count (capped at cap).
static int cine_decode(const char *s, int *out, int cap) {
  int n = 0;
  while (*s && n < cap) {
    int len;
    out[n++] = cine_char(s, &len);
    s += len;
  }
  return n;
}

// The hero: a front-view figure like the reference sprite - red tunic, dark
// hair, grey trousers, tan boots, and a short sword at his side. 12x24, two
// walk frames. When `sword_up` is set he carries the blade drawn overhead
// instead of sheathed, which is how kind 3's traveller appears.
static void cine_hero(int x, int y, int frame, const int *palette, int sword_up) {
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
  int gold = palette ? palette[CP_WINDOW_GLOW] : CP_WINDOW_GLOW;
  int steel = palette ? palette[CP_WHITE] : CP_WHITE;
  int back = palette ? palette[CP_STONE] : CP_STONE;
  int gripc = palette ? palette[CP_WOOD] : CP_WOOD;
  if (sword_up) {
    // The blade drawn: his sword arm goes straight up off his right shoulder
    // and the steel runs from the fist to above his head. The same three-tone
    // blade as the sheathed version - bright edge, shaded back, dark outline -
    // so the weapon reads as the same object, not a walking stick.
    int ax = x + 1;  // the raised arm hangs just off his right side
    for (int i = 0; i < 5; i++)
      cine_put(ax, y + 7 - i, palette ? palette[CP_SKIN] : CP_SKIN);  // forearm
    for (int c = ax - 2; c <= ax + 2; c++) cine_put(c, y + 2, gold);  // crossguard
    cine_put(ax - 2, y + 2, CP_OUTLINE);
    cine_put(ax + 2, y + 2, CP_OUTLINE);
    for (int i = 0; i < 10; i++) {  // the blade, rising above the head
      int by = y - 9 - i;
      cine_put(ax, by, steel);
      cine_put(ax + 1, by, back);
      cine_put(ax + 2, by, CP_OUTLINE);
    }
    cine_put(ax, y - 19, steel);  // the point
    cine_put(ax, y - 20, CP_OUTLINE);
    return;
  }
  // The sword he carries point-down at his left side. A wide brass crossguard,
  // a pommel and a two-pixel steel blade with a bright edge and a dark back are
  // what make it read as a weapon rather than a walking stick. Drawn after the
  // body so it sits out from him, and outlined so it separates from the grass.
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
static void cine_draw_text_bar(double beat_time, const char *message, double heading,
                               const char *stats) {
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
  const char *labels[5][2] = {
      {i18n("Item"), i18n("Magic")}, {i18n("Talk"), i18n("Buy")},
      {i18n("Use"), i18n("Cast")}, {i18n("Take"), i18n("Look")},
      {i18n("Give"), i18n("Help")},
  };
  int bx0 = 186, bw = 28, bh = 8, bgap = 2, vgap = 0;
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
      int tx0 = bxx + (bw - cine_text_w_utf8(lab, -1)) / 2;  // centred
      int ty0 = byy + (bh - 7) / 2;
      cine_text_utf8(tx0 + 1, ty0 + 1, lab, CP_BLACK);  // drop shadow
      cine_text_utf8(tx0, ty0, lab, CP_WHITE);
    }
  }
  // --- date readout (replaces the compass rose) ---------------------------
  // The same format the main date line uses, minus the year: "%A, %d %B", set on
  // two lines at the right of the bar, drawn straight on the dark stone in a
  // light parchment ink (no plate behind it).
  (void)heading;
  // The widest date ("30 September") is 69 px, so the region runs from just
  // past the button frames to the screen edge.
  int dx0 = bx0 + 2 * bw + bgap + 3, dwr = CINE_W - dx0;  // the region the date is centred in
  static char dline[2][24];
  static int cached_yday = -1;
  static unsigned cached_epoch = 0;
  time_t raw = time(NULL);
  struct tm tmn;
  if (localtime_safe(&raw, &tmn) &&
      (tmn.tm_yday != cached_yday || i18n_locale_epoch() != cached_epoch)) {
    cached_yday = tmn.tm_yday;
    cached_epoch = i18n_locale_epoch();
    strftime(dline[0], sizeof dline[0], "%A,", &tmn);
    strftime(dline[1], sizeof dline[1], "%d %B", &tmn);
  }
  int blk_h = 12 + 7;  // two lines: 12px leading plus the 7px glyph height
  int ipy = y0 + (CINE_BAR_H - blk_h) / 2;
  for (int ln = 0; ln < 2; ln++) {
    // UTF-8 aware: French weekdays/months carry accents ("jeudi", "décembre").
    int sx = dx0 + (dwr - cine_text_w_utf8(dline[ln], -1)) / 2;  // centred in the region
    cine_text_utf8(sx, ipy + ln * 12, dline[ln], CP_PARCH);
  }
  // --- parchment text panel ----------------------------------------------
  int pw = 184;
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
  // Lines break on whole words, by pixel width. Decoded to codepoints first so
  // UTF-8 accents type and wrap as single characters.
  int cps[512];
  int len = cine_decode(message, cps, 512);
  int shown = (int)(beat_time * 20.0);
  if (shown > len) shown = len;
  const int max_w = pw - 7 - 4;
  int wrap_at[3];
  int lines = 1, at = 0;
  while (at < len && lines < 3) {
    int end = at, w = 0;
    while (end < len && w + cine_adv_cp(cps[end]) - 1 <= max_w) w += cine_adv_cp(cps[end++]);
    if (end >= len) {
      end = len;
    } else {  // back off to a whole word
      int sp = end;
      while (sp > at && cps[sp - 1] != ' ') sp--;
      if (sp > at + 1) end = sp;  // else a word longer than the line: break it
    }
    wrap_at[lines - 1] = end;
    at = end;
    while (at < len && cps[at] == ' ') at++;  // leading spaces start the next line
    lines++;
  }
  wrap_at[lines - 1] = len;
  int ty = y0 + 2;
  for (int ln = 0; ln < lines; ln++) {
    int start = ln ? wrap_at[ln - 1] : 0;
    while (start < len && cps[start] == ' ') start++;
    int end = wrap_at[ln];
    int n = shown - start;
    if (n <= 0) break;
    if (n > end - start) n = end - start;
    int tx = 7;
    for (int i = 0; i < n; i++) {
      int c = cps[start + i];
      cine_glyph_cp(tx, ty, c, CP_TEXT);
      // The original 5x7 'g' has no descender (its bowl ends at row 6). Draw a
      // small tail hook one row below, leaving the upper part untouched.
      if (c == 'g') {
        int lo, hi;
        cine_glyph_span('g', &lo, &hi);
        Uint8 tail = 0x0E;  // cols 1-3, a left-sweeping hook under the bowl
        for (int col = 0; col < 5; col++)
          if (tail & (0x10 >> col)) cine_put(tx + col - lo, ty + 7, CP_TEXT);
      }
      tx += cine_adv_cp(c);
    }
    // The typing cursor: a block after the last revealed character, but only on
    // the line the reveal head is on (shown within this line) so finished
    // wrapped lines don't keep a stale second cursor.
    if (shown < len && shown <= end && ((int)(beat_time * 3.0) & 1))
      cine_fill(tx, ty, 5, 7, CP_TEXT);
    ty += 10;
  }
  // The status line along the bottom of the panel, like the game's stat row.
  // Each scene passes its own; Tambry's stats are the default.
  if (!stats) stats = "Brv:8 Lck:6 Knd:5 Vit:4 Wlth:12";
  for (int i = 0, ax = 0; stats[i]; ax += cine_adv(stats[i++])) {
    cine_glyph(7 + ax, y0 + CINE_BAR_H - 9, stats[i], CP_PARCH_EDGE);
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

  // The sky's light source: a sun through the day and amber dusk, a half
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
    int moon_x = 60 + (int)(sin(time * 0.05) * 5.0), moon_y = 9;
    for (int dy = -4; dy <= 4; dy++)
      for (int dx = -4; dx <= 0; dx++)
        if (dx * dx + dy * dy <= 17) cine_put(moon_x + dx, moon_y + dy, CP_MOON);
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 0; dx++) cine_put(moon_x + dx, moon_y + dy, CP_WHITE);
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
    // The castle is one solid colour that changes as he comes nearer: while it
    // is still far off (its first two stages) it takes the sky's own colours, so
    // it is only a faint shape on the horizon; once he is close it turns pale
    // stone grey. No dithering, no palette flip - just the tone switching.
    (void)night;
    static const int sky_tops[3] = {CP_SKY_DAY, CP_SKY_AMBER, CP_SKY_INDIGO};
    static const int sky_lows[3] = {CP_SKY_DAY_LOW, CP_SKY_AMBER_LOW, CP_SKY_INDIGO_LOW};
    int body, trim;
    if (near > 0.85) {
      body = CP_CASTLE_NEAR;
      trim = CP_CASTLE_TRIM;
    } else {
      body = sky_lows[light];
      trim = sky_tops[light];
    }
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
  cine_hero(hero_x, hero_feet - 24, hero_frame, sprite_map, 0);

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
      message = i18n("You start your journey in your home village of Tambry. It is morning.");
      beat_start = 0.0;
      break;
    case 1:
      message = i18n("You follow the old stone road north. The smoke of the town rises ahead.");
      beat_start = 14.0;
      break;
    case 2:
      message = i18n("The road to the castle is closed. The goblins have taken the bridge.");
      beat_start = 28.0;
      break;
    case 3:
      message = i18n("\"Then you must find another way north.\" The villager points the way.");
      beat_start = 44.0;
      break;
    case 4:
      message = i18n("You turn north. The windows of Tambry glow behind you in the dusk.");
      beat_start = 60.0;
      break;
    default:
      message = i18n("Somewhere to the north, past the dark water, the goblins wait.");
      beat_start = 76.0;
      break;
  }
  cine_draw_text_bar(time - beat_start, message, heading, NULL);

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

// ===========================================================================
// Kind 3: The Crossroads Outside Elvenwood
// ---------------------------------------------------------------------------
// A rain-soaked evening on the road, built from the same 320x200 indexed
// framebuffer, the same 5x7 UI face and the same village props as kind 2, but
// turned sideways. Where Tambry's camera tracks a road running away from the
// viewer, this one lies ACROSS the screen: the road is a band of fixed rows and
// the camera pans along it in world x, so the ruts, puddles and verges stream
// past from the side. Six scripted beats over 90 s: the bandit asks, you draw,
// he runs, she hands you the cracked watch, and walks off toward Elvenwood.
// ===========================================================================

// Remap a palette index through an optional dusk table, so every sprite in this
// scene can be pushed a tone darker without duplicating its pixel maps.
#define CRP(i) (pal ? pal[i] : (i))

// The road's geometry, shared by every band function below.
enum { CR_SKY_LINE = 30, CR_ROAD_TOP = 76, CR_ROAD_BOT = 112 };

// A filled ellipse with an optional outline ring. Integer test only, so it
// lands on exact pixel boundaries like the rest of the framebuffer.
static void cr_blob(int cx, int cy, int rx, int ry, int fill, int edge) {
  if (rx < 1 || ry < 1) return;
  int lim = rx * rx * ry * ry;
  for (int dy = -ry; dy <= ry; dy++) {
    for (int dx = -rx; dx <= rx; dx++) {
      int v = dx * dx * ry * ry + dy * dy * rx * rx;
      if (v > lim) continue;
      cine_put(cx + dx, cy + dy, (edge && v > lim * 7 / 10) ? edge : fill);
    }
  }
}

// A one-pixel line, for legs, branches, reins and the spokes of a tipped wheel.
static void cr_line(int x0, int y0, int x1, int y1, int colour) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0);
  int n = dx > dy ? dx : dy;
  if (!n) {
    cine_put(x0, y0, colour);
    return;
  }
  for (int i = 0; i <= n; i++) {
    cine_put(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, colour);
  }
}

// The cracked pocket watch, defined below; the woman holds it out.
static void cr_watch(int x, int y, int big, const int *pal);

// The rain-ring clock: each surface ring pops on its own offset cycle so the
// puddles never blink in unison. Returns seconds into a 0.9 s cycle.
static double cr_ring_time(double time, unsigned int h) {
  return fmod(time * 1.1 + (double)(h % 100u) * 0.13, 0.9);
}

// The wet evening sky: no sun, only a low cloud deck with a dying amber break
// along the horizon and heavy cloud heads rolling slowly across it. Dithered
// bands, never a gradient. `dim` 0 = dusk, 1 = closing, 2 = full dark.
static void cr_draw_sky(int dim, double time) {
  static const int tops[3] = {CP_CLOUD_HI, CP_CLOUD_MID, CP_SKY_INDIGO};
  static const int lows[3] = {CP_CLOUD_LO, CP_CLOUD_LO, CP_SKY_INDIGO_LOW};
  int top = tops[dim], low = lows[dim];
  // The sky runs all the way down to the treeline; CINE_SKY_H alone stops short.
  const int sky_h = CR_SKY_LINE;
  for (int band = 0; band < 4; band++) {
    int y0 = band * sky_h / 4, y1 = (band + 1) * sky_h / 4;
    cine_fill(0, y0, CINE_W, y1 - y0, band < 2 ? top : low);
  }
  // Cloud heads: slow dark rolls drifting left, so the deck is never still.
  for (int k = 0; k < 9; k++) {
    unsigned int h = fx_hash(7717u, (unsigned)k);
    int cx = (int)((h % (unsigned)(CINE_W + 80))) - (int)(time * 3.0) - 40;
    cx = ((cx % (CINE_W + 80)) + (CINE_W + 80)) % (CINE_W + 80) - 40;
    int cy = 2 + (int)((h >> 9) % (unsigned)(sky_h - 6));
    int rx = 12 + (int)((h >> 15) % 14u);
    cr_blob(cx, cy, rx, 3, dim == 2 ? CP_SKY_INDIGO : CP_CLOUD_MID, low);
  }
  // The sky/wall boundary is painted by the thicket pass, not a separate
  // dither band, so it has no broken checker seam.
}

// The far bank: a wall of dark woodland behind the road, so the crossroads sits
// in a clearing rather than in open country. A solid thicket field with a
// speckled canopy and an uneven top edge.
static void cr_draw_thicket(int cam_x, int dim) {
  // A rain-soaked evening, so the wood is dark and desaturated from the first
  // frame and only deepens from there: never the bright day-green of Tambry.
  int wall = dim == 2 ? CP_GRASS_SHADOW : CP_WETGRASS_DARK;
  (void)cam_x;
  cine_fill(0, CR_SKY_LINE, CINE_W, CR_ROAD_TOP - CR_SKY_LINE, wall);
  // Flat, uninterrupted woodland from the horizon to the road.  No random
  // canopy pixels or separate fir pass are allowed to cross CR_SKY_LINE.
  cine_fill(0, CR_SKY_LINE, CINE_W, CR_ROAD_TOP - CR_SKY_LINE, wall);
  // Clean treeline: a flat, single-height canopy.  The old rounded-lobe loop
  // crossed the sky/ground boundary at every other sine phase and produced the
  // white/blue teeth visible in the live frame.  No canopy pixel is allowed to
  // cross CR_SKY_LINE here.
  cine_fill(0, CR_SKY_LINE - 2, CINE_W, 2, wall);
  cine_fill(0, CR_SKY_LINE, CINE_W, 3, wall);
}

// The road, running across the screen. Mud rather than cobbles: a wet brown
// bed with two cart ruts, stone edging along both sides, and puddles that hold
// the grey sky. Everything is fixed in world x, so panning the camera slides it
// past the viewer exactly as kind 2's cobbles stream downward.
static void cr_draw_road(int cam_x, int dim, double time) {
  int bed = CP_MUD, bed_dark = CP_MUD_DARK, lit = dim == 2 ? CP_MUD : CP_MUD_LIT;
  cine_fill(0, CR_ROAD_TOP, CINE_W, CR_ROAD_BOT - CR_ROAD_TOP, bed);
  // The near edge lies wetter and darker than the far one.
  cine_fill(0, CR_ROAD_BOT - 4, CINE_W, 4, bed_dark);
  // Two cart ruts: dark grooves with a raised crown between them, dashed by the
  // world lattice so they are worn rather than perfect.
  for (int px = 0; px < CINE_W; px++) {
    int wx = px + cam_x;
    int w = ((wx % 16) + 16) % 16;
    if (w < 3) continue;  // rut gaps let the bed show through
    for (int r = 0; r < 2; r++) {
      int ry = CR_ROAD_TOP + (r ? 20 : 8);
      cine_put(px, ry, bed_dark);
      cine_put(px, ry + 1, bed_dark);
      cine_put(px, ry + 2, r ? bed_dark : lit);
    }
    if (w == 8) cine_put(px, CR_ROAD_TOP + 14, lit);  // the crown between them
  }
  // Trodden mud texture: darker and lighter speckle on a world lattice.
  for (int py = CR_ROAD_TOP; py < CR_ROAD_BOT; py++) {
    for (int px = 0; px < CINE_W; px++) {
      int wx = px + cam_x;
      unsigned int h = (unsigned int)(wx * 11 + py * 19) * 2654435761u;
      if ((h >> 24) % 13 == 0) cine_put(px, py, bed_dark);
      else if ((h >> 24) % 29 == 0) cine_put(px, py, lit);
    }
  }
  // Stone edging on both sides, block joints on a 6 px world pitch - the curbs
  // of the Tambry road turned on their side.
  for (int side = 0; side < 2; side++) {
    int ey = side ? CR_ROAD_BOT : CR_ROAD_TOP - 2;
    for (int px = 0; px < CINE_W; px++) {
      int wx = px + cam_x;
      int joint = (((wx % 6) + 6) % 6) == 0;
      cine_put(px, ey, joint ? CP_STONE_DARK : dim ? CP_STONE : CP_STONE_LIT);
      cine_put(px, ey + 1, dim == 2 ? CP_STONE_DARK : CP_STONE);
    }
  }
  // Puddles: flat grey ellipses holding the sky, each ringed by rain. Fixed in
  // world x, so they slide past as the camera pans.
  for (int k = 0; k < 14; k++) {
    unsigned int h = fx_hash(4409u, (unsigned)k);
    int wx = (int)(h % 900u);
    int px = wx - cam_x;
    if (px < -20 || px > CINE_W + 20) continue;
    int py = CR_ROAD_TOP + 7 + (int)((h >> 12) % (unsigned)(CR_ROAD_BOT - CR_ROAD_TOP - 14));
    int rx = 6 + (int)((h >> 20) % 9u);
    cr_blob(px, py, rx, 2, dim == 2 ? CP_WATER_DARK : CP_PUDDLE, bed_dark);
    for (int dx = -rx + 1; dx < rx - 1; dx += 2) cine_put(px + dx, py - 1, CP_PUDDLE_LIT);
    // Rain rings popping on the surface.
    for (int ring = 0; ring < 3; ring++) {
      unsigned int hr = fx_hash(h, 31u + (unsigned)ring);
      double rt = cr_ring_time(time, hr);
      if (rt < 0.15) continue;
      int rr = (int)(rt * 3.6);
      int cx = px - rx / 2 + (int)(hr % (unsigned)(rx + 1));
      int cy = py + (int)((hr >> 8) % 3u) - 1;
      cine_put(cx - rr, cy, CP_PUDDLE_LIT);
      cine_put(cx + rr, cy, CP_PUDDLE_LIT);
      if (rr > 1) {
        cine_put(cx, cy - 1, CP_PUDDLE_LIT);
        cine_put(cx, cy + 1, CP_PUDDLE_LIT);
      }
    }
  }
}

// The near verge: wet grass below the road, going darker toward the bottom of
// the frame, with the mud of the crossing smeared over its edge.
static void cr_draw_verge(int cam_x, int dim) {
  // Wet grass at dusk: a muted, darkened green rather than Tambry's vivid
  // day-grass, so the whole lower field sits in the evening from the start.
  int base = dim == 2 ? CP_GRASS_SHADOW : CP_WETGRASS;
  int speck = dim == 2 ? CP_GRASS_DARK : CP_WETGRASS_LIT;
  int dark = dim == 2 ? CP_GRASS_SHADOW : CP_WETGRASS_DARK;
  cine_fill(0, CR_ROAD_BOT + 2, CINE_W, CINE_PLAY_H - (int)CR_ROAD_BOT - 2, base);
  for (int py = CR_ROAD_BOT + 2; py < CINE_PLAY_H; py++) {
    for (int px = 0; px < CINE_W; px++) {
      int wx = px + cam_x;
      unsigned int h = (unsigned int)(wx * 7 + py * 13) * 2654435761u;
      if ((h >> 24) % 11 == 0) cine_put(px, py, speck);
      else if ((h >> 24) % 23 == 0) cine_put(px, py, dark);
    }
  }
  // Soaked where the road drains, so a dithered mud fringe lies along the
  // edging rather than a hard line.
  cine_dither(0, CR_ROAD_BOT + 1, CINE_W, 3, base, CP_MUD_DARK, 0.45);
  // Runoff channels cutting down from the road into the grass.
  for (int c = 0; c < 4; c++) {
    int wx = 90 + c * 210;
    int px = wx - cam_x;
    if (px < 0 || px > CINE_W - 4) continue;
    for (int dy = 0; dy < 9; dy++)
      cine_put(px + dy / 4, CR_ROAD_BOT + 2 + dy, dy & 1 ? CP_PUDDLE : CP_MUD_DARK);
  }
}

// The two lanes that branch off the crossroads and climb away into the trees,
// drawn as wedges narrowing toward the treeline. The right-hand one is the road
// to Elvenwood, so the village lights sit at its mouth; the left one goes down
// toward the swamp and stays bare.
static void cr_draw_lanes(int cam_x, int dim) {
  struct Lane {
    int wx;    // world column where the lane leaves the main road
    int top;   // world column where it reaches the treeline
    int wide;  // half-width where it meets the road
  };
  static const struct Lane lanes[2] = {{-40, -120, 13}, {250, 300, 12}};
  for (int l = 0; l < 2; l++) {
    int x0 = lanes[l].wx - cam_x, x1 = lanes[l].top - cam_x;
    if ((x0 < -40 && x1 < -40) || (x0 > CINE_W + 40 && x1 > CINE_W + 40)) continue;
    for (int row = CR_SKY_LINE; row < CR_ROAD_TOP; row++) {
      double u = (double)(CR_ROAD_TOP - row) / (double)(CR_ROAD_TOP - CR_SKY_LINE);
      double cx = x0 + (x1 - x0) * u;
      int half = (int)(lanes[l].wide * (1.0 - u * 0.72)) + 1;
      int mud = row < CR_SKY_LINE + 5 ? CP_MUD_DARK : dim == 2 ? CP_MUD_DARK : CP_MUD;
      for (int dx = -half; dx <= half; dx++) {
        int px = (int)(cx + dx);
        cine_put(px, row, mud);
        if (abs(dx) == half) cine_put(px, row, dim == 2 ? CP_STONE_DARK : CP_STONE);
      }
      // Water lies in the ruts of a lane too, since it climbs and drains.
      if (row % 5 == ((cam_x + row) & 3)) cine_put((int)cx, row, CP_PUDDLE_LIT);
    }
  }
}

// A dead birch: a pale leaning trunk with the dark horizontal eyes of the
// species and bare forked branches reaching up. Black with age on the lower
// half, which is what standing water does to birch.
static void cr_birch(int x, int y, int h, const int *pal) {
  int bark = CRP(CP_BIRCH), dark = CRP(CP_BIRCH_DARK), ink = CP_OUTLINE;
  for (int i = 0; i < h; i++) {
    int w = i > h - 6 ? 1 : 2;
    int tx = x - i / 14;  // leans as it rises
    for (int dx = 0; dx < w; dx++) cine_put(tx + dx, y - i, i > h * 2 / 3 ? dark : bark);
    cine_put(tx - 1, y - i, ink);
    if ((i % 7) == 3) cine_put(tx + w, y - i, ink);  // bark eyes
    if ((i % 11) == 5) cine_put(tx, y - i, dark);
  }
  // Bare branches: five forks off the upper trunk, each forking once more.
  int top = y - h;
  struct Tip {
    int dx, dy;
  };
  static const struct Tip tips[5] = {{-9, -7}, {-4, -12}, {5, -10}, {10, -5}, {2, -15}};
  for (int b = 0; b < 5; b++) {
    int bx = x - (h - 6) / 14 + (b < 2 ? -1 : 1), by = top + 3 + b * 2;
    cr_line(bx, by, bx + tips[b].dx, by + tips[b].dy, dark);
    cr_line(bx + tips[b].dx * 2 / 3, by + tips[b].dy * 2 / 3,
            bx + tips[b].dx * 2 / 3 + (tips[b].dx > 0 ? 3 : -3),
            by + tips[b].dy * 2 / 3 - 3, dark);
  }
}

// An overturned cart wheel, which is what she is sitting on: a hoop of spokes
// tipped onto its side, hub up, one edge dug into the mud.
static void cr_wheel(int x, int y, int r, const int *pal) {
  int wood = CRP(CP_WOOD), dark = CRP(CP_WOOD_DARK);
  for (int a = 0; a < 24; a++) {
    double th = a * 3.14159 / 12.0;
    int px = x + (int)(cos(th) * r);
    int py = y - (int)(sin(th) * r * 0.45) - 1;
    cine_put(px, py, wood);
    cine_put(px, py + 1, dark);
    cr_line(x, y - 1, px, py, dark);  // spoke
  }
  cr_blob(x, y - 1, 2, 1, wood, dark);  // hub
  cine_put(x - r, y, dark);
  cine_put(x + r, y, dark);
}

// The wreck of the cart that wheel came off, a few paces down the road: a
// tilted bed, a snapped shaft dragging in the mud, and spilled hay.
static void cr_cart_wreck(int x, int y, const int *pal) {
  int wood = CRP(CP_WOOD), dark = CRP(CP_WOOD_DARK), ink = CP_OUTLINE;
  for (int i = 0; i < 16; i++) {
    int py = y - 8 + i / 5;
    cine_fill(x - 8 + i, py, 1, 3, i % 4 == 0 ? dark : wood);
    cine_put(x - 8 + i, py - 1, ink);
  }
  cr_line(x + 8, y - 7, x + 17, y - 2, dark);
  cr_line(x + 8, y - 6, x + 16, y - 1, wood);
  cr_line(x + 16, y - 2, x + 19, y + 1, ink);
  cine_fill(x - 14, y - 1, 8, 1, wood);  // a plank fallen off
  cine_fill(x - 13, y, 6, 1, dark);
  for (int k = 0; k < 7; k++) {  // spilled hay
    unsigned int h = fx_hash(991u, (unsigned)k);
    int sx = x - 10 + (int)(h % 22u);
    int sy = y - (int)((h >> 9) % 3u);
    cine_put(sx, sy, CRP(CP_ROOF));
    cine_put(sx + 1, sy + 1, CRP(CP_PATH));
  }
}

// A dead horse lying on its side in the field, facing left: weathered hide
// still clinging to the haunch and belly, the rib cage stripped to pale bone
// over a dark hollow, the spine and neck bare, the legs stiff.
static void cr_horse_carcass(int x, int y, const int *pal) {
  int bone = CRP(CP_BIRCH), bone_dk = CRP(CP_BIRCH_DARK), hide = CRP(CP_LEATHER_DARK);
  int stain = CRP(CP_MUD_DARK), ink = CP_OUTLINE;
  cr_blob(x, y, 21, 2, stain, stain);  // the dark ground where it has lain
  // Far legs, lying behind the body.
  cr_line(x + 15, y - 6, x + 26, y - 9, bone_dk);
  cr_line(x - 7, y - 6, x - 15, y - 10, bone_dk);
  // The hollow of the chest, then the ribs curving down from the spine.
  cr_blob(x + 1, y - 6, 9, 4, ink, ink);
  for (int i = 0; i < 6; i++) {
    int rx = x - 6 + i * 3;
    cr_line(rx, y - 10, rx + 2, y - 7, bone);
    cr_line(rx + 2, y - 7, rx + 1, y - 2, bone);
    cine_put(rx + 1, y - 2, bone_dk);
  }
  // Spine and a sagging strip of belly hide holding the ribs together.
  cr_line(x - 8, y - 11, x + 12, y - 11, bone);
  for (int i = 0; i < 20; i += 2) cine_put(x - 8 + i, y - 12, bone_dk);  // vertebrae
  cr_line(x - 5, y - 1, x + 11, y - 1, hide);
  // The haunch still wears its hide, split to show the pelvis.
  cr_blob(x + 16, y - 6, 6, 5, hide, ink);
  cr_line(x + 14, y - 8, x + 18, y - 4, bone);
  cine_put(x + 19, y - 9, bone);
  cine_put(x + 20, y - 3, CRP(CP_ROOF_RED_DARK));
  // Near legs, stiff and angled, ending in dark hooves.
  cr_line(x + 17, y - 2, x + 28, y, bone);
  cine_fill(x + 28, y - 1, 2, 2, ink);
  cr_line(x - 6, y - 3, x - 16, y - 1, bone);
  cine_fill(x - 18, y - 2, 2, 2, ink);
  // Neck running out along the ground to the skull, a few strands of mane left.
  cr_line(x - 8, y - 10, x - 17, y - 5, bone);
  cr_line(x - 8, y - 11, x - 17, y - 6, ink);
  cr_line(x - 17, y - 5, x - 19, y - 3, bone);
  cr_blob(x - 21, y - 3, 4, 3, bone, ink);
  cine_fill(x - 29, y - 2, 6, 2, bone);  // the long muzzle
  cine_fill(x - 30, y - 1, 1, 2, ink);
  cine_put(x - 22, y - 4, ink);  // eye socket
  cine_put(x - 20, y - 6, ink);  // ear
}

// A leaning finger post at the junction, two arrow boards pointing one way each:
// the crossroads named.
static void cr_signpost(int x, int y, const int *pal) {
  (void)pal;
  cine_fill(x - 1, y - 16, 2, 16, CP_WOOD);
  cine_fill(x - 1, y - 16, 1, 16, CP_WOOD_DARK);
  for (int b = 0; b < 2; b++) {
    int by = y - 15 + b * 6;
    cine_fill(x - 9, by, 10, 3, CP_ROOF_LIT);
    cine_fill(x - 9, by, 10, 1, CP_ROOF);
    cine_put(x - 10, by + 1, CP_ROOF);  // arrow point, left
    cine_fill(x + 1, by + 1, 8, 3, CP_ROOF);
    cine_fill(x + 1, by + 1, 8, 1, CP_ROOF_LIT);
    cine_put(x + 9, by + 2, CP_ROOF);  // arrow point, right
  }
  cine_put(x - 1, y, CP_OUTLINE);
  cine_put(x, y, CP_OUTLINE);
}

// A lantern on a post at the crossing - the only warm light for a mile. Its
// flame flickers on two frames and the glow lies wet in the rain.
static void cr_lamp(int x, int y, const int *pal) {
  (void)pal;
  cine_fill(x - 1, y - 22, 2, 22, CP_WOOD_DARK);
  cine_put(x - 1, y, CP_OUTLINE);
  cine_put(x, y, CP_OUTLINE);
  cine_fill(x - 3, y - 29, 6, 1, CP_STONE_DARK);  // the lantern, on its post
  cine_fill(x - 2, y - 28, 5, 6, CP_STONE_DARK);
  int flick = ((int)(SDL_GetTicks() / 170.0) & 1) ? CP_LAMP : CP_WINDOW_GLOW;
  cine_fill(x - 1, y - 27, 3, 4, flick);
  cine_fill(x - 1, y - 26, 1, 2, CP_WINDOW_GLOW_DIM);
  // The glow: a dithered halo wider than the lamp, broken up by the rain.
  for (int dy = -3; dy <= 3; dy++)
    for (int dx = -4; dx <= 4; dx++) {
      if (dx * dx + dy * dy > 16 || ((dx + dy) & 1) == 0) continue;
      cine_put(x + dx, y - 25 + dy, CP_LAMP);
    }
  // Light pooling on the wet ground below it.
  for (int dx = -6; dx <= 6; dx++)
    if ((dx & 1) == 0) cine_put(x + dx, y + 1, CP_MUD_LIT);
}

// Elvenwood, seen through the rain up the right-hand lane: a low ridge of dark
// roofs with a chapel spire and a scatter of lamp-lit windows. It only comes
// into frame during the last beat, as the camera pans toward it.
static void cr_village(int cam_x, double near, int dim) {
  (void)dim;
  int vx = 300 - cam_x;
  if (vx < -70 || vx > CINE_W + 70) return;
  int w = (int)(26 + near * 34);
  for (int i = 0; i < 7; i++) {
    int rx = vx - w / 2 + i * (w / 7);
    int rh = 4 + (i % 3) * 2;
    for (int dy = 0; dy < rh; dy++) {
      int span = (rh - dy) / 2 + 1;
      cine_fill(rx - span, CR_SKY_LINE - rh + dy, span * 2, 1, CP_STONE_DARK);
    }
    for (int dy = 0; dy < rh; dy++)
      cine_put(rx - (rh - dy) / 2 - 1, CR_SKY_LINE - rh + dy, CP_OUTLINE);
    // A lit window in each roofline, flickering independently.
    if (((int)(SDL_GetTicks() / 400.0) + i) % 4) cine_put(rx, CR_SKY_LINE - 2, CP_WINDOW_GLOW);
  }
  // The spire: two pixels wide, taller than everything, with a lit cap.
  int sx = vx + w / 2 - 4;
  for (int dy = 0; dy < 14; dy++) cine_put(sx, CR_SKY_LINE - 6 - dy, CP_STONE);
  cine_put(sx, CR_SKY_LINE - 20, CP_STONE_LIT);
  cine_put(sx - 1, CR_SKY_LINE - 12, CP_WINDOW_GLOW);
}

// The cracked pocket watch. At full size it is a brass disc with a fogged glass
// face and a hairline crack. Its two hands show the current local time. `big`
// draws it three times the size, for the moment she holds it out.
static void cr_watch(int x, int y, int big, const int *pal) {
  int r = big ? 7 : 3;
  int rim = CRP(CP_BRASS), face = CRP(CP_WATCH_FACE), glass = CRP(CP_GLASS);
  cr_blob(x, y, r, r, face, rim);
  cine_put(x, y - r - 1, rim);  // the crown at twelve
  if (big) cine_put(x, y - r - 2, rim);
  // Condensation fogging the glass: a dithered ring inside the rim.
  for (int dy = -r + 1; dy <= r - 1; dy++)
    for (int dx = -r + 1; dx <= r - 1; dx++) {
      if (dx * dx + dy * dy < (r - 1) * (r - 1) || ((dx + dy) & 1)) continue;
      cine_put(x + dx, y + dy, glass);
    }
  if (big) {
    time_t raw = time(NULL);
    struct tm tmn;
    int hour = 0, minute = 0;
    if (localtime_safe(&raw, &tmn)) {
      hour = tmn.tm_hour;
      minute = tmn.tm_min;
    }
    double hour_angle = ((hour % 12) + minute / 60.0) * 2.0 * 3.14159 / 12.0 - 3.14159 / 2.0;
    double minute_angle = minute * 2.0 * 3.14159 / 60.0 - 3.14159 / 2.0;
    int hx = x + (int)(cos(hour_angle) * (r * 0.55));
    int hy = y + (int)(sin(hour_angle) * (r * 0.55));
    int mx = x + (int)(cos(minute_angle) * (r * 0.78));
    int my = y + (int)(sin(minute_angle) * (r * 0.78));
    cr_line(x, y, hx, hy, CP_OUTLINE);
    cr_line(x, y, mx, my, CP_OUTLINE);
    cine_put(x, y, rim);
    int cx = x - r, cy = y - 2;  // the crack across the crystal
    for (int i = 0; i < 9; i++) cine_put(cx + i, cy + (i > 5 ? 1 : 0), glass);
    cine_put(cx + 4, cy + 1, glass);
  } else {
    cine_put(x, y + 1, CP_OUTLINE);
    cine_put(x + 1, y + 1, CP_OUTLINE);
  }
}

// Her satchel, open at her feet: a leather bag with the flap thrown back, a
// folded letter showing, and the watch lying out of it in the mud.
static void cr_satchel(int x, int y, int letter, int watch, const int *pal) {
  int lea = CRP(CP_LEATHER), dark = CRP(CP_LEATHER_DARK), strap = CRP(CP_WOOD_DARK);
  cine_fill(x, y - 6, 10, 6, lea);
  cine_fill(x, y - 6, 10, 1, strap);
  cine_fill(x, y - 1, 10, 1, dark);
  for (int dy = 0; dy < 6; dy++) cine_put(x - 1, y - 6 + dy, CP_OUTLINE);
  for (int dx = 0; dx < 10; dx++) cine_put(x + dx, y - 7, CP_OUTLINE);
  cine_fill(x + 1, y - 8, 8, 2, dark);  // the flap, thrown back
  cine_fill(x + 2, y - 8, 6, 1, strap);
  if (letter) {
    cine_fill(x + 6, y - 9, 4, 3, CRP(CP_PAPER));
    cine_put(x + 7, y - 8, CP_OUTLINE);
    cine_put(x + 9, y - 7, CP_OUTLINE);
  }
  if (watch) cr_watch(x + 12, y - 1, 0, pal);
  cine_put(x + 4, y - 4, CRP(CP_BRASS));  // buckle
}

// The woman in the mud-stained travelling cloak. `pose` 0 seated on the
// overturned wheel with her back against the birch, 1 standing, 2 standing with
// one arm out holding the watch, 3 walking away seen from behind. `sz` 1 is the
// small distant silhouette she becomes up the lane. She is not crying, but her
// hands will not hold still.
static void cr_woman(int x, int y, int pose, double t, int sz, const int *pal) {
  enum { _O0 = 0, O = 1, C = 2, D = 3, L = 4, S = 5, H = 6, B = 7, M = 8 };
  static const int slots[] = {0, CP_OUTLINE, CP_CLOAK, CP_CLOAK_DARK, CP_CLOAK_LIT,
                              CP_SKIN, CP_HAIR_LONG, CP_BOOTS, CP_MUD_DARK};
  int tremble = pose == 0 ? ((int)(t * 9.0) & 1) : 0;  // the shaking hands
  if (sz) {
    // Distant: a hood and a cloak, no face. Reads as a walking shape.
    static const Uint8 tiny[13][6] = {
        {0, 0, O, O, O, 0}, {0, O, C, C, O, 0}, {0, O, C, C, O, 0}, {0, O, C, O, 0, 0},
        {O, C, C, C, O, 0}, {O, C, C, C, O, 0}, {O, C, C, C, O, 0}, {O, C, C, C, O, 0},
        {O, C, C, C, O, 0}, {O, C, C, C, O, 0}, {O, C, D, D, C, O}, {0, O, B, B, O, 0},
        {0, O, O, O, O, 0},
    };
    for (int row = 0; row < 13; row++)
      for (int col = 0; col < 6; col++) {
        int slot = tiny[row][col];
        if (slot) cine_put(x + col, y - 13 + row, CRP(slots[slot]));
      }
    return;
  }
  if (pose == 0) {
    // Seated: back against the trunk, knees up, boots flat, cloak pooling.
    static const Uint8 sit[16][14] = {
        {0, 0, 0, 0, 0, O, O, O, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, O, C, C, C, O, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, O, C, S, H, O, 0, 0, 0, 0, 0},
        {0, 0, 0, O, C, C, S, H, O, 0, 0, 0, 0, 0},
        {0, 0, 0, O, C, C, C, O, 0, 0, 0, 0, 0, 0},
        {0, 0, O, C, L, C, C, O, 0, 0, 0, 0, 0, 0},
        {0, 0, O, C, C, C, C, C, O, 0, 0, 0, 0, 0},
        {0, 0, O, C, C, C, C, C, O, 0, 0, 0, 0, 0},
        {0, 0, O, C, C, C, C, C, C, O, 0, 0, 0, 0},
        {0, 0, O, C, C, C, C, C, C, C, C, C, O, 0},
        {0, 0, O, C, C, C, C, C, C, C, C, C, O, 0},
        {0, 0, O, C, C, C, C, D, C, C, C, O, 0, 0},
        {0, 0, 0, O, C, C, C, C, C, C, O, 0, 0, 0},
        {0, 0, 0, 0, O, M, M, M, O, S, S, O, 0, 0},
        {0, 0, 0, 0, 0, O, O, O, 0, O, B, B, O, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, O, O, O, O, 0},
    };
    for (int row = 0; row < 16; row++)
      for (int col = 0; col < 14; col++) {
        int slot = sit[row][col];
        if (!slot) continue;
        int dx = (row >= 13 && col >= 9) ? tremble : 0;  // only the hands shake
        cine_put(x + col + dx, y - 16 + row, CRP(slots[slot]));
      }
    return;
  }
  // Standing, offering, or walking away: one 10x22 map, three variants.
  static const Uint8 stand[22][10] = {
      {0, 0, 0, O, O, O, O, 0, 0, 0},
      {0, 0, O, C, C, C, C, O, 0, 0},
      {0, 0, O, C, S, S, H, O, 0, 0},
      {0, 0, O, C, C, C, H, O, 0, 0},
      {0, 0, O, C, C, C, C, O, 0, 0},
      {0, O, C, L, C, C, C, C, O, 0},
      {0, O, C, C, C, C, C, C, O, 0},
      {0, O, C, C, C, C, C, C, O, 0},
      {0, O, C, C, C, C, C, C, O, 0},
      {0, O, C, C, C, C, C, C, O, 0},
      {O, C, C, C, C, C, C, C, C, O},
      {O, C, C, C, C, C, C, C, C, O},
      {O, C, C, C, C, C, C, C, C, O},
      {O, C, C, C, C, C, C, C, C, O},
      {O, C, C, C, C, C, C, C, C, O},
      {O, C, D, C, C, C, C, D, C, O},
      {O, C, C, C, C, C, C, C, C, O},
      {O, C, C, D, C, C, D, C, C, O},
      {O, C, C, C, D, D, C, C, C, O},
      {M, M, C, C, C, C, C, C, M, M},
      {0, O, B, B, O, O, B, B, O, 0},
      {0, O, O, O, O, O, O, O, O, 0},
  };
  for (int row = 0; row < 22; row++)
    for (int col = 0; col < 10; col++) {
      int slot = stand[row][col];
      if (!slot) continue;
      if (pose == 3 && (row == 2 || row == 3)) slot = C;  // no face from behind
      // Walking: one boot in stride, then the other.
      if (pose == 3 && row == 20 && ((col < 4) == (((int)(t * 3.0) & 1) == 0))) continue;
      cine_put(x + col, y - 22 + row, CRP(slots[slot]));
    }
  if (pose == 2) {
    // The arm held out: a cloak sleeve, a hand, and the watch resting in it.
    int ay = y - 13 + ((int)(t * 2.0) & 1);  // steady, but barely
    for (int i = 0; i < 5; i++) cine_put(x + 9 + i, ay, CRP(CP_CLOAK));
    cine_put(x + 10, ay + 1, CRP(CP_CLOAK_DARK));
    cine_put(x + 14, ay, CRP(CP_SKIN));
    cine_put(x + 15, ay, CRP(CP_SKIN));
    cine_put(x + 14, ay - 1, CRP(CP_SKIN));
    cr_watch(x + 17, ay - 4, 1, pal);  // the cracked watch, held out
  }
}

// The bandit on foot, drawn facing right toward the woman. `pose` 0 stands
// (weight shifting), 1 flinches back from the blade with a hand up, 2 runs off
// to the left. The hooded upper body is one pixel map; the legs are lines so the
// run cycle can swap them each frame.
static void cr_bandit(int x, int y, int pose, int frame, const int *pal) {
  static const char *const body[16] = {
      "...OOOO...",
      "..OJJJJO..",
      ".OJJJJJJO.",
      ".OJJJSSO..",
      ".OJJJSSO..",
      "..OJJJSO..",
      "...OJJO...",
      "..OJJJJO..",
      ".OJJLJJJO.",
      "OJJJLJJJJO",
      "OJJJLJJJJO",
      "OJJJLJJJJO",
      "OJJJBBJJJO",
      ".OJJJJJJO.",
      ".OJJJJJJO.",
      ".OJJJJJJO.",
  };
  const int dir = pose == 2 ? -1 : 1;
  const int bob = pose == 2 ? (frame & 1) : 0;
  const int lean = pose == 1 ? -2 : pose == 2 ? 2 : 0;
  const int top = y - 22 - bob;

  if (pose != 2)
    for (int dx = -7; dx <= 7; dx += 2) cine_put(x + dx, y, CP_MUD_DARK);

  for (int row = 0; row < 16; row++) {
    int shift = (row < 8 ? lean : lean / 2) * dir;
    for (int col = 0; col < 10; col++) {
      char ch = body[row][col];
      if (ch == '.') continue;
      int colr = ch == 'O' ? CP_OUTLINE : ch == 'J' ? CP_CLOAK_DARK : ch == 'L' ? CP_CLOAK
               : ch == 'S' ? CP_SKIN : CP_LEATHER;
      int mx = dir > 0 ? col : 9 - col;
      cine_put(x - 5 + mx + shift, top + row, CRP(colr));
    }
  }

  if (pose == 1) {
    // One hand thrown up, palm out, as the blade comes up.
    cr_line(x + 3, top + 9, x + 7, top + 5, CRP(CP_CLOAK_DARK));
    cine_fill(x + 7, top + 3, 2, 3, CRP(CP_SKIN));
  } else if (pose == 2) {
    // The cloak streams out behind him as he runs.
    for (int i = 0; i < 5; i++) cine_put(x + 5 + i, top + 8 + i / 2, CRP(CP_CLOAK_DARK));
  }

  const int hip = top + 16;
  for (int k = 0; k < 2; k++) {
    int hx = x - 2 + k * 3;
    int fx = hx + (k ? 1 : -1) * dir, fy = y - 1;
    if (pose == 2) {
      int stride = (frame + k) & 1;
      fx = hx + dir * (stride ? 5 : -5);
      fy = stride ? y - 4 : y - 1;
    }
    cr_line(hx, hip, fx, fy - 2, CRP(CP_LEATHER_DARK));
    cr_line(hx + 1, hip, fx + 1, fy - 2, CRP(CP_LEATHER_DARK));
    cine_fill(fx - (dir < 0 ? 1 : 0), fy - 1, 3, 2, CRP(CP_BLACK));
  }
}

// Rain. Two layers: a dim one behind the figures and a bright fast one in
// front, which is what gives the frame its depth. Each streak is a short slant
// on a fixed wind angle, wrapping from the top of the play area so the shower
// never visibly loops.
static void cr_draw_rain(Uint32 seed, double time, int layer, int upto) {
  int streaks = layer ? 64 : 40;
  int col = layer ? CP_RAIN : CP_RAIN_DIM;
  int speed = layer ? 420 : 300;  // logical pixels per second
  for (int i = 0; i < streaks; i++) {
    unsigned int h = fx_hash(seed, 3000u + (unsigned)i * 13u + (unsigned)layer * 991u);
    int span = upto + 24;
    int y = (int)(((h >> 8) % (unsigned)span) + (unsigned)(time * speed + i * 7)) % (unsigned)span -
            24;
    int x = (int)(h % (unsigned)(CINE_W + 30)) - 15 - y / 5;  // the wind leans it
    int len = (layer ? 4 : 3) + (int)((h >> 22) % 2u);
    for (int k = 0; k < len; k++) cine_put(x - k / 5, y + k, col);
  }
}

#if 0
// Superseded distant conifer renderer.
// A distant conifer on the treeline, drawn as a dark silhouette with a lit
// windward flank. Kind 2's cine_tree keeps its day-green foliage regardless of
// the light, which is wrong for a wood seen through rain at dusk, so the wall
// of firs gets its own shape here: three stacked triangles on a hidden trunk,
// every colour taken from the remap so the whole ridge sinks with the scene.
static void cr_fir(int x, int feet, int size, const int *pal) {
  int body = CRP(CP_THICKET), edge = CRP(CP_GRASS_SHADOW), lit = CRP(CP_MUD_DARK);
  (void)lit;
  int h = size + size / 2;
  int top = feet - h;
  for (int tier = 0; tier < 3; tier++) {
    int t_top = top + tier * (h / 3);
    int t_h = h / 3 + 3;
    int t_base = size * (tier + 1) / 3;
    for (int dy = 0; dy < t_h; dy++) {
      int span = t_base * (dy + 1) / t_h;
      for (int dx = -span; dx <= span; dx++) {
        int ex = x + dx, ey = t_top + dy;
        int edge_row = (dx == -span || dx == span || dy == t_h - 1);
        cine_put(ex, ey, edge_row ? edge : body);
      }
    }
  }
  cine_put(x, top - 1, edge);  // spire tip
}
#endif

// The wet sheen that ties the frame together: a very sparse scatter of bright
// pixels over the road only, as though the whole surface is reflecting the
// cloud. Drawn after the props so figures get a sparkle at their feet too.
static void cr_draw_sheen(int cam_x, Uint32 seed, double time) {
  for (int px = 0; px < CINE_W; px++) {
    int wx = px + cam_x;
    unsigned int h = fx_hash(seed, 6000u + (unsigned)wx);
    if ((h >> 20) % 7u) continue;
    int py = CR_ROAD_TOP + (int)((h >> 8) % (unsigned)(CR_ROAD_BOT - CR_ROAD_TOP));
    if (((int)(time * 6.0) + (int)(h >> 4)) % 5) cine_put(px, py, CP_PUDDLE_LIT);
  }
}

// The scripted scene. One continuous shot from a planted camera through the
// first four beats, then the camera pans right along the road as she walks
// toward Elvenwood, so the whole crossroads slides out of frame behind her.
static void draw_retro_crossroads(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                  Uint32 seed) {
  (void)scale;
  double time = phase / 1000.0;
  if (time > 90.0) time = fmod(time, 90.0);  // the scene loops

  cine_build_palette();

  // Beat clock: 0-14 the crossroads, 14-28 he asks, 28-44 you draw, 44-58 he
  // runs, 58-74 she gives you the watch, 74-90 she walks off and you follow.
  int beat = time < 14 ? 0 : time < 28 ? 1 : time < 44 ? 2 : time < 58 ? 3 : time < 74 ? 4 : 5;
  // The rain-heavy evening closes down as the scene runs: dusk, closing, dark.
  int dim = time < 44 ? 0 : time < 74 ? 1 : 2;

  // Camera along the road. The pan is tied to how far she walks, so the pair
  // stay in frame while the crossroads slides away to the left.
  int cam_x = time >= 74.0 ? (int)((time - 74.0) * 7.5) : 0;
  int far_x = cam_x / 2;  // the treeline parallaxes at half rate

  // Dusk remaps for the sprites, so the cast sinks with the weather instead of
  // staying day-bright over a darkening world.
  int dusk_map[CP_COUNT];
  for (int i = 0; i < CP_COUNT; i++) dusk_map[i] = i;
  dusk_map[CP_CLOAK] = CP_CLOAK_DARK;
  dusk_map[CP_CLOAK_LIT] = CP_CLOAK;
  dusk_map[CP_SKIN] = CP_SKIN_DARK;
  dusk_map[CP_BIRCH] = CP_STONE;
  dusk_map[CP_WATCH_FACE] = CP_STONE_LIT;
  dusk_map[CP_WOOD] = CP_WOOD_DARK;
  dusk_map[CP_ROOF] = CP_PATH_DARK;
  dusk_map[CP_ROOF_LIT] = CP_PATH;
  dusk_map[CP_PAPER] = CP_PARCH_EDGE;
  dusk_map[CP_GRASS] = CP_GRASS_DARK;
  dusk_map[CP_GRASS_SPECK] = CP_GRASS;
  int night_map[CP_COUNT];
  for (int i = 0; i < CP_COUNT; i++) night_map[i] = dusk_map[i];
  night_map[CP_CLOAK] = CP_OUTLINE_SOFT;
  night_map[CP_CLOAK_LIT] = CP_CLOAK_DARK;
  night_map[CP_BIRCH] = CP_STONE_DARK;
  night_map[CP_BOOTS] = CP_BLACK;
  night_map[CP_GRASS] = CP_GRASS_SHADOW;
  night_map[CP_GRASS_SPECK] = CP_GRASS_DARK;
  const int *pal = dim == 2 ? night_map : dim == 1 ? dusk_map : NULL;

  cr_draw_sky(dim, time);
  cr_draw_thicket(far_x, dim);

  // Distant treeline belongs entirely to cr_draw_thicket.  A separate fir pass
  // here overpainted the sky line and is what caused the teeth/glitch in captures.

  // Elvenwood comes up the right-hand lane once you start following her.
  if (beat >= 5) cr_village(cam_x, (time - 74.0) / 16.0, dim);

  cr_draw_lanes(cam_x, dim);
  cr_draw_road(cam_x, dim, time);
  cr_draw_verge(cam_x, dim);

  // The dim rain, behind everything standing.
  cr_draw_rain(seed, time, 0, CR_ROAD_BOT);

  // --- the cast, laid back to front along the road ------------------------
  // The bandit holds the middle of the road, ten paces off. He shifts his
  // weight while he waits for her answer, flinches from the blade, and is gone
  // to the left before she has moved.
  int bandit_x, bandit_pose = 0;
  int bandit_y = CR_ROAD_TOP + 20;
  int bandit_frame = (int)(time * 8.0) & 3;
  if (time < 28.0) {
    bandit_x = 74 + (int)(sin(time * 0.9) * 2.0);
  } else if (time < 34.0) {
    bandit_x = 74 + (int)(sin(time * 1.6) * 3.0);  // he sees the sword come out
  } else if (time < 40.0) {
    bandit_pose = 1;
    bandit_x = 70;
  } else if (time < 52.0) {
    bandit_pose = 2;
    bandit_x = (int)(70.0 - (time - 40.0) * 50.0);  // three strides and gone
  } else {
    bandit_x = -999;
  }
  // The finger post stands on the far bank, so the bandit passes in front of it.
  cr_signpost(26 - cam_x, CR_ROAD_TOP - 3, pal);
  if (bandit_x > -40 && beat <= 3) cr_bandit(bandit_x, bandit_y, bandit_pose, bandit_frame, pal);

  // The dead birch, the overturned wheel she sits on, and the wreck the wheel
  // came off. All world-fixed, so they slide out of frame when the camera pans.
  cr_horse_carcass(118 - cam_x, CR_ROAD_TOP - 5, pal);
  cr_cart_wreck(200 - cam_x, CR_ROAD_TOP - 6, pal);
  cr_birch(152 - cam_x, CR_ROAD_TOP - 1, 34, pal);
  cr_wheel(143 - cam_x, CR_ROAD_TOP + 2, 7, pal);
  cr_lamp(300 - cam_x, CR_ROAD_TOP - 2, pal);

  // The woman: planted against the trunk until she gives you the watch, then
  // standing, then up the lane toward the village.
  int woman_x = 136 - cam_x, woman_pose = 0, woman_sz = 0;
  int woman_y = CR_ROAD_TOP + 3;
  if (beat >= 4 && time < 74.0) {
    woman_pose = time < 62.0 ? 1 : 2;  // stands, then holds the watch out
    woman_y = CR_ROAD_TOP + 8;
  } else if (time >= 74.0) {
    // First across the road to the lane mouth, then up the lane toward the
    // lights: her ground row climbs toward the treeline while the world slides
    // past, and she shrinks to the distant silhouette.
    if (time < 78.0) {
      double u = (time - 74.0) / 4.0;
      woman_x = (int)(136.0 + u * 114.0) - cam_x;
      woman_y = CR_ROAD_TOP + 8;
      woman_pose = 3;
    } else {
      double v = (time - 78.0) / 12.0;
      if (v > 1.0) v = 1.0;
      woman_x = (int)(250.0 + v * 50.0) - cam_x;
      woman_y = (int)(CR_ROAD_TOP + 8 - v * 46.0);
      woman_pose = 3;
      woman_sz = v > 0.40 ? 1 : 0;
    }
  }
  if (woman_x > -20 && woman_x < CINE_W + 20) {
    cr_woman(woman_x, woman_y, woman_pose, time, woman_sz, pal);
    // Her shadow hugging the wet ground under her.
    for (int dx = 0; dx < (woman_sz ? 5 : 9); dx++) cine_put(woman_x + dx, woman_y + 1, CP_OUTLINE);
  }

  // The satchel at her feet, spilling. The letter goes back into it and the
  // watch comes up out of the mud before she stands.
  if (time < 76.0) {
    cr_satchel(154 - cam_x, CR_ROAD_TOP + 10, time < 58.0 ? 1 : 0, 0, pal);
    if (time < 58.0) cr_watch(168 - cam_x, CR_ROAD_TOP + 9, 0, pal);  // in the mud
  }

  // You. You come in from the right when the blade goes up, stand between the
  // two of them for the rest, and finally follow at a distance.
  if (time >= 26.0) {
    int hero_x, hero_frame = 0, sword_up = 0;
    if (time < 30.0) {
      double ct = (time - 26.0) / 4.0;  // walking in from off the right edge
      hero_x = (int)(CINE_W + 12 - ct * 96.0);
      hero_frame = (int)(time * 4.0) & 1;
    } else if (time < 44.0) {
      hero_x = 248;
      sword_up = time >= 30.0;  // the blade comes up as he flinches
    } else if (time < 58.0) {
      hero_x = 248 - (int)((time - 44.0) * 1.5);  // you step toward her
      sword_up = time < 50.0;                     // and lower it once he is gone
    } else {
      hero_x = 226;
    }
    if (time >= 74.0) {
      // Following: you keep your distance on the road as the camera pans, while
      // she goes small up the lane ahead of you.
      double v = (time - 74.0) / 16.0;
      hero_x = (int)(226.0 + v * 46.0) - cam_x;
      hero_frame = (int)(time * 4.0) & 1;
    }
    int hy = CR_ROAD_BOT - 4;  // you stand on the near side of the road
    for (int dx = -5; dx < 6; dx++)
      for (int dy = 0; dy < 2; dy++) {
        if (abs(dy) * 3 + abs(dx) / 2 > 4) continue;
        cine_put(hero_x + 5 + dx, hy + dy, CP_OUTLINE);
      }
    cine_hero(hero_x, hy - 24, hero_frame, pal, sword_up);
    // Your reflection, smeared down into the wet mud under your boots.
    for (int dy = 1; dy <= 3; dy++)
      for (int dx = 0; dx < 12; dx++)
        if ((dx & 1) == (dy & 1)) cine_put(hero_x + dx, hy + dy, CP_PUDDLE);
  }

  // After the gallop, the splash he leaves behind: droplets settling along the
  // road and fading out.
  if (time >= 44.0 && time < 50.0) {
    double ft = time - 44.0;
    for (int k = 0; k < 8; k++) {
      unsigned int h = fx_hash(seed, 7700u + (unsigned)k);
      int px = 70 - (int)(ft * 50.0) + (int)(h % 26u) - 13;
      int py = CR_ROAD_TOP + 8 + (int)((h >> 10) % 10u);
      if (px < 0 || px > CINE_W || ((int)(time * 8.0) + k) % 6 > 2) continue;
      cine_put(px, py, CP_PUDDLE_LIT);
      cine_put(px + 1, py - 1, CP_RAIN);
    }
  }

  // Somewhere in the treeline, a branch cracks, and the sound carries further
  // than it should in the wet air.
  if (beat >= 5 && ((int)time % 7) < 3) {
    int sx = 40 - far_x;
    for (int k = 0; k < 5; k++) {
      unsigned int h = fx_hash(seed, 8800u + (unsigned)k);
      cine_put(sx + (int)(h % 9u) - 4, CR_SKY_LINE + 2 + (int)((h >> 9) % 4u), CP_RAIN);
    }
  }

  // When she holds the watch out, it is the watch in her hand that matters, so
  // the arm is drawn a touch higher and the little brass disc catches the last
  // of the light. No separate close-up: at this scale a big dial floating over
  // the road reads as a stray object, not a detail. The live hands are in the
  // text bar where the eye is reading the line anyway.

  // The bright rain in front of the cast, and the wet sheen on the ground.
  cr_draw_sheen(cam_x, seed, time);
  cr_draw_rain(seed, time, 1, CINE_PLAY_H);

  // The UI bar: the same parchment panel, verb grid and date readout as the
  // Tambry cinematic, carrying this scene's narration.
  const char *message;
  double beat_start;
  switch (beat) {
    case 0:
      message = i18n("Rain soaks through everything in about four minutes. You find them at the crossroads.");
      beat_start = 0.0;
      break;
    case 1:
      message = i18n("He asks, very quietly, if she has anything worth taking. She is only looking at the watch.");
      beat_start = 14.0;
      break;
    case 2:
      message = i18n("You draw your sword. He sees the blade, and he does not wait.");
      beat_start = 28.0;
      break;
    case 3:
      message = i18n("He flinches and he is running. Into the treeline in three strides. You do not chase.");
      beat_start = 44.0;
      break;
    case 4: {
      time_t raw_watch = ::time(NULL);
      struct tm tm_watch;
      static char watch_message[256];
      if (localtime_safe(&raw_watch, &tm_watch)) {
        char watch_time[16];
        int hour12 = tm_watch.tm_hour % 12;
        if (hour12 == 0) hour12 = 12;
        snprintf(watch_time, sizeof(watch_time), "%d:%02d", hour12, tm_watch.tm_min);
        snprintf(watch_message, sizeof(watch_message),
                 i18n("\"It is broken. I cannot fix it and I cannot throw it away. Take it.\" The hands show %s."),
                 watch_time);
        message = watch_message;
      } else {
        message = i18n("\"It is broken. I cannot fix it and I cannot throw it away. Take it.\"");
      }
      beat_start = 58.0;
      break;
    }
    default:
      message = i18n("She tucks the letter away and walks toward Elvenwood. You follow at a distance.");
      beat_start = 74.0;
      break;
  }
  cine_draw_text_bar(time - beat_start, message, 0.0, "Brv:10 Lck:6 Knd:5 Vit:5 Wlth:14");

  // ---- Upload the framebuffer and stretch it over the whole surface --------
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  // Like kind 2, the scene hands back to the landscape rather than fading
  // through black: the whole frame blends over the backdrop at the scheduler's
  // fade.
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

// ---------------------------------------------------------------------------
// Kind 4: joker_money - the parade scene. Gotham at night, searchlights, and
// money raining from the sky; every bill carries the Joker's grinning face
// (it is his fake money, not real currency). Pixel art on the shared 320x200
// framebuffer, 90 s loop. The UI is NOT the Faery Tale parchment bar: it is
// modelled on Ocean's Batman: The Movie (Amiga, 1989) - a dark panel with a
// cyan frame, the BATMAN wordmark, a yellow score readout, Joker-head lives
// icons and a gadget row, with the narration typed in white inside the panel.
// ---------------------------------------------------------------------------

// The Batman-style bottom panel: black plate, double cyan frame, the BATMAN
// wordmark top-left, SCORE in yellow, three Joker-head icons as the "lives"
// row, a gadget strip, and the beat's narration typed out in white.
static void jm_batman_bar(double beat_time, const char *message, int score) {
  int y0 = CINE_H - CINE_BAR_H;
  cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_BLACK);
  // Double frame: cyan outer, dark blue inner - the Ocean panel look.
  cine_fill(0, y0, CINE_W, 1, CP_WATER_LIT);
  cine_fill(0, y0 + 1, CINE_W, 1, CP_MENU_BLUE);
  cine_fill(0, y0, 1, CINE_BAR_H, CP_WATER_LIT);
  cine_fill(CINE_W - 1, y0, 1, CINE_BAR_H, CP_WATER_LIT);
  cine_fill(0, CINE_H - 1, CINE_W, 1, CP_WATER_LIT);

  // Left block: wordmark + score + lives, 92 px wide.
  cine_fill(92, y0 + 2, 1, CINE_BAR_H - 4, CP_MENU_BLUE);  // divider
  const char *mark = "BATMAN";
  for (int i = 0, ax = 0; mark[i]; ax += cine_adv(mark[i++]))
    cine_glyph(6 + ax, y0 + 4, mark[i], CP_WATER_LIT);
  char score_text[24];
  snprintf(score_text, sizeof(score_text), i18n("SCORE %06d"), score);
  for (int i = 0, ax = 0; score_text[i]; ax += cine_adv(score_text[i++]))
    cine_glyph(6 + ax, y0 + 14, score_text[i], CP_PARADE_GOLD);
  // Lives: three tiny Joker heads (hair, face, grin) - his game, his rules.
  for (int l = 0; l < 3; l++) {
    int hx = 6 + l * 10, hy = y0 + 25;
    cine_fill(hx, hy, 6, 1, CP_JOKER_HAIR);
    cine_fill(hx, hy + 1, 6, 4, CP_JOKER_FACE);
    cine_put(hx + 1, hy + 2, CP_BLACK);
    cine_put(hx + 4, hy + 2, CP_BLACK);
    cine_fill(hx + 1, hy + 4, 4, 1, CP_JOKER_GRIN);
  }
  // Gadget strip along the bottom of the left block: batarang, grapple, gas
  // mask - three framed slots like the game's weapon selector, first lit.
  static const char *gadgets[3] = {"B", "G", "M"};
  for (int g = 0; g < 3; g++) {
    int gx = 40 + g * 16, gy = y0 + 24;
    cine_fill(gx - 1, gy - 1, 12, 12, g == 0 ? CP_WATER_LIT : CP_MENU_BLUE);
    cine_fill(gx, gy, 10, 10, CP_BLACK);
    cine_glyph(gx + 3, gy + 2, gadgets[g][0], g == 0 ? CP_PARADE_GOLD : CP_WATER_LIT);
  }

  // The date, small, along the panel's bottom right in dim cyan. UTF-8 aware:
  // French carries accents ("jeudi 24 déc.") that must draw as single glyphs.
  // The full weekday is the priority: if the whole line doesn't fit, drop the
  // month before abbreviating the day. Computed before the narration so the
  // last text line can wrap around it.
  static char dline[48];
  static int cached_yday = -1;
  static unsigned cached_epoch = 0;
  time_t raw = time(NULL);
  struct tm tmn;
  if (localtime_safe(&raw, &tmn) &&
      (tmn.tm_yday != cached_yday || i18n_locale_epoch() != cached_epoch)) {
    cached_yday = tmn.tm_yday;
    cached_epoch = i18n_locale_epoch();
    strftime(dline, sizeof dline, "%A %d %b", &tmn);
    if (cine_text_w_utf8(dline, -1) > CINE_W - 12) {
      strftime(dline, sizeof dline, "%A %d", &tmn);
      if (cine_text_w_utf8(dline, -1) > CINE_W - 12)
        strftime(dline, sizeof dline, "%a %d", &tmn);
    }
  }
  int dw = cine_text_w_utf8(dline, -1);
  int dx = CINE_W - dw - 6;

  // Right block: the narration, typed out, wrapped over up to four lines.
  // Decoded to codepoints so UTF-8 accents type and wrap as single characters.
  // Lines sit at y0+4, +14, +24, +34 (7px glyphs, 10px leading). The date row
  // shares the last line's row, so that line wraps short of the date - no
  // overlap, and no text is ever dropped: four lines hold the longest beat.
  const int tx0 = 98, max_w = CINE_W - tx0 - 6;
  const int last_w = dx - 4 - tx0;  // room left of the date on the bottom row
  int cps[512];
  int len = cine_decode(message, cps, 512);
  int shown = (int)(beat_time * 24.0);
  if (shown > len) shown = len;
  int wrap_at[4];
  int lines = 1, at = 0;
  while (at < len && lines < 4) {
    int lim = lines == 3 ? last_w : max_w;  // line 4 shares the date's row
    int end = at, w = 0;
    while (end < len && w + cine_adv_cp(cps[end]) - 1 <= lim) w += cine_adv_cp(cps[end++]);
    if (end < len) {
      int sp = end;
      while (sp > at && cps[sp - 1] != ' ') sp--;
      if (sp > at + 1) end = sp;
    }
    wrap_at[lines - 1] = end;
    at = end;
    while (at < len && cps[at] == ' ') at++;
    lines++;
  }
  wrap_at[lines - 1] = len;
  int ty = y0 + 4;
  for (int ln = 0; ln < lines; ln++) {
    int start = ln ? wrap_at[ln - 1] : 0;
    while (start < len && cps[start] == ' ') start++;
    int end = wrap_at[ln];
    int n = shown - start;
    if (n <= 0) break;
    if (n > end - start) n = end - start;
    int tx = tx0;
    for (int i = 0; i < n; i++) {
      int c = cps[start + i];
      cine_glyph_cp(tx, ty, c, CP_WHITE);
      if (c == 'g') {  // the 5x7 face's g needs its descender tail
        int lo, hi;
        cine_glyph_span('g', &lo, &hi);
        Uint8 tail = 0x0E;
        for (int col = 0; col < 5; col++)
          if (tail & (0x10 >> col)) cine_put(tx + col - lo, ty + 7, CP_WHITE);
      }
      tx += cine_adv_cp(c);
    }
    if (shown < len && shown <= end && ((int)(beat_time * 3.0) & 1))
      cine_fill(tx, ty, 5, 7, CP_WHITE);
    ty += 10;  // 7px glyphs + 3px gap
  }
  cine_text_utf8(dx, CINE_H - 10, dline, CP_WATER_LIT);
}

// Deterministic per-item hash, so every bill's path is fixed by (seed, index).
static Uint32 jm_hash(Uint32 seed, int i, int salt) {
  Uint32 h = seed ^ ((Uint32)i * 2654435761u) ^ ((Uint32)salt * 2246822519u);
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  return h;
}

// The Gotham skyline: three depth bands of flat-roofed towers with lit
// windows. World-fixed, drawn once per frame from the hash lattice.
static void jm_skyline(Uint32 seed, double time) {
  // Sky: two dithered bands, deep night blue.
  cine_fill(0, 0, CINE_W, 40, CP_GOTHAM_SKY);
  cine_dither(0, 40, CINE_W, 26, CP_GOTHAM_SKY, CP_GOTHAM_SKY_LOW, 0.5);
  cine_fill(0, 66, CINE_W, CINE_PLAY_H - 66, CP_GOTHAM_SKY_LOW);
  // A few stars, twinkling slowly.
  for (int s = 0; s < 26; s++) {
    Uint32 h = jm_hash(seed, s, 11);
    int x = (int)(h % CINE_W), y = (int)((h >> 9) % 52);
    if (((h >> 4) + (int)(time * 2.0)) % 7 != 0)
      cine_put(x, y, CP_WHITE);
  }
  // Far band: dim silhouettes.
  int x = -4;
  for (int b = 0; x < CINE_W; b++) {
    Uint32 h = jm_hash(seed, b, 21);
    int w = 14 + (int)(h % 18), top = 34 + (int)((h >> 5) % 26);
    cine_fill(x, top, w, CINE_PLAY_H - top, CP_GOTHAM_FAR);
    x += w + 1;
  }
  // Mid band with sparse dim windows.
  x = -8;
  for (int b = 0; x < CINE_W; b++) {
    Uint32 h = jm_hash(seed, b, 31);
    int w = 20 + (int)(h % 22), top = 52 + (int)((h >> 5) % 30);
    cine_fill(x, top, w, CINE_PLAY_H - top, CP_GOTHAM_MID);
    for (int wy = top + 3; wy < CINE_PLAY_H - 14; wy += 5)
      for (int wx = x + 3; wx < x + w - 3; wx += 4)
        if (jm_hash(seed, wx * 31 + wy, 41) % 5 == 0)
          cine_fill(wx, wy, 2, 2, CP_GOTHAM_WIN_DIM);
    x += w + 2;
  }
  // Near band: dark towers, brighter windows, rooftop water tanks and masts.
  x = -12;
  for (int b = 0; x < CINE_W; b++) {
    Uint32 h = jm_hash(seed, b, 51);
    int w = 30 + (int)(h % 30), top = 78 + (int)((h >> 5) % 34);
    cine_fill(x, top, w, CINE_PLAY_H - top, CP_GOTHAM_NEAR);
    cine_fill(x, top, w, 1, CP_GOTHAM_MID);  // lit roof edge
    if (h % 3 == 0) {  // water tank
      cine_fill(x + w / 2 - 3, top - 6, 7, 6, CP_GOTHAM_NEAR);
      cine_fill(x + w / 2 - 4, top - 7, 9, 1, CP_GOTHAM_MID);
    }
    if (h % 4 == 1) cine_fill(x + w - 6, top - 9, 1, 9, CP_GOTHAM_MID);  // mast
    for (int wy = top + 4; wy < CINE_PLAY_H - 12; wy += 6)
      for (int wx = x + 3; wx < x + w - 3; wx += 5) {
        Uint32 wh = jm_hash(seed, wx * 17 + wy, 61);
        if (wh % 3 == 0)
          cine_fill(wx, wy, 2, 3, wh % 9 == 0 ? CP_GOTHAM_WIN_DIM : CP_GOTHAM_WIN);
      }
    x += w + 3;
  }
}

// Two searchlights sweeping the sky from behind the skyline, drawn as
// dithered wedge beams so they read as light, not solid triangles.
static void jm_searchlights(double time) {
  for (int l = 0; l < 2; l++) {
    int base_x = l == 0 ? 40 : 280;
    double angle = -SCENE_PI / 2.0 + sin(time * 0.35 + l * 2.1) * 0.55;
    for (int d = 8; d < 120; d++) {
      int px = base_x + (int)(cos(angle) * d);
      int py = 96 + (int)(sin(angle) * d);
      int spread = d / 14;
      for (int s = -spread; s <= spread; s++)
        if (((px + s + py) & 3) == 0)  // sparse dither: a beam, not a slab
          cine_put(px + s, py, CP_SEARCHLIGHT);
    }
  }
}

// The Bat-Signal: a beam from the near rooftops up to a bright disc on the
// cloud deck with the bat silhouette inside it. It switches on when the
// money starts to fall - somebody has noticed.
static void jm_bat_signal(double time, double strength) {
  if (strength <= 0.0) return;
  int cx = 236, cy = 22, r = 13;
  int base_x = 150, base_y = 92;
  // The beam: a dithered wedge from the rooftop projector to the disc.
  for (int step = 0; step < 60; step++) {
    double f = step / 60.0;
    int px = base_x + (int)((cx - base_x) * f);
    int py = base_y + (int)((cy - base_y) * f);
    int spread = 1 + (int)(f * 7.0);
    for (int s = -spread; s <= spread; s++)
      if (((px + s + py) & 3) == 0)
        cine_put(px + s, py, CP_BAT_SIGNAL);
  }
  // The disc on the clouds, flickering slightly like a real arc lamp.
  int flicker = ((int)(time * 9.0) % 11) == 0 ? 1 : 0;
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++)
      if (dx * dx + dy * dy <= r * r)
        cine_put(cx + dx, cy + dy, flicker ? CP_WHITE : CP_BAT_SIGNAL);
  // The bat: wings out, scalloped bottom edge, ears on top. 17x7, centred.
  static const char *bat[7] = {
      "....B.......B....",
      "...BBB.....BBB...",
      ".BBBBBBBBBBBBBBB.",
      "BBBBBBBBBBBBBBBBB",
      "BBBB.BBBBBBB.BBBB",
      "BB.....BBB.....BB",
      "B.......B.......B",
  };
  for (int r2 = 0; r2 < 7; r2++)
    for (int c = 0; c < 17; c++)
      if (bat[r2][c] == 'B') cine_put(cx - 8 + c, cy - 3 + r2, CP_BLACK);
  // The projector housing on the rooftop.
  cine_fill(base_x - 3, base_y - 2, 7, 4, CP_BAT_DARK);
  cine_fill(base_x - 1, base_y - 4, 3, 2, CP_BAT_GREY);
}

// The Dark Knight on a rooftop ledge at the left, watching the parade: grey
// suit, black cape hanging in the wind, cowl with ears, the bat on his chest.
// 14x26, side-on facing right. His cape ripples; he never leaves the ledge.
static void jm_batman(int x, int y, double time) {
  int ripple = (int)(sin(time * 1.7) * 2.0);
  // The cape: a black sheet from the shoulders to below the ledge, its lower
  // edge swaying with the wind.
  for (int dy = 0; dy < 22; dy++) {
    int sway = dy > 8 ? (int)(sin(time * 1.7 + dy * 0.25) * (dy - 8) * 0.25) : 0;
    int w = 4 + dy / 4;
    cine_fill(x - w + sway, y + 4 + dy, w, 1, CP_BAT_CAPE);
  }
  // Cowl: black, two ears, a pale jaw.
  cine_fill(x + 2, y, 6, 6, CP_BAT_CAPE);
  cine_put(x + 2, y - 2, CP_BAT_CAPE);
  cine_put(x + 7, y - 2, CP_BAT_CAPE);
  cine_fill(x + 4, y + 4, 4, 2, CP_SKIN);          // jaw
  cine_put(x + 6, y + 2, CP_WHITE);                // the white eye slit
  // Body: grey suit, black trunks and boots, gold belt.
  cine_fill(x + 2, y + 6, 7, 8, CP_BAT_GREY);
  cine_fill(x + 2, y + 12, 7, 1, CP_PARADE_GOLD);  // belt
  cine_fill(x + 2, y + 14, 7, 3, CP_BAT_CAPE);     // trunks
  cine_fill(x + 3, y + 17, 2, 7, CP_BAT_GREY);     // legs
  cine_fill(x + 6, y + 17, 2, 7, CP_BAT_GREY);
  cine_fill(x + 3, y + 24, 2, 2, CP_BAT_CAPE);     // boots
  cine_fill(x + 6, y + 24, 2, 2, CP_BAT_CAPE);
  // The bat on the chest: 5 px of black.
  cine_put(x + 4, y + 8, CP_BAT_CAPE);
  cine_fill(x + 3, y + 9, 5, 1, CP_BAT_CAPE);
  cine_put(x + 5, y + 10, CP_BAT_CAPE);
  // One arm folded, the other at his side; the cape covers the shoulders.
  cine_fill(x + 8, y + 7, 2, 6, CP_BAT_GREY);
  cine_fill(x + 8, y + 13, 2, 2, CP_BAT_CAPE);     // glove
  (void)ripple;
}

// The Joker's face, 13x13: green hair, white skin, dark eyes, the wide red
// grin. Used both on the big float billboard (scaled) and tiny on each bill.
static void jm_joker_face(int x, int y, int scale) {
  // H hair, F face, E eye, G grin, T teeth, . transparent
  static const char *rows[13] = {
      "..HHHHHHHHH..",
      ".HHHHHHHHHHH.",
      "HHHFFFFFFFHHH",
      "HHFFFFFFFFFHH",
      ".FFEEFFFEEFF.",
      ".FFEEFFFEEFF.",
      ".FFFFFFFFFFF.",
      ".FFFFFFFFFFF.",
      ".FGGGGGGGGGF.",
      ".FGTGTGTGTGF.",
      "..FGGGGGGGF..",
      "...FFFFFFF...",
      "....FFFFF....",
  };
  for (int r = 0; r < 13; r++)
    for (int c = 0; c < 13; c++) {
      int colour;
      switch (rows[r][c]) {
        case 'H': colour = CP_JOKER_HAIR; break;
        case 'F': colour = CP_JOKER_FACE; break;
        case 'E': colour = CP_BLACK; break;
        case 'G': colour = CP_JOKER_GRIN; break;
        case 'T': colour = CP_WHITE; break;
        default: continue;
      }
      cine_fill(x + c * scale, y + r * scale, scale, scale, colour);
    }
}

// One banknote, 16x9 at full size: pale green paper, dark ink frame, and the
// Joker's face in the centre oval - his money, not the treasury's. `flip`
// squashes the width as the bill turns edge-on while it flutters down.
static void jm_bill(int x, int y, int width, int shade) {
  if (width < 3) {  // edge-on: a sliver
    cine_fill(x, y, 1, 7, shade ? CP_BILL_SHADE : CP_BILL);
    return;
  }
  int paper = shade ? CP_BILL_SHADE : CP_BILL;
  cine_fill(x, y, width, 9, CP_BILL_INK);          // ink frame
  cine_fill(x + 1, y + 1, width - 2, 7, paper);    // paper
  if (width >= 12) {
    // The face: hair, white oval, two eyes, the grin - 6x5 px of Joker.
    int fx = x + width / 2 - 3;
    cine_fill(fx, y + 1, 6, 1, CP_JOKER_HAIR);
    cine_fill(fx, y + 2, 6, 4, CP_JOKER_FACE);
    cine_put(fx + 1, y + 3, CP_BLACK);
    cine_put(fx + 4, y + 3, CP_BLACK);
    cine_fill(fx + 1, y + 5, 4, 1, CP_JOKER_GRIN);
    // Corner denominations: his grin replaces the number.
    cine_put(x + 2, y + 2, CP_BILL_INK);
    cine_put(x + width - 3, y + 6, CP_BILL_INK);
  } else {  // half-turned: just the grin stripe
    cine_fill(x + 1, y + 4, width - 2, 1, CP_JOKER_GRIN);
  }
}

// The parade float: a big purple-and-gold stage on wheels with the Joker's
// giant grinning face on the billboard, arms-wide silhouette beneath it.
static void jm_float(int x, int y, double time) {
  // Trailer bed and wheels.
  cine_fill(x, y + 40, 92, 8, CP_JOKER_SUIT);
  cine_fill(x, y + 40, 92, 2, CP_PARADE_GOLD);
  for (int w = 0; w < 3; w++) {
    int wx = x + 12 + w * 30;
    cine_fill(wx - 4, y + 46, 9, 6, CP_BLACK);
    cine_fill(wx - 2, y + 48, 5, 2, CP_STONE);
  }
  // Billboard frame.
  cine_fill(x + 6, y - 2, 80, 42, CP_PARADE_GOLD);
  cine_fill(x + 8, y, 76, 38, CP_JOKER_SUIT);
  // The giant face (13x13 at 2x = 26x26), high on the board so the man
  // standing in front of it never covers the grin.
  jm_joker_face(x + 33, y + 2, 2);
  // Marquee bulbs around the frame, chasing.
  for (int b = 0; b < 20; b++) {
    int bx = x + 6 + (b % 10) * 8, by = b < 10 ? y - 2 : y + 38;
    int lit = ((b + (int)(time * 6.0)) % 3) == 0;
    cine_fill(bx, by, 2, 2, lit ? CP_PARADE_GOLD : CP_GOTHAM_WIN_DIM);
  }
  // The man himself, arms wide on the bed at the LEFT of the board, clear of
  // the giant face: purple suit, orange shirt, green hair, white face.
  int jx = x + 12, jy = y + 18;
  cine_fill(jx + 5, jy, 6, 2, CP_JOKER_HAIR);          // hair
  cine_fill(jx + 5, jy + 2, 6, 4, CP_JOKER_FACE);      // face
  cine_put(jx + 6, jy + 3, CP_BLACK);
  cine_put(jx + 9, jy + 3, CP_BLACK);
  cine_fill(jx + 6, jy + 5, 4, 1, CP_JOKER_GRIN);      // grin
  cine_fill(jx + 4, jy + 6, 8, 9, CP_JOKER_SUIT);      // torso
  cine_fill(jx + 7, jy + 6, 2, 8, CP_JOKER_SHIRT);     // shirt front
  // Arms thrown wide, waving with the beat.
  int wave = (int)(sin(time * 3.0) * 2.0);
  for (int a = 0; a < 6; a++) {
    cine_put(jx + 3 - a, jy + 7 - a + wave, CP_JOKER_SUIT);
    cine_put(jx + 12 + a, jy + 7 - a - wave, CP_JOKER_SUIT);
  }
  cine_fill(jx + 4, jy + 15, 3, 6, CP_JOKER_SUIT);     // legs
  cine_fill(jx + 9, jy + 15, 3, 6, CP_JOKER_SUIT);
  cine_fill(jx + 3, jy + 21, 4, 1, CP_BLACK);          // shoes
  cine_fill(jx + 9, jy + 21, 4, 1, CP_BLACK);
}

// The crowd: dark heads and shoulders along the bottom of the play area,
// arms up grabbing at the money. Each figure bobs on its own beat.
static void jm_crowd(Uint32 seed, double time, double frenzy) {
  for (int i = 0; i < 40; i++) {
    Uint32 h = jm_hash(seed, i, 71);
    int x = (int)(h % CINE_W);
    int bob = (int)(sin(time * (2.0 + frenzy * 3.0) + (h % 628) / 100.0) * (1.0 + frenzy));
    int y = CINE_PLAY_H - 10 + (int)((h >> 8) % 5) + bob;
    int tone = (h >> 4) % 2 ? CP_GOTHAM_NEAR : CP_BLACK;
    cine_fill(x - 2, y + 3, 5, 8, tone);       // shoulders
    cine_fill(x - 1, y, 3, 3, tone);           // head
    if (frenzy > 0.3 && (h >> 6) % 3 != 0) {   // arms up, grabbing
      int reach = (int)(2.0 + frenzy * 3.0);
      cine_fill(x - 3, y - reach, 1, reach + 2, tone);
      cine_fill(x + 3, y - reach + 1, 1, reach + 1, tone);
    }
  }
}

// Bills already landed: a drift of pale notes along the street, growing as
// the scene runs.
static void jm_litter(Uint32 seed, double cover) {
  int count = (int)(cover * 90.0);
  for (int i = 0; i < count; i++) {
    Uint32 h = jm_hash(seed, i, 81);
    int x = (int)(h % CINE_W);
    int y = CINE_PLAY_H - 4 + (int)((h >> 7) % 4);
    cine_fill(x, y, 4 + (int)(h % 3), 2, (h >> 3) % 2 ? CP_BILL : CP_BILL_SHADE);
    cine_put(x + 1, y, CP_JOKER_GRIN);  // a flash of the grin on each note
  }
}

static void draw_retro_joker_money(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                   Uint32 seed) {
  (void)scale;
  double time = phase / 1000.0;
  if (time > 90.0) time = fmod(time, 90.0);  // the scene loops

  cine_build_palette();
  cine_clip_y0 = 0;

  // Beats: 0-15 the promise, 15-35 the rain begins, 35-60 the frenzy,
  // 60-78 the float rolls through, 78-90 the punchline.
  int beat = time < 15 ? 0 : time < 35 ? 1 : time < 60 ? 2 : time < 78 ? 3 : 4;
  double frenzy = beat == 0 ? 0.0 : beat == 1 ? 0.4 : beat == 2 ? 1.0 : beat == 3 ? 0.7 : 0.2;
  // How much money is in the air: ramps up fast, stays heavy, thins at the end.
  double rain = time < 8 ? 0.0 : time < 20 ? (time - 8) / 12.0 : time < 74 ? 1.0 :
                1.0 - (time - 74) / 16.0;
  double cover = time < 15 ? 0.0 : time < 70 ? (time - 15) / 55.0 : 1.0;

  jm_skyline(seed, time);
  jm_searchlights(time);
  // The Bat-Signal switches on once the money starts to fall.
  jm_bat_signal(time, time < 15 ? 0.0 : time < 20 ? (time - 15) / 5.0 : 1.0);
  // The Dark Knight watches from a rooftop ledge at the left, above the crowd.
  cine_fill(0, 118, 34, 4, CP_GOTHAM_NEAR);       // the ledge
  cine_fill(0, 118, 34, 1, CP_GOTHAM_MID);
  jm_batman(14, 92, time);

  // The float rolls in from the right during beat 3 and parks centre-stage.
  if (beat >= 3) {
    double roll = time < 66 ? (time - 60) / 6.0 : 1.0;
    int fx = (int)((double)CINE_W - roll * (CINE_W / 2 + 46));
    jm_float(fx, CINE_PLAY_H - 56, time);
  }

  jm_litter(seed, cover);
  jm_crowd(seed, time, frenzy);

  // The money rain: 110 bills, each on its own fixed flutter path. They fall
  // from above the frame to the street, swaying side to side and turning
  // edge-on as they flip. Depth layers: far bills smaller, dimmer, slower.
  int bills = (int)(rain * 110.0);
  for (int i = 0; i < bills; i++) {
    Uint32 h = jm_hash(seed, i, 91);
    int layer = (int)(h % 3);                    // 0 far, 1 mid, 2 near
    double speed = 14.0 + layer * 9.0 + (h >> 8) % 8;
    double fall_span = (double)CINE_PLAY_H + 24.0;
    double y = fmod(((h >> 4) % 1000) / 1000.0 * fall_span + time * speed, fall_span) - 12.0;
    double sway = sin(time * (1.2 + layer * 0.4) + (h % 628) / 100.0) * (6.0 + layer * 4.0);
    int x = (int)(((h >> 12) % CINE_W) + sway);
    // The flutter: width follows |cos| so the bill turns edge-on and back.
    double flip = cos(time * (2.2 + (h % 100) / 60.0) + (h % 628) / 100.0);
    int full_w = 10 + layer * 3;
    int w = (int)(full_w * (flip < 0 ? -flip : flip));
    jm_bill(x - w / 2, (int)y, w, layer == 0);
  }

  // Narration: Gotham, the night of the parade. The Dark Knight watches.
  const char *message;
  double beat_start;
  switch (beat) {
    case 0:
      message = i18n("Gotham, night. A parade nobody ordered rolls down the avenue. The loudspeaker promises money for everyone.");
      beat_start = 0.0;
      break;
    case 1:
      message = i18n("It starts to rain money. Every bill has his face on it, grinning. On the clouds, the Bat-Signal comes on.");
      beat_start = 15.0;
      break;
    case 2:
      message = i18n("The crowd scrambles, pockets full. Nobody asks why the money is laughing. He watches from the rooftop.");
      beat_start = 35.0;
      break;
    case 3:
      message = i18n("The float rolls through: purple suit, arms wide, that smile ten feet tall. The cape on the ledge goes still.");
      beat_start = 60.0;
      break;
    default:
      message = i18n("The rain thins. The street is papered in grins. The ledge is empty. Somewhere below, a very quiet ticking.");
      beat_start = 78.0;
      break;
  }
  // He steps off the ledge for the last beat - the ledge stays, he is gone.
  if (beat == 4) {
    cine_fill(0, 92, 34, 26, CP_GOTHAM_SKY_LOW);
    cine_fill(0, 118, 34, 4, CP_GOTHAM_NEAR);
    cine_fill(0, 118, 34, 1, CP_GOTHAM_MID);
  }
  // The score climbs with the money in the air - his game keeps the count.
  jm_batman_bar(time - beat_start, message, (int)(cover * 25000.0));

  // Upload the framebuffer, stretched over the surface, blended at the
  // scheduler's fade like kinds 2 and 3.
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

// ---------------------------------------------------------------------------
// Kind 9: Bozo's Night Out - an original C64-style night out in the spirit of
// the 1984 Taskset game. Our hero is REG, not Bozo: five beats over 90 s -
// the pub, the stagger home past Gibbo's Joint, the park with the pink
// elephant, the collision, and the hospital punchline. True VIC-II palette,
// the beer-mug meter up top (it drains as the night goes on), chunky sprites
// on the shared 320x200 framebuffer, narration typed in the bottom bar.
// ---------------------------------------------------------------------------

// One beer mug for the meter: 4x5 including the handle, foam on top.
static void bz_mug(int x, int y, int full) {
  int body = full ? CP_C64_YELLOW : CP_C64_DGREY;
  int foam = full ? CP_C64_WHITE : CP_C64_MGREY;
  cine_fill(x, y, 3, 1, foam);
  cine_fill(x, y + 1, 3, 4, body);
  cine_fill(x + 1, y + 2, 1, 2, full ? CP_C64_ORANGE : CP_C64_BLACK);
  cine_put(x + 3, y + 2, body);
}

// The top status band: PLAYER 1, the pint count, and the mug meter.
// Fixed layout, nothing overlaps: PLAYER 1 centred in rows 2-8, the pint
// number in its own left block (x 8-20), the mug grid right of it -
// 40 columns x 4 rows of 4x4 mugs on a 7x6 pitch, x 30..304, y 11..34,
// inside the 34-row band and clear of the PLAYER 1 text. 4 mugs per pint.
static void bz_header(int pints, double time) {
  cine_fill(0, 0, CINE_W, 34, CP_C64_MGREY);
  cine_fill(0, 34, CINE_W, 1, CP_C64_LGREY);
  const char *p1 = "PLAYER 1";
  int pw = cine_text_w_utf8(p1, -1);
  cine_text_utf8((CINE_W - pw) / 2, 2, p1, CP_C64_YELLOW);
  char num[16];
  snprintf(num, sizeof num, "%d", pints);
  cine_text_utf8(8, 12, num, CP_C64_WHITE);
  // Four rows of mugs; the count drains with the night. 40 pints max.
  int mugs = pints * 4;
  for (int i = 0; i < 160; i++) {
    int mx = 30 + (i % 40) * 7, my = 11 + (i / 40) * 6;
    bz_mug(mx, my, i < mugs);
  }
  (void)time;
}

// Reg: a chunky C64 bloke, 12x22, two walk frames, cap and belly. dir flips.
static void bz_reg(int x, int y, double time, int dir, int wobble) {
  int frame = ((int)(time * 5.0)) & 1;
  int sway = wobble ? (int)(sin(time * 2.2) * 3.0) : 0;
  x += sway;
  int skin = CP_C64_LRED, shirt = CP_C64_BLUE, pants = CP_C64_PURPLE;
  int cap = CP_C64_BLUE, boot = CP_C64_BLACK;
  #define RP(ox, oy) (x + (dir > 0 ? (ox) : 11 - (ox))), (y + (oy))
  // Cap + head.
  cine_fill(RP(3, 0), 6, 2, cap);
  cine_fill(RP(2, 2), 8, 5, skin);
  cine_put(RP(dir > 0 ? 8 : 3, 4), CP_C64_BLACK);   // eye
  cine_fill(RP(4, 6), 4, 1, CP_C64_RED);            // the nose, honking
  // Belly + arms.
  cine_fill(RP(1, 7), 10, 8, shirt);
  cine_fill(RP(2, 9), 8, 4, CP_C64_LBLUE);          // the vest stripe
  cine_fill(RP(0, 8), 2, 5, skin);
  cine_fill(RP(10, 8), 2, 5, skin);
  // Legs, two frames. Boots sit EXACTLY under their legs - same width,
  // same x - so the foot reads as attached, never a floating slab. Both
  // frames keep a gap between the legs so they never merge into a skirt.
  if (frame == 0) {
    cine_fill(RP(2, 15), 3, 5, pants);
    cine_fill(RP(7, 15), 3, 5, pants);
    cine_fill(RP(2, 20), 3, 2, boot);
    cine_fill(RP(7, 20), 3, 2, boot);
  } else {
    cine_fill(RP(3, 15), 3, 5, pants);
    cine_fill(RP(7, 15), 3, 5, pants);
    cine_fill(RP(3, 20), 3, 2, boot);
    cine_fill(RP(7, 20), 3, 2, boot);
  }
  #undef RP
}

// A pedestrian: simpler bloke in a coat, walks the other way. The boots
// move WITH the legs each frame (never planted while the legs shift), and
// a light collar keeps the head readable against the night sky.
static void bz_ped(int x, int y, double time, int dir, int coat) {
  int frame = ((int)(time * 4.0)) & 1;
  int skin = CP_C64_LRED;
  // Width-aware mirror: a rect [ox, ox+w) facing left maps to
  // [10-ox-w, 10-ox), so every part stays aligned under the coat. The old
  // anchor-only mirror (9-ox) shifted each part by its width and detached
  // the legs from the body when facing left.
  #define PF(ox, oy, w, h, col) \
    cine_fill(x + (dir > 0 ? (ox) : 10 - (ox) - (w)), y + (oy), w, h, col)
  PF(2, 0, 6, 4, skin);
  PF(1, 0, 8, 2, CP_C64_DGREY);                   // hat, grey not black
  cine_put(x + (dir > 0 ? 6 : 3), y + 2, CP_C64_BLACK);  // eye, facing side
  PF(1, 4, 8, 9, coat);
  PF(2, 4, 6, 1, CP_C64_LGREY);                   // collar
  PF(0, 5, 1, 6, coat);
  PF(9, 5, 1, 6, coat);
  // Boots are EXACTLY the leg width at the leg x, so each foot sits flush
  // under its leg (no outward splay, no floating slab) and moves with it.
  if (frame == 0) {
    PF(2, 13, 2, 5, CP_C64_DGREY);
    PF(6, 13, 2, 5, CP_C64_DGREY);
    PF(2, 18, 2, 1, CP_C64_BLACK);
    PF(6, 18, 2, 1, CP_C64_BLACK);
  } else {
    PF(3, 13, 2, 5, CP_C64_DGREY);
    PF(6, 13, 2, 5, CP_C64_DGREY);
    PF(3, 18, 2, 1, CP_C64_BLACK);
    PF(6, 18, 2, 1, CP_C64_BLACK);
  }
  #undef PF
}

// The pink elephant: 40x28, trunk swinging, ears flapping. Only Reg sees it.
// Big enough to read as an elephant at a glance, C64-chunky.
static void bz_elephant(int x, int y, double time) {
  int pink = CP_C64_LRED, dark = CP_C64_RED;
  int flap = ((int)(time * 3.0)) & 1;
  cine_fill(x + 6, y + 4, 26, 14, pink);            // body
  cine_fill(x + 8, y + 2, 20, 4, pink);             // back dome
  cine_fill(x + 28, y + 0, 10, 12, pink);           // head
  cine_fill(x + (flap ? 26 : 27), y + 2, 6, 9, dark);  // ear
  cine_put(x + 35, y + 4, CP_C64_BLACK);            // eye
  cine_fill(x + 36, y + 3, 2, 2, CP_C64_WHITE);     // tusk
  // Trunk: four segments, swinging. Each segment overlaps the one above
  // by a row so the swing never opens a gap between them.
  int sw = (int)(sin(time * 2.6) * 3.0);
  cine_fill(x + 36, y + 8, 3, 7, pink);
  cine_fill(x + 36 + sw / 2, y + 14, 3, 6, pink);
  cine_fill(x + 35 + sw, y + 19, 3, 5, pink);
  cine_fill(x + 34 + sw, y + 23, 4, 3, pink);
  // Legs, alternating. They start inside the body (y+16) so no gap shows
  // between belly and leg on any frame.
  int step = ((int)(time * 4.0)) & 1;
  cine_fill(x + 8, y + 16, 4, 12, pink);
  cine_fill(x + 24, y + 16, 4, 12, pink);
  cine_fill(x + (step ? 14 : 17), y + 16, 4, 12, dark);
  cine_fill(x + (step ? 20 : 18), y + 16, 4, 12, dark);
  cine_fill(x + 2, y + 6, 3, 8, pink);              // tail
  cine_fill(x + 1, y + 13, 2, 3, dark);             // tail tuft
}

// A bare winter tree against the night, C64-style forked branches.
static void bz_tree(int x, int y, Uint32 seed) {
  cine_fill(x + 4, y + 8, 3, 12, CP_C64_LGREY);
  cine_fill(x + 3, y + 18, 5, 2, CP_C64_MGREY);
  for (int b = 0; b < 4; b++) {
    Uint32 h = jm_hash(seed, x, b);
    int bx = x + 5, by = y + 8;
    int dx = (b < 2 ? -1 : 1) * (2 + (int)(h % 3));
    for (int s = 0; s < 4; s++) {
      cine_fill(bx, by - s * 2, 2, 2, CP_C64_YELLOW);
      bx += dx; by -= 1;
    }
  }
}

// The street: brick wall, paving slabs in perspective, night sky above.
static void bz_street(double scroll, Uint32 seed) {
  cine_fill(0, 35, CINE_W, 30, CP_C64_BLACK);       // night sky
  for (int s = 0; s < 14; s++) {                    // a few stars
    Uint32 h = jm_hash(seed, s, 7);
    cine_put((int)(h % CINE_W), 36 + (int)((h >> 8) % 26), CP_C64_LGREY);
  }
  // Bare trees behind the wall, scrolling slowly.
  for (int t = 0; t < 4; t++) {
    int tx = (int)fmod(t * 90.0 - scroll * 0.4, CINE_W + 60.0) - 30;
    bz_tree(tx, 40, seed + t);
  }
  // Brick wall.
  cine_fill(0, 65, CINE_W, 30, CP_C64_RED);
  for (int row = 0; row < 5; row++) {
    int yy = 65 + row * 6;
    cine_fill(0, yy + 5, CINE_W, 1, CP_C64_LGREY);
    int off = (row & 1) ? 8 : 0;
    for (int bx = -16; bx < CINE_W + 16; bx += 16) {
      int xx = bx + off - (int)fmod(scroll, 16.0);
      cine_fill(xx, yy, 1, 5, CP_C64_LGREY);
    }
  }
  // Paving: perspective slabs, scrolling.
  cine_fill(0, 95, CINE_W, CINE_PLAY_H - 95, CP_C64_MGREY);
  for (int row = 0; row < 5; row++) {
    int yy = 95 + row * 12;
    cine_fill(0, yy, CINE_W, 1, CP_C64_DGREY);
    int off = (row & 1) ? 20 : 0;
    for (int sx = -40; sx < CINE_W + 40; sx += 40) {
      int xx = sx + off - (int)fmod(scroll * (1.0 + row * 0.15), 40.0);
      // Slanted slab edges for the perspective look.
      for (int k = 0; k < 12; k++)
        cine_put(xx + k / 3, yy + k, CP_C64_DGREY);
    }
  }
}

// Gibbo's Joint: the pub facade with lit windows and the sign. The sign
// panel is 18 rows so both 7-row lines fit with a 2-row gap between them.
static void bz_pub(int x, int y) {
  cine_fill(x, y, 90, 60, CP_C64_LGREY);
  cine_fill(x + 2, y + 2, 86, 18, CP_C64_MGREY);
  const char *sign = "GIBBO'S";
  const char *sign2 = "JOINT";
  cine_text_utf8(x + 45 - cine_text_w_utf8(sign, -1) / 2, y + 3, sign, CP_C64_YELLOW);
  cine_text_utf8(x + 45 - cine_text_w_utf8(sign2, -1) / 2, y + 12, sign2, CP_C64_YELLOW);
  // Door.
  cine_fill(x + 38, y + 20, 16, 40, CP_C64_RED);
  cine_fill(x + 40, y + 22, 5, 12, CP_C64_YELLOW);
  cine_fill(x + 47, y + 22, 5, 12, CP_C64_YELLOW);
  cine_put(x + 52, y + 40, CP_C64_BLACK);
  // Windows: 3x3 lit panes each side.
  for (int side = 0; side < 2; side++) {
    int wx = x + (side ? 62 : 6);
    for (int r = 0; r < 3; r++)
      for (int c = 0; c < 3; c++)
        cine_fill(wx + c * 7, y + 22 + r * 10, 5, 7, CP_C64_YELLOW);
  }
}

// The park: grass, bushes, the brick wall behind, a gate.
static void bz_park(double scroll, Uint32 seed) {
  cine_fill(0, 35, CINE_W, 25, CP_C64_BLACK);
  cine_fill(0, 60, CINE_W, 18, CP_C64_BROWN);       // far wall
  for (int bx = -16; bx < CINE_W + 16; bx += 16) {
    int xx = bx - (int)fmod(scroll * 0.5, 16.0);
    cine_fill(xx, 60, 1, 18, CP_C64_ORANGE);
  }
  cine_fill(0, 78, CINE_W, CINE_PLAY_H - 78, CP_C64_GREEN);
  // Grass speckle.
  for (int g = 0; g < 90; g++) {
    Uint32 h = jm_hash(seed, g, 3);
    int gx = (int)((h % (CINE_W + 40)) - fmod(scroll, 40.0));
    int gy = 80 + (int)((h >> 8) % (CINE_PLAY_H - 82));
    cine_put(gx, gy, CP_C64_LGREEN);
  }
  // Bushes: lumpy domes.
  for (int b = 0; b < 5; b++) {
    int bx = (int)fmod(b * 70.0 - scroll, CINE_W + 50.0) - 25;
    int by = 100 + (b % 3) * 16;
    cine_fill(bx + 2, by, 14, 6, CP_C64_GREEN);
    cine_fill(bx, by + 3, 18, 6, CP_C64_LGREEN);
    cine_fill(bx + 3, by + 1, 10, 2, CP_C64_LGREEN);
  }
  // The gate Reg came through.
  int gx = (int)fmod(160.0 - scroll, CINE_W + 60.0) - 30;
  cine_fill(gx, 60, 3, 26, CP_C64_LGREEN);
  cine_fill(gx + 14, 60, 3, 26, CP_C64_LGREEN);
  for (int v = 0; v < 4; v++) cine_fill(gx + 4 + v * 3, 62, 1, 22, CP_C64_LGREEN);
}

// The pub interior: bar, stools, tables, the door home.
static void bz_interior(double time) {
  cine_fill(0, 35, CINE_W, CINE_PLAY_H - 35, CP_C64_BROWN);
  cine_fill(0, 35, CINE_W, 8, CP_C64_ORANGE);       // ceiling band
  // The bar counter, left.
  cine_fill(0, 70, 120, 12, CP_C64_YELLOW);
  cine_fill(0, 82, 120, 30, CP_C64_ORANGE);
  cine_fill(0, 68, 120, 2, CP_C64_LGREEN);
  // Bottles on the back bar.
  for (int b = 0; b < 3; b++)
    cine_fill(20 + b * 8, 56, 3, 12, b == 1 ? CP_C64_RED : CP_C64_LRED);
  // The door, right of centre.
  cine_fill(180, 60, 30, 52, CP_C64_BLACK);
  cine_fill(178, 58, 34, 2, CP_C64_LGREEN);
  // Tables.
  for (int t = 0; t < 2; t++) {
    int tx = 150 + t * 70;
    cine_fill(tx, 128, 34, 5, CP_C64_BLUE);
    cine_fill(tx + 2, 133, 3, 14, CP_C64_BLACK);
    cine_fill(tx + 29, 133, 3, 14, CP_C64_BLACK);
  }
  // The fruit machine by the door, blinking.
  cine_fill(240, 78, 18, 34, CP_C64_RED);
  cine_fill(242, 80, 14, 8, ((int)(time * 2.0)) & 1 ? CP_C64_YELLOW : CP_C64_LGREEN);
  cine_fill(244, 92, 10, 6, CP_C64_BLACK);
}

// The hospital: bed, cross banner, GET WELL SOON. Draw order keeps every
// element clear: rails first, then mattress, then Reg, then the blanket -
// nothing paints over his face. The banner text sits above the panel with
// a 2-row gap; the drip stand reaches the floor.
static void bz_hospital(double time) {
  cine_fill(0, 35, CINE_W, CINE_PLAY_H - 35, CP_C64_LGREY);
  cine_fill(0, 110, CINE_W, CINE_PLAY_H - 110, CP_C64_RED);  // floor
  // The banner: text row 36-42, panel starts 46 - never touching.
  const char *gws = "GET WELL SOON";
  cine_text_utf8((CINE_W - cine_text_w_utf8(gws, -1)) / 2, 36, gws, CP_C64_YELLOW);
  cine_fill(110, 46, 100, 36, CP_C64_BLUE);
  cine_fill(140, 50, 40, 28, CP_C64_WHITE);
  cine_fill(154, 53, 12, 22, CP_C64_RED);
  cine_fill(146, 60, 28, 8, CP_C64_RED);
  // The bed: posts and rails FIRST (behind everything on the bed).
  cine_fill(98, 108, 6, 30, CP_C64_MGREY);
  cine_fill(216, 108, 6, 30, CP_C64_MGREY);
  for (int r = 0; r < 5; r++) cine_fill(104 + r * 24, 100, 2, 12, CP_C64_MGREY);
  cine_fill(104, 100, 112, 2, CP_C64_MGREY);
  // Mattress, then Reg, then the blanket up to his chin.
  cine_fill(100, 118, 120, 16, CP_C64_LGREEN);
  cine_fill(100, 112, 120, 6, CP_C64_WHITE);
  cine_fill(112, 104, 14, 10, CP_C64_LRED);
  cine_fill(110, 102, 18, 4, CP_C64_BLUE);          // the cap, still on
  cine_put(118, 108, CP_C64_BLACK);
  cine_fill(120, 110, 3, 2, CP_C64_RED);            // the nose
  cine_fill(126, 112, 90, 8, CP_C64_LGREEN);        // blanket
  // The drip stand, beeping - pole runs to the floor, bag hangs beside it.
  cine_fill(240, 80, 2, 58, CP_C64_MGREY);
  cine_fill(236, 136, 10, 2, CP_C64_MGREY);         // the base
  cine_fill(236, 78, 10, 12, CP_C64_CYAN);
  if (((int)(time * 2.0)) & 1) cine_put(241, 92, CP_C64_WHITE);
}

// The bottom bar: black, the narration typed out, the DATE at bottom right
// like the other retro scenes (the pint/fare count lives in the header).
// The narration wraps across the full bar width; the LAST row of each page
// wraps short of the date so they never overlap. The bar shows four rows at
// a time (8 px pitch: y0+12, +20, +28, +36 - 7-row glyphs plus the g tail
// end at y0+43, the bar's last row). Longer narration is SPLIT INTO PAGES:
// a page types out, holds 2 s, then the next page types. Same font, same
// words - nothing is clipped, nothing is dropped.
static void bz_bar_date(double beat_time, const char *message) {
  int y0 = CINE_H - CINE_BAR_H;
  cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_C64_BLACK);
  cine_fill(0, y0, CINE_W, 1, CP_C64_MGREY);
  // The date, bottom right, dim grey - same format ladder as the Batman
  // panel: full weekday first, drop the month before abbreviating the day.
  static char dline[48];
  static int cached_yday = -1;
  static unsigned cached_epoch = 0;
  time_t raw = time(NULL);
  struct tm tmn;
  if (localtime_safe(&raw, &tmn) &&
      (tmn.tm_yday != cached_yday || i18n_locale_epoch() != cached_epoch)) {
    cached_yday = tmn.tm_yday;
    cached_epoch = i18n_locale_epoch();
    strftime(dline, sizeof dline, "%A %d %b", &tmn);
    if (cine_text_w_utf8(dline, -1) > CINE_W / 2) {
      strftime(dline, sizeof dline, "%A %d", &tmn);
      if (cine_text_w_utf8(dline, -1) > CINE_W / 2)
        strftime(dline, sizeof dline, "%a %d", &tmn);
    }
  }
  int dw = cine_text_w_utf8(dline, -1);
  int dx = CINE_W - dw - 6;
  cine_text_utf8(dx, y0 + 36, dline, CP_C64_LGREY);
  int tx0 = 6, max_w = CINE_W - 12;
  int last_w = dx - 4 - tx0;   // room left of the date on a page's last row
  int cps[512];
  int len = cine_decode(message, cps, 512);
  if (len == 0) return;
  // Wrap the WHOLE message - no line cap. Every fourth row (the one that
  // shares the date's row) wraps short of the date.
  int wrap_at[16];
  int lines = 0, at = 0;
  while (at < len && lines < 16) {
    int lim = (lines % 4 == 3) ? last_w : max_w;
    int end = at, w = 0;
    while (end < len && w + cine_adv_cp(cps[end]) - 1 <= lim) w += cine_adv_cp(cps[end++]);
    if (end < len) {
      int sp = end;
      while (sp > at && cps[sp - 1] != ' ') sp--;
      if (sp > at + 1) end = sp;
    }
    wrap_at[lines++] = end;
    at = end;
    while (at < len && cps[at] == ' ') at++;
  }
  // Find the current page on the beat's timeline: each page takes its
  // typing time plus a 2 s hold; the last page stays up for the rest.
  int pages = (lines + 3) / 4;
  int page = 0;
  double t = beat_time;
  while (page < pages - 1) {
    int ps = page ? wrap_at[page * 4 - 1] : 0;
    int pe = wrap_at[page * 4 + 3];
    double dur = (pe - ps) / 24.0 + 2.0;
    if (t < dur) break;
    t -= dur;
    page++;
  }
  int first = page * 4;
  int last = first + 4;
  if (last > lines) last = lines;
  int page_start = first ? wrap_at[first - 1] : 0;
  while (page_start < len && cps[page_start] == ' ') page_start++;
  int page_end = wrap_at[last - 1];
  int page_chars = page_end - page_start;
  int shown = (int)(t * 24.0);
  if (shown > page_chars) shown = page_chars;
  int ty = y0 + 12;
  for (int ln = first; ln < last; ln++) {
    int start = ln ? wrap_at[ln - 1] : 0;
    while (start < len && cps[start] == ' ') start++;
    int end = wrap_at[ln];
    int n = shown - (start - page_start);
    if (n <= 0) break;
    if (n > end - start) n = end - start;
    int tx = tx0;
    for (int i = 0; i < n; i++) {
      int c = cps[start + i];
      cine_glyph_cp(tx, ty, c, CP_C64_WHITE);
      if (c == 'g') {
        int lo, hi;
        cine_glyph_span('g', &lo, &hi);
        Uint8 tail = 0x0E;
        for (int col = 0; col < 5; col++)
          if (tail & (0x10 >> col)) cine_put(tx + col - lo, ty + 7, CP_C64_WHITE);
      }
      tx += cine_adv_cp(c);
    }
    if (shown < page_chars && shown <= end - page_start && ((int)(beat_time * 3.0) & 1))
      cine_fill(tx, ty, 5, 7, CP_C64_WHITE);
    ty += 8;
  }
}

// The night-out bar: narration + date (the pint count is in the header).
static void bz_bar(double beat_time, const char *message) {
  bz_bar_date(beat_time, message);
}

static void draw_retro_bozo(RenderTarget *surface, Uint32 phase, int scale, double fade,
                            Uint32 seed) {
  (void)scale;
  double time = phase / 1000.0;
  if (time > 90.0) time = fmod(time, 90.0);

  cine_build_palette();
  cine_clip_y0 = 0;

  // Beats: 0-18 the pub, 18-40 the stagger home, 40-62 the park and the
  // elephant, 62-74 the collision, 74-90 the hospital.
  int beat = time < 18 ? 0 : time < 40 ? 1 : time < 62 ? 2 : time < 74 ? 3 : 4;
  // The pint tally is FIXED within each beat (owner rule) and only ever
  // goes UP as the night goes on - he's getting drunker and drunker: 5 at
  // the pub, 17 on the street, 28 in the park, 40 at the collision. Only
  // the hospital resets it: 2 left on the meter.
  static const int beat_pints[5] = {5, 17, 28, 40, 2};
  int pints = beat_pints[beat];
  double scroll = time * 26.0;

  const char *message;
  double beat_start;
  switch (beat) {
    case 0: {
      bz_interior(time);
      // Reg at the bar, then weaving toward the door.
      double walk = time < 10 ? 0.0 : (time - 10) / 8.0;
      int rx = (int)(40.0 + walk * 140.0);
      bz_reg(rx, 100, time, 1, time > 10);
      message = i18n("Reg said one pint. That was four pints ago. The fruit machine keeps winking at him. Time for home.");
      beat_start = 0.0;
      break;
    }
    case 1: {
      bz_street(scroll, seed);
      // Gibbo's Joint slides past behind him, on the wall line so the sign
      // and lit windows read against the night sky.
      int px = (int)fmod(560.0 - scroll * 0.8, CINE_W + 240.0) - 120;
      bz_pub(px, 35);
      // Reg staggers centre-frame; pedestrians pass the other way on the
      // near paving row (y 132), clear of Reg's row (y 118-140): the two
      // walking lanes never share pixels.
      bz_reg(150, 118, time, 1, 1);
      for (int p = 0; p < 3; p++) {
        int pxx = (int)fmod(p * 130.0 + scroll * 1.3, CINE_W + 40.0) - 20;
        bz_ped(CINE_W - pxx, 132, time + p, -1,
               p == 0 ? CP_C64_PURPLE : p == 1 ? CP_C64_ORANGE : CP_C64_BLUE);
      }
      message = i18n("The street is a ship's deck. Reg tacks port to starboard past Gibbo's Joint. Every pedestrian is a buoy he nearly hits.");
      beat_start = 18.0;
      break;
    }
    case 2: {
      bz_park(scroll, seed);
      bz_reg(96, 116, time, 1, 1);
      // The pink elephant keeps pace just ahead. Reg sways +/-3 px (max
      // right edge 96+3+12=111); the elephant starts at 124 - always clear.
      // At the end of the beat it LEAVES by walking off the right edge
      // (58-62 s) - it does not flash out when the camera cuts.
      int ex = 124 + (int)(smooth_step(58.0, 62.0, time) * 220.0);
      if (ex < CINE_W + 4) bz_elephant(ex, 100, time);
      message = i18n("In the park a pink elephant falls into step beside him. Reg is not surprised. He has seen worse on a number 38 bus.");
      beat_start = 40.0;
      break;
    }
    case 3: {
      bz_street(scroll * 0.3, seed);
      // The collision: Reg and a pedestrian meet, stars burst. They stop
      // 14 px apart at impact (Reg ends x+12, ped starts x+2) - no overlap.
      double hit = time - 62.0;
      int rx = (int)(120.0 + fmin(hit, 4.0) * 6.0);
      int pxx = (int)(200.0 - fmin(hit, 4.0) * 6.0);
      // The fall plays across 1 s after impact: both tip and drop into
      // their down positions - one sprite each, no ghost, no pose-snap.
      double down = smooth_step(4.0, 5.0, hit);
      if (down < 0.5) {
        bz_reg(rx + (int)((138 - rx) * down * 2.0), 118 + (int)(16.0 * down),
               time, 1, 1);
        bz_ped(pxx + (int)((182 - pxx) * down * 2.0), 122 + (int)(16.0 * down),
               time, -1, CP_C64_PURPLE);
      } else {
        // Both down, apart. Reg is the dazed one - he's the drunk who ends
        // up in hospital - so the stars circle HIS head, not the midpoint.
        bz_reg(138, 126, time, 1, 0);
        bz_ped(182, 130, time, -1, CP_C64_PURPLE);
        for (int s = 0; s < 6; s++) {
          double a = time * 3.0 + s * 1.047;
          int sx = 144 + (int)(cos(a) * 14.0), sy = 120 + (int)(sin(a) * 5.0);
          cine_fill(sx, sy, 2, 2, CP_C64_YELLOW);
          cine_put(sx + 2, sy, CP_C64_WHITE);
          cine_put(sx - 1, sy + 1, CP_C64_WHITE);
        }
      }
      message = i18n("A pedestrian steps out of nowhere. Reg cannot stop; neither can he. The stars that burst are the only ones he sees all night.");
      beat_start = 62.0;
      break;
    }
    default: {
      bz_hospital(time);
      message = i18n("Reg wakes in a clean bed with a drip and a banner. Two pints left on the meter. The nurse says he was singing. He does not remember.");
      beat_start = 74.0;
      break;
    }
  }

  bz_header(pints, time);
  bz_bar(time - beat_start, message);

  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

// ---------------------------------------------------------------------------
// Kind 10: Bozo's Night Out - The Taxi Home. A 150 s cinematic in two movements.
// Movement one (0-90): a YELLOW cab heads north up a straight road, shot like
// the retro:2 cinematic - the camera tracks the road in depth, tarmac and
// verge stream toward the viewer, lamp posts and signs pop over the horizon
// and slide past. Reg is in the back; the cabbie talks; the pink elephant is
// already on the roof rack (only Reg sees it). Movement two (90-150): the cab
// pulls up outside home and the camera SWITCHES to the street - Reg, fed and
// steady, deals the damage in a scrap, and the dazed BIRDS circle the OTHER
// guy's head. FARE meter header, dry narration in the bottom bar, VIC-II
// palette, 320x200 framebuffer, nothing overlaps.
// ---------------------------------------------------------------------------

// A little C64 bird for the dazed circle: 7x5, V-wings that flap up/down,
// body + head + beak facing dir. Reads as a bird even at 320x200.
static void tx_bird(int x, int y, int dir, int frame) {
  int body = CP_C64_WHITE, wing = CP_C64_LGREY;
  // Wings: a V above the body (frame 0) or below it (frame 1).
  int wy = frame == 0 ? -1 : 3;
  int s = frame == 0 ? -1 : 1;
  cine_put(x - 3, y + wy + s, wing);
  cine_put(x - 2, y + wy, wing);
  cine_put(x + 2, y + wy + s, wing);
  cine_put(x + 1, y + wy, wing);
  // Body: 5x2, with the head end facing dir.
  cine_fill(x - 2, y, 5, 2, body);
  int hx = x + (dir > 0 ? 2 : -2);
  cine_put(hx, y - 1, body);                          // head
  cine_put(hx + (dir > 0 ? 1 : -1), y - 1, CP_C64_YELLOW);  // beak
  cine_put(hx, y, CP_C64_BLACK);                      // eye
  cine_put(x + (dir > 0 ? -3 : 3), y, wing);          // tail
}

// The taxi header: PLAYER 1, the fare, and a row of meter lamps. Fixed layout.
static void tx_header(int fare, double time) {
  cine_fill(0, 0, CINE_W, 34, CP_C64_MGREY);
  cine_fill(0, 34, CINE_W, 1, CP_C64_LGREY);
  const char *p1 = "PLAYER 1";
  int pw = cine_text_w_utf8(p1, -1);
  cine_text_utf8((CINE_W - pw) / 2, 2, p1, CP_C64_YELLOW);
  char num[24];
  snprintf(num, sizeof num, "FARE %d", fare);
  cine_text_utf8(8, 12, num, CP_C64_WHITE);
  int lit = fare / 2;
  if (lit > 20) lit = 20;
  for (int i = 0; i < 20; i++) {
    int lx = 120 + i * 9;
    int on = i < lit;
    cine_fill(lx, 12, 6, 6, on ? CP_C64_YELLOW : CP_C64_DGREY);
    cine_fill(lx + 1, 13, 4, 4, on ? CP_C64_ORANGE : CP_C64_BLACK);
    if (on && ((int)(time * 2.0) + i) % 7 == 0) cine_put(lx + 2, 14, CP_C64_WHITE);
  }
}

// The pink elephant that rides the roof rack, drawn on its own so it can
// LEAVE by moving: it hops off the roof and walks out of frame, never
// flashes out of existence. (x,y) is the same anchor tx_cab used: feet on
// the rack at y+12, body above. 20 px wide, 15 tall.
static void tx_roof_elephant(int x, int y, double time) {
  int pink = CP_C64_LRED, dark = CP_C64_RED;
  int ex = x, ey = y;
  cine_fill(ex, ey + 2, 16, 7, pink);
  cine_fill(ex + 12, ey, 6, 6, pink);
  cine_fill(ex + 15, ey + 4, 2, 5, pink);     // trunk
  cine_put(ex + 15, ey + 1, CP_C64_BLACK);    // eye
  int step = ((int)(time * 4.0)) & 1;
  cine_fill(ex + 2, ey + 9, 2, 3, pink);
  cine_fill(ex + 11, ey + 9, 2, 3, pink);
  cine_fill(ex + (step ? 6 : 7), ey + 9, 2, 3, dark);
}

// The yellow cab, seen from behind as it heads north. A car silhouette, not a
// box: a narrower cabin on a wider body, rear window, bumper, wheel arches,
// tail lights. (x,y) is the top-left of the 34-wide body; the cabin is inset.
// The roof sign is a full 7 rows tall so TAXI's letters are never clipped.
// rack: draw the empty roof rack (the elephant has its own helper now).
static void tx_cab(int x, int y, double time, int rack) {
  int bounce = ((int)(time * 6.0)) & 1;
  y += bounce;
  // Wheels: dark arches poking out below the body, each side.
  cine_fill(x - 2, y + 16, 4, 8, CP_C64_BLACK);
  cine_fill(x + 32, y + 16, 4, 8, CP_C64_BLACK);
  cine_fill(x - 1, y + 17, 2, 6, CP_C64_DGREY);
  cine_fill(x + 33, y + 17, 2, 6, CP_C64_DGREY);
  // Body: wide yellow lower half with a darker skirt and a bumper.
  cine_fill(x, y + 10, 34, 12, CP_C64_YELLOW);
  cine_fill(x, y + 19, 34, 3, CP_C64_ORANGE);
  cine_fill(x + 2, y + 22, 30, 2, CP_C64_MGREY);      // bumper
  // Cabin: narrower, inset 4 each side, with the rear window.
  cine_fill(x + 4, y + 2, 26, 9, CP_C64_YELLOW);
  cine_fill(x + 6, y + 3, 22, 6, CP_C64_BLACK);       // window frame
  cine_fill(x + 8, y + 4, 18, 4, CP_C64_LBLUE);       // glass
  // The roof sign: TAXI, lit. A full 7 rows so no letter is clipped.
  cine_fill(x + 6, y - 8, 22, 8, CP_C64_WHITE);
  cine_fill(x + 6, y - 8, 22, 1, CP_C64_LGREY);
  cine_text_utf8(x + 8, y - 7, "TAXI", CP_C64_BLACK);
  // Tail lights on the body corners.
  cine_fill(x + 1, y + 16, 5, 3, CP_C64_RED);
  cine_fill(x + 28, y + 16, 5, 3, CP_C64_RED);
  // Number plate centred on the bumper line.
  cine_fill(x + 13, y + 16, 8, 4, CP_C64_WHITE);
  // The rack bars above the sign, clear of it (sign top at y-8). The
  // elephant has its own helper (tx_roof_elephant) so it can leave by moving.
  if (rack) cine_fill(x + 7, y - 9, 20, 1, CP_C64_DGREY);
}

// The north road through the CITY at night (they just left the hospital):
// tarmac down the centre, pavements each side, buildings with lit windows
// streaming toward the viewer retro:2-style - a building appears only when
// its whole silhouette fits below the header, then slides past. One building
// in six is the hospital, red cross lit, sliding away behind them.
static void tx_north_road(int cam_y, Uint32 seed, double time) {
  int horizon = 40;
  double scroll = -cam_y;
  // Night sky.
  cine_fill(0, 35, CINE_W, horizon - 35, CP_C64_BLACK);
  for (int k = 0; k < 22; k++) {
    Uint32 h = jm_hash(seed, k, 31);
    int sx = (int)(h % CINE_W), sy = 36 + (int)((h >> 9) % (horizon - 37));
    if (((int)(time * 2.0) + k) % 7 != 0) cine_put(sx, sy, CP_C64_LGREY);
  }
  // The moon, high right - fits entirely inside the sky band (35..39).
  cine_fill(262, 35, 5, 5, CP_C64_WHITE);
  cine_fill(263, 36, 3, 3, CP_C64_LGREY);
  // City ground: dark, not grass.
  cine_fill(0, horizon, CINE_W, CINE_PLAY_H - horizon, CP_C64_DGREY);
  // The tarmac: a straight band down the centre, kerbs each side.
  int cx = CINE_W / 2, half = 34;
  cine_fill(cx - half, horizon, half * 2, CINE_PLAY_H - horizon, CP_C64_BLACK);
  // Pavements: grey strips beside the kerbs, slab joints scrolling.
  for (int py = horizon; py < CINE_PLAY_H; py++) {
    int wy = py + cam_y;
    cine_fill(cx - half - 10, py, 10, 1, CP_C64_MGREY);
    cine_fill(cx + half, py, 10, 1, CP_C64_MGREY);
    cine_put(cx - half - 1, py, CP_C64_LGREY);
    cine_put(cx + half, py, CP_C64_LGREY);
    if (((wy % 12) + 12) % 12 == 0) {
      cine_fill(cx - half - 10, py, 10, 1, CP_C64_DGREY);
      cine_fill(cx + half, py, 10, 1, CP_C64_DGREY);
    }
  }
  // Dashed centre line, streaming toward the viewer.
  for (int py = horizon; py < CINE_PLAY_H; py++) {
    int wy = py + cam_y;
    if (((wy % 16) + 16) % 16 < 8) cine_fill(cx - 1, py, 2, 1, CP_C64_YELLOW);
  }
  // Buildings stream past both sides, back to front. Depth wraps over 480
  // world px; nearer buildings are taller and wider. A building pops in only
  // when its whole silhouette fits below the sky top (no header teeth).
  struct B { int feet, x, w, h, side, hosp; };
  struct B bs[16];
  int nb = 0;
  for (int side = -1; side <= 1; side += 2) {
    for (int k = 0; k < 8; k++) {
      double d = k * 60.0 + (side > 0 ? 30.0 : 0.0);
      double z = fmod(d + scroll, 480.0);
      int feet = horizon + (int)z;
      // retro:2 rule: never cull until the WHOLE prop has slid off the
      // bottom - popping out mid-screen is the old glitch.
      if (feet - (24 + (int)(z / 6.0)) >= CINE_PLAY_H) continue;
      int w = 26 + (int)(z / 12.0);
      int h = 24 + (int)(z / 6.0);
      int x = side < 0 ? cx - half - 12 - w : cx + half + 12;
      if (feet - h < horizon - 4) continue;   // not fully in yet
      Uint32 hh = jm_hash(seed, k + (side > 0 ? 40 : 0), 33);
      // One in six carries the cross - but the first left building is ALWAYS
      // the hospital: they just left it, so the red cross must be on screen
      // at departure whatever the seed.
      int hosp = (side < 0 && k == 0) ? 1 : (k % 6 == (int)(hh % 2));
      if (nb < 16) bs[nb++] = (struct B){feet, x, w, h, side, hosp};
    }
  }
  // Sort by feet ascending (far first) so near buildings occlude far ones.
  for (int i = 1; i < nb; i++)
    for (int j = i; j > 0 && bs[j].feet < bs[j - 1].feet; j--) {
      struct B t = bs[j]; bs[j] = bs[j - 1]; bs[j - 1] = t;
    }
  for (int i = 0; i < nb; i++) {
    int x = bs[i].x, w = bs[i].w, feet = bs[i].feet, h = bs[i].h;
    int top = feet - h;
    // Facade: brown brick, darker roof line, lit windows on a grid.
    cine_fill(x, top, w, h, CP_C64_BROWN);
    cine_fill(x, top, w, 2, CP_C64_RED);
    for (int wy = top + 5; wy < feet - 6; wy += 8)
      for (int wx = x + 3; wx < x + w - 4; wx += 7) {
        Uint32 lh = jm_hash(seed, wx * 3 + wy, 34);
        cine_fill(wx, wy, 4, 5, (lh % 3) ? CP_C64_YELLOW : CP_C64_BLACK);
      }
    // Door at street level.
    cine_fill(x + w / 2 - 3, feet - 8, 6, 8, CP_C64_BLACK);
    if (bs[i].hosp) {
      // The hospital: a lit white panel with the red cross.
      int px = x + w / 2 - 6, py = top + 3;
      cine_fill(px, py, 12, 10, CP_C64_WHITE);
      cine_fill(px + 5, py + 1, 2, 8, CP_C64_RED);
      cine_fill(px + 2, py + 4, 8, 2, CP_C64_RED);
    }
  }
  // Lamp posts on the pavements, popping in fully formed like the buildings.
  for (int k = 0; k < 8; k++) {
    double d = k * 60.0;
    int feet = horizon + (int)fmod(d + scroll, 480.0);
    // retro:2 rule: the pole slides off the BOTTOM (cull only when its top
    // has passed the play area), never pops out at the kerb line.
    if (feet >= CINE_PLAY_H + 60) continue;
    int side = (k & 1) ? 1 : -1;
    int lx = side < 0 ? cx - half - 6 : cx + half + 4;
    int ph = 18 + (feet - horizon) / 6;
    if (feet - ph < horizon - 4) continue;
    cine_fill(lx, feet - ph, 2, ph, CP_C64_MGREY);
    cine_fill(lx + (side < 0 ? 0 : -4), feet - ph, 6, 2, CP_C64_MGREY);
    cine_fill(lx + (side < 0 ? 1 : -3), feet - ph + 2, 3, 2, CP_C64_YELLOW);
  }
}

// Reg seated in the back, seen through the rear window: cap, head, shoulders.
// The glass interior is rows y+4..y+7 of the cab; he fits entirely inside it.
static void tx_reg_back(int x, int y, double time) {
  int sway = (int)(sin(time * 1.7) * 1.0);
  x += sway;
  cine_fill(x + 1, y, 6, 1, CP_C64_BLUE);       // cap
  cine_fill(x, y + 1, 8, 2, CP_C64_LRED);       // head
  cine_put(x + 6, y + 1, CP_C64_BLACK);         // eye
  cine_fill(x - 1, y + 3, 10, 1, CP_C64_BLUE);  // shoulders
}

// The street outside home for movement two: terrace, lit door, pavement.
// reg_in: Reg has gone inside - the door light dies with him. top_off: the
// top window goes dark, someone who waited up has decided he is home.
static void tx_street_home(double time, int reg_in, int top_off) {
  cine_fill(0, 35, CINE_W, CINE_PLAY_H - 35, CP_C64_BLACK);   // night
  // The terrace house, left of centre.
  int hx = 30, hy = 44;
  cine_fill(hx, hy, 90, 70, CP_C64_RED);
  cine_fill(hx + 4, hy + 4, 82, 8, CP_C64_BROWN);
  cine_fill(hx + 36, hy + 26, 18, 44, reg_in ? CP_C64_DGREY : CP_C64_YELLOW);   // door
  cine_fill(hx + 38, hy + 28, 14, 40, reg_in ? CP_C64_BLACK : CP_C64_ORANGE);
  cine_put(hx + 49, hy + 48, CP_C64_BLACK);
  for (int wx = 0; wx < 2; wx++)
    cine_fill(hx + 8 + wx * 56, hy + 22, 14, 14, CP_C64_YELLOW);
  // The top window: someone waited up, light flickering - until it goes off.
  cine_fill(hx + 36, hy + 8, 16, 8,
            top_off ? CP_C64_BLACK
                    : (((int)(time * 1.5)) & 1 ? CP_C64_YELLOW : CP_C64_ORANGE));
  // Pavement across the bottom.
  cine_fill(0, 118, CINE_W, CINE_PLAY_H - 118, CP_C64_MGREY);
  for (int sx = 0; sx < CINE_W; sx += 24) cine_fill(sx, 118, 1, CINE_PLAY_H - 118, CP_C64_DGREY);
  cine_fill(0, 118, CINE_W, 1, CP_C64_LGREY);
  // The yellow cab parked at the kerb, right side, tail lights on.
  tx_cab(228, 94, time, 0);
}

// The bloke on the pavement: lying on his back, head to the right, cap off
// beside him. He stays down for the rest of the scene - nobody flashes out
// of existence. Birds circle HIS head (he's the dazed one).
// (x,y) anchors the torso; the whole body spans rows y..y+6 and columns
// x-9..x+23, so y=118 puts him flat ON the pavement (top row 118), not
// floating against the night. dy lifts him during the fall animation.
static void tx_bloke_down(int x, int y, int dy) {
  y += dy;
  int skin = CP_C64_LRED, coat = CP_C64_PURPLE;
  // Body horizontal: coat torso, legs to the left, boots at the end.
  cine_fill(x, y + 1, 12, 5, coat);
  cine_fill(x + 2, y + 1, 8, 1, CP_C64_LGREY);      // collar
  cine_fill(x - 7, y + 2, 7, 3, CP_C64_DGREY);      // legs
  cine_fill(x - 9, y + 2, 2, 3, CP_C64_BLACK);      // boots
  // Head to the right, on the pavement, eye closed (a line, not a dot).
  cine_fill(x + 12, y, 6, 5, skin);
  cine_fill(x + 13, y + 2, 3, 1, CP_C64_BLACK);     // closed eye
  // His hat, fallen off beside his head.
  cine_fill(x + 19, y + 3, 5, 2, CP_C64_DGREY);
  // One arm flopped out.
  cine_fill(x + 4, y + 5, 5, 2, skin);
}

// The five birds, one formula for the whole scene so nothing ever teleports:
// they FLY IN from the right edge (staggered, off-screen at the beat start),
// settle into the circle over the bloke's head, and at t=128 FREEZE at their
// exact positions - same angles, same radius, wings still. Nothing vanishes.
static void tx_birds(double time) {
  double st = time - 108.0;
  double spin = time < 128.0 ? time : 128.0;
  for (int b = 0; b < 5; b++) {
    double a = spin * 2.5 + b * 1.257;
    int cx = 211 + (int)(cos(a) * 13.0), cy = 106 + (int)(sin(a) * 4.0);
    double fly = smooth_step(0.0, 3.0, st - b * 0.6);
    int sx = 330 + b * 12, sy = 44 + b * 7;   // off the right edge, in the sky
    int bx = sx + (int)((cx - sx) * fly);
    int by = sy + (int)((cy - sy) * fly);
    // Face the way they fly: along the path while arriving, tangent to the
    // circle once settled (and at the freeze, the tangent they held).
    int dir;
    if (fly < 1.0) {
      dir = cx < sx ? -1 : 1;
    } else {
      dir = -sin(a) > 0 ? 1 : -1;
    }
    int frame = time < 128.0 ? (((int)(time * 5.0) + b) & 1) : 0;
    tx_bird(bx, by, dir, frame);
  }
}

static void draw_retro_bozo_taxi(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                 Uint32 seed) {
  (void)scale;
  double time = phase / 1000.0;
  if (time > 150.0) time = fmod(time, 150.0);

  cine_build_palette();
  cine_clip_y0 = 0;

  // Two movements. North road 0-90 (five beats), street 90-150 (three beats).
  // Fare fixed within each beat (house rule).
  int beat;
  int fare;
  const char *message;
  double beat_start;
  if (time < 90.0) {
    // Movement one: the cab heads north. Camera scrolls the road in depth.
    double scroll = time * 12.0;
    int cam_y = -(int)scroll;
    beat = time < 18 ? 0 : time < 36 ? 1 : time < 54 ? 2 : time < 72 ? 3 : 4;
    static const int fare1[5] = {3, 7, 12, 18, 24};
    fare = fare1[beat];
    tx_north_road(cam_y, seed, time);
    // The cab sits centre-frame, heading north; Reg in the rear window.
    int cx0 = CINE_W / 2 - 17;
    tx_cab(cx0, 96, time, 1);
    tx_reg_back(CINE_W / 2 - 4, 100, time);
    // The elephant rides the roof until the last beat, then LEAVES by
    // moving: a hop off the roof BESIDE the cab (74-76 s), a walk to the
    // right edge (76-84 s), gone before the camera switches. No flash-out.
    {
      int bounce = ((int)(time * 6.0)) & 1;
      double hop = smooth_step(74.0, 76.0, time);
      double walk = smooth_step(76.0, 84.0, time);
      int ex = cx0 + 9 + (int)(hop * 32.0) + (int)(walk * 200.0);
      int ey = 75 + (int)(bounce * (1.0 - hop)) + (int)(hop * 42.0);
      if (ex < CINE_W + 4) tx_roof_elephant(ex, ey, time);
    }
    switch (beat) {
      case 0:
        message = i18n("Discharged at last. Reg folds into the back of a yellow cab outside the hospital. The driver asks where to. Reg says north, which is not a destination, and the driver, who has heard worse, starts the meter.");
        beat_start = 0.0; break;
      case 1:
        message = i18n("The cabbie says the elephant on the roof is extra. Reg says there is no elephant. The cabbie says there is now, and adds two pounds. Reg decides not to look up.");
        beat_start = 18.0; break;
      case 2:
        message = i18n("They pass the same chip shop twice. Reg knows because the elephant waves at it both times. The cabbie takes the long way, which is the only way he knows.");
        beat_start = 36.0; break;
      case 3:
        message = i18n("The radio plays a song about going home. Reg hums the wrong words with great feeling. The elephant, a captive audience, says nothing, which is the correct review.");
        beat_start = 54.0; break;
      default:
        message = i18n("North turns out to be home, the way it always does when you stop arguing with the driver. The cab pulls up. The meter stops. The elephant hops down off the roof and ambles off without a word, discreet to the last.");
        beat_start = 72.0; break;
    }
  } else {
    // Movement two: the street outside home. The scrap, and the birds.
    double st = time - 90.0;
    beat = st < 18 ? 5 : st < 38 ? 6 : 7;
    static const int fare2[3] = {24, 24, 24};
    fare = fare2[beat - 5];
    // Reg goes IN at the end of the last beat: he steps into the doorway
    // (140-142 s), the door light dies with him, and two seconds later the
    // top window goes off - someone who waited up has decided he is home.
    int reg_in = st >= 52;
    int top_off = st >= 54;
    tx_street_home(time, reg_in, top_off);
    if (beat == 5) {
      // Reg steps out, steady. The bloke walks in from the right; at the
      // end of the beat Reg puts him down - a real fall: he tips and drops
      // across 2 s (16-18), the standing sprite gone the moment he lands.
      double fall = smooth_step(16.0, 18.0, st);
      bz_reg(150, 100, time, 1, 0);
      // He WALKS IN from off the right edge (never present at the cut),
      // passing in front of the parked cab on the near pavement lane.
      int px = (int)(330.0 - 128.0 * smooth_step(0.0, 14.0, st));
      if (fall < 0.5) {
        // Still on his feet, tipping as he goes down.
        bz_ped(px, 104 + (int)(fall * 14.0), time, -1, CP_C64_PURPLE);
      } else {
        // Down: the lying body settles the last few px into place as the
        // fall completes - one continuous motion, no ghost double-image.
        tx_bloke_down(196, 118, -(int)((1.0 - fall) * 16.0));
      }
      message = i18n("A bloke from the doorway says something about Reg's cap. Reg, who has eaten chicken and kimchi and is at peace with the world, takes off the cap and hands it to him, politely, and then puts him on the pavement.");
      beat_start = 90.0;
    } else if (beat == 6) {
      // Reg deals the damage: the bloke LIES on the pavement, birds circle
      // HIS head. He stays down - he does not vanish. The birds FLY IN from
      // the right edge, staggered, and settle into the circle.
      bz_reg(150, 100, time, 1, 0);
      tx_bloke_down(196, 118, 0);
      tx_birds(time);
      message = i18n("The birds arrive the way they do in the pictures, circling the bloke's head, tweeting the national anthem of being knocked out. Reg did not know he could do that. Neither, frankly, did the bloke.");
      beat_start = 108.0;
    } else {
      // Reg walks to the door and GOES IN: the walk ends with him standing
      // INSIDE the lit doorway (x 72, door spans 66-84); he pauses two
      // seconds, then the door light dies with him - he is inside. The
      // birds STOP, frozen at their exact circling positions, wings still.
      // The bloke does not move.
      double walk = smooth_step(0.0, 12.0, st - 38.0);
      if (!reg_in)
        bz_reg((int)(150.0 - walk * 78.0), 100, time, -1, 0);
      tx_bloke_down(196, 118, 0);
      tx_birds(time);
      message = i18n("Reg puts the cap back on, nods at the birds like colleagues, and goes in. The birds have stopped. They sit in the air, quiet, the way they do when it is over. The light in the top window goes off. Someone who waited up has decided he is home, and is right.");
      beat_start = 128.0;
    }
  }

  tx_header(fare, time);
  bz_bar_date(time - beat_start, message);

  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

// ---------------------------------------------------------------------------
// Kind 5: intruders - the red alert. A starbase security console screams
// INTRUDERS DETECTED for 50 s: rotating klaxon domes throw sweeping dithered
// beams, the whole screen pulses red, hazard stripes scroll, a radar sweep
// tracks three intruder blips closing on the core, and the status panel counts
// down to lockdown. Pixel art on the shared 320x200 framebuffer, its OWN UI
// (no parchment, no Batman panel): a red-framed console with a live THREAT
// readout, a LOCKDOWN countdown and typed status lines. Attention-grabbing by
// design - everything on screen moves or flashes.
// ---------------------------------------------------------------------------

// One glyph of the current face at an integer pixel scale, for the big headline.
static void ia_big_glyph_cp(int x, int y, int cp, int s, int colour) {
  const Uint8 *rows = cine_rows(cp);
  int h = cine_face->cell_h;
  Uint8 left = (Uint8)(1u << (cine_face->cell_w - 1));
  int lo, hi;
  cine_glyph_span_cp(cp, &lo, &hi);
  for (int row = 0; row < h; row++)
    for (int col = lo; col <= hi; col++)
      if (rows[row] & (left >> col))
        cine_fill(x + (col - lo) * s, y + row * s, s, s, colour);
}

// Width of the first n characters (n < 0 = whole string) at scale s.
static int ia_big_w(const char *s, int n, int scale) {
  int w = 0, count = 0;
  while (*s && (n < 0 || count < n)) {
    int len, cp = cine_char(s, &len);
    w += cine_adv_cp(cp) * scale;
    s += len;
    count++;
  }
  return w > 0 ? w - scale : 0;
}

static void ia_big_text(int x, int y, const char *s, int n, int scale, int colour) {
  int ax = x, count = 0;
  while (*s && (n < 0 || count < n)) {
    int len, cp = cine_char(s, &len);
    ia_big_glyph_cp(ax, y, cp, scale, colour);
    ax += cine_adv_cp(cp) * scale;
    s += len;
    count++;
  }
}

// Small text, left- or centre-aligned helper around the 1x face.
static void ia_text(int x, int y, const char *s, int colour) {
  cine_text_utf8(x, y, s, colour);
}

// The alert colour scheme: the four alert roles that change between the red
// kinds (5, 8) and the yellow lower-level kinds (6, 7), plus the room's
// background/grid/panel wash so the whole scene reads red or yellow - the
// shared room roles were red-tinted, which made the yellow alert look orange.
// The steel brackets and the amber countdown stay shared.
typedef struct { int main_c, hi, dim, beam, bg, bg_low, grid, panel, steel; } IaScheme;
static const IaScheme IA_RED = {CP_ALERT_RED, CP_ALERT_RED_HI, CP_ALERT_RED_DIM,
                                CP_ALERT_BEAM, CP_ALERT_BG, CP_ALERT_BG_LOW,
                                CP_ALERT_GRID, CP_ALERT_PANEL, CP_ALERT_STEEL};
static const IaScheme IA_ORANGE = {CP_ALERT_ORANGE, CP_ALERT_ORANGE_HI, CP_ALERT_ORANGE_DIM,
                                   CP_ALERT_ORANGE_BEAM, CP_ALERT_YBG, CP_ALERT_YBG_LOW,
                                   CP_ALERT_YGRID, CP_ALERT_YPANEL, CP_ALERT_YSTEEL};

// The alert backdrop: near-black red room, a faint console grid, and a
// full-screen wash that pulses with the klaxon phase. `pulse` 0..1.
static void ia_backdrop(double time, double pulse, const IaScheme *s) {
  cine_fill(0, 0, CINE_W, CINE_H, s->bg);
  cine_dither(0, CINE_H - 70, CINE_W, 70, s->bg, s->bg_low, 0.5);
  // Console wall grid: dim seams every 20 px, slowly scrolling down.
  int drift = (int)(time * 3.0) % 20;
  for (int gy = drift - 20; gy < CINE_H; gy += 20)
    cine_fill(0, gy, CINE_W, 1, s->grid);
  for (int gx = 10; gx < CINE_W; gx += 20)
    cine_fill(gx, 0, 1, CINE_H, s->grid);
  // The klaxon wash: the whole room breathes the alert colour, denser at the edges.
  int amt = (int)(pulse * 3.0);
  if (amt > 0) {
    cine_dither(0, 0, CINE_W, 14, s->bg, s->dim, amt / 3.0);
    cine_dither(0, CINE_H - 14, CINE_W, 14, s->bg, s->dim, amt / 3.0);
    cine_dither(0, 0, 10, CINE_H, s->bg, s->dim, amt / 3.0);
    cine_dither(CINE_W - 10, 0, 10, CINE_H, s->bg, s->dim, amt / 3.0);
  }
  if (pulse > 0.75)  // the peak of each flash: a sparse sprinkle everywhere
    for (int y = 0; y < CINE_H; y += 2)
      for (int x = (y >> 1) & 3; x < CINE_W; x += 4)
        cine_put(x, y, s->dim);
}

// A klaxon dome on the wall with a rotating beacon: the bright face of the
// lamp orbits the dome and throws a dithered wedge beam that sweeps around.
static void ia_beacon(int cx, int cy, double angle, double pulse, const IaScheme *sc) {
  // A real klaxon dome, no theatrical beams: the lamp flashes with the pulse
  // and a tight dithered glow breathes around it. The rotation still moves
  // the hot spot around the dome, like a real rotating beacon seen head-on.
  int glow_r = 10 + (int)(pulse * 5.0);
  for (int dy = -glow_r; dy <= glow_r; dy++)
    for (int dx = -glow_r; dx <= glow_r; dx++) {
      int d2 = dx * dx + dy * dy;
      if (d2 <= glow_r * glow_r && d2 > 49 && ((cx + dx + cy + dy) & 1) == 0)
        cine_put(cx + dx, cy + dy, pulse > 0.6 ? sc->beam : sc->dim);
    }
  // Housing: steel bracket and dark base.
  cine_fill(cx - 7, cy + 4, 15, 3, sc->steel);
  cine_fill(cx - 5, cy + 7, 11, 2, sc->bg_low);
  // The dome: an alert-coloured half-circle, its lit side following the rotation.
  int lit_dx = (int)(cos(angle) * 3.0);
  for (int dy = -6; dy <= 4; dy++)
    for (int dx = -6; dx <= 6; dx++)
      if (dx * dx + dy * dy <= 36) {
        int lit = (dx - lit_dx) * (dx - lit_dx) + dy * dy <= 9;
        cine_put(cx + dx, cy + dy, lit ? (pulse > 0.5 ? sc->hi : sc->main_c) : sc->dim);
      }
  cine_fill(cx - 6, cy + 4, 13, 1, sc->steel);
}

// Scrolling hazard stripes: the diagonal alert/black warning tape above the
// console, crawling sideways the whole scene.
static void ia_stripes(int y, double time, const IaScheme *s) {
  int shift = (int)(time * 14.0) % 12;
  for (int x = 0; x < CINE_W; x++)
    for (int dy = 0; dy < 5; dy++)
      cine_put(x, y + dy, ((x + dy + shift) % 12) < 6 ? s->main_c : CP_BLACK);
  cine_fill(0, y - 1, CINE_W, 1, s->steel);
  cine_fill(0, y + 5, CINE_W, 1, s->steel);
}

// The radar: rings, crosshair, a rotating sweep with a dithered afterglow
// trail, and three intruder blips closing on the core. Blips flare white as
// the sweep passes them and blink faster the nearer they get.
static void ia_radar(int cx, int cy, int r, double time, double close, const IaScheme *s) {
  // Dish face and rings.
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++)
      if (dx * dx + dy * dy <= r * r)
        cine_put(cx + dx, cy + dy, s->panel);
  for (int ring = r; ring >= r / 3; ring -= r / 3)
    for (int a = 0; a < 360; a += 2) {
      double rad = a * SCENE_PI / 180.0;
      cine_put(cx + (int)(cos(rad) * ring), cy + (int)(sin(rad) * ring), s->grid);
    }
  cine_fill(cx - r, cy, 2 * r + 1, 1, s->grid);
  cine_fill(cx, cy - r, 1, 2 * r + 1, s->grid);
  // The sweep: one bright spoke plus a fading trail behind it.
  double sweep = fmod(time * 1.6, SCENE_TAU);
  for (int t = 0; t < 14; t++) {
    double a = sweep - t * 0.05;
    int col = t == 0 ? s->hi : t < 5 ? s->main_c : s->dim;
    for (int d = 2; d < r; d++)
      if (t == 0 || ((d + t) & 1) == 0)
        cine_put(cx + (int)(cos(a) * d), cy + (int)(sin(a) * d), col);
  }
  // The core: the base being approached, a steady bright pip in the alert colour.
  cine_fill(cx - 1, cy - 1, 3, 3, s->hi);
  // Three intruders on fixed bearings, drifting inward as `close` grows.
  for (int b = 0; b < 3; b++) {
    double bearing = 0.7 + b * 2.1;
    double dist = (double)r * (0.92 - 0.62 * close) + sin(time * 0.9 + b * 1.7) * 2.0;
    int bx = cx + (int)(cos(bearing) * dist);
    int by = cy + (int)(sin(bearing) * dist);
    // Flare when the sweep passes this bearing.
    double da = fmod(sweep - bearing + SCENE_TAU, SCENE_TAU);
    int flare = da < 0.6;
    int blink = ((int)(time * (3.0 + close * 5.0)) + b) & 1;
    int col = flare ? CP_WHITE : blink ? s->hi : s->main_c;
    cine_fill(bx - 1, by - 1, 3, 3, col);
    if (flare) {  // target brackets around a freshly-painted blip
      cine_put(bx - 3, by - 3, s->hi); cine_put(bx + 3, by - 3, s->hi);
      cine_put(bx - 3, by + 3, s->hi); cine_put(bx + 3, by + 3, s->hi);
    }
  }
  // Rim.
  for (int a = 0; a < 360; a++) {
    double rad = a * SCENE_PI / 180.0;
    cine_put(cx + (int)(cos(rad) * r), cy + (int)(sin(rad) * r), s->steel);
  }
}

// The console panel along the bottom: red double frame, a SECURITY wordmark,
// a THREAT bar that fills as the intruders close, the LOCKDOWN countdown, and
// the beat's status line typed out with a blinking cursor.
static void ia_console(double beat_time, const char *message, double close, int countdown,
                       const IaScheme *s) {
  int y0 = CINE_H - CINE_BAR_H;
  cine_fill(0, y0, CINE_W, CINE_BAR_H, s->panel);
  cine_fill(0, y0, CINE_W, 1, s->hi);
  cine_fill(0, y0 + 1, CINE_W, 1, s->dim);
  cine_fill(0, y0, 1, CINE_BAR_H, s->main_c);
  cine_fill(CINE_W - 1, y0, 1, CINE_BAR_H, s->main_c);
  cine_fill(0, CINE_H - 1, CINE_W, 1, s->main_c);

  // Left block: wordmark, threat meter, countdown. 96 px wide.
  cine_fill(96, y0 + 2, 1, CINE_BAR_H - 4, s->dim);
  ia_text(6, y0 + 4, i18n("SECURITY"), s->hi);
  ia_text(6, y0 + 14, i18n("THREAT"), s->main_c);
  cine_fill(42, y0 + 14, 48, 7, s->bg);
  cine_fill(42, y0 + 14, (int)(48.0 * close), 7, close > 0.8 ? s->hi : s->main_c);
  for (int sx = 42; sx < 90; sx += 6) cine_fill(sx, y0 + 14, 1, 7, s->panel);
  char cd[24];
  snprintf(cd, sizeof(cd), i18n("LOCKDOWN %02d"), countdown);
  ia_text(6, y0 + 25, cd, ((countdown <= 5) && ((int)(beat_time * 4.0) & 1)) ? CP_WHITE
                                                                            : s->hi);
  // Three status lamps: perimeter, sensors, core - they light one by one.
  for (int l = 0; l < 3; l++) {
    int lit = close > 0.15 + l * 0.3;
    cine_fill(6 + l * 10, y0 + 35, 6, 4, lit ? s->hi : s->dim);
  }
  ia_text(40, y0 + 34, "P S C", s->dim);

  // Right block: the status line, typed out, wrapped over three lines.
  // Decoded to codepoints so UTF-8 accents type and wrap as single characters.
  const int tx0 = 102, max_w = CINE_W - tx0 - 6;
  int cps[512];
  int len = cine_decode(message, cps, 512);
  int shown = (int)(beat_time * 28.0);
  if (shown > len) shown = len;
  int wrap_at[3];
  int lines = 1, at = 0;
  while (at < len && lines < 3) {
    int end = at, w = 0;
    while (end < len && w + cine_adv_cp(cps[end]) - 1 <= max_w) w += cine_adv_cp(cps[end++]);
    if (end < len) {
      int sp = end;
      while (sp > at && cps[sp - 1] != ' ') sp--;
      if (sp > at + 1) end = sp;
    }
    wrap_at[lines - 1] = end;
    at = end;
    while (at < len && cps[at] == ' ') at++;
    lines++;
  }
  wrap_at[lines - 1] = len;
  int ty = y0 + 6;
  for (int ln = 0; ln < lines; ln++) {
    int start = ln ? wrap_at[ln - 1] : 0;
    while (start < len && cps[start] == ' ') start++;
    int end = wrap_at[ln];
    int n = shown - start;
    if (n <= 0) break;
    if (n > end - start) n = end - start;
    int tx = tx0;
    for (int i = 0; i < n; i++) {
      cine_glyph_cp(tx, ty, cps[start + i], s->hi);
      tx += cine_adv_cp(cps[start + i]);
    }
    if (shown < len && shown <= end && ((int)(beat_time * 3.0) & 1))
      cine_fill(tx, ty, 5, 7, s->hi);
    ty += 11;
  }
}

// The shared intruder-alert renderer. `level` picks the severity:
//   0 = kind 5, red    INTRUDERS DETECTED - the original alert
//   1 = kind 6, orange INTRUDER ALERT - lower level, slower pulse
//   2 = kind 7, orange INTRUDER ALERT - lower level, offset sweep phase
//   3 = kind 8, red    INTRUDER ALERT - critical, fastest pulse, full strobe
// Dead serious in every level: a real security console, no gags.
static void draw_retro_intruders_level(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade, Uint32 seed, int level) {
  (void)scale; (void)seed;
  double time = phase / 1000.0;
  // The alert runs 180 s: the 50 s script plays three times, so the klaxons
  // never stop while the scheduler's window is open.
  if (time > 50.0) time = fmod(time, 50.0);

  cine_build_palette();
  cine_clip_y0 = 0;

  const IaScheme *s = (level == 1 || level == 2) ? &IA_ORANGE : &IA_RED;
  // Severity scales the tempo: orange levels breathe slower, critical faster.
  double tempo = level == 3 ? 1.5 : level == 0 ? 1.0 : 0.65;
  // Kind 7 runs the same orange alert half a sweep out of phase, so two
  // screens side by side never flash in lockstep.
  double t = level == 2 ? time + 1.9 : time;

  // Beats: 0-6 klaxons spin up, 6-18 the headline, 18-32 tracking,
  // 32-44 lockdown countdown, 44-50 they are inside.
  int beat = time < 6 ? 0 : time < 18 ? 1 : time < 32 ? 2 : time < 44 ? 3 : 4;
  // The klaxon pulse: breathing, sharper as the threat closes.
  double rate = (beat == 0 ? 0.7 : beat == 4 ? 1.8 : 1.1) * tempo;
  double pulse = 0.5 + 0.5 * sin(t * rate * SCENE_TAU);
  // How close the intruders are: ramps the whole scene, pins at 1 for beat 4.
  double close = time < 6 ? 0.05 : time < 44 ? 0.05 + (time - 6) / 38.0 * 0.9 : 1.0;

  ia_backdrop(t, pulse, s);

  // Two klaxon domes high on the wall, beacons counter-rotating.
  ia_beacon(48, 26, t * 2.4 * tempo, pulse, s);
  ia_beacon(272, 26, -t * 2.4 * tempo + SCENE_PI, pulse, s);

  // Hazard tape above the console, crawling the whole time.
  ia_stripes(CINE_H - CINE_BAR_H - 8, t, s);

  // The radar on the right, tracking the three blips. The label sits above
  // the dish, clear of the hazard tape below it.
  ia_text(232, 50, i18n("SECTOR 7"), s->main_c);
  ia_radar(252, 100, 40, t, close, s);

  // The headline block on the left, clear of the clock cards' centre.
  const char *head1 = level == 0 ? i18n("INTRUDERS") : i18n("INTRUDER");
  const char *head2 = level == 0 ? i18n("DETECTED") : i18n("ALERT");
  int hscale = 2;
  int hw1 = ia_big_w(head1, -1, hscale);
  int hx = 12;
  if (beat == 0) {
    // Spin-up: WARNING flickers on as the klaxons come up to speed.
    if (((int)(t * 3.0) & 1) || time > 4.0)
      ia_big_text(hx, 66, i18n("WARNING"), -1, hscale, s->hi);
    ia_text(hx, 96, i18n("PERIMETER SENSORS TRIPPED"), s->main_c);
  } else {
    // The big headline: hard flash between bright and dim, with a one-pixel
    // jitter on the fastest beat so it reads as a klaxon, not a lamp.
    int flash = ((int)(t * (beat == 4 ? 6.0 : 3.0) * tempo) & 1);
    int jx = beat == 4 ? (((int)(t * 12.0) & 1) ? 1 : 0) : 0;
    int col = flash ? s->hi : s->dim;
    ia_big_text(hx + jx, 60, head1, -1, hscale, col);
    ia_big_text(hx + jx, 78, head2, -1, hscale, col);
    // Underline bar chasing left to right beneath the headline.
    int chase = (int)(t * 40.0) % (hw1 + 20);
    cine_fill(hx, 94, hw1, 2, s->dim);
    cine_fill(hx + (chase < hw1 ? chase : hw1 - 1), 94, chase < hw1 ? 12 : 1, 2, s->hi);
    if (beat >= 2) {
      char contacts[64];
      snprintf(contacts, sizeof(contacts), i18n("CONTACTS 3  RANGE %03dM"),
               (int)((1.0 - close) * 400.0));
      ia_text(hx, 102, contacts, s->main_c);
    }
    if (beat >= 3)
      ia_text(hx, 114, i18n("ALL HANDS TO DEFENCE STATIONS"),
              ((int)(t * 2.0) & 1) ? s->hi : s->main_c);
  }

  // The console message is just the alert itself - no narration, no prose.
  const char *message = level == 0 ? i18n("INTRUDERS DETECTED") : i18n("INTRUDER ALERT");
  // The countdown: 44 s of grace, then zero - it never goes negative.
  int countdown = 44 - (int)time;
  if (countdown < 0) countdown = 0;
  ia_console(time, message, close, countdown, s);

  // Upload the framebuffer, stretched over the surface, blended at the
  // scheduler's fade like kinds 2-4.
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

static void draw_retro_intruders(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                 Uint32 seed) {
  draw_retro_intruders_level(surface, phase, scale, fade, seed, 0);
}

static void draw_retro_intruders_amber(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade, Uint32 seed) {
  draw_retro_intruders_level(surface, phase, scale, fade, seed, 1);
}

static void draw_retro_intruders_caution(RenderTarget *surface, Uint32 phase, int scale,
                                         double fade, Uint32 seed) {
  draw_retro_intruders_level(surface, phase, scale, fade, seed, 2);
}

static void draw_retro_intruders_critical(RenderTarget *surface, Uint32 phase, int scale,
                                          double fade, Uint32 seed) {
  draw_retro_intruders_level(surface, phase, scale, fade, seed, 3);
}

// ---------------------------------------------------------------------------
// Kind 11: PELHAM - a mashup of Factorio rail logistics and The Taking of
// Pelham 1 2 3 (1974). A closed Factorio loop with one dead-end spur carries a
// maroon-locomotive consist; the film intrudes as monochrome cab cuts (Mr Blue
// and the motorman, the "73" board) and as the MTA dispatch half of the bar.
// Reference art: dev/captures/pelham/ (palette sampled from those pixels).
//
// NO-GLITCH RULE (owner, 2026-12-29): trains and characters never render as
// scattered parts. The consist is ONE rigid body: every car's origin is
// sampled from the same arc-length parameterisation at a fixed spacing behind
// the head, and every car/character is drawn from a single origin with fixed
// offsets. The only permitted disassembly is the deliberate run-over gag.

typedef struct { double x, y; } pel_pt;

// The network in world coords: a rounded loop plus a dead-end spur off the
// east straight. Screen = world - camera, and the camera is fixed per beat.
static const pel_pt pel_loop[] = {{40, 40},  {280, 40}, {320, 80}, {320, 160},
                                  {280, 200}, {80, 200}, {40, 160}, {40, 40}};
#define PEL_LOOP_N ((int)(sizeof(pel_loop) / sizeof(pel_loop[0])))
static const pel_pt pel_spur[] = {{320, 120}, {380, 120}, {380, 162}};
#define PEL_SPUR_N ((int)(sizeof(pel_spur) / sizeof(pel_spur[0])))

static double pel_seg[PEL_LOOP_N - 1], pel_total = 0.0;
static void pel_init(void) {
  if (pel_total > 0.0) return;
  for (int i = 0; i + 1 < PEL_LOOP_N; i++) {
    double dx = pel_loop[i + 1].x - pel_loop[i].x;
    double dy = pel_loop[i + 1].y - pel_loop[i].y;
    pel_seg[i] = sqrt(dx * dx + dy * dy);
    pel_total += pel_seg[i];
  }
}

// Point + unit direction at arc length s along the loop (wraps).
static void pel_point(double s, double *x, double *y, double *dx, double *dy) {
  pel_init();
  s = fmod(s, pel_total);
  if (s < 0.0) s += pel_total;
  for (int i = 0; i + 1 < PEL_LOOP_N; i++) {
    if (s <= pel_seg[i] || i + 2 == PEL_LOOP_N) {
      double t = pel_seg[i] > 0.0 ? s / pel_seg[i] : 0.0;
      *x = pel_loop[i].x + (pel_loop[i + 1].x - pel_loop[i].x) * t;
      *y = pel_loop[i].y + (pel_loop[i + 1].y - pel_loop[i].y) * t;
      double len = pel_seg[i] > 0.0 ? pel_seg[i] : 1.0;
      *dx = (pel_loop[i + 1].x - pel_loop[i].x) / len;
      *dy = (pel_loop[i + 1].y - pel_loop[i].y) / len;
      return;
    }
    s -= pel_seg[i];
  }
}

// One rigid vehicle box: length L along (dx,dy), width W across, drawn from a
// single origin so a car can never come apart. `kind`: 0 loco, 1 wagon.
static void pel_car(double ox, double oy, double dx, double dy, int L, int W,
                    int kind, double camx, double camy) {
  double px = -dy, py = dx;  // perpendicular
  for (int u = 0; u < L; u++) {
    for (int v = 0; v < W; v++) {
      double lu = u - (L - 1) * 0.5, lv = v - (W - 1) * 0.5;
      int sx = (int)(ox + lu * dx + lv * px - camx + 0.5);
      int sy = (int)(oy + lu * dy + lv * py - camy + 0.5);
      int edge = (u == 0 || u == L - 1 || v == 0 || v == W - 1);
      int c;
      if (kind == 0) {  // maroon loco, red cab at the front, lit roof stripe
        if (edge) c = CP_RAIL_LOCO_DARK;
        else if (u >= L - 5) c = (v == W / 2) ? CP_RAIL_CAB_RED_LIT : CP_RAIL_CAB_RED;
        else c = (v == W / 2) ? CP_RAIL_LOCO_LIT : CP_RAIL_LOCO;
      } else {  // grey-brown wagon with a lit roof line
        if (edge) c = CP_RAIL_WAGON_DARK;
        else c = (v == W / 2) ? CP_RAIL_WAGON_LIT : CP_RAIL_WAGON;
      }
      cine_put(sx, sy, c);
    }
  }
}

// Ballast bed, sleepers and both rails for one polyline, streamed along arc
// length so curves stay continuous.
static void pel_track(const pel_pt *pts, int n, double camx, double camy) {
  double acc = 0.0;
  for (int i = 0; i + 1 < n; i++) {
    double dx = pts[i + 1].x - pts[i].x, dy = pts[i + 1].y - pts[i].y;
    double len = sqrt(dx * dx + dy * dy);
    dx /= len; dy /= len;
    double px = -dy, py = dx;
    for (double s = 0.0; s < len; s += 1.0) {
      double x = pts[i].x + dx * s, y = pts[i].y + dy * s;
      int sleeper = ((int)(acc + s) % 6) < 2;
      for (int o = -2; o <= 2; o++) {
        int sx = (int)(x + px * o - camx + 0.5), sy = (int)(y + py * o - camy + 0.5);
        int c = (o == -1 || o == 1) ? CP_RAIL_STEEL
              : sleeper            ? CP_RAIL_SLEEPER
                                   : CP_RAIL_BALLAST;
        cine_put(sx, sy, c);
      }
      cine_put((int)(x + px * -1 - camx + 0.5), (int)(y + py * -1 - camy + 0.5),
               CP_RAIL_STEEL_LIT);
    }
    acc += len;
  }
}

static void pel_text(int x, int y, const char *s, int colour) {
  // UTF-8 aware: the dispatch date carries French accents ("déc."), which
  // the old byte-at-a-time loop drew as '?' garbage.
  cine_text_utf8(x, y, s, colour);
}

// The monochrome cab cut: Mr Blue (bowler, round glasses, bow tie, houndstooth
// coat, levelled gun) and the motorman (peaked cap, ribbed jacket), both drawn
// from ONE origin each with pose-fixed offsets. `pose` 1 = the sneeze.
static void pel_bust_blue(int ox, int oy, int pose, Uint32 seed, int frame) {
  (void)seed; (void)frame;
  int tilt = pose ? 1 : 0;
  for (int r = 0; r < 6; r++) {  // bowler dome
    int w = 8 + r * 2;
    cine_fill(ox + 24 - w / 2 + tilt, oy + r + tilt, w, 1, CP_PEL_BW0);
  }
  cine_fill(ox + 11 + tilt, oy + 6 + tilt, 26, 2, CP_PEL_BW0);  // brim
  cine_fill(ox + 13 + tilt, oy + 6 + tilt, 22, 1, CP_PEL_BW1);
  cine_fill(ox + 15, oy + 8, 18, 19, CP_PEL_BW3);  // head
  cine_fill(ox + 15, oy + 8, 3, 19, CP_PEL_BW2);
  if (!pose) {  // round glasses: rims + glint
    for (int a = 0; a < 8; a++) {
      double an = a * 0.7853981634;
      cine_put(ox + 20 + (int)(2.4 * cos(an)), oy + 14 + (int)(2.4 * sin(an)), CP_PEL_BW0);
      cine_put(ox + 29 + (int)(2.4 * cos(an)), oy + 14 + (int)(2.4 * sin(an)), CP_PEL_BW0);
    }
    cine_put(ox + 19, oy + 13, CP_PEL_BW5);
    cine_put(ox + 28, oy + 13, CP_PEL_BW5);
    cine_fill(ox + 23, oy + 14, 4, 1, CP_PEL_BW0);  // bridge
  } else {  // squeezed shut behind the sneeze
    cine_fill(ox + 18, oy + 14, 5, 1, CP_PEL_BW0);
    cine_fill(ox + 27, oy + 14, 5, 1, CP_PEL_BW0);
  }
  cine_fill(ox + 19, oy + 20, 10, 2, CP_PEL_BW1);  // moustache
  cine_fill(ox + 18, oy + 28, 4, 4, CP_PEL_BW0);   // bow tie
  cine_fill(ox + 26, oy + 28, 4, 4, CP_PEL_BW0);
  cine_fill(ox + 22, oy + 29, 4, 2, CP_PEL_BW1);
  for (int r = 0; r < 38; r++) {  // houndstooth coat: mid-grey check, lit flecks
    for (int c = 0; c < 44; c++) {
      int chk = (((c / 2) + (r / 2)) & 1);
      int cc = chk ? CP_PEL_BW3 : CP_PEL_BW2;
      if (chk && ((c + r) % 8 == 0)) cc = CP_PEL_BW4;
      cine_put(ox + 2 + c, oy + 32 + r, cc);
    }
  }
  cine_fill(ox + 2, oy + 32, 44, 4, CP_PEL_BW3);       // collar
  cine_fill(ox + 18, oy + 32, 4, 38, CP_PEL_BW4);      // lapel
  cine_fill(ox + 26, oy + 32, 4, 38, CP_PEL_BW4);
  cine_fill(ox + 40, oy + 40, 18, 5, CP_PEL_BW3);      // gun arm sleeve
  cine_fill(ox + 56, oy + 38, 5, 6, CP_PEL_BW0);       // gloved hand
  cine_fill(ox + 60, oy + 39, 26, 2, CP_PEL_BW1);      // barrel
  cine_fill(ox + 60, oy + 39, 26, 1, CP_PEL_BW4);
  cine_fill(ox + 62, oy + 41, 3, 4, CP_PEL_BW0);       // grip
}

static void pel_bust_motorman(int ox, int oy, int pose) {
  int back = pose ? 2 : 0;  // leans away from the sneeze
  ox += back;
  for (int r = 0; r < 5; r++) {  // peaked cap dome
    int w = 10 + r * 2;
    cine_fill(ox + 14 - w / 2, oy + r, w, 1, CP_PEL_BW1);
  }
  cine_fill(ox + 2, oy + 5, 16, 2, CP_PEL_BW3);  // brim, facing left
  cine_fill(ox + 6, oy + 7, 17, 18, CP_PEL_BW3); // head
  cine_fill(ox + 20, oy + 7, 3, 18, CP_PEL_BW2);
  cine_put(ox + 6, oy + 15, CP_PEL_BW2);         // nose
  cine_put(ox + 10, oy + 13, CP_PEL_BW1);        // eye
  cine_fill(ox + 8, oy + 20, 8, 1, CP_PEL_BW2);  // set mouth
  for (int r = 0; r < 40; r++)                   // ribbed jacket
    for (int c = 0; c < 34; c++)
      cine_put(ox + 2 + c, oy + 26 + r, (c % 3 == 0) ? CP_PEL_BW0 : CP_PEL_BW1);
  cine_fill(ox + 2, oy + 26, 34, 3, CP_PEL_BW2);  // collar
}

// Film grain + the occasional vertical scratch, over the monochrome cuts.
static void pel_grain(Uint32 seed, int frame) {
  for (int i = 0; i < 120; i++) {
    unsigned int h = fx_hash(seed, 9000u + (unsigned)i + (unsigned)frame / 3u);
    int x = (int)(h % 320u), y = (int)((h >> 9) % 152u) + 2;
    cine_put(x, y, (h & 8u) ? CP_PEL_BW5 : CP_PEL_BW0);
  }
  if ((frame / 8) % 7 == 3) {
    int x = 40 + (int)((frame / 8) % 240);
    for (int y = 2; y < 154; y += 3) cine_put(x, y, CP_PEL_BW5);
  }
}

// Split bar: Factorio stop panel left, MTA dispatch board right.
static void pel_bar(double t, double head_s, const char *caption) {
  int y0 = CINE_PLAY_H;
  cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_BLACK);
  // --- left: the stop panel -------------------------------------------------
  cine_fill(4, y0 + 2, 152, 40, CP_RAIL_BALLAST);
  cine_fill(4, y0 + 2, 152, 1, CP_RAIL_STEEL_LIT);
  cine_fill(4, y0 + 41, 152, 1, CP_RAIL_STEEL);
  pel_text(8, y0 + 5, "STOP PELHAM 1-2-3", CP_C64_WHITE);
  cine_fill(8, y0 + 15, 5, 5, CP_RAIL_SIGNAL_G);  // signal lamp
  int wait_s = (int)(59.0 - fmod(t, 60.0));
  char wl[24];
  snprintf(wl, sizeof(wl), "WAIT %02d:%02d", wait_s / 60, wait_s % 60);
  pel_text(17, y0 + 15, wl, CP_C64_LGREEN);
  cine_fill(8, y0 + 24, 5, 5, CP_RAIL_LOCO);  // cargo chips + counts
  cine_fill(16, y0 + 24, 5, 5, CP_RAIL_WAGON);
  cine_fill(24, y0 + 24, 5, 5, CP_RAIL_SAND);
  pel_text(33, y0 + 24, "1 4 2", CP_C64_LGREY);
  pel_text(8, y0 + 33, "SIGNAL", CP_C64_MGREY);
  cine_fill(44, y0 + 33, 4, 5, CP_RAIL_SIGNAL_G);
  cine_fill(50, y0 + 33, 4, 5, CP_RAIL_SIGNAL_R);
  // --- right: the dispatch board -------------------------------------------
  cine_fill(164, y0 + 2, 152, 40, CP_PEL_BW1);
  cine_fill(164, y0 + 2, 152, 1, CP_PEL_BW4);
  cine_fill(164, y0 + 41, 152, 1, CP_PEL_BW0);
  pel_text(168, y0 + 5, "MTA DISPATCH", CP_PEL_BW5);
  pel_text(168, y0 + 14, "TRN PELHAM 123", CP_PEL_BW4);
  pel_init();
  int blk = (int)(fmod(head_s, pel_total) / (pel_total / 8.0));  // occupied block
  for (int i = 0; i < 8; i++)
    cine_fill(248 + i * 8, y0 + 14, 6, 6, i == blk ? CP_PEL_BW5 : CP_PEL_BW0);
  int rem = 3600 - (int)(t * 40.0);
  if (rem < 0) rem = 0;
  char cl[24];
  snprintf(cl, sizeof(cl), "$1M  T-%02d:%02d", (rem / 60) % 100, rem % 60);
  pel_text(168, y0 + 24, cl, CP_PEL_BW5);
  char dl[24];
  time_t now = time(NULL);
  struct tm tmv;
  if (localtime_safe(&now, &tmv)) {
    strftime(dl, sizeof(dl), "%a %d %b", &tmv);
  } else {
    snprintf(dl, sizeof(dl), "-- -- ---");
  }
  pel_text(168, y0 + 33, dl, CP_PEL_BW3);
  (void)caption;
}

static void draw_retro_pelham(RenderTarget *surface, Uint32 phase, int scale,
                              double fade, Uint32 seed) {
  (void)scale;
  cine_build_palette();
  double time = phase / 1000.0;
  int frame = (int)(phase / 40.0);
  int beat = time < 14.0 ? 0 : time < 28.0 ? 1 : time < 44.0 ? 2
           : time < 58.0 ? 3 : time < 74.0 ? 4 : 5;
  pel_init();

  // Head arc length: held at the stop, cruise, then ease home and halt.
  double s_stop = 110.0, v = 20.4, s;
  if (time < 1.5) s = s_stop;
  else if (time < 78.0) s = s_stop + v * (time - 1.5);
  else if (time < 84.0) {
    double s78 = s_stop + v * 76.5;
    s = s78 + (s_stop + 2.0 * pel_total - s78) * smooth_step(78.0, 84.0, time);
  } else s = s_stop + 2.0 * pel_total;

  const char *caption = NULL;
  if (beat == 1 || beat == 4) {
    // ---- monochrome cab cut ------------------------------------------------
    cine_fill(0, 0, CINE_W, CINE_PLAY_H, CP_PEL_BW2);
    for (int x = 0; x < CINE_W; x += 24)  // cab panelling
      cine_fill(x, 2, 1, CINE_PLAY_H - 4, CP_PEL_BW1);
    cine_fill(0, 60, CINE_W, 2, CP_PEL_BW1);
    // the "73" board, top left, at 3x
    cine_fill(8, 6, 34, 26, CP_PEL_BW4);
    cine_fill(8, 6, 34, 1, CP_PEL_BW5);
    ia_big_text(12, 10, "73", -1, 3, CP_PEL_BW0);
    int pose = beat == 4 ? 1 : 0;
    pel_bust_blue(36, 26, pose, seed, frame);
    pel_bust_motorman(196, 30, pose);
    if (beat == 4) {  // the sneeze: three quick frames of hand-to-face
      int ph = (frame / 3) % 3;
      cine_fill(58 + ph, 44 + ph, 6, 5, CP_PEL_BW5);
    }
    pel_grain(seed, frame);
    cine_fill(0, 0, CINE_W, 2, CP_PEL_BW0);
    cine_fill(0, CINE_PLAY_H - 2, CINE_W, 2, CP_PEL_BW0);
    caption = beat == 1
        ? i18n("Four men board a car that is not in service. Mr Blue has a gun, a bowler hat and a very reasonable manner.")
        : i18n("Mr Blue sneezes. The dead man's handle does exactly what it was built to do.");
    cine_fill(0, 132, CINE_W, 24, CP_PEL_BW0);
    // Same pixel-width word wrap as the Batman bar: measure by codepoint
    // advance, back up to the last space when a line overflows, never cut
    // mid-word or mid-byte. Two lines at y 136/145 hold the longest caption.
    {
      int cps[512];
      int len = cine_decode(caption, cps, 512);
      const int tx0 = 6, max_w = CINE_W - tx0 - 6;
      int wrap_at[2];
      int lines = 1, at = 0;
      while (at < len && lines < 2) {
        int end = at, w = 0;
        while (end < len && w + cine_adv_cp(cps[end]) - 1 <= max_w)
          w += cine_adv_cp(cps[end++]);
        if (end < len) {
          int sp = end;
          while (sp > at && cps[sp - 1] != ' ') sp--;
          if (sp > at + 1) end = sp;
        }
        wrap_at[lines - 1] = end;
        at = end;
        while (at < len && cps[at] == ' ') at++;
        lines++;
      }
      wrap_at[lines - 1] = len;
      int ty = 136;
      for (int ln = 0; ln < lines; ln++) {
        int start = ln ? wrap_at[ln - 1] : 0;
        while (start < len && cps[start] == ' ') start++;
        int end = wrap_at[ln];
        int tx = tx0;
        for (int i = start; i < end; i++) {
          cine_glyph_cp(tx, ty, cps[i], CP_PEL_BW4);
          tx += cine_adv_cp(cps[i]);
        }
        ty += 9;
      }
    }
    pel_bar(time, s, caption);
  } else {
    // ---- network view -------------------------------------------------------
    int desert = (beat == 2 || beat == 3);
    double hx0, hy0, hdx0, hdy0;
    pel_point(s, &hx0, &hy0, &hdx0, &hdy0);
    // The camera tracks the head so the consist is always in frame; the desert
    // beats sit on the east straight, the grass beats on the top one.
    double camx = (beat == 2 || beat == 3) ? hx0 - 160.0 : 20.0;
    double camy = (beat == 2 || beat == 3) ? hy0 - 78.0 : 10.0;
    if (camx < 0.0) camx = 0.0;
    if (camy < 0.0) camy = 0.0;
    int g_base = desert ? CP_RAIL_SAND : beat == 5 ? CP_RAIL_GRASS_DARK : CP_RAIL_GRASS;
    int g_lit = desert ? CP_RAIL_SAND_LIT : CP_RAIL_GRASS_LIT;
    int g_dark = desert ? CP_RAIL_SAND_DARK : CP_RAIL_GRASS_DARK;
    for (int y = 0; y < CINE_PLAY_H; y++)
      for (int x = 0; x < CINE_W; x++) {
        unsigned h = fx_hash(seed, 500u + (unsigned)(x / 4) * 131u + (unsigned)(y / 4) * 17u);
        unsigned h2 = fx_hash(seed, 61u + (unsigned)x * 7u + (unsigned)y * 13u);
        int c = g_base;
        if (desert) {  // sand: single-pixel flecks, no blocky patches
          if (h2 % 41u == 0u) c = g_lit;
          else if (h2 % 53u == 0u) c = g_dark;
        } else {
          if (h % 13u == 0u) c = g_lit;
          else if (h % 17u == 5u) c = g_dark;
          if (h2 % 61u == 0u) c = g_lit;  // fine speckle like the ref
        }
        cine_put(x, y, c);
      }
    if (!desert) {  // pond + trees
      for (int dy = -7; dy <= 7; dy++)
        for (int dx = -10; dx <= 10; dx++)
          if (dx * dx / 2 + dy * dy < 40)
            cine_put(70 + dx - (int)camx, 180 + dy - (int)camy,
                     (dy == -6) ? CP_RAIL_WATER_LIT : CP_RAIL_WATER);
      for (int i = 0; i < 14; i++) {
        unsigned h = fx_hash(seed, 700u + (unsigned)i);
        int tx = (int)(h % 340u), ty = (int)((h >> 10) % 190u) + 20;
        int aut = (i % 3 == 0);
        cine_fill(tx - 2 - (int)camx, ty - 5 - (int)camy, 5, 4,
                  aut ? CP_RAIL_TREE_AUT : CP_RAIL_TREE_GRN);
        cine_fill(tx - 1 - (int)camx, ty - 6 - (int)camy, 3, 1,
                  aut ? CP_RAIL_TREE_AUT_LIT : CP_RAIL_TREE_GRN_LIT);
        cine_put(tx - (int)camx, ty - 1 - (int)camy, CP_RAIL_TREE_DARK);
      }
    } else {  // scrub + rocks
      for (int i = 0; i < 22; i++) {
        unsigned h = fx_hash(seed, 800u + (unsigned)i);
        int tx = (int)(h % 380u), ty = (int)((h >> 10) % 200u) + 10;
        cine_fill(tx - (int)camx, ty - (int)camy, 3, 1, CP_RAIL_TREE_DARK);
        cine_put(tx + 1 - (int)camx, ty - 1 - (int)camy, CP_RAIL_SAND_DARK);
      }
    }
    pel_track(pel_loop, PEL_LOOP_N, camx, camy);
    pel_track(pel_spur, PEL_SPUR_N, camx, camy);
    // the stop platform beside the top straight: concrete, not bright plate
    cine_fill(138 - (int)camx, 46 - (int)camy, 40, 6, CP_RAIL_STEEL);
    cine_fill(138 - (int)camx, 46 - (int)camy, 40, 1, CP_RAIL_STEEL_LIT);
    // catenary poles + sagging wire along the whole loop, offset to one side
    for (double ps = 0.0; ps < pel_total; ps += 40.0) {
      double wx, wy, wdx, wdy;
      pel_point(ps, &wx, &wy, &wdx, &wdy);
      int sx = (int)(wx - wdy * 4.0 - camx), sy = (int)(wy + wdx * 4.0 - camy);
      cine_fill(sx, sy - 7, 1, 8, CP_RAIL_POLE);
      cine_fill(sx - 2, sy - 7, 5, 1, CP_RAIL_POLE_DARK);
      double nx, ny, ndx, ndy;
      pel_point(ps + 40.0, &nx, &ny, &ndx, &ndy);
      for (int k = 1; k < 12; k++) {  // sag between this pole and the next
        double t = k / 12.0;
        double mx = wx + (nx - wx) * t, my = wy + (ny - wy) * t;
        double sag = 3.0 * sin(3.14159265 * t);
        cine_put((int)(mx - wdy * 4.0 - camx), (int)(my + wdx * 4.0 - camy + sag),
                 CP_RAIL_WIRE);
      }
    }
    // the inserter junction: one rigid rotating arm on a fixed base
    {
      int ix = 240 - (int)camx, iy = 46 - (int)camy;
      cine_fill(ix - 2, iy - 2, 5, 5, CP_RAIL_INS_PURPLE);
      double an = time * 1.2;
      for (int r = 1; r <= 4; r++)
        cine_put(ix + (int)(r * cos(an)), iy + (int)(r * sin(an)), CP_RAIL_INS_PINK);
    }
    // signals: red while the head occupies their block
    for (int si = 0; si < 2; si++) {
      double ss = si == 0 ? 200.0 : 520.0;
      double hs = fmod(s, pel_total);
      int occ = hs >= ss && hs < ss + 260.0;
      double wx, wy, wdx, wdy;
      pel_point(ss, &wx, &wy, &wdx, &wdy);
      (void)wdx; (void)wdy;
      int sx = (int)(wx + 4 - camx), sy = (int)(wy + 3 - camy);
      cine_fill(sx, sy, 1, 5, CP_RAIL_POLE_DARK);
      cine_put(sx, sy, occ ? CP_RAIL_SIGNAL_R : CP_RAIL_SIGNAL_G);
    }
    // beat 3: the hostage wagon on the dead-end spur, NO PATH over it
    if (beat == 3) {
      pel_car(380, 150, 0, 1, 12, 6, 1, camx, camy);
      pel_text(352 - (int)camx, 124 - (int)camy, "NO PATH", CP_RAIL_SIGNAL_R);
    }
    // the consist: ONE rigid body, cars at fixed spacing behind the head
    {
      double hx, hy, hdx, hdy;
      pel_point(s, &hx, &hy, &hdx, &hdy);
      pel_car(hx, hy, hdx, hdy, 18, 7, 0, camx, camy);
      for (int i = 1; i <= 4; i++) {
        double cx, cy, cdx, cdy;
        pel_point(s - 3.0 - i * 14.0, &cx, &cy, &cdx, &cdy);  // 2 px couplings
        pel_car(cx, cy, cdx, cdy, 12, 6, 1, camx, camy);
      }
    }
    // beat 5: the runner. Crosses, is hit, comes apart, reassembles, tips his
    // cap. The ONLY permitted disassembly in the scene.
    if (beat == 5) {
      double st = time - 74.0;
      int rx = 120 - (int)camx;
      double hit = 7.0;  // st at impact (t=81)
      if (st < hit) {
        int ry = 26 + (int)(smooth_step(4.0, 7.0, st) * 22.0);
        cine_fill(rx - 2, ry - (int)camy + 8, 4, 7, CP_PEL_BW4);   // light shirt
        cine_fill(rx - 1, ry - (int)camy + 5, 3, 3, CP_PEL_BW3);   // head
        cine_fill(rx - 1, ry - (int)camy + 4, 3, 1, CP_PEL_BW1);   // cap
        cine_fill(rx - 2, ry - (int)camy + 15, 2, 4, CP_PEL_BW0);  // legs
        cine_fill(rx + 1, ry - (int)camy + 15, 2, 4, CP_PEL_BW0);
      } else if (st < hit + 3.0) {
        double q = st - hit;
        double back = q > 1.5 ? smooth_step(1.5, 3.0, q) : 0.0;  // reassemble
        static const int pxo[6] = {0, -1, 1, -2, 2, 0};
        static const int pyo[6] = {-8, 0, 2, 6, 6, 12};
        static const int pvx[6] = {-6, -9, 8, -12, 11, 4};
        static const int pvy[6] = {-14, -6, -8, 2, 3, -4};
        for (int p = 0; p < 6; p++) {
          double fx = pxo[p] + pvx[p] * q * (1.0 - back);
          double fy = pyo[p] + pvy[p] * q * (1.0 - back) + 6.0 * q * q * (1.0 - back);
          int ddx = (int)(fx * (1.0 - back)), ddy = (int)(fy * (1.0 - back));
          int c = p == 0 ? CP_PEL_BW3 : p < 3 ? CP_PEL_BW4 : CP_PEL_BW0;
          int sz = p == 0 ? 2 : 3;  // readable fragments, not lone dark pixels
          cine_fill(rx + ddx, 36 - (int)camy + ddy + (p == 0 ? 0 : 2), sz, sz, c);
        }
      } else {
        int ry = 48 - (int)camy;  // standing, dusted off, cap tipped
        cine_fill(rx - 2, ry, 4, 7, CP_PEL_BW4);
        cine_fill(rx - 1, ry - 3, 3, 3, CP_PEL_BW3);
        cine_fill(rx - 1, ry - 4, 3, 1, CP_PEL_BW1);
        cine_fill(rx - 2, ry + 7, 2, 4, CP_PEL_BW0);
        cine_fill(rx + 1, ry + 7, 2, 4, CP_PEL_BW0);
      }
    }
    caption = beat == 0
        ? i18n("PELHAM 1-2-3 clears the stop on time. The network is quiet. It will not stay that way.")
        : beat == 2
        ? i18n("The demand is one million dollars in one hour. The desert line runs on, indifferent.")
        : beat == 3
        ? i18n("Somewhere a wagon sits on a spur with no path home. Even the network has hostages.")
        : i18n("The train comes home. A runner learns why the timetable is written in bold.");
    pel_bar(time, s, caption);
  }

  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}

// --- kind 12: Pipe Dream -------------------------------------------------
// The Assembly Line / Lucas Arts puzzle (1989), played to a win. A 10x7
// board, a five-piece preview queue, a start tap and a drain. The player's
// cursor lays pieces ahead of the ooze; the route is SCRIPTED and verified
// connected (no-glitch rule: every placed piece joins the chain, the ooze
// never leaks). 90 s, six beats:
//   0-12  the board waits, cursor browses the queue
//  12-24  first pieces laid, the tap starts to drip
//  24-40  the ooze flows, the player builds ahead of it
//  40-56  a near-miss: the queue offers a wrong piece, cursor hesitates,
//         discards it (the one tension beat) and lays the right one
//  56-74  the home stretch, ooze two cells behind the cursor
//  74-90  the drain fills, LEVEL COMPLETE, score tallies, cursor rests
// Everything is deterministic from `phase` - no statics but the date cache.

constexpr int PD_COLS = 10, PD_ROWS = 7, PD_CELL = 16;
constexpr int PD_BX = 8, PD_BY = 24;              // board origin (play area)
constexpr int PD_PX = 176;                        // side panel x
// Piece types: connections as a 4-bit mask N=1 E=2 S=4 W=8.
enum {
  PD_NS = 1 | 4, PD_EW = 2 | 8,
  PD_NE = 1 | 2, PD_ES = 2 | 4, PD_SW = 4 | 8, PD_WN = 8 | 1,
  PD_CROSS = 1 | 2 | 4 | 8
};

// The scripted solution: 16 pieces, every step's entry matching the
// previous exit (verified below). Path (col,row,entry->exit):
//   start (0,3) W->E, (1,3) W->N, (1,2) S->E, (2,2) W->S, (2,3) N->E,
//   (3,3) W->E, (4,3) W->N, (4,2) S->E, (5,2) W->S, (5,3) N->E,
//   (6,3) W->E, (7,3) W->S, (7,4) N->E, (8,4) W->N, (8,3) S->E,
//   (9,3) W->E -> drain. The tension beat is the discard, not a crossing.
typedef struct { int col, row, piece; } PdStep;
static const PdStep pd_path[] = {
    {0, 3, PD_EW}, {1, 3, PD_WN}, {1, 2, PD_ES}, {2, 2, PD_SW},
    {2, 3, PD_NE}, {3, 3, PD_EW}, {4, 3, PD_WN}, {4, 2, PD_ES},
    {5, 2, PD_SW}, {5, 3, PD_NE}, {6, 3, PD_EW}, {7, 3, PD_SW},
    {7, 4, PD_NE}, {8, 4, PD_WN}, {8, 3, PD_ES}, {9, 3, PD_EW},
};
constexpr int PD_PATH_N = (int)(sizeof(pd_path) / sizeof(pd_path[0]));

// Placement schedule: piece i lands at t = 12 + i*3.4 s (last at ~63 s).
// The ooze starts at 26 s and takes 3.4 s per cell, entering cell i at
// 26 + i*3.4 - always ~14 s (4 cells) behind the cursor. It reaches the
// drain at 26 + 16*3.4 = 80.4 s; the win banner lands at 81.
static double pd_place_time(int i) { return 12.0 + i * 3.4; }
static double pd_ooze_cell_time(int i) { return 26.0 + i * 3.4; }

// The queue: the next five needed pieces, always honest (the game shows
// what comes next). The one scripted wrong piece appears at beat 3.
static int pd_queue_piece(int placed, int slot) {
  int idx = placed + slot;
  if (idx < PD_PATH_N) return pd_path[idx].piece;
  return PD_EW;  // after the route: filler, never placed
}

// Draw one pipe piece into a cell. `fill` 0..1 = how much ooze occupies it
// (drawn along the piece's arms from the entry side). entry_dir is the
// side the ooze came in (1/2/4/8) so the fill grows from there.
static void pd_piece(int cx, int cy, int piece, double fill, int entry_dir) {
  int x = PD_BX + cx * PD_CELL, y = PD_BY + cy * PD_CELL;
  int mid = PD_CELL / 2;
  // The pipe body: 6px-wide arms from the centre to each connected edge,
  // dark edge + lit top-left highlight, like bent steel tube.
  for (int dir = 1; dir <= 8; dir <<= 1) {
    if (!(piece & dir)) continue;
    int ax = x, ay = y, aw = 0, ah = 0;
    if (dir == 1) { ax = x + mid - 3; ay = y; aw = 6; ah = mid + 3; }
    if (dir == 4) { ax = x + mid - 3; ay = y + mid - 3; aw = 6; ah = mid + 3; }
    if (dir == 8) { ax = x; ay = y + mid - 3; aw = mid + 3; ah = 6; }
    if (dir == 2) { ax = x + mid - 3; ay = y + mid - 3; aw = mid + 3; ah = 6; }
    cine_fill(ax, ay, aw, ah, CP_PD_PIPE);
    // Lit edge: the top row of horizontal arms, left column of vertical.
    if (dir == 1 || dir == 4) cine_fill(ax, ay, 1, ah, CP_PD_PIPE_LIT);
    else cine_fill(ax, ay, aw, 1, CP_PD_PIPE_LIT);
    // Dark far edge.
    if (dir == 1 || dir == 4) cine_fill(ax + aw - 1, ay, 1, ah, CP_PD_PIPE_DARK);
    else cine_fill(ax, ay + ah - 1, aw, 1, CP_PD_PIPE_DARK);
    // Flange at the cell border: a 2px collar.
    if (dir == 1) cine_fill(x + mid - 4, y, 8, 2, CP_PD_PIPE_EDGE);
    if (dir == 4) cine_fill(x + mid - 4, y + PD_CELL - 2, 8, 2, CP_PD_PIPE_EDGE);
    if (dir == 8) cine_fill(x, y + mid - 4, 2, 8, CP_PD_PIPE_EDGE);
    if (dir == 2) cine_fill(x + PD_CELL - 2, y + mid - 4, 2, 8, CP_PD_PIPE_EDGE);
  }
  // Centre hub.
  cine_fill(x + mid - 3, y + mid - 3, 6, 6, CP_PD_PIPE);
  cine_put(x + mid - 3, y + mid - 3, CP_PD_PIPE_LIT);
  // Ooze: 4px core along each arm, grown from the entry side. Simplified
  // honest fill: fraction of each arm from the centre outward, entry arm
  // fills first (from the edge inward), exit arm second.
  if (fill > 0.0) {
    double f = fill > 1.0 ? 1.0 : fill;
    for (int dir = 1; dir <= 8; dir <<= 1) {
      if (!(piece & dir)) continue;
      // Entry arm fills in the first half, others in the second half.
      double g = (dir == entry_dir) ? (f < 0.5 ? f * 2.0 : 1.0)
                                    : (f < 0.5 ? 0.0 : (f - 0.5) * 2.0);
      if (g <= 0.0) continue;
      int len = (int)(g * (mid + 1));
      if (len < 1) len = 1;
      int ox = x + mid - 2, oy = y + mid - 2;
      if (dir == 1) cine_fill(ox, y + mid - len, 4, len + 2, CP_PD_OOZE);
      if (dir == 4) cine_fill(ox, y + mid - 2, 4, len + 2, CP_PD_OOZE);
      if (dir == 8) cine_fill(x + mid - len, oy, len + 2, 4, CP_PD_OOZE);
      if (dir == 2) cine_fill(x + mid - 2, oy, len + 2, 4, CP_PD_OOZE);
    }
    cine_fill(x + mid - 2, y + mid - 2, 4, 4, CP_PD_OOZE);
    // Bright meniscus pixel at the hub while flowing.
    if (f < 1.0) cine_put(x + mid - 1, y + mid - 1, CP_PD_OOZE_LIT);
  }
}

// The board: grid, start tap, drain, placed pieces, ooze, cursor.
static void pd_board(double time, int placed, int ooze_cell, double ooze_frac,
                     int cur_col, int cur_row, int holding) {
  cine_fill(0, 0, CINE_W, CINE_PLAY_H, CP_PD_BG);
  // Title strip.
  cine_fill(0, 0, CINE_W, 18, CP_PD_PANEL_DARK);
  cine_fill(0, 17, CINE_W, 1, CP_PD_PANEL_LIT);
  cine_text_utf8(8, 5, "PIPE DREAM", CP_PD_TEXT);
  // Board frame + cells.
  cine_fill(PD_BX - 2, PD_BY - 2, PD_COLS * PD_CELL + 4, PD_ROWS * PD_CELL + 4,
            CP_PD_GRID_LIT);
  cine_fill(PD_BX - 1, PD_BY - 1, PD_COLS * PD_CELL + 2, PD_ROWS * PD_CELL + 2,
            CP_PD_BG_DARK);
  for (int r = 0; r < PD_ROWS; r++)
    for (int c = 0; c < PD_COLS; c++) {
      int x = PD_BX + c * PD_CELL, y = PD_BY + r * PD_CELL;
      cine_fill(x, y, PD_CELL - 1, PD_CELL - 1, CP_PD_BG);
      cine_fill(x, y, PD_CELL - 1, 1, CP_PD_GRID);
      cine_fill(x, y, 1, PD_CELL - 1, CP_PD_GRID);
    }
  // Start tap at the west edge of (0,3): a valve box with a drip.
  {
    int y = PD_BY + 3 * PD_CELL + 4;
    cine_fill(PD_BX - 8, y - 2, 7, 12, CP_PD_START);
    cine_fill(PD_BX - 8, y - 2, 7, 2, CP_PD_PANEL_LIT);
    cine_fill(PD_BX - 2, y + 2, 3, 4, CP_PD_PIPE);
    // Drip before the flow starts (beat 1 onward), then a steady stream.
    if (time > 14.0) {
      int drip = (int)(time * 6.0) % 8;
      if (time < 26.0) cine_put(PD_BX - 1, y + 6 + drip / 2, CP_PD_OOZE);
      else cine_fill(PD_BX - 2, y + 2, 3, 4, CP_PD_OOZE);
    }
  }
  // Drain at the east edge of (9,3): a grating that fills green on the win.
  {
    int y = PD_BY + 3 * PD_CELL + 2;
    int dx = PD_BX + PD_COLS * PD_CELL + 1;
    cine_fill(dx, y, 6, 12, CP_PD_END);
    for (int i = 0; i < 3; i++) cine_fill(dx + 1, y + 2 + i * 4, 4, 1, CP_PD_BG_DARK);
    if (ooze_cell >= PD_PATH_N) {
      int lvl = (int)((time - pd_ooze_cell_time(PD_PATH_N - 1) - 3.4) * 3.0);
      if (lvl > 10) lvl = 10;
      if (lvl > 0) cine_fill(dx + 1, y + 11 - lvl, 4, lvl, CP_PD_OOZE);
    }
  }
  // Placed pieces with their ooze state.
  for (int i = 0; i < placed && i < PD_PATH_N; i++) {
    double fill = 0.0;
    int entry = 8;  // default: from the west
    if (i > 0) {
      // Entry side = opposite of the previous cell's exit direction.
      int pc = pd_path[i - 1].col, pr = pd_path[i - 1].row;
      int cc = pd_path[i].col, cr = pd_path[i].row;
      if (cc > pc) entry = 8; else if (cc < pc) entry = 2;
      else if (cr > pr) entry = 1; else entry = 4;
    }
    if (i < ooze_cell) fill = 1.0;
    else if (i == ooze_cell) fill = ooze_frac;
    pd_piece(pd_path[i].col, pd_path[i].row, pd_path[i].piece, fill, entry);
  }
  // The cursor: a white corner-bracket box around the target cell, with
  // the held piece ghosted inside before it lands.
  if (cur_col >= 0) {
    int x = PD_BX + cur_col * PD_CELL, y = PD_BY + cur_row * PD_CELL;
    int blink = ((int)(time * 4.0)) & 1;
    int col = blink ? CP_PD_CURSOR : CP_PD_TEXT_DIM;
    for (int k = 0; k < 4; k++) {
      cine_fill(x + k, y, 1, 1, col);                 // TL
      cine_fill(x, y + k, 1, 1, col);
      cine_fill(x + PD_CELL - 2 - k, y, 1, 1, col);   // TR
      cine_fill(x + PD_CELL - 2, y + k, 1, 1, col);
      cine_fill(x + k, y + PD_CELL - 2, 1, 1, col);   // BL
      cine_fill(x, y + PD_CELL - 2 - k, 1, 1, col);
      cine_fill(x + PD_CELL - 2 - k, y + PD_CELL - 2, 1, 1, col);  // BR
      cine_fill(x + PD_CELL - 2, y + PD_CELL - 2 - k, 1, 1, col);
    }
    if (holding >= 0 && placed < PD_PATH_N) {
      // Ghost of the held piece: dim arms, no flanges.
      int piece = pd_path[placed].piece;
      int mid = PD_CELL / 2;
      for (int dir = 1; dir <= 8; dir <<= 1) {
        if (!(piece & dir)) continue;
        if (dir == 1) cine_fill(x + mid - 1, y + 2, 2, mid - 2, CP_PD_TEXT_DIM);
        if (dir == 4) cine_fill(x + mid - 1, y + mid, 2, mid - 2, CP_PD_TEXT_DIM);
        if (dir == 8) cine_fill(x + 2, y + mid - 1, mid - 2, 2, CP_PD_TEXT_DIM);
        if (dir == 2) cine_fill(x + mid, y + mid - 1, mid - 2, 2, CP_PD_TEXT_DIM);
      }
    }
  }
}

// The side panel: NEXT queue (5 slots), score, level, and the tension
// beat's discard flash.
static void pd_panel(double time, int placed, int score, int discard_flash) {
  int px = PD_PX, pw = CINE_W - PD_PX - 6;
  cine_fill(px, PD_BY - 2, pw, PD_ROWS * PD_CELL + 4, CP_PD_PANEL);
  cine_fill(px, PD_BY - 2, pw, 1, CP_PD_PANEL_LIT);
  cine_fill(px, PD_BY - 2, 1, PD_ROWS * PD_CELL + 4, CP_PD_PANEL_LIT);
  cine_fill(px + pw - 1, PD_BY - 2, 1, PD_ROWS * PD_CELL + 4, CP_PD_PANEL_DARK);
  cine_text_utf8(px + 6, PD_BY + 3, "NEXT", CP_PD_TEXT);
  // Five queue slots, each a mini piece in a 20px box. The top slot is the
  // piece in hand; during the discard flash it shows the WRONG piece in
  // warning colour, then the queue shifts.
  for (int s = 0; s < 5; s++) {
    int sy = PD_BY + 14 + s * 20;
    int wrong = (s == 0 && discard_flash);
    cine_fill(px + 6, sy, 24, 18, wrong ? CP_PD_WARN : CP_PD_BG_DARK);
    cine_fill(px + 6, sy, 24, 1, CP_PD_PANEL_LIT);
    int piece = wrong ? PD_NS : pd_queue_piece(placed, s);
    // Mini piece: 2px arms in an 18px box.
    int mx = px + 6 + 12, my = sy + 9;
    int col = wrong ? CP_PD_BG_DARK : CP_PD_PIPE_LIT;
    if (piece & 1) cine_fill(mx - 1, my - 7, 2, 7, col);
    if (piece & 4) cine_fill(mx - 1, my, 2, 7, col);
    if (piece & 8) cine_fill(mx - 7, my - 1, 7, 2, col);
    if (piece & 2) cine_fill(mx, my - 1, 7, 2, col);
    cine_fill(mx - 1, my - 1, 2, 2, col);
    if (s == 0 && !wrong) {
      // "in hand" arrow
      cine_text_utf8(px + 34, sy + 5, "<", CP_PD_GOOD);
    }
  }
  char buf[24];
  snprintf(buf, sizeof(buf), "SCORE %05d", score);
  cine_text_utf8(px + 6, PD_BY + 118, buf, CP_PD_TEXT);
  snprintf(buf, sizeof(buf), "LEVEL 01");
  cine_text_utf8(px + 6, PD_BY + 130, buf, CP_PD_TEXT_DIM);
  // Flow meter: how far the ooze has come, as a green bar.
  int filled = (int)(score / 100);
  if (filled > PD_PATH_N) filled = PD_PATH_N;
  cine_fill(px + 6, PD_BY + 142, 100, 6, CP_PD_BG_DARK);
  if (filled > 0) cine_fill(px + 6, PD_BY + 142, filled * 100 / PD_PATH_N, 6, CP_PD_OOZE);
  (void)time;
}

// The win banner: a Workbench-style requester over the board.
static void pd_win(double time) {
  double t = time - 81.0;
  if (t < 0.0) return;
  int w = 180, h = 54;
  int x = PD_BX + (PD_COLS * PD_CELL - w) / 2;
  int y = PD_BY + (PD_ROWS * PD_CELL - h) / 2;
  cine_fill(x + 2, y + 2, w, h, CP_PD_BG_DARK);       // drop shadow
  cine_fill(x, y, w, h, CP_PD_PANEL);
  cine_fill(x, y, w, 1, CP_PD_PANEL_LIT);
  cine_fill(x, y, 1, h, CP_PD_PANEL_LIT);
  cine_fill(x + w - 1, y, 1, h, CP_PD_PANEL_DARK);
  cine_fill(x, y + h - 1, w, 1, CP_PD_PANEL_DARK);
  cine_fill(x + 2, y + 2, w - 4, 10, CP_PD_PANEL_DARK);
  cine_text_utf8(x + 8, y + 4, "PIPE DREAM", CP_PD_TEXT);
  const char *msg = "LEVEL COMPLETE";
  int mw = cine_text_w_utf8(msg, -1);
  cine_text_utf8(x + (w - mw) / 2, y + 20, msg, CP_PD_GOOD);
  // The bonus tally climbs for 4 s, then holds.
  int bonus = (int)(t < 4.0 ? t / 4.0 * 2500 : 2500);
  char buf[32];
  snprintf(buf, sizeof(buf), "BONUS %05d", bonus);
  int bw = cine_text_w_utf8(buf, -1);
  cine_text_utf8(x + (w - bw) / 2, y + 34, buf, CP_PD_TEXT);
}

static void draw_retro_pipe_dream(RenderTarget *surface, Uint32 phase, int scale,
                                  double fade, Uint32 seed) {
  (void)scale; (void)seed;
  cine_build_palette();
  cine_clip_y0 = 0;
  // The wall clock is sampled BEFORE `time` shadows time() below.
  time_t raw_clock = time(NULL);
  double time = phase / 1000.0;
  if (time > 90.0) time = fmod(time, 90.0);

  // How many pieces are laid, and where the ooze is.
  int placed = 0;
  while (placed < PD_PATH_N && time >= pd_place_time(placed)) placed++;
  int ooze_cell = -1;
  double ooze_frac = 0.0;
  if (time >= 26.0) {
    double ot = (time - 26.0) / 3.4;
    ooze_cell = (int)ot;
    ooze_frac = ot - ooze_cell;
    if (ooze_cell > PD_PATH_N) { ooze_cell = PD_PATH_N; ooze_frac = 1.0; }
  }
  // The cursor: moves to the next cell ~1.2 s before the piece lands,
  // holds the ghost, then the piece snaps in. Between placements it
  // rests on the last placed cell. During beat 0 it browses the queue.
  int cur_col = -1, cur_row = -1, holding = -1;
  if (placed < PD_PATH_N) {
    double next_t = pd_place_time(placed);
    if (time >= next_t - 1.2) {
      cur_col = pd_path[placed].col;
      cur_row = pd_path[placed].row;
      holding = placed;
    } else if (placed > 0) {
      cur_col = pd_path[placed - 1].col;
      cur_row = pd_path[placed - 1].row;
    } else {
      // Beat 0: browse down the queue and back.
      cur_col = 0; cur_row = 3;
    }
  } else {
    cur_col = pd_path[PD_PATH_N - 1].col;
    cur_row = pd_path[PD_PATH_N - 1].row;
  }
  // The tension beat (40-56): at 44-47 s the queue's top slot shows a wrong
  // piece (flashing), the cursor pulls back to the previous cell, then the
  // discard lands and the right piece is held again. Placement timing is
  // unchanged - the hesitation is pure theatre over the honest schedule.
  int discard_flash = (time >= 44.0 && time < 47.0) ? (((int)(time * 6.0)) & 1) : 0;
  if (time >= 44.0 && time < 46.0 && placed > 0) {
    cur_col = pd_path[placed - 1].col;
    cur_row = pd_path[placed - 1].row;
    holding = -1;
  }
  // Score: 100 per piece the ooze has fully passed, +50 per placed piece.
  int passed = ooze_cell < 0 ? 0 : (ooze_cell > PD_PATH_N ? PD_PATH_N : ooze_cell);
  int score = passed * 100 + placed * 50;
  if (time >= 81.0) score += (int)((time - 81.0) < 4.0 ? (time - 81.0) / 4.0 * 2500 : 2500);

  pd_board(time, placed, ooze_cell, ooze_frac, cur_col, cur_row, holding);
  pd_panel(time, placed, score, discard_flash);
  pd_win(time);

  // Narration beats, typed in the bottom bar like the other retro scenes.
  const char *message;
  double beat_start;
  if (time < 12.0) {
    message = i18n("The board is empty and the tap is cold. Five pieces wait in the queue. The player studies the route before the first click.");
    beat_start = 0.0;
  } else if (time < 24.0) {
    message = i18n("Click. Click. The first pipes land true, elbow to straight. The tap starts to drip - the ooze is coming, and it does not wait.");
    beat_start = 12.0;
  } else if (time < 40.0) {
    message = i18n("The ooze is in the pipe. The player builds four cells ahead, no faster, no slower. Every piece joins the chain; nothing leaks.");
    beat_start = 24.0;
  } else if (time < 56.0) {
    message = i18n("The queue offers a straight where an elbow belongs. The cursor pulls back. One wrong piece would end it - discard, and the right one lands.");
    beat_start = 40.0;
  } else if (time < 74.0) {
    message = i18n("The home stretch. The ooze is two cells behind the cursor and gaining nothing. The drain is in sight, and the route has never leaked.");
    beat_start = 56.0;
  } else {
    message = i18n("The drain fills green. LEVEL COMPLETE - the bonus tallies, the cursor rests. Somewhere a 1989 modem hums its approval.");
    beat_start = 74.0;
  }
  // The bar: reuse the C64 bar's typewriter + date layout but in PD colours.
  {
    int y0 = CINE_PLAY_H;
    cine_fill(0, y0, CINE_W, CINE_BAR_H, CP_PD_BG_DARK);
    cine_fill(0, y0, CINE_W, 1, CP_PD_PANEL_LIT);
    // Date, bottom right, dim - same ladder as the Batman panel.
    static char dline[48];
    static int cached_yday = -1;
    static unsigned cached_epoch = 0;
    struct tm tmn;
    if (localtime_safe(&raw_clock, &tmn) &&
        (tmn.tm_yday != cached_yday || i18n_locale_epoch() != cached_epoch)) {
      cached_yday = tmn.tm_yday;
      cached_epoch = i18n_locale_epoch();
      strftime(dline, sizeof dline, "%A %d %b", &tmn);
      if (cine_text_w_utf8(dline, -1) > CINE_W / 2) {
        strftime(dline, sizeof dline, "%A %d", &tmn);
        if (cine_text_w_utf8(dline, -1) > CINE_W / 2)
          strftime(dline, sizeof dline, "%a %d", &tmn);
      }
    }
    int dw = cine_text_w_utf8(dline, -1);
    int dx = CINE_W - dw - 6;
    cine_text_utf8(dx, y0 + 36, dline, CP_PD_TEXT_DIM);
    // Typewriter narration, pixel-width WORD wrap like the Batman bar:
    // precompute line ends by codepoint advance, back up to the last space,
    // last line short of the date. Words never split across lines.
    double bt = time - beat_start;
    int cps[512];
    int len = cine_decode(message, cps, 512);
    int shown = (int)(bt * 28.0);
    if (shown > len) shown = len;
    const int tx0 = 6, max_w = CINE_W - 12;
    const int last_w = dx - 4 - tx0;
    int wrap_at[4];
    int lines = 1, at = 0;
    while (at < len && lines < 4) {
      int lim = lines == 3 ? last_w : max_w;
      int end = at, w = 0;
      while (end < len && w + cine_adv_cp(cps[end]) - 1 <= lim)
        w += cine_adv_cp(cps[end++]);
      if (end < len) {
        int sp = end;
        while (sp > at && cps[sp - 1] != ' ') sp--;
        if (sp > at + 1) end = sp;
      }
      wrap_at[lines - 1] = end;
      at = end;
      while (at < len && cps[at] == ' ') at++;
      lines++;
    }
    wrap_at[lines - 1] = len;
    int ty = y0 + 4, cx = tx0, cy = ty;
    for (int ln = 0; ln < lines; ln++) {
      int start = ln ? wrap_at[ln - 1] : 0;
      while (start < len && cps[start] == ' ') start++;
      int end = wrap_at[ln];
      int n = shown - start;
      if (n <= 0) break;
      if (n > end - start) n = end - start;
      int tx = tx0;
      for (int i = 0; i < n; i++) {
        cine_glyph_cp(tx, ty, cps[start + i], CP_PD_TEXT);
        tx += cine_adv_cp(cps[start + i]);
      }
      cx = tx; cy = ty;
      ty += 10;
    }
    if (shown < len && (((int)(bt * 2.0)) & 1))
      cine_fill(cx, cy, 4, 7, CP_PD_CURSOR);
  }

  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                       SDL_TEXTUREACCESS_STREAMING, CINE_W, CINE_H);
  if (!tex) return;
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_UpdateTexture(tex, NULL, cine_framebuffer, CINE_W * 4);
  SDL_SetTextureAlphaMod(tex, (Uint8)(255.0 * fade));
  SDL_FRect src_f = {0, 0, (float)CINE_W, (float)CINE_H};
  SDL_FRect dst_f = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, &src_f, &dst_f);
  SDL_DestroyTexture(tex);
}
void render_retro_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed) {
  if (kind < 0 || kind >= RETRO_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;
  cine_select_face();
  if (kind == RETRO_FAERY_TALE) {
    draw_retro_faery_tale(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_TAMBRY) {
    draw_retro_tambry(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_CINEMATIC) {
    draw_retro_cinematic(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_CROSSROADS) {
    draw_retro_crossroads(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_JOKER_MONEY) {
    draw_retro_joker_money(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_INTRUDERS) {
    draw_retro_intruders(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_INTRUDERS_AMBER) {
    draw_retro_intruders_amber(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_INTRUDERS_CAUTION) {
    draw_retro_intruders_caution(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_INTRUDERS_CRITICAL) {
    draw_retro_intruders_critical(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_BOZO) {
    draw_retro_bozo(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_BOZO_TAXI) {
    draw_retro_bozo_taxi(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_PELHAM) {
    draw_retro_pelham(surface, phase, scale, fade, seed);
  } else if (kind == RETRO_PIPE_DREAM) {
    draw_retro_pipe_dream(surface, phase, scale, fade, seed);
  }
}
