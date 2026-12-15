#include "scene_gallery.h"
#include "gfx_primitives.h"
#include <ctype.h>

typedef struct {
  Uint16 birth;
  Uint16 survive;
} LifeRule;

typedef struct {
  const char *name;
  int width;
  int height;
  int generation_ms;
  const char *rle;
} LifeSeed;

static const LifeRule LIFE_RULES[] = {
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
static_assert(sizeof(LIFE_RULES) / sizeof(LIFE_RULES[0]) == LIFE_RULE_KIND_COUNT,
              "Update LIFE_RULE_KIND_COUNT when changing the rule table");

static const LifeRule CONWAY_LIFE_RULE = {1u << 3, (1u << 2) | (1u << 3)};

/* Appended rule variations (kinds 27-36). Each is written as its B/S notation in the comment. */
static const LifeRule LIFE_EXTRA_RULES[LIFE_EXTRA_RULE_KIND_COUNT] = {
    {0x004 | 0x008 | 0x010, 0x000},  /* B234/S      Serviettes */
    {0x008, 0x01E},                  /* B3/S1234    Mazectric */
    {0x1C2, 0x035},                  /* B1678/S0245 */
    {0x0C9, 0x08C},                  /* B0367/S237 */
    {0x0A8, 0x12A},                  /* B357/S1358  Ameoba */
    {0x102, 0x001},                  /* B18/S0 */
    {0x004, 0x018},                  /* B2/S34 */
    {0x008, 0x00F},                  /* B3/S0123 */
    {0x087, 0x180},                  /* B0127/S78 */
    {0x088, 0x10E},                  /* B37/S1238 */
};

/* Rule for a kind: kinds 0-19 use LIFE_RULES, appended kinds use LIFE_EXTRA_RULES. */
static LifeRule life_rule_for(int kind) {
  if (kind < LIFE_RULE_KIND_COUNT) return LIFE_RULES[kind];
  if (kind < LIFE_LATE_SEED_FIRST) return LIFE_EXTRA_RULES[kind - LIFE_EXTRA_FIRST];
  return CONWAY_LIFE_RULE; /* seeds run under Conway's rules */
}

static const char GOSPER_GLIDER_GUN_RLE[] =
    "24bo$22bobo$12b2o6b2o12b2o$11bo3bo4b2o12b2o$2o8bo5bo3b2o$2o8bo3bob2o4bobo$"
    "10bo5bo7bo$11bo3bo$12b2o!";

/* Three-by-three gun arrangement; it emits gliders but does not breed new guns. */
static const char GOSPER_GUN_BANK_RLE[] =
    "24bo37bo37bo$22bobo35bobo35bobo$12boo6boo12boo14boo6boo12boo14boo6boo12boo$"
    "11bo3bo4boo12boo13bo3bo4boo12boo13bo3bo4boo12boo$"
    "oo8bo5bo3boo16boo8bo5bo3boo16boo8bo5bo3boo$"
    "oo8bo3boboo4bobo13boo8bo3boboo4bobo13boo8bo3boboo4bobo$"
    "10bo5bo7bo23bo5bo7bo23bo5bo7bo$11bo3bo33bo3bo33bo3bo$"
    "12boo36boo36boo3$24bo37bo37bo$22bobo35bobo35bobo$"
    "12boo6boo12boo14boo6boo12boo14boo6boo12boo$"
    "11bo3bo4boo12boo13bo3bo4boo12boo13bo3bo4boo12boo$"
    "oo8bo5bo3boo16boo8bo5bo3boo16boo8bo5bo3boo$"
    "oo8bo3boboo4bobo13boo8bo3boboo4bobo13boo8bo3boboo4bobo$"
    "10bo5bo7bo23bo5bo7bo23bo5bo7bo$11bo3bo33bo3bo33bo3bo$"
    "12boo36boo36boo3$24bo37bo37bo$22bobo35bobo35bobo$"
    "12boo6boo12boo14boo6boo12boo14boo6boo12boo$"
    "11bo3bo4boo12boo13bo3bo4boo12boo13bo3bo4boo12boo$"
    "oo8bo5bo3boo16boo8bo5bo3boo16boo8bo5bo3boo$"
    "oo8bo3boboo4bobo13boo8bo3boboo4bobo13boo8bo3boboo4bobo$"
    "10bo5bo7bo23bo5bo7bo23bo5bo7bo$11bo3bo33bo3bo33bo3bo$"
    "12boo36boo36boo!";

/* Add the RLE and descriptor for each Conway seed, then increment LIFE_SEED_KIND_COUNT.
   Table order assigns kind numbers starting at LIFE_RULE_KIND_COUNT. */
static const LifeSeed LIFE_SEEDS[] = {
    {"Gosper glider gun", 36, 9, 90, GOSPER_GLIDER_GUN_RLE},
    {"Gosper gun bank", 112, 31, 30, GOSPER_GUN_BANK_RLE},
    {"Pentadecathlon", 10, 1, 90, "10o!"},
    {"Lightweight spaceship", 5, 4, 60, "bo2bo$o4b$o3bo$4o!"},
    {"R-pentomino", 3, 3, 110, "b2o$2ob$bo!"},
    {"Acorn", 7, 3, 110, "bo5b$3bo$2o2b3o!"},
    {"Pulsar", 13, 13, 150, "2b3o3b3o$$o4bobo4bo$o4bobo4bo$o4bobo4bo$2b3o3b3o$$2b3o3b3o$o4bobo4bo$o4bobo4bo$o4bobo4bo$$2b3o3b3o!"},
};
static_assert(sizeof(LIFE_SEEDS) / sizeof(LIFE_SEEDS[0]) == LIFE_SEED_KIND_COUNT,
              "Update LIFE_SEED_KIND_COUNT when adding a Conway seed");

/* Famous seeds (kinds 37-38), taken from the lifeworldjs test fixtures and checked with
   dev/tools/life_check.py. Each is drawn under Conway's rules, like the seeds above. */
static const LifeSeed LIFE_LATE_SEEDS[LIFE_LATE_SEED_KIND_COUNT] = {
    {"Sir Robin", 31, 79, 90, "4b2o$4bo2bo$4bo3bo$6b3o$2b2o6b4o$2bob2o4b4o$bo4bo6b3o$2b4o4b2o3bo$o9b2o$bo3bo$6b3o2b2o2bo$2b2o7bo4bo$13bob2o$10b2o6bo$11b2ob3obo$10b2o3bo2bo$10bobo2b2o$10bo2bobobo$10b3o6bo$11bobobo3bo$14b2obobo$11bo6b3o2$11bo9bo$11bo3bo6bo$12bo5b5o$12b3o$16b2o$13b3o2bo$11bob3obo$10bo3bo2bo$11bo4b2ob3o$13b4obo4b2o$13bob4o4b2o$19bo$20bo2b2o$20b2o$21b5o$25b2o$19b3o6bo$20bobo3bobo$19bo3bo3bo$19bo3b2o$18bo6bob3o$19b2o3bo3b2o$20b4o2bo2bo$22b2o3bo$21bo$21b2obo$20bo$19b5o$19bo4bo$18b3ob3o$18bob5o$18bo$20bo$16bo4b4o$20b4ob2o$17b3o4bo$24bobo$28bo$24bo2b2o$25b3o$22b2o$21b3o5bo$24b2o2bobo$21bo2b3obobo$22b2obo2bo$24bobo2b2o$26b2o$22b3o4bo$22b3o4bo$23b2o3b3o$24b2ob2o$25b2o$25bo2$24b2o$26bo!"},
    {"Snark", 17, 23, 90, "6b2o3b2o$6b2o2bob3o$10bo4bo$6b4ob2o2bo$6bo2bobobob2o$9bobobobo$10b2obobo$14bo2$2o$bo7b2o$bobo5b2o$2b2o7$12b2o$3b2o7bo$2bobo8b3o$4bo10bo!"},
};
static_assert(sizeof(LIFE_LATE_SEEDS) / sizeof(LIFE_LATE_SEEDS[0]) == LIFE_LATE_SEED_KIND_COUNT,
              "Update LIFE_LATE_SEED_KIND_COUNT when adding a famous seed");


static Uint32 life_hash(Uint32 value) {
  value ^= value >> 16;
  value *= 0x7feb352du;
  value ^= value >> 15;
  value *= 0x846ca68bu;
  return value ^ (value >> 16);
}


static void life_seed_rle(Uint8 *board, int columns, int rows, int origin_x, int origin_y,
                          const char *pattern) {
  int x = origin_x, y = origin_y, run = 0;
  for (const char *cursor = pattern; *cursor; cursor++) {
    unsigned char ch = (unsigned char)*cursor;
    if (isdigit(ch)) {
      run = run * 10 + (ch - '0');
    } else if (ch == 'b' || ch == 'o') {
      int count = run ? run : 1;
      if (ch == 'o' && y >= 0 && y < rows) {
        for (int offset = 0; offset < count; offset++) {
          int cell_x = x + offset;
          if (cell_x >= 0 && cell_x < columns) board[y * columns + cell_x] = 1;
        }
      }
      x += count;
      run = 0;
    } else if (ch == '$') {
      y += run ? run : 1;
      x = origin_x;
      run = 0;
    } else if (ch == '!') {
      break;
    }
  }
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
  if (kind < 0 || kind >= LIFE_GALLERY_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;

  const LifeSeed *life_seed = NULL;
  if (kind >= LIFE_RULE_KIND_COUNT && kind < LIFE_EXTRA_FIRST) {
    life_seed = &LIFE_SEEDS[kind - LIFE_RULE_KIND_COUNT];
  } else if (kind >= LIFE_LATE_SEED_FIRST) {
    life_seed = &LIFE_LATE_SEEDS[kind - LIFE_LATE_SEED_FIRST];
  }
  int cell_size = scale / 96;
  if (cell_size < 4) cell_size = 4;
  if (life_seed) {
    // Seeds are drawn large: the pattern spans about a third of the screen height, capped so
    // the grid stays within MAX_SIDE cells.
    int wanted = surface->h / (3 * life_seed->height);
    if (wanted > cell_size) cell_size = wanted;
    if (cell_size > 20) cell_size = 20;
  }
  int columns = (surface->w + cell_size - 1) / cell_size;
  int rows = (surface->h + cell_size - 1) / cell_size;
  if (columns > MAX_SIDE) columns = MAX_SIDE;
  if (rows > MAX_SIDE) rows = MAX_SIDE;
  if (columns < 24) columns = 24;
  if (rows < 24) rows = 24;
  if (life_seed) {
    if (columns < life_seed->width + 4) columns = life_seed->width + 4;
    if (rows < life_seed->height + 4) rows = life_seed->height + 4;
  }
  if (columns > MAX_SIDE) columns = MAX_SIDE;
  if (rows > MAX_SIDE) rows = MAX_SIDE;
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
    if (life_seed) {
      life_seed_rle(board, columns, rows, (columns - life_seed->width) / 2,
                    (rows - life_seed->height) / 2, life_seed->rle);
    } else {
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
  }

  int generation_ms = life_seed ? life_seed->generation_ms : GENERATION_MS;
  Uint32 target_generation = phase / generation_ms;
  while (cached_generation < target_generation) {
    int next_board = 1 - cached_board;
    const Uint8 *current = boards[cached_board];
    Uint8 *next = boards[next_board];
    const LifeRule rule = life_seed ? CONWAY_LIFE_RULE : life_rule_for(kind);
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
      // Seeds stay in a narrow gold-to-red band that shifts gently with age and time.
      double hue = life_seed ? 0.06 + 0.035 * sin(age * 0.045) + 0.01 * sin(phase / 12000.0)
                             : kind * 0.071 + age * 0.009 + phase / 36000.0;
      Uint8 red, green, blue;
      life_color(hue, &red, &green, &blue);
      int left = x * cell_w, top = y * cell_h;
      int right = left + cell_w - 1, bottom = top + cell_h - 1;
      if (right >= surface->w) right = surface->w - 1;
      if (bottom >= surface->h) bottom = surface->h - 1;
      Uint8 alpha = (Uint8)((122.0 + fmin(age, 110) * 1.15) * fade);
      if (life_seed) {
        // Seeds are lifted toward white and drawn opaque so the patterns stand out.
        red = (Uint8)fmin(255.0, red * 0.7 + 110.0);
        green = (Uint8)fmin(255.0, green * 0.7 + 90.0);
        blue = (Uint8)fmin(255.0, blue * 0.7 + 60.0);
        alpha = (Uint8)(255.0 * fade);
      }
      boxRGBA(surface, left, top, right, bottom, red, green, blue, alpha);
    }
  }
}
