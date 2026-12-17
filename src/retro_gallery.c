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

enum { RETRO_FAERY_TALE = 0 };
#define RETRO_KIND_COUNT 1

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

void render_retro_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                          Uint32 seed) {
  if (kind < 0 || kind >= RETRO_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;
  if (kind == RETRO_FAERY_TALE) {
    draw_retro_faery_tale(surface, phase, scale, fade, seed);
  }
}
