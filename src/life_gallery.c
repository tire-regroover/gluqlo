#include "scene_gallery.h"
#include "gfx_primitives.h"

typedef struct {
  Uint16 birth;
  Uint16 survive;
} LifeRule;

static const LifeRule LIFE_RULES[20] = {
    {1u << 3, (1u << 2) | (1u << 3)},
    {(1u << 3) | (1u << 6), (1u << 2) | (1u << 3)},
    {1u << 2, 0},
    {(1u << 3) | (1u << 6) | (1u << 7) | (1u << 8),
     (1u << 3) | (1u << 4) | (1u << 6) | (1u << 7) | (1u << 8)},
    {1u << 3, 0x1ff},
    {1u << 3, (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5)},
    {(1u << 3) | (1u << 6), (1u << 1) | (1u << 2) | (1u << 5)},
    {(1u << 1) | (1u << 3) | (1u << 5) | (1u << 7),
     (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7)},
    {(1u << 4) | (1u << 6) | (1u << 7) | (1u << 8),
     (1u << 3) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8)},
    {(1u << 3) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8),
     (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8)},
    {(1u << 3) | (1u << 4) | (1u << 5), 1u << 5},
    {(1u << 3) | (1u << 6) | (1u << 8), (1u << 2) | (1u << 4) | (1u << 5)},
    {1u << 3, (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8)},
    {(1u << 3) | (1u << 4) | (1u << 5),
     (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7)},
    {(1u << 4) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8),
     (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5)},
    {(1u << 3) | (1u << 6) | (1u << 7) | (1u << 8),
     (1u << 2) | (1u << 3) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8)},
    {1u << 1, 1u << 1},
    {(1u << 3) | (1u << 5) | (1u << 7), (1u << 2) | (1u << 3) | (1u << 8)},
    {(1u << 3) | (1u << 4), (1u << 3) | (1u << 4)},
    {(1u << 1) | (1u << 3) | (1u << 5) | (1u << 7),
     (1u << 0) | (1u << 2) | (1u << 4) | (1u << 6) | (1u << 8)}};


static Uint32 life_hash(Uint32 value) {
  value ^= value >> 16;
  value *= 0x7feb352du;
  value ^= value >> 15;
  value *= 0x846ca68bu;
  return value ^ (value >> 16);
}


static void life_color(double hue, Uint8 *red, Uint8 *green, Uint8 *blue) {
  double angle = hue * SCENE_TAU;
  *red = (Uint8)(128.0 + 127.0 * cos(angle));
  *green = (Uint8)(128.0 + 127.0 * cos(angle - 2.0943951));
  *blue = (Uint8)(128.0 + 127.0 * cos(angle - 4.1887902));
}


void render_life_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed) {
  enum { MAX_SIDE = 144, MAX_CELLS = MAX_SIDE * MAX_SIDE, GENERATION_MS = 170 };
  // Preserve generations between paint frames; catch up in fixed time steps.
  static Uint8 boards[2][MAX_CELLS];
  static int cached_kind = -1, cached_cols = 0, cached_rows = 0, cached_board = 0;
  static Uint32 cached_seed = 0, cached_generation = 0;
  if (kind < 0 || kind >= 20 || surface->w <= 0 || surface->h <= 0) return;

  int cell_size = scale / 96;
  if (cell_size < 4) cell_size = 4;
  int columns = (surface->w + cell_size - 1) / cell_size;
  int rows = (surface->h + cell_size - 1) / cell_size;
  if (columns > MAX_SIDE) columns = MAX_SIDE;
  if (rows > MAX_SIDE) rows = MAX_SIDE;
  if (columns < 24) columns = 24;
  if (rows < 24) rows = 24;
  if (columns > surface->w) columns = surface->w;
  if (rows > surface->h) rows = surface->h;

  bool reset = cached_kind != kind || cached_seed != seed || cached_cols != columns ||
               cached_rows != rows;
  if (reset) {
    cached_kind = kind;
    cached_seed = seed;
    cached_cols = columns;
    cached_rows = rows;
    cached_generation = 0;
    cached_board = 0;
    Uint8 *board = boards[cached_board];
    memset(board, 0, (size_t)columns * rows);
    int density = 110 + (kind * 47) % 190;
    for (int y = 0; y < rows; y++) {
      for (int x = 0; x < columns; x++) {
        Uint32 cell_seed = seed ^ ((Uint32)x * 0x9e3779b9u) ^ ((Uint32)y * 0x85ebca6bu) ^
                           ((Uint32)kind * 0xc2b2ae35u);
        if (life_hash(cell_seed) % 1000 < (Uint32)density) {
          board[y * columns + x] = 1;
        }
      }
    }

    static const int glider[5][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
    int origin_x = columns / 2 - 1, origin_y = rows / 2 - 1;
    for (int cell = 0; cell < 5; cell++) {
      int x = (origin_x + glider[cell][0]) % columns;
      int y = (origin_y + glider[cell][1]) % rows;
      board[y * columns + x] = 1;
    }
  }

  Uint32 target_generation = phase / GENERATION_MS;
  while (cached_generation < target_generation) {
    int next_board = 1 - cached_board;
    const Uint8 *current = boards[cached_board];
    Uint8 *next = boards[next_board];
    const LifeRule rule = LIFE_RULES[kind];
    for (int y = 0; y < rows; y++) {
      int above = y == 0 ? rows - 1 : y - 1;
      int below = y + 1 == rows ? 0 : y + 1;
      for (int x = 0; x < columns; x++) {
        int left = x == 0 ? columns - 1 : x - 1;
        int right = x + 1 == columns ? 0 : x + 1;
        int neighbors = current[above * columns + left] > 0;
        neighbors += current[above * columns + x] > 0;
        neighbors += current[above * columns + right] > 0;
        neighbors += current[y * columns + left] > 0;
        neighbors += current[y * columns + right] > 0;
        neighbors += current[below * columns + left] > 0;
        neighbors += current[below * columns + x] > 0;
        neighbors += current[below * columns + right] > 0;
        bool alive = current[y * columns + x] != 0;
        bool survives = alive && (rule.survive & (1u << neighbors));
        bool born = !alive && (rule.birth & (1u << neighbors));
        Uint8 age = current[y * columns + x];
        next[y * columns + x] = survives ? (age == 255 ? age : age + 1) : born ? 1 : 0;
      }
    }
    cached_board = next_board;
    cached_generation++;
  }

  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 5, 9, 22,
          (Uint8)(32.0 * fade));
  int cell_w = (surface->w + columns - 1) / columns;
  int cell_h = (surface->h + rows - 1) / rows;
  const Uint8 *board = boards[cached_board];
  for (int y = 0; y < rows; y++) {
    for (int x = 0; x < columns; x++) {
      Uint8 age = board[y * columns + x];
      if (!age) continue;
      double hue = kind * 0.071 + age * 0.009 + phase / 36000.0;
      Uint8 red, green, blue;
      life_color(hue, &red, &green, &blue);
      int left = x * cell_w, top = y * cell_h;
      int right = left + cell_w - 1, bottom = top + cell_h - 1;
      if (right >= surface->w) right = surface->w - 1;
      if (bottom >= surface->h) bottom = surface->h - 1;
      Uint8 alpha = (Uint8)((122.0 + fmin(age, 110) * 1.15) * fade);
      boxRGBA(surface, left, top, right, bottom, red, green, blue, alpha);
    }
  }
}
