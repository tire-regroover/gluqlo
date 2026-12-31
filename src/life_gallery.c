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
/* Seeds (B2/S): birth on exactly two neighbours, no survival. */
static const LifeRule B2S_LIFE_RULE = {1u << 2, 0};
/* Each famous pattern of kinds 45-60 runs under its own rule, listed in LIFE_MIRROR_SEEDS order. */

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

/* Curated starts for rule kinds, checked under each kind's rule by dev/tools/life_rule_starts.py.
   Kinds without an entry keep the random start. The table is written between the markers by that script. */
typedef struct {
  int kind;
  int width;
  int height;
  const char *rle;
} LifeStart;

/* LIFE_RULE_STARTS:START */
static const LifeStart LIFE_RULE_STARTS[] = {
    {0, 39, 39, "b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo!"},  /* r_pentomino (5x5 lattice) */
    {1, 43, 39, "bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o!"},  /* acorn (5x5 lattice) */
    {3, 39, 39, "b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo$$$$$$$b2o7b2o7b2o7b2o7b2o$2o7b2o7b2o7b2o7b2o$bo8bo8bo8bo8bo!"},  /* r_pentomino (5x5 lattice) */
    {6, 43, 39, "bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o!"},  /* acorn (5x5 lattice) */
    {10, 24, 24, "4bo$o3bo15bo$bo2bo4bo3bobo6bo$o16bo5bo$o12bo$5bob2obo4bo$obo2bob2o5bobo$o7bo4bo5b2o$o2bo5bobo3b2obo$$5b2obobobo$2obo$obobobo4b5obo2bo$6bo8bo$7bo3bobo3bobo$10b3o4bo2bo2bo$10bo9bobo$bo4bo3bo3bo2bobo$2o13bo3bo$2o3bo6bo10bo$$b2o4bo12b2o$5bob2o2bo2b3o$3bobo12bo!"},  /* soup density 0.15 seed 6 */
    {13, 24, 24, "bob2o7b2o5bo$bo3bobo12bo2bo$o6bo9b2o$obo5bo8bobo3bo$2o3bo3b3ob2o3bo$2bo5bo5b2o$bo15bo3bobo$2b2o5bobobo$2b2o4bo3bo2bo7bo$o6bobo4bob2o5bo$5bo17bo$3b3obo5bo2bo3b2o$3bo6bo$9b2o6b2o$o5bo3bo6b3ob2o$13bo2b2o$2bobob2o6bo$o6bo$2bo6bo3bo3bo3bobo$bo7bo9b2o$8bo3bobob2o5bo$3bo2bo5bobobobobo$3bo5bo4b3o$2o3bo5bo3b2o4bo!"},  /* soup density 0.2 seed 4 */
    {14, 24, 24, "o7b2o3bo5b2o$2bo8bo6bo$8bo14bo$o18bo$4bo11bo$3b3o2bo2bo8bo$o5b3o$o10bobo$4bo6bo$4bo13bob3o$8bo8bob2obo$2bo3bo7bob2o5bo$3bo10bo$9bobob2o8bo$6bo4bobo$3bo9bo3bob2o$3bo16b2o$19bo$2bo6bo12bo$bo2bo3bo2bo$8bobo5bo6bo$10bo$3bo$11bo5bo!"},  /* soup density 0.15 seed 1 */
    {15, 24, 23, "4bo$o3bo15bo$bo11bobo$o16bo5bo$$5bob2o6bo$7bo8bo$8bo4bo5b2o$o2bo5bo5b2obo$$5b2o5bo$3bo$obo3bo4bob3obo$$11bobo3bo$10bo9bo$20bobo$bo12bo4bo$o14bo3bo$2o3bo6bo10bo$$bo5bo12b2o$11bo3b2o!"},  /* soup density 0.1 seed 6 */
    {17, 43, 39, "bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o$$$$$$$bo8bo8bo8bo8bo$3bo8bo8bo8bo8bo$2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o2b2o2b3o!"},  /* acorn (5x5 lattice) */
    {30, 24, 24, "8b2o3bo5b2o$2bo8bo$8bo14bo$o18bo$4bo11bo$3b3o5bo8bo$6b2o$o10bobo$11bo$4bo16b2o$8bo8bobo2bo$16b2o5bo$14bo$9bobob2o8bo$13bo$3bo9bo3bo$3bo16b2o$19bo$2bo$8bo2bo$23bo$10bo$3bo$11bo5bo!"},  /* soup density 0.1 seed 1 */
    {31, 24, 24, "5b2o8bo5bo$bo11b2o$7bo9bo2bo2bo$3bobo7bob2o2b2o$17bo2bo2bo$6b2o13bo$4bo2bo5bo5bobo$o5bo8b2o$7bo3bo6bobo$9bo2bo4bo2bo$3b5o2bo7bobo$2o16bo$4bo7bob2ob3ob2o$o6bo3bo2bo4bo$4bo4bo7b2o$obo12bo2bo3bo$20bobo$7b2o5bo8bo$2bo2bo13bo$bo2bo2bobo7b2o$3bo10bob2o2b2o$3bobo5bo$2bo5bobo6bo2bo2bo$5bo12b3obo!"},  /* soup density 0.2 seed 3 */
    {-1, 0, 0, NULL},
};
/* LIFE_RULE_STARTS:END */

/* Tiled copies of curated rule kinds, appended after kind 85. Entry i is kind LIFE_TILED_FIRST + i; it
   runs the rule and curated start of the source kind, tiled across the grid instead of stretched. */
static const int LIFE_TILED_SOURCES[LIFE_TILED_KIND_COUNT] = {0, 1, 3, 6, 10, 13, 14, 15, 17, 30, 31};

static const LifeStart *life_rule_start(int kind) {
  for (const LifeStart *s = LIFE_RULE_STARTS; s->kind >= 0; s++) {
    if (s->kind == kind) return s;
  }
  return NULL;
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

/* Seeds of the B2/S (Seeds) rule, kinds 39-44. Taken from Jason Summers' Seeds collection
   (entropymine.com b2s.zip) and checked with dev/tools/b2s_check.py under their own rule. */
static const LifeSeed LIFE_B2S_SEEDS[LIFE_B2S_SEED_KIND_COUNT] = {
    {"Eaters", 33, 63, 90, "30bo$8bo20bo$9bo$7b3o19bo$bo7bo12bo7bo$bbo5bo14bo$bbo20bo$bo20bo7bo$29bo$$29bo$30bo5$30bo$8bo20bo$9bo$7b3o19bo$bo7bo12bo7bo$bbo5bo14bo$bbo20bo$o20bo8bo$29bo$$29bo$30bo5$30bo$29bo$$29bo$21bo8bo$23bo$23bo$21bo8bo$29bo$$29bo$30bo8$29bo$30boo$30boo$32bo$bo19bo$bbo20bo$bbo20bo$o20bo$11bo20bo$9boo19boo$9boo19boo$8bo20bo!"},
    {"Period-6 oscillator", 16, 15, 90, "5bo5bo$4bo5bo$$7bo$obbobboo6bo$bobobobobboo3bo$5bo4bo$$5bo4bo$o3boobbobobobo$bo6boobbobbo$8bo$$5bo5bo$4bo5bo!"},
    {"Period-4 oscillator", 108, 98, 90, "56bo9bo11bo6bo$57bo7bo13bo7bo$60b3o19b3obboo$12bo15bo28bo7bo13bo$11bo3bo11bo28bobbo3bobbo11bobbo7bo$14bo15bo29bobo19bob3obo$29bo30bobo19bob3obo$56bobbo3bobbo11bobbo7bo$57bo7bo13bo$60b3o19b3obboo$57bo7bo13bo7bo$56bo9bo11bo6bo7$17bobo14bobo$16bo3bo12bo3bo$$5bobo42bo39bo$4bo3bo42bo39boo$20bo3bo24b3o7bobo3bo4bobbo4bo3bobo6boo$21bobo9bo3bo13bo11bo16bo12bo$34bobo13bo6bo7bo4bobbo4bo7bo$55bo32bo$55bo32bo$50bo6bo7bo4bobbo4bo7bo$51bo11bo16bo12bo$49b3o7bobo3bo4bobbo4bo3bobo6boo$51bo39boo$50bo39bo8$36bo$35bo20bo26bobo$39bo18bo23bo3bo$35bo21bo6bobbo6bobbo20bo$bbo36boo17b3o38boo4bo$bo30b3o23bo3b3obbo5boobbo5bo15boo3bo$5b6obb6obb6obb3o7b3o21bo7bobo7bobo17bo5bo$bo30b3o28bo7bobo7bobo22bo$bbo36boo17bo3b3obbo5boobbo5bo19bo$35bo22b3o38bo$39bo17bo6bobbo6bobbo22bo5bo$35bo22bo23bo3bo10bo6boo$36bo19bo26bobo12bo5boo$103bo8$5bo16bo$bo5bo9bo4bobo64bo$bbo3bo10bobbo66bobobo5bo3bo$14bobobboo67b3o7bobo$4bo8bo12bo35bo$bbobobo12boobbobo32bo4bo$3bobo13bobbo18b4obbo11boo27bobo7bobo$bo5bo7bobo4bo42bo$5bo11bo19bobo$36bo3bo5bo3bo5bobo28bo3bo$47bobo5bo3bo3bo3bo20b3o$64bobo30bo3bo$98bobo4$bo45bo$o3bo39bo3bo15bo6bo$3bo41bo16bo10bo$11bo3bo7bo3bo7bo3bo23bo8bo22bo$5bobo7bobobo7bobobo7bobobo17b3obo4bob3o19bo$3bo5bo5bo5bo5bo5bo5bo5bo15bo12bo$9bobobo7bobobo7bobobo19bo3bo12bo3bo11bo3bo6bo$9bo7bo3bo7bo3bo7bo14bo3bobobbo4bobbobo3bo11bobbo7bo$bo45bo11bobbobboboobobbobbo11bo7bobbo$o3bo39bo3bo40bo6bo3bo$3bo41bo17boo6boo$96bo$63bo8bo22bo$64bo6bo3$bo3bo3bo9bo3bo3bo3bo3bo3bo$bbo7bo9bo17bo$4bo17bo5bobo5bo$bbo7bo9bo17bo$bo3bo3bo9bo3bo3bo3bo3bo3bo!"},
    {"Quasi-steady pattern c2p002", 91, 109, 90, "21bo47bo$21bo16bo13bo16bo$19bobobobbobo7bo3bo9bo3bo7bobobbobobo$13bobo3bo3bo43bo3bo3bobo$13bobo4bobo3boo6bo4boo9boo4bo6boo3bobo4bobo$11bo4bo17boobo7bo7boboo17bo4bo$14bobo12bobobbobbobo5bo5bobobbobbobo12bobo$14bo11bo3boo7bo3bobobo3bo7boo3bo11bo$12bobbobbo12bo11bo3bo11bo12bobbobbo$23bo15boo9boo15bo$15boo3bobbo16bobbooboobbo16bobbo3boo$16bo3boobbo6bo27bo6bobboo3bo$17bobo9bo3bo6boo7boo6bo3bo9bobo$17bo4b3obo5boo23boo5bob3o4bo$28boo3bobbobo13bobobbo3boo$25bo10boo3bo7bo3boo10bo$28bo7bo17bo7bo10$17bo13bo13bo13bo13bo$10bo6bo6bo6bo6bo6bo6bo6bo6bo6bo6bo$10bo4bobobo4bo4bobobo4bo4bobobo4bo4bobobo4bo4bobobo4bo$8bobobobbo3bobbobobobbo3bobbobobobbo3bobbobobobbo3bobbobobobbo3bobbobobo$bbobo3bo3bo9bo3bo9bo3bo9bo3bo9bo3bo9bo3bo3bobo$bbobo4bobo3booboo3bobo3booboo3bobo3booboo3bobo3booboo3bobo3booboo3bobo4bobo$o4bo79bo4bo$3bobo79bobo$3bo11bo3bo9bo3bo9bo3bo9bo3bo9bo3bo11bo$bobbobbo75bobbobbo$12bo65bo$4boo3bobbo65bobbo3boo$5bo3boobbo19bobo19bobo19bobboo3bo$6bobo24bobo19bobo24bobo$6bo4b3obo6bobo6bo5bo6bobo6bo5bo6bobo6bob3o4bo$17bo4bobo4bobbobobobbo4bobo4bobbobobobbo4bobo4bo$14bo5bo5bo15bo5bo15bo5bo5bo$17boobbobobobboo9boobbobobobboo9boobbobobobboo$34bo21bo$18bo9bo11bo9bo11bo9bo$23bo21bo21bo9$76bo$76bo$17bo51bobobbobobo$17bo56bo3bo3bobo$15bobobobbobo24bobo9bobo6boo3bobo4bobo$9bobo3bo3bo27bobboo7bobboo17bo4bo$9bobo4bobo3boo6bobo9bobo6bobbobo6bobbobo12bobo$7bo4bo17boobbo7boobboo6boobboo6boo3bo11bo$10bobo12bobobbo6bobobbo11bo11bo12bobbobbo$10bo11bo3boo6boobboo6bo11bo15bo$8bobbobbo12bo11bo34bobbo3boo$19bo15bo37bobboo3bo$11boo3bobbo58bobo$12bo3boobbo41bobo6bob3o4bo$13bobo46bobo4bo$13bo4b3obo6bobo19bobo6bo5bo5bo$24bo4bobo19bobo4bobbobobobboo$21bo5bo5bo6bobo6bo5bo$24boobbobobobbo4bobo4bobbobobobboo9bo$38bo5bo18bo$25bo9boobbobobobboo9bo$30bo21bo$36bo9bo$41bo10$17bo59bo$17bo29bo29bo$15bobobobbobo15bo6bo6bo15bobobbobobo$9bobo3bo3bo20bo4bobobo4bo20bo3bo3bobo$9bobo4bobo3boo9bobobbobobobbo3bobbobobobbobo9boo3bobo4bobo$7bo4bo25bo3bo9bo3bo25bo4bo$10bobo12bobo6boo3bobo3booboo3bobo3boo6bobo12bobo$10bo11bo3boo39boo3bo11bo$8bobbobbo12bobbobo29bobobbo12bobbobbo$19bo10boo3bo9bo3bo9bo3boo10bo$11boo3bobbo10bo33bo10bobbo3boo$12bo3boobbo53bobboo3bo$13bobo63bobo$13bo4b3obo24bo24bob3o4bo$24bo20bo3bo20bo$21bo5bo8bo21bo8bo5bo$24boo3bo4bo3bo4bo7bo4bo3bo4bo3boo$28boo13booboboboo13boo$25bo3bobbo7bobbobbobobbobbo7bobbo3bo$32booboboboo13booboboboo$32bobbobobbo13bobbobobbo!"},
    {"Quasi-steady pattern c4d", 83, 82, 90, "43bo$14bo32bo$43bo$8bo5bo24bobobbo$8bobo4bo29bobo3bo$8boo6bo26bobo4boboo$10boo5bo19bo5boboo3bobbo$12b4o27bo4boobboo$12bo24bo$12bo25bobbobo4bo3bo$5bo33bobbo7bo$9bobboo27bo$5bo4boo29bo6bo$6bo5bo28bobboo$8bobo31bo$43bo$44bobbo$42boo$41bobo$43bo15$45bo$8bo$45bo$8bo37bo3bo$9bo3bo33bo$10bo36bo$10bo34bo6bo$8bo6bo28bo3bo$7bo3bo25bo11bobboo$o11bobboo25bo3bo$5bo3bo27bo3boo4b3oboobo$o3boo4b3oboobo20bo7bo$bo7bo30bo5bobb4obbo$3bo5bobb4obbo22bo3boo7bo6bo$4bo3boo7bo25b3o6booboo$6b3o6booboo34bo6bo$17bo30bo5bo7bo$11bo5bo6bobo19bo3boboo9bobbo$9bo3boboo10bo22bobboobbo6bobo$13bobboo34bo4boboboobobobo$15bobboo8bo27bobo8bo$19bo5bo32bo9boo$18bobo5bobo30bo3bo$20bo5bo28bobo9b4obo$21b3obobo22bo7bo6bo3boo$21bo3bo34b3o6bo3bo$15bobo3bo28bo4bo13boo$18bobbo29bo3booboboo7bo3boo$19bo33bobb3o8b3obbo$20bo35boboo9bo$56bobbobbo5bo$57bobobbo5bo3bo4bo$68boobbo6bo$70boo3boo3bo$63bobobo4b4o$60boo5bo4bo4bo3bo$65bobo4bo3b3o$60bobbobo13boo$70bobbo$74bo4bo$68boo6bobobbo$74bobbobobbo$71bo5bo$71bo6boobbo$$76bo$72bo$80bo!"},
    {"Long-period pattern c1p001", 23, 3, 90, "boo7boo8boo$obbo5bo$12bo6bobbo!"},
};
static_assert(sizeof(LIFE_B2S_SEEDS) / sizeof(LIFE_B2S_SEEDS[0]) == LIFE_B2S_SEED_KIND_COUNT,
              "Update LIFE_B2S_SEED_KIND_COUNT when adding a Seeds pattern");

/* Famous patterns in other two-state rules, kinds 45-60. Each is taken from the lifewiki-oca folder
   of destbreso/life-patterns (the LifeWiki pattern collection), checked with dev/tools/b2s_check.py under
   its own rule, and drawn under that rule. Rules are masks of neighbour counts: bit n is set for n. */
static const LifeSeed LIFE_MIRROR_SEEDS[LIFE_MIRROR_SEED_KIND_COUNT] = {
    {"2x2 glider", 5, 4, 90, "3o2b2$2bobo$bo!"},
    {"2x2 block oscillators", 26, 2, 90, "8o6b12o$8o6b12o!"},
    {"2x2 period 2 oscillators", 51, 16, 90, "49b2o$34b2o11b2obo$27b2o4bobo4bo5bobo2b$2b2o3b2o4b2o4b3o4bo13bo5bo4b$3bo3b2o6bo2bobobo2bobo3bobo4bobobo4bobob$b2o4b2o3b2o4bobobo2bo5b2o5b2o2bo5b2ob$7b2o42b3$37b2o6b2o4b$2b2o5b2o7bo7bo2bo6bo2bo5bo5b$3bo5bob2o5bob2o5b3o4b3obo4bob4o2b$o3b2o5b2o7bobo3b3o4bo9b4obo2b$2o3bo5b2obo3bob2o4bo2bo4b2o10bo4b$2bo10b2o3bo26b2o4b$2b2o!"},
    {"2x2 line puffer", 5, 9, 90, "4bo$3bob$2bo2b2$o4b$o2bob$obo2b2$2bo!"},
    {"B3578/S238 replicator", 7, 7, 90, "3o4b$obo4b$3o4b2$4b3o$4bobo$4b3o!"},
    {"Bomber predecessor", 10, 6, 90, "b3o6b$o9b$o9b$o8bo$9bo$9bo!"},
    {"Day & Night fireball", 11, 51, 90, "6bo$6b2o2$8bo$5bo2bo$5b3o9$3bo$3bo$b3obob2o$ob3ob2obo$ob7o$b9o$3b7o$11o$obob5obo$2b6obo$bob4obo$3b6o$3b5o$3b2o$2b2o$3b2ob2o$3b2obo$4b3o$obob2obo$o2b5o$2b4obo$ob4o$b6o$2b4o$2b4obo$3b4ob2o$3b7o$4b5o$3b7o$11o$11o$b9o$8o$b8o$2b6o$3b4o$4b2o!"},
    {"Golden head", 10, 13, 90, "4b2o$3b4o$4b2o$2b6o$3b4o2$2b2o2b2o$2obo2bob2o$3bo2bo3$4b2o$4b2o!"},
    {"HighLife replicator oscillator", 35, 19, 90, "2o33b$2o10bo22b$11b2o22b$10bobo22b$9b3o23b$35b$15b3o17b$14bobo18b$14b2o19b$14bo20b$35b$35b$35b$35b$35b$35b$35b$33b2o$33b2o!"},
    {"Jason's bow", 92, 42, 90, "15b2o75b$14b4obo72b$11b2obo2b2ob2o70b$10bo3b3o4b2o18b4o47b$9bo2bobo2b2o3bo18b4o47b$4o5bo2bobo2b2o3bo69b$4o6bo3b3o4b2o69b$11b2obo2b2ob2o70b$14b4obo33bo38b$15b2o37bo37b$51bob3o36b$51bo2bo13b4o3bo16b$40b2o10bobo13b3o3b2o16b$24b2o14b3o9b3o11b3obob3o17b$24b2o14b3o8bo2bo11b3obo3b2o16b$24b2o14b2o8bobo12b4o4bo18b$24b2o26bo13b3obo3b2o16b$52bo13b3obob3o17b$50b5o13b3o3b2o16b$51bo3b2o11b4o3bo16b$50bo5bo35b$20b2o28bo2b2obo35b$16b3ob4o26b3o39b$17bobo3bo26b2obo38b$17b2o4b2o26bobobobo34b$16b2o4b3o28bo3bo8b2o24b$18bo3b3o16b2o9b2ob2obo7b2o24b$16b2o4b3o16b3o6bob3ob2o8b2o24b$17b2o4b2o16b3o8b4o10b2o24b$17bobo3bo17b2o11bo37b$16b3ob4o68b$20b2o70b$62b2o28b$61b4obo25b$58b2obo2b2ob2o23b$57bo3b3o4b2o18b4o$56bo2bobo2b2o3bo18b4o$47b4o5bo2bobo2b2o3bo22b$47b4o6bo3b3o4b2o22b$58b2obo2b2ob2o23b$61b4obo25b$62b2o!"},
    {"Jellyfish", 4, 4, 90, "bo2b$obob$3bo$2bo!"},
    {"Move puffer", 2, 6, 90, "ob$bo$bo$bo$bo$o!"},
    {"Maze period 2", 28, 5, 90, "2obo3b2obo4b2ob2o3b2ob2o$bobo4bobo5bobo5bob2o$o6bo2b2o3bo2b2o3bo2bob$o2bo3bo3bo3bo3bo3bo3bo$2b2o5b2o6b2o6b2o!"},
    {"Pedestrian Life oblique spaceship", 40, 28, 90, "2o$2o2$8b2o$7bo2bo$5b2ob2o$5b2ob2o$7bo5$18b3o$18bobo$18b3o7$24b2o$23b3o$23bo2bo$24b2o$37b2o$37bobo$38bo!"},
    {"Pedestrian Life period 106 gun", 8, 6, 90, "o2bo$5bo$o3bob2o$o3bo$ob2o$obo!"},
    {"Replicator predecessor", 4, 4, 90, "b3o$o3b$o3b$o!"},
};
static_assert(sizeof(LIFE_MIRROR_SEEDS) / sizeof(LIFE_MIRROR_SEEDS[0]) == LIFE_MIRROR_SEED_KIND_COUNT,
              "Update LIFE_MIRROR_SEED_KIND_COUNT when adding a pattern");
static const LifeRule LIFE_MIRROR_RULES[LIFE_MIRROR_SEED_KIND_COUNT] = {
    {0x048, 0x026}, /* 125/36 */
    {0x048, 0x026}, /* 125/36 */
    {0x048, 0x026}, /* 125/36 */
    {0x048, 0x026}, /* b36/s125 */
    {0x1A8, 0x10C}, /* 238/3578 */
    {0x048, 0x00C}, /* 23/36 */
    {0x1C8, 0x1D8}, /* B3678/S34678 */
    {0x088, 0x00C}, /* B37/S23 */
    {0x048, 0x00C}, /* B36/S23 */
    {0x148, 0x034}, /* b368/s245 */
    {0x148, 0x034}, /* 245/368 */
    {0x148, 0x034}, /* 245/368 */
    {0x008, 0x03E}, /* 12345/3 */
    {0x108, 0x00C}, /* B38/S23 */
    {0x108, 0x00C}, /* B38/S23 */
    {0x048, 0x00C}, /* 23/36 */
};
static_assert(sizeof(LIFE_MIRROR_RULES) / sizeof(LIFE_MIRROR_RULES[0]) == LIFE_MIRROR_SEED_KIND_COUNT,
              "Each mirror pattern needs one rule");

/* Famous Conway-rule patterns from all.zip, kinds 61-85. Each file's header matches its parsed cells, and
   each is bounded and moves or oscillates under B3/S23 (checked with dev/tools/b2s_check.py). */
static const LifeSeed LIFE_LIB_SEEDS[LIFE_LIB_SEED_KIND_COUNT] = {
    {"Acorn", 7, 3, 90, "bo5b$3bo3b$2o2b3o!"},
    {"2-engine Cordership", 41, 49, 90, "19b2o$19b4o$19bob2o2$20bo$19b2o$19b3o$21bo$33b2o$33b2o7$36bo$35b2o$34bo3bo$35b2o2bo$40bo$37bobo$38bo$38bo$38b2o$38b2o3$13bo10bo$12b5o5bob2o11bo$11bo10bo3bo9bo$12b2o8b3obo9b2o$13b2o9b2o12bo$2o13bo21b3o$2o35b3o7$8b2o$8b2o11b2o$19b2o2bo$24bo3bo$18bo5bo3bo$19bo2b2o3bobo$20b3o5bo$28bo!"},
    {"4-engine Cordership", 77, 74, 90, "48bo28b$48bo7bo20b$48bo5b3o20b$47b2o3bobo22b$53bo2bo20b$52bo2b2o20b$67b2o8b$67b2o8b7$75b2o$75b2o$56b2o3b2o14b$50bo3b4o3bobo13b$50bob2o2bo2bo3bo13b$50bob2o4bo3b2o13b$54bo3bo18b$59bo17b3$40b3o6bo27b$41b2o3b2obo27b$40b2o5bobo27b$45b3obo27b$48b2o27b9$27bo49b$24b4o49b4$27bobo47b$28bo48b$2o2bo21b2o49b$3bobo20bo2bo47b$2bo16bo5b2ob2o47b$19bo57b$4b2o13bo57b2$5b2o12b2o56b$4bo13bo2bo55b$2b2ob2o11bobo56b$5b2o10b2o58b$3bo13bo59b$20b2o55b$20b2o55b$20b2o55b$17b2obo56b$18b3o56b$19bo57b4$7b2o68b$7b2o68b7$15b2o60b$15b2o!"},
    {"B-52 bomber", 39, 21, 90, "b2o36b$b2o17bo18b$19bobo12bobo2b$20bo12bo5b$2o7b2o23bo2bob$2obo5b2o23bobobo$3bo23bo7bo2bo$3bo23b2o7b2ob$o2bo17b2o5bo10b$b2o18bo17b$21b3o15b$36b2ob$36b2ob$b2o36b$o2bo35b$obobo16bobo4b2o5b2o2b$bo2bo17b2o4b2o5b2obo$5bo12bo3bo15bo$2bobo12bobo18bo$18bo16bo2bo$36b2o!"},
    {"Half middleweight volcano", 14, 15, 90, "6bo$4bo$8bo$3bo$b3ob2obobo$o3bo2b2ob3o$2ob2o3b2o3bo$bobo7bobo$bo2bo2b6o$2b2o2bo$3bob2obob3o$3bo2bo4bobo$4bo3b2o3bo$5b3o2b3o$7bo2bo!"},
    {"Period 7 sparker 120", 25, 25, 90, "8bo7bo$6bo3bo3bo3bo$5bo4bo3bo4bo$11bobo$7b3obobob3o$2bo4bo3bobo3bo4bo$bo9bobo9bo$4b2o5bobo5b2o$o3bo6bobo6bo3bo$4bo5bo3bo5bo$b2o6bo5bo6b2o$3b6o7b6o2$3b6o7b6o$b2o6bo5bo6b2o$4bo5bo3bo5bo$o3bo6bobo6bo3bo$4b2o5bobo5b2o$bo9bobo9bo$2bo4bo3bobo3bo4bo$7b3obobob3o$11bobo$5bo4bo3bo4bo$6bo3bo3bo3bo$8bo7bo!"},
    {"Period 7 sparker 60", 22, 14, 90, "10b2o$8b6o$7b8o$6bo8bo$5b2o8b2o$3b3ob8ob3o$2bob2o2b6o2b2obo$b2ob2o4b2o4b2ob2o$2bo2b2o8b2o2bo$o2bobo10bobo2bo$2obobobo6bobobob2o$3bo2b2o6b2o2bo$2obo14bob2o$obo16bobo!"},
    {"Period 8 sparker 50", 12, 17, 90, "9bo$2o2bo5bo$bo2bobo4bo$3bobob2obo2$3b6o$2bo6bo$bo8bo$bobo4bobo$2obo4bob2o$2bobo2bobo$2bo6bo$3bo4bo$4b4o2$5b2o$5b2o!"},
    {"Period 8 sparker 58", 27, 14, 90, "o15bo$3o13b3o$3bo15bo$2bo15bo$2bo3bo11bo3bo2$2b2o3bo10b2o3bo$2bo2bobo10bo2bobo$2bobobo11bobobo$4bobobo11bobobo$2bobo2b2o9bobob2obo$bob2o13b2o5bo$bo23b2o$2o!"},
    {"Period 9 domino sparker", 14, 14, 90, "2bo3b3o3bo$bobo7bobo$obo3bobo3bo$bo$5b4o$4bo4bobobo$obobob2obo3bo$o3bob2obobobo$obobo4bo$5b4o$12bo$bo3bobo3bobo$obo7bobo$bo3b3o3bo!"},
    {"Air force", 14, 15, 90, "7bo6b$6bobo5b$7bo6b2$5b5o4b$4bo5bob2o$3bob2o3bob2o$3bobo2bobo3b$2obo3b2obo3b$2obo5bo4b$4b5o5b2$6bo7b$5bobo6b$6bo!"},
    {"Four boats", 8, 8, 90, "3bo4b$2bobo3b$bob2o3b$obo2b2ob$b2o2bobo$3b2obob$3bobo2b$4bo!"},
    {"Beacon", 7, 7, 90, "2b2o3b$bobo3b$o2bob2o$2obo2bo$bobo3b$bo2bo2b$2b2o!"},
    {"Two fumaroles and a blinker", 15, 12, 90, "2o13b$o2b2o4bo5b$b2ob2o3bo5b$4b2o3bo5b$4b2o9b$b2ob2o4b2o3b$o2b2o3bo4bob$2o6bo4bob$8bo4bob$9bo2bo2b$7bobo2bobo$7b2o4b2o!"},
    {"Twin bees shuttle", 29, 11, 90, "17b2o$2o15bobo7b2o$2o17bo7b2o$17b3o4$17b3o$2o17bo$2o15bobo$17b2o!"},
    {"Pentadecathlon on a period 7 pattern", 26, 11, 90, "20b3o$19bo3bo$2b2o5bo8bo5bo$o2bo4bo$9bo2b2o3bo7bo$6b2obobo2bo2bo7bo$o4b2o2b2o4bo$bo2bobob2o8bo5bo$2b2o2bo12bo3bo$7bo4bo2bo4b3o$6bo5b2o!"},
    {"Pre-pulsar shuttle", 37, 37, 90, "16bo3bo$10b2o4bo3bo4b2o$10bo5bo3bo5bo$7b2obo15bob2o$6bobob2o13b2obobo$6bobo5b3o3b3o5bobo$4b2o2bo5bobo3bobo5bo2b2o$3bo4b2o4b3o3b3o4b2o4bo$3b5o21b5o$7bo21bo$b4o27b4o$bo2bo27bo2bo2$15b2o3b2o$5b3o8bo3bo8b3o$5bobo5bo9bo5bobo$3o2b3o5b2o7b2o5b3o2b3o4$3o2b3o5b2o7b2o5b3o2b3o$5bobo5bo9bo5bobo$5b3o8bo3bo8b3o$15b2o3b2o2$bo2bo27bo2bo$b4o27b4o$7bo21bo$3b5o21b5o$3bo4b2o4b3o3b3o4b2o4bo$4b2o2bo5bobo3bobo5bo2b2o$6bobo5b3o3b3o5bobo$6bobob2o13b2obobo$7b2obo15bob2o$10bo5bo3bo5bo$10b2o4bo3bo4b2o$16bo3bo!"},
    {"Honey farm hassler", 48, 46, 90, "8b2o12b2o$8bobo4b2o4bobo$10bo3bo2bo3bo$10b2o3b2o3b2o$12bo6bo$10b3ob4ob3o$9bo12bo$7bo2bo10bo2bo$7b2obo10bob2o$8bob12obo$8bobo10bobo$9bo12bo2$39b2o$37b3o6b2o$7b2o27bo4bo5bo$2o6b3o26b4obob3o$o5bo4bo5b3o20bobobo$b3obob4o5bo3bo16bobobo2bo$3bobobo7bo5bo14bo3bo$3bo2bobobo4bo5bo14bo4bo3bo$7bo3bo3bo5bo14bo4bo2bobo$2bo3bo4bo4bo3bo7b3o5bo4bo2bobo$bobo2bo4bo5b3o7bo3bo4bo4bo3bo$bobo2bo4bo14bo5bo3bo3bo$2bo3bo4bo14bo5bo4bobobo2bo$7bo3bo14bo5bo7bobobo$3bo2bobobo16bo3bo5b4obob3o$3bobobo20b3o5bo4bo5bo$b3obob4o26b3o6b2o$o5bo4bo27b2o$2o6b3o$7b2o2$25bo12bo$24bobo10bobo$24bob12obo$23b2obo10bob2o$23bo2bo10bo2bo$25bo12bo$26b3ob4ob3o$28bo6bo$26b2o3b2o3b2o$26bo3bo2bo3bo$24bobo4b2o4bobo$24b2o12b2o!"},
    {"Lobster", 26, 26, 90, "11b3o$13bo$8b2o2bo$8b2o$12b2o$11b2o$10bo2bo2$8bo2bo$7bo3bo$6bob3o$5bo$5bo13bobo2b2o$6bo13b2obobo$b2o13b2o2bo4bo$o2b2o2b2o6bo3bo$5bo2bo6bo6b2o$9b2o4bobo4b2o$2bo3bo3bo5bo$6b2o4bo2bo$bobo5bo3b2o$2o8bo$5bo4bo$7bo3bo$4b2o5bo$4bo5bo!"},
    {"Two weekenders with a tagalong", 37, 24, 90, "bo12bo7bo12bo$bo12bo7bo12bo$obo10bobo5bobo10bobo$bo12bo7bo12bo$bo12bo7bo12bo$2bo3b4o3bo9bo3b4o3bo$6b4o8bo8b4o$2b4o4b4o2b5o2b4o4b4o$15bobobobo$4bo6bo13bo6bo$5b2o2b2o6bobo6b2o2b2o$14bo2bobo2bo$14bo2bobo2bo$14bobo3bobo3$14b2o5b2o$14b2o5b2o2$16b2ob2o$15bobobobo$15bobobobo$17bobo$15b2o3b2o!"},
    {"Queen bee shuttle", 22, 7, 90, "9bo$7bobo$6bobo$2o3bo2bo11b2o$2o4bobo11b2o$7bobo$9bo!"},
    {"Heavyweight volcano", 24, 17, 90, "11b2o2$4bo3bo6bo3bo$2b3o2bo8bo2b3o$bo3b3o3b2o3b3o3bo$bob2ob5o2b5ob2obo$2obo6b4o6bob2o$bo2b5obo2bob5o2bo$bo7b2o2b2o7bo$2b3ob2obo4bob2ob3o$4bobo2bo4bo2bobo$4bo2bobo4bobo2bo$5bobob6obobo$4b2ob2o2b2o2b2ob2o$7bo8bo$7bobo4bobo$8b2o4b2o!"},
    {"Merzenich's p31", 38, 24, 90, "22b2o7b2o$22b2o7b2o6$19bobo11bobo$18bo2b2o9b2o2bo$21b3o7b3o$20bo2b2o5b2o2bo$17bo2bob3o5b3obo2bo$6bo5b2o3bo2bob3o5b3obo2bo$7bo4bo2bo4bo2b2o5b2o2bo$2b2o2bo14b3o7b3o$bo2bobob2o8bo2b2o9b2o2bo$o4b2o2b2o4bo3bobo11bobo$6b2obobo2bo$9bo2b2o$o2bo4bo$2b2o5bo2$22b2o7b2o$22b2o7b2o!"},
    {"Herschel pair climber", 61, 58, 90, "2o57b2o$2o57b2o30$2o57b2o$2o57b2o18$55b3o$55bo2bo$55bo2bo$54b4o$7b3o44b2o$8bo44bo$6b3o45bo$54bo!"},
    {"Kills a beehive", 23, 16, 90, "bo$obo$obo$bo$5bo$5bo8bo$4bobo5bo3bo$12bo3b2o$9bob2o5b2o$5b6o2bo6bo$6b2o6bo3b3o$14bo3bob2o$17bo$22bo$21bo$21bo!"},
};
static_assert(sizeof(LIFE_LIB_SEEDS) / sizeof(LIFE_LIB_SEEDS[0]) == LIFE_LIB_SEED_KIND_COUNT,
              "Update LIFE_LIB_SEED_KIND_COUNT when adding a pattern");
static const LifeRule LIFE_LIB_RULES[LIFE_LIB_SEED_KIND_COUNT] = {
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
};
static_assert(sizeof(LIFE_LIB_RULES) / sizeof(LIFE_LIB_RULES[0]) == LIFE_LIB_SEED_KIND_COUNT,
              "Each library pattern needs one rule");

/* Thirty more Conway patterns from all.zip, kinds 97-126 (appended after the
   tiled block so no kind number moves). Curated by dev/tools/curate_life30.py:
   B3/S23, bounded, and verified alive at generation 300 on a torus (no
   die-outs, no still lifes). The family weight keeps Life a rare treat. */
static const LifeSeed LIFE_LIB2_SEEDS[LIFE_LIB2_SEED_KIND_COUNT] = {
    {"max127", 27, 23, 90, "20b3o$19bo2bo$19bo2bo$13b3o3bo3bo$12bo2bo2bo3bo$5b2o4bo3bo2bo6bo$5bo5bo10bo3bo$2b4o7bo3bobo2b5o$2bo7bobo11bo$4bo2b2ob3ob2o$6bo3bobobo2bo2b2obo$b2obo3bobo2bo2bobo3bob2o$3bob2o2bo2bobobo3bo$11b2ob3ob2o2bo$2bo11bobo7bo$5o2bobo3bo7b4o$o3bo10bo5bo$bo6bo2bo3bo4b2o$4bo3bo2bo2bo$3bo3bo3b3o$4bo2bo$4bo2bo$4b3o!"},
    {"p52piheptominohassler", 46, 43, 90, "23b2o4b2o4b2o$22bo2bobo4bobo2bo$22b3o10b3o$25b2o6b2o$24bo2b6o2bo$24b2o8b2o2$14b2o$14b2o5$7b2o20bo$7b2o19bobo$40b2o$4bo35b2o$3bobo$3bobo$2b2ob2o34b2o$bo2bo2bo9b2o8b2o11bo2bo$obobobobo7bobo8bobo10bobo$bobobobo8bo12bo8bobobobo$3bobo10bobo8bobo7bobobobobo$2bo2bo11b2o8b2o9bo2bo2bo$3b2o34b2ob2o$40bobo$40bobo$4b2o35bo$4b2o$37b2o$37b2o2$7bo13b2o$6bobo12bobo$7bo15bo$23b2o5b2o$30b2o$8b2o$8b2o6b2o$16bobob2o$14bobob2obo$14b2o!"},
    {"doublebulldozertagalong", 42, 41, 90, "5b8o16b8o$4bob6obo14bob6obo$4b3o4b3o14b3o4b3o$7bo2bo20bo2bo$6bo4bo18bo4bo$6b2o2b2o18b2o2b2o3$6b2o2b2o18b2o2b2o2$5bo2b2o2bo16bo2b2o2bo$8b2o22b2o$6b6o18b6o3$obo12bobo6bobo12bobo$o2bo10bo2bo6bo2bo10bo2bo$o2bo2b6o2bo2bo6bo2bo2b6o2bo2bo2$2b3o8b3o10b3o8b3o$3bobob4obobo12bobob4obobo$5bo2b2o2bo16bo2b2o2bo$5bo6bo16bo6bo$6b2o2b2o18b2o2b2o2$6bo4bo18bo4bo$6b6o18b6o$5b2ob2ob2o16b2ob2ob2o$3bob2o4b2obo12bob2o4b2obo$3bob2o4b2obo12bob2o4b2obo$2b2o10b2o10b2o10b2o3$15bo10bo$14bobo8bobo$15b2o8b2o$20b2o$20b2o$17b8o$16bobo4bobo$17b2o4b2o!"},
    {"brainperturbingglider", 22, 14, 90, "b3o9b3o$obob2o5b2obobo$obobo7bobobo$bob2ob2ob2ob2obo$5bobobobo$3bobobobobobo$2b2obobobobob2o$2b3o2bobo2b3o$2b2o2bo3bo2b2o$bo4b2ob2o4bo$bo13bo$19b2o$19bobo$19bo!"},
    {"lumpsofmuckhitsblock", 9, 3, 90, "2o4bo$2o2b2ob2o$7b2o!"},
    {"p29prepulsarshuttleeater4", 52, 25, 90, "10b2o28b2o$10bobo27bobo$12bo29bo$8b4ob2o23b4ob2o$8bo2bo3bo22bo2bo3bo$12b2obo26b2obo$12b2o2b2o24b2o2b2o$18bo29bo$15b2obo26b2obo$bo13b2o2b2o10bo13b2o2b2o$obo5bo8b2o2bo8bobo5bo8b2o2bo$bo4b2o10bob2o9bo4b2o10bob2o$8bo9bo19bo9bo$17b2o28b2o2$15bo27bo$8bo7bo12b2o5bo7bo$bo4b2o8bo12b2o3b2o8bo$obo5bo6bo20bo6bo$bo2$12b2o26b2o$12bo27bo$13b3o25b3o$15bo27bo!"},
    {"wasp", 22, 9, 90, "10bo3bo7b$7bobob2ob3o5b$6bo2bo6b2ob2ob$b2o2b2o2bo3bo2bo2b2ob$b2obob2o2bo2bo4bo2bo$o3bo4b2o11b$obobo2bo2b2o10b$9bo12b$b3o!"},
    {"p92piheptominohassler", 59, 46, 90, "41b2o$40bobo$39bo2bob2obo$37b3obobobob3o$27b2o7bo4bo3bo4bo$27bo8b2ob2ob3ob2ob2o$28bo8bo2bobobobo2bo$15bo11b2o8bobo7bobo$15b3o8bo2b2o7bob2o3b2obo$18bo7bobo2bo5b2ob2obob2ob2o$17b2o6b2obobo9b7o$12b2o12bobob2o10b3o$13bo13bo23b2o$13bobo35bobo$14b2o37bo$6b2o12b3o23b2o4b2ob2o$5bobo12bo25bobo3bo2bo2bo$5bo14b3o25bo2b2o4b2o$2b2ob2o4b2o33bob5o$o2bo2bo3bobo33b3o3bo$2o4b2o2bo34b2o6bo$6b5obo32b3o4b2o$6bo3b3o32b2o6bo$5bo6b2o32b3o3bo$5b2o4b3o32bob5o$5bo6b2o34bo2b2o4b2o$6bo3b3o33bobo3bo2bo2bo$6b5obo33b2o4b2ob2o$2o4b2o2bo25b3o14bo$o2bo2bo3bobo25bo12bobo$2b2ob2o4b2o23b3o12b2o$5bo37b2o$5bobo35bobo$6b2o23bo13bo$14b3o10b2obobo12b2o$12b7o9bobob2o6b2o$9b2ob2obob2ob2o5bo2bobo7bo$10bob2o3b2obo7b2o2bo8b3o$9bobo7bobo8b2o11bo$9bo2bobobobo2bo8bo$8b2ob2ob3ob2ob2o8bo$8bo4bo3bo4bo7b2o$9b3obobobob3o$11bob2obo2bo$16bobo$16b2o!"},
    {"p82lomhassler", 30, 29, 90, "3b2o$3b2o24bo$28b2o$28b2o$28bo2$27bo$27bo$27bo4$8b2o$7bo2bo11bo5b2o$2o5bobo10bobo5b2o$2o5bo11bo2bo$20b2o4$2bo$2bo$2bo2$bo$2o$2o$o24b2o$25b2o!"},
    {"p62honeyfarmhassler", 55, 60, 90, "18b2ob2ob2o$17bo3b2o3bo$15b2o4b2o4b2o$10b2o4bob2o4b2obo4b2o$10b2o5b2o6b2o5b2o$18bo6bo$18b2o4b2o$17bobo4bobo2$17bobo4bobo$18b2o4b2o$18bo6bo$10b2o5b2o6b2o5b2o$10b2o4bob2o4b2obo4b2o$15b2o4b2o4b2o$17bo3b2o3bo$18b2ob2ob2o$41b2o7b2o$41b2o7b2o$3b2o7b2o$3b2o7b2o2$40bo11bo$39bobo2b2ob2o2bobo$2bo11bo27bo7bo$bobo2b2ob2o2bobo23b3ob2o3b2ob3o$4bo7bo25b3o3bo3bo3b3o$b3ob2o3b2ob3o23bo4bo3bo4bo$3o3bo3bo3b3o5b2o7bo7bo13bo$bo4bo3bo4bo6bobo5bobo6bo13bo$bo13bo6bobo5bobo6bo4bo3bo4bo$bo13bo7bo7b2o5b3o3bo3bo3b3o$bo4bo3bo4bo23b3ob2o3b2ob3o$3o3bo3bo3b3o25bo7bo$b3ob2o3b2ob3o23bobo2b2ob2o2bobo$4bo7bo27bo11bo$bobo2b2ob2o2bobo$2bo11bo2$41b2o7b2o$41b2o7b2o$3b2o7b2o$3b2o7b2o$29b2ob2ob2o$28bo3b2o3bo$26b2o4b2o4b2o$21b2o4bob2o4b2obo4b2o$21b2o5b2o6b2o5b2o$29bo6bo$29b2o4b2o$28bobo4bobo2$28bobo4bobo$29b2o4b2o$29bo6bo$21b2o5b2o6b2o5b2o$21b2o4bob2o4b2obo4b2o$26b2o4b2o4b2o$28bo3b2o3bo$29b2ob2ob2o!"},
    {"66p42", 29, 23, 90, "8b2o$7bobo$3b2o2bo$3bobob2o$5bo$5bob2o$ob2obo2bo$2obo2b2o$3bo$3b2o12bo$17b3o$10bo7bo$9b3o$11bo12b2o$25bo$21b2o2bob2o$20bo2bob2obo$20b2obo$23bo$20b2obobo$21bo2b2o$19bobo$19b2o!"},
    {"p50lumpsofmuckhassler7", 46, 52, 90, "16b2o6b2o$10bob2obobo6bobob2obo$10b2obobo10bobob2o$15b2o8b2o$14b2o10b2o2$17b2o4b2o$18b2o2b2o$17b3o2b3o$13b2o2b3o2b3o2b2o$13b2o2b2ob2ob2o2b2o$17b8o4$26b2o$27bo$2o25bobo$bo26b2o3bo$bobo28bobo$2b2o3bo26b2o$6bobo10b3o8bo2bo$8b2o9bobo6b3o6b3o$4bo2bo10bo2bo7bo4b2o4b2o$2b3o6b3o4bobo8bo2b2o$3bo4b2o4b2o2b3o17b2o2bo$3bo2b2o17b3o2b2o4b2o4bo$12b2o2bo8bobo4b3o6b3o$4b2o4b2o4bo7bo2bo10bo2bo$6b3o6b3o6bobo9b2o$12bo2bo8b3o10bobo$10b2o26bo3b2o$11bobo28bobo$12bo3b2o26bo$16bobo25b2o$18bo$18b2o4$21b8o$17b2o2b2ob2ob2o2b2o$17b2o2b3o2b3o2b2o$21b3o2b3o$22b2o2b2o$21b2o4b2o2$18b2o10b2o$19b2o8b2o$14b2obobo10bobob2o$14bob2obobo6bobob2obo$20b2o6b2o!"},
    {"38p4h1v1.1", 17, 17, 90, "12b2o$12bobo$12bo$15bo$14bobo$14bobo$14bo$14bo$10bo3bo$9b3obo$8b2o$7b2o$2o6b2o$obo3bo2bo$o3bo3bo$3b2o$3bo3b2o!"},
    {"hivenudgerwithfourlwss", 13, 13, 90, "4o5bo2bo$o3bo3bo$o7bo3bo$bo2bo3b4o2$5b2o$5b2o$5b2o2$bo2bo3b4o$o7bo3bo$o3bo3bo$4o5bo2bo!"},
    {"beehivestopper", 48, 48, 90, "bo$2bo$3o13$46bo$45bo$45b3o7$37bo$37bobo$37b2o6$23b2o5bo$23b2o4bobo$29bobo$30bo$44b2o$44bobo$46bo$35b2o9b2o$28b2o5b2o$27bobo$27b2o2$30b2o$30bo$31b3o$33bo!"},
    {"54p12h6v0", 25, 9, 90, "b3o5bo5bo5b3o$o2bo4b3o3b3o4bo2bo$3bo3bo2b2ob2o2bo3bo$3bo3bo3bobo3bo3bo$obo6bobobobo6bobo$5bo3b2o3b2o3bo$5b2o11b2o2$6b2o9b2o!"},
    {"twirlingttetsons2stable", 40, 40, 90, "22b2o$21bo2bo$18bo2b2o2bo$18b3o2b2o$22bo2b3o$20b2obo4bo$19bobobob2o2bob2o$6bo12bo4bo2b3obo$6b3o5bob2obo5bo5bo$9bo4b2obobobo4b2ob2o$6b2ob3o8bobo4bobo$5bobo4bo8bo5bobo$4bo2bob3o16bo$4bobo2bo$2bobobobo21b2o$bobo3bo22bo$o2bob2o24bo$obobo5bo4bo5bo8b2o$b2o2b2o2bobo2b2o5b2o13b2o$3bobo4bo4bo5bo8b4o2bo$3bo2b4o19bo4bobo$2b2o24bobo2b2o2b2o$8b2o19bo5bobobo$8bo24b2obo2bo$9bo22bo3bobo$8b2o21bobobobo$30bo2bobo$11bo16b3obo2bo$10bobo4bo9bo4bobo$10bobo4bobo8b3ob2o$9b2ob2o3b2obobob2o4bo$8bo5bo5bob2obo5b3o$8bob3o2bo4bo12bo$7b2obo2b2obobobo$11bo4bob2o$12b3o2bo$15b2o2b3o$14bo2b2o2bo$15bo2bo$16b2o!"},
    {"tetraplets", 54, 31, 90, "4o6b3o7b3o7b2obo6b2o8b2o$13bo8bo9bo9b2o8bo$53bo7$2o8b2o8b2o8b2o8b2o8b2o$2bo9bo8b2o8bo9bo8b2o$2bo8bo20bo7bo7$obo7bo9bo9bo9bo9bo$bobo7b2o8b2o8bobo7bo9bo$13bo7bo10bo9bo8bo$43bo6bo7$bo8bo9bobo7bo$obo7b2o9bo9b2o$bo8bo11bo7bo!"},
    {"loafflipper2", 59, 55, 90, "23b2o$23bobob2o$25bobo$24bo2bo$17b2ob2obobob2o$18bobo3b2o3bo$18bobo5b3o$19bob5o$27b2o$17b7o2b2obo$16bo12bo$17b3ob4ob3o$19b8o4$22b2o$10b2o10b2o$10bo7bo2bo$11b2o7b2o$8b4o6b4o$8b2o7b2o$8bo2bo7bo15b4o$6b2o10b2o14b6o$6b2o25b8o$32b2o6b2o$33b8o$34b6o$3b8o24b4o$b3ob4ob3o$o12bo6b2o$ob2o2b7o6bo2bo$b2o16bobo25b2o6b2o$4b5obo9bo25bo2bo4bo2bo$b3o5bobo33b6o2b6o$o3b2o3bobo23bobo8bo2bo4bo2bo$b2obobob2ob2o22bobo9b2o6b2o$2bo2bo26bo2bo2bo$2bobo27bo4bo$b2obobo24bo2bo2bo$5b2o6b2o6b2o9bobo$12bo2bo4bo2bo8bobo$11b6o2b6o$12bo2bo4bo2bo$13b2o6b2o24b2obo$47b2ob3o$53bo$47b2ob3o$31b4o13bobo$30b6o12bobo$29b8o12bo$28b2o6b2o$29b8o$30b6o$31b4o!"},
    {"cl48cloop", 40, 40, 90, "22bo$21bobo$21bobo$12bo7b2ob3o$12b3o11bo$9bo5bo4b2ob3o4bo$8bobo3b2o4b2obo5bobo$8bobo18bobo$6b3ob2o16b2ob3o$5bo28bo$6b3ob2o16b2ob3o$8bob2o16b2obo$35b2o$4bo30bo$3bobo27bobo$3bobo27b2o$b3ob2o$o$b3ob2o$3bob2o7b2o$14bo18b2obo$14bobo16b2ob3o$15b2o22bo$33b2ob3o$5b2o27bobo$4bobo27bobo$4bo30bo$3b2o$8bob2o16b2obo$6b3ob2o16b2ob3o$5bo28bo$6b3ob2o16b2ob3o$8bobo18bobo$8bobo5bob2o4b2o3bobo$9bo4b3ob2o4bo5bo$13bo11b3o$14b3ob2o7bo$16bobo$16bobo$17bo!"},
    {"boatstretcher1", 21, 21, 90, "10bo10b$9b2o10b$9bobo3bo5b$13b2o6b$14bo2bo3b$12b2obo2bo2b$8b3ob2o4bo2b$7bo2bo4bo5b$6bo4bo4b2o3b$b2o3bo5bobob2o3b$2o4b2o9bo3b$2bo5bo9bo2b$5b2o2bo6b3o2b$3bob2o11bobo$3b2o4bo9b2o$2bo2bobo13b$8b2o2bo8b$4bo3b3obo8b$5b2o4b3o7b$14bo6b$13b2o!"},
    {"p58piheptominohassler3", 45, 26, 90, "13bo$11b3o$10bo$10b2o22b2o$34b2o$8bo$7bobo$7bo2bo$8b2o$2b2o35b2o$2bobo23b3o8bo3b2o$3b2o23bo12bo2bo$28b3o9b4o$b4o9b3o$o2bo12bo23b2o$2o3bo8b3o23bobo$4b2o35b2o$35b2o$34bo2bo$35bobo$36bo$9b2o$9b2o22b2o$34bo$31b3o$31bo!"},
    {"p9honeyfarmhassler5", 33, 32, 90, "7bo$6bobo2b2o$6bobo3bo$4b2obob3o$3bobobobo$2bo6bo7b2o$3b4obo8bobo2bo$6bo4b2o6b4o$3b2obobo3bo4bo$bo2bobo10bo3b4o$b2obobo4bo7b3o2bo$4bo3b2o5b3obo2bo$4b2o8bo2b2o3b2o$10bo3b2o2b2o$9bobo$8bo3bo$8bo3bo$8bo3bo$2o2b2o3bobo3b2o$o2bobo4bo4bobo$2b2o13bo$3bo7b2o4b2o12b2o$3bobo3bo4bo7b2o7bo$4b2o2bo6bo4bo4bo3bobo$7bo8bo2bo6bo2b2o$7bo8bobo8bo$7bo8bobo8bo$4b2o2bo6bo2bo8bo$3bobo3bo4bo4bo6bo2b2o$3bo7b2o7bo4bo3bobo$2b2o18b2o7bo$31b2o!"},
    {"omnibuspredecessor", 14, 3, 90, "7b3o$3o4bo3b3o$7b3o!"},
    {"p20lumpsofmuckhassler2", 36, 45, 90, "8b2o$8bo10b2o10b2o$2o7bo5b2o3bo10bo$bo6b2o5bo2bo13bo$bob2obo10b3o5bo5b2o$2bob3ob2o11b2obobob2o$7bobo2b2ob6obobobobob5o$3b2obobob2obobo4bo3bobo3bo4bo$2bo2bobobo7b2ob2o2bobo2b2ob3o$2b2o2b2o6b3obo5bobo5bo$9bob4o$6bo12bo3bo3bo3bo$7b2o12bo7bo$15b3o$14bob2o4b2o$8b2o4bo2bo4b2o$9bo5bo13b2o$9bobo10b2o4bo2bo$10b2o10b2o3bobobo$26b3obo$26b3o$16b2o$17b2o$18b2o$7b3o$5bob3o$4bobobo3b2o10b2o$4bo2bo4b2o10bobo$5b2o13bo5bo$12b2o4bo2bo4b2o$12b2o4b2obo$18b3o$6bo7bo12b2o$4bo3bo3bo3bo12bo$21b4obo$3bo5bobo5bob3o6b2o2b2o$b3ob2o2bobo2b2ob2o7bobobo2bo$o4bo3bobo3bo4bobob2obobob2o$b5obobobobob6ob2o2bobo$6b2obobob2o11b2ob3obo$3b2o5bo5b3o10bob2obo$3bo13bo2bo5b2o6bo$4bo10bo3b2o5bo7b2o$3b2o10b2o10bo$26b2o!"},
    {"ccsemicenark", 35, 35, 90, "bo$2bo$3o7$23b2o$22bobo$17b2o2bo$13bo3bo2bob2o$14bo4b2obobo$12b3o8bo$29b2o$29bo$16b2o9bobo$16b2o9b2o4$13b2o4b2o$12bobo3bobo$12bo6bo$11b2o2$30b2o$28bo2bo$28b3o2$23b2o3b2obob2o$23b2o4bob2obo$29bo$28b2o!"},
    {"p822hdreflector", 19, 20, 90, "14b2o$14bo$obo9bobo$b2o9b2o$bo3$11b2o$11b2o3b2o$15bo2bo2$14bo$b2o11bo2bo$bo5b2o3b2ob2o$2b3o2b2o3b3o$4bo8bo$2b2o$2bo$3bo8b2o$2b2o8b2o!"},
    {"p84bfactory", 51, 52, 90, "25bo$24bo2bo$24bo2bo$26bo4$30b2o13b2o$29bobo9bob3obo$9bo19b2o10b2o4bo$9bo33bobob2o$9bobo13bobo12b3ob2o3bo$9bob2o2bo5b2o4bo12b3o3b2o2bo$11b2o2b3ob2obo2b3o11b2o3b2o2b3o$15bo3bo2b4o13b3o3bobo$7bo2b2o7bo3b3o13b2o3b2o2bo$6bobo2bo8bo5b2o12b3o3b3o$6bo2b2o10bo2b3o2bo3b2o5b3ob2o$5b2o15b4o5bo11bobob2o$23bob2o3bo10b2o4bo$24bo4bo11bob3obo$25b4o16b2o$26bo7$24bo$4b2o16b4o$3bob3obo11bo4bo$3bo4b2o10bo3b2obo$2b2obobo11bo5b4o15b2o$5b2ob3o5b2o3bo2b3o2bo10b2o2bo$2b3o3b3o12b2o5bo8bo2bobo$2bo2b2o3b2o13b3o3bo7b2o2bo$3bobo3b3o13b4o2bo3bo$3o2b2o3b2o11b3o2bob2ob3o2b2o$o2b2o3b3o12bo4b2o5bo2b2obo$bo3b2ob3o12bobo13bobo$2b2obobo33bo$3bo4b2o10b2o19bo$3bob3obo9bobo$4b2o13b2o4$24bo$23bo2bo$23bo2bo$25bo!"},
    {"moldon41p7.2", 15, 14, 90, "4bo6b2o2b$2b2obo5bo3b$bo10bo2b$obo2bo5b2o2b$o2bo6bo4b$b2o8b2o2b$10bo2bob$5bob5o2bo$3b3obo4b2ob$2bo4bobobo3b$3b4o4bo3b$7b4o4b$5bo2bo6b$5b2o!"},
    {"58cellchampagneglass", 15, 17, 90, "5b2o$6bo$4bo$4b5o$8bo$4b2o3b2o$2obobo5bob2o$bobo7bobo$o2b2o5b2o2bo$b2o6bo2b2o$3b3o4b2o$3bo4bo2bo$4b7o2$6b3o$6bo2bo$8b2o!"},
};
static const LifeRule LIFE_LIB2_RULES[LIFE_LIB2_SEED_KIND_COUNT] = {
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
};
static_assert(sizeof(LIFE_LIB2_SEEDS) / sizeof(LIFE_LIB2_SEEDS[0]) == LIFE_LIB2_SEED_KIND_COUNT,
              "Update LIFE_LIB2_SEED_KIND_COUNT when adding a pattern");
static_assert(sizeof(LIFE_LIB2_RULES) / sizeof(LIFE_LIB2_RULES[0]) == LIFE_LIB2_SEED_KIND_COUNT,
              "Each library-2 pattern needs one rule");

/* Tiled copies of the tile-safe lib2 patterns (kinds 127-140). Verified by
   dev/tools/life_tiled_check.py: tiled with the renderer's 4-cell gap, every
   copy stays bounded and alive for 300 generations. Sources are lib2-relative
   indices (kind = LIFE_LIB2_FIRST + index). */
static const int LIFE_TILED2_SOURCES[LIFE_TILED2_KIND_COUNT] = {
    1, 5, 7, 10, 11, 16, 18, 19, 21, 22, 24, 27, 28, 29
};
static_assert(sizeof(LIFE_TILED2_SOURCES) / sizeof(LIFE_TILED2_SOURCES[0]) == LIFE_TILED2_KIND_COUNT,
              "Update LIFE_TILED2_KIND_COUNT when adding a tiled copy");

/* Three hundred more Conway patterns from all.zip, kinds 141-440 (appended).
   Curated by dev/tools/curate_life300.py: B3/S23, bounded, verified alive at
   generation 300 on a torus; die-outs and still lifes rejected. */
static const LifeSeed LIFE_LIB3_SEEDS[LIFE_LIB3_SEED_KIND_COUNT] = {
    {"centinal", 52, 17, 90, "2o48b2o$bo48bob$bobo21b2o21bobob$2b2o8bo12b2o12b2o7b2o2b$11b2o26bobo10b$10b2o29bo10b$11b2o2b2o22b3o10b4$11b2o2b2o22b3o10b$10b2o29bo10b$11b2o26bobo10b$2b2o8bo12b2o12b2o7b2o2b$bobo21b2o21bobob$bo48bob$2o48b2o!"},
    {"p6dominofountain2", 26, 13, 90, "12b2o2$8bo8bo$7b2o8b2o$3b2o2b2o8b2o2b2o$3bo6b6o6bo$bobobo14bobobo$obob4o10b4obobo$obo4bo10bo4bobo$bobob2o12b2obobo$3bobo14bobo$3bobo14bobo$4bo16bo!"},
    {"p105piheptominohassler", 42, 28, 90, "30b8o$30bob4obo$11b3o16b8o4$19bobo$19bobo$19b3o8bo2bob2obo2bo$30b4ob2ob4o$30bo2bob2obo2bo7$o2bob2obo2bo$4ob2ob4o$o2bob2obo2bo8b3o$20bobo$20bobo4$4b8o16b3o$4bob4obo$4b8o!"},
    {"hbkreaction", 59, 53, 90, "57bo$56bo$56b3o12$36bo$34b2o$35b2o22$20b2o$19bo2bo$19bobo$17b2obo$16bo2bo$16bobo$17bo2$4b2o$3bo2bo$3bobo$b2obo$o2bo$obo$bo!"},
    {"p39honeyfarmhassler", 48, 37, 90, "32bo$26b2o3bobo$27bo3bo2bo$27bob2obobo$28bobobobob2o$32bobo2bo$31bobobo$31bobob2o$18bo13b2obo2bo$18b3o16b2o2b2o$12bo8bo19bobo$12b3o5b2o21bo$15bo23b4ob2o$5b2o7b2o13b3o7bo2bobo$6bo21bo3bo13bo$4bo22bo5bo11b2o$2b4o21bo5bo5b2o3bo$bo14b3o8bo5bo5b2o2bob2o$o2bo11bo3bo8bo3bo11bo2bo$b2obo2b2o5bo5bo8b3o14bo$3bo3b2o5bo5bo21b4o$b2o11bo5bo22bo$bo13bo3bo21bo$3bobo2bo7b3o13b2o7b2o$2b2ob4o23bo$4bo21b2o5b3o$4bobo19bo8bo$5b2o2b2o16b3o$9bo2bob2o13bo$11b2obobo$12bobobo$10bo2bobo$10b2obobobobo$13bobob2obo$13bo2bo3bo$14bobo3b2o$15bo!"},
    {"p94piheptominohassler", 30, 25, 90, "20bo$18b3o3bo$17bo5bobo$17b2o4bobo$22b2ob3o$28bo$o21b2ob3o$3o19b2obo$3bo$2b2o$20bo$19b3o$18bo3bo$18b2ob2o2$26b2o$26bo$4bob2o19b3o$2b3ob2o21bo$bo$2b3ob2o$4bobo4b2o$4bobo5bo$5bo3b3o$9bo!"},
    {"p48centuryhassler", 51, 28, 90, "8bobo29bobo$11bo27bo$7bo4bo2b2o17b2o2bo4bo$7b2obo2bob2o17b2obo2bob2o$11b2o25b2o8$18b3o9b3o$18bobo9bobo$17bo2bo9bo2bo$17b2o13b2o3$5bo3bo31bo3bo$4bobobobo29bobobobo$3bo2bobo2bo27bo2bobo2bo$2b2ob2ob2ob2o25b2ob2ob2ob2o$bo3bo3bo3bo23bo3bo3bo3bo$o2bob2ob2obo2bo21bo2bob2ob2obo2bo$3bo7bo27bo7bo$5b2ob2o31b2ob2o$o5bobo5bo21bo5bobo5bo$b2ob2o3b2ob2o23b2ob2o3b2ob2o!"},
    {"hwssonhwss1", 7, 9, 90, "b2o$2ob4o$b6o$2b4o2$2b4o$b6o$2ob4o$b2o!"},
    {"robsp16", 8, 9, 90, "5b2o$2bo2b2o$bo4bo$bo4bo$6bo$2obobo$2ob2o2$5b3o!"},
    {"negentropy", 11, 12, 90, "3b2obo4b$3bob2o4b2$4b3o4b$3bobobob2o$3b2o2bob2o$2obo3bo3b$2obo3bo3b$4b3o4b2$4b2obo3b$4bob2o!"},
    {"caterer_synth", 19, 20, 90, "10bo$8b2o$9b2o3$4bobo$5b2o$5bo4bobo4bo$10b2o4bo$4bo6bo4b3o$5bo$3b3o$15b2o$14bobo$16bo3$bo$b2o$obo!"},
    {"168p6h1v0.1", 17, 40, 90, "4b2o5b2o$5bo5bo$3bobo5bobo$3bo9bo$b2o3bo3bo3b2o$2b2o2b2ob2o2b2o$3bo3bobo3bo$6b2ob2o$7bobo$3bob3ob3obo$2ob2o7b2ob2o$b4o2bobo2b4o$5bobobobo2$4bo2b3o2bo2$2b4obobob4o$2b6ob6o$4b2o5b2o$2bo2bo5bo2bo2$2b3o7b3o2$o15bo$2o13b2o$2o13b2o$b4o7b4o$5bo5bo$4bo7bo2$b3o9b3o3$b3o9b3o$4b2o5b2o$3b2o2b3o2b2o$3o2b2obob2o2b3o$8bo$7bobo$7bobo!"},
    {"unixon74p127", 42, 39, 90, "28bo$b2o23b3o$b2o22bo$25b2o$bo$obo$o2bo2b2o4bo10bo9b2o$4bob2o3bobo8b2o9b2o$2b2o8bo7b2o$18b2o2bo$22bo2bo$24bo$18bobo3bo$19b3o4bo2$4b2o$4b2o6$40b2o$40b2o2$19bo4b3o$21bo3bobo$21bo$20bo2bo$23bo2b2o$24b2o7bo$11b2o9b2o8bobo$11b2o9bo10bo3$19b2o$20bo$17b3o$17bo!"},
    {"pentadecathlonon56p27", 35, 30, 90, "15b2o$15b2o5$13b3o$13bobo$15bo$9b2o9bo$10b2o7b2o$19bo2$2o20b2o$2o4b3o14bo$6bo14b3o4b2o$6b2o20b2o2$10bo$9b2o7b2o$9bo9b2o$14bo$14bobo$14b3o10bo4bo$25b2ob4ob2o$27bo4bo3$13b2o$13b2o!"},
    {"p39c4piheptominohassler", 57, 57, 90, "14b2o$14bobo2b2o$11bo4bo3bo$11b5ob3o$17bo8bo$11b5obo6b3o$10bo2bob2o6bo$10b2o11b2o2$19bo$18b3o28b2o$17b2ob2o18bo8bobob2o$18b3o19b3o8bobo$13b2o4bo23bo6b2obo$12bobo23bo3b2o7bobob2o$12bo19b2o3bobo10b2obo2bo$11b2o19b2o4bo11bo3b2o$15bo29bo5b3o$14bobo27b3o6bo$15bo27b2ob2o5bobo$32b3o9b3o7b2o$21b2o8bo3bo9bo$20bobo3b2o3b2ob2o$15b2o3bo28b2o$15b2o3bobo26bobo$21b2o28bo$34bo16b2o$34bo2$22bo$4b2o16bo$5bo28b2o$5bobo26bobo3b2o$6b2o28bo3b2o$21b2ob2o3b2o3bobo$11bo9bo3bo8b2o$b2o7b3o9b3o$bobo5b2ob2o27bo$3bo6b3o27bobo$3b3o5bo29bo$b2o3bo11bo4b2o19b2o$o2bob2o10bobo3b2o19bo$2obobo7b2o3bo23bobo$3bob2o6bo23bo4b2o$3bobo8b3o19b3o$2b2obobo8bo18b2ob2o$6b2o28b3o$37bo2$32b2o11b2o$33bo6b2obo2bo$30b3o6bob5o$30bo8bo$37b3ob5o$36bo3bo4bo$36b2o2bobo$41b2o!"},
    {"washingmachine", 7, 7, 90, "b2ob2ob$ob2o2bo$2o4bo$bo3bob$o4b2o$o2b2obo$b2ob2o!"},
    {"lwsson7wssonlwss1", 8, 16, 90, "4o$o3bo$o$bo2bo$5bo$bo5bo$o$o6bo$7o4$4o$o3bo$o$bo2bo!"},
    {"p118centuryhassler", 41, 48, 90, "30bo$30bobo$29bobo$31bo3$28bo$27bobo$27bobo$28bo6$7b2o8bo$7bo8bobo13b2o$5bobo2b3o4bo12bo2bo$4bobo4b3o16bobo$2o3bo24b3o$2o7$39b2o$8b3o24bo3b2o$8bobo16b3o4bobo$7bo2bo12bo4b3o2bobo$7b2o13bobo8bo$23bo8b2o6$12bo$11bobo$11bobo$12bo3$9bo$9bobo$8bobo$10bo!"},
    {"gourmet2", 20, 20, 90, "10b2o$10bo$2bob2ob2obo3b2o$2b2obobobo4bo$8bo8bo$16b2o2$16b2o$o10bo3bobo$3o7b3o3bo$3bo6bobo4b3o$2bobo14bo$2b2o2$2b2o$2bo8bo$5bo4bobobob2o$4b2o3bob2ob2obo$9bo$8b2o!"},
    {"72p119", 51, 32, 90, "24b2o$24b2o$19bo$17b3o$16bo25b2o$16b2o24b2o3$2b2o$2b2o$25bo$24b3o$23bo3bo$23b2ob2o19b2o$47bobo$2o47bo$bo47b2o$bobo$2b2o19b2ob2o$23bo3bo$24b3o$25bo$47b2o$47b2o3$7b2o24b2o$7b2o25bo$31b3o$31bo$25b2o$25b2o!"},
    {"p4bumper", 60, 53, 90, "57bo$57bobo$57b2o7$48bo$48bobo$48b2o13$bo$2o30bo$obo29bobo$32b2o6$10bo$9b2o12bo$9bobo11bobo$23b2o7$10b2o4b2o$9bo2bo2bo2bo$16bobo$17bo$8bo2bo$8bob2o9b2o$9bob3o7bo$6b3o3bobo7b3o$6bo7bo9bo$14b2o!"},
    {"p48toadhassler", 36, 54, 90, "3b2o9b2o2b2o9b2o5b$4bo9bo4bo9bo6b$3bo11bo2bo11bo5b$3b2o9b2o2b2o9b2o5b$4bo4bo4bo4bo4bo4bo6b$b3ob9ob4ob9ob3o3b$o2bo3bobobo3bo2bo3bobobo3bo2bo2b$2o30b2o2b$6b2o3b2o8b2o3b2o8b2$4b2ob2ob2ob2o4b2ob2ob2ob2o6b$3bo5bo5bo2bo5bo5bo5b$3b2obo5bob2o2b2obo5bob2o5b2$9bo14bo11b2$16b2o18b$10bo4bo2bo4bo12b$10bo5b2o5bo12b$9bobo10bobo11b$10bo12bo12b$10bo12bo12b$27b2o7b$4b3o19bobo7b$4b3o19b2o8b$4b3o11bo13b3ob$b3o12bo2bo12b3ob$b3o12bo2bo12b3ob$b3o13bo11b3o4b$8b2o19b3o4b$7bobo19b3o4b$7b2o27b$12bo12bo10b$12bo12bo10b$11bobo10bobo9b$12bo5b2o5bo10b$12bo4bo2bo4bo10b$18b2o16b2$11bo14bo9b2$5b2obo5bob2o2b2obo5bob2o3b$5bo5bo5bo2bo5bo5bo3b$6b2ob2ob2ob2o4b2ob2ob2ob2o4b2$8b2o3b2o8b2o3b2o6b$2b2o30b2o$2bo2bo3bobobo3bo2bo3bobobo3bo2bo$3b3ob9ob4ob9ob3ob$6bo4bo4bo4bo4bo4bo4b$5b2o9b2o2b2o9b2o3b$5bo11bo2bo11bo3b$6bo9bo4bo9bo4b$5b2o9b2o2b2o9b2o!"},
    {"glidereflectedangel", 5, 4, 90, "2bo$2ob2o$bobo$2b2o!"},
    {"60p128", 40, 21, 90, "33b2o$33bo$16b2o13bobo$16b2o13b2o3$5bo$14b3o$3b3obo$2bob2o31bo$2b2obo$ob3o30b3obo$21b2o11bob2o$2bo12b2obo2bo12b2obo$19bo12bob3o$16b2o$9b2o3bo2bo16bo$9b2o3bo2bo$16bo$22b2o$22b2o!"},
    {"period48glidergun2021", 35, 16, 90, "33b2o$8bo9b2o13bo$7bob2o7b2o11bobo$6bo3bo14b2o4b2o$6bo5bo11b2obo$3bo2bo5bo12bob2o$2bobo7bo13b2o$3b2o2b4o$21b3o$3b2o2b4o9bo3bo$2bobo7bo7bo3bo$3bo2bo5bo7bob2o7b2o$6bo5bo18bobo$6bo3bo4b2o9bo6bo$7bob2o4b2o10bo5b2o$8bo16b3o!"},
    {"gosperguninlineinverter", 36, 20, 90, "9bo$7bobo$8b2o5$16bo$17bo$15b3o2$23bobo$21bo3bo$13bo7bo$12b4o4bo4bo8b2o$11b2obobo4bo12b2o$2o8b3obo2bo3bo3bo$2o9b2obobo6bobo$12b4o$13bo!"},
    {"p5pipsquirter", 15, 13, 90, "2$6b3o$5bobobo$3b3o3b3o$2bo4bo4bo$bobo7bobo$o2bo7bo2bo$2o2b3ob3o2b2o3$4b2o3b2o$4b2o3b2o!"},
    {"2ttetrominoes", 8, 7, 90, "bo$3o4$6bo$5b3o!"},
    {"bosswithgriddles", 11, 14, 90, "5bo$4bobo$4bobo$3b2ob2o$2bo5bo$bobobobo$3bo3bob2o$2obo3bo$3bobobobo$2bo5bo$3b2ob2o$4bobo$4bobo$5bo!"},
    {"p56lumpsofmuckhassler", 37, 47, 90, "17b2o$16bo2bo$15bobobo$15bo2bo$14bo$15bobo$20bo$b2o5b2o8bo2bo$b2o5b2o8b2ob2o$21bo$18b3o6bo$19b2o5b3o$25b3obo$2b2o3b2o17bo3bo$b2o5b2o17bo3bo$o2bo3bo2bo17bob3o$obo5bobo18b3o$3o5b3o4b3o12bo$15bobo$15bo2bo$b2o5b2o6bobo$b2o5b2o6b3o4$18b3o6b2o5b2o$18bobo6b2o5b2o$18bo2bo$19bobo$6bo12b3o4b3o5b3o$5b3o18bobo5bobo$4b3obo17bo2bo3bo2bo$5bo3bo17b2o5b2o$6bo3bo17b2o3b2o$7bob3o$8b3o5b2o$9bo6b3o$15bo$14b2ob2o8b2o5b2o$15bo2bo8b2o5b2o$16bo$19bobo$22bo$18bo2bo$17bobobo$17bo2bo$18b2o!"},
    {"l200", 42, 54, 90, "32b2o$32bo$30b3o16$30b2o$30b2o2$21b2obo$21bob2o$39b2o$39bo$37bobo$37b2o$23bo$23b3o$2o24bo$bo13b2o6b3o$bobo11b2o6bo16bo$2b2o35bobo$40bo6$2bo$2bobo$2b3o31b2o$4bo25b2o4bobo$30b2o5b2o2$34b2o$35bo$11b2o3b2o14b3o$12bo3bo15bo$10bobobobobo$10b2obobob2o$13bobo$13bobo$14bo!"},
    {"lx84", 25, 53, 90, "12b2o$13bo$13b3o16$14b2o$14b2o2$21bob2o$21b2obo7$19bo$18bobo$8bo10b2o$9b2o$10b2o$12bo$7b5o$10bo4$8b6o$7bo6bo$3b2obo8bob2o$3b2obo8bob2o$10b2o2$7b3o2b3o2$4b3o8b3o$6bo8bo$2obobo10bobob2o$ob2obobo6bobob2obo$6b2o6b2o!"},
    {"griddleandbeehive", 6, 8, 90, "3bo2b$bobo2b$o4bo$6o2$2b2o2b$bo2bob$2b2o!"},
    {"fx119fast", 25, 34, 90, "2o$bo13b2o$bobo11b2o$2b2o4$22b2o$22b2o2$2bo$2bobo$2b3o$4bo12$11b2o11bo$6b2o3b2o9b3o$6b2o14bo$22bo2$5b2o$6bo4b2o$3b3o5b2o$3bo!"},
    {"bracketquasar", 35, 35, 90, "15bo3bo$15bo3bo$15bo3bo$14b2o3b2o$13bobo3bobo$10b5o5b5o4$10b5o5b5o$5bo3bobo11bobo3bo$5bo3b2o13b2o3bo$5bo3bo15bo3bo$4b2o3bo15bo3b2o$3bobo3bo15bo3bobo$5o25b5o4$5o25b5o$3bobo3bo15bo3bobo$4b2o3bo15bo3b2o$5bo3bo15bo3bo$5bo3b2o13b2o3bo$5bo3bobo11bobo3bo$10b5o5b5o4$10b5o5b5o$13bobo3bobo$14b2o3b2o$15bo3bo$15bo3bo$15bo3bo!"},
    {"p5reflector", 29, 24, 90, "8b2o19b$5bo2bobo18b$4bobobobo18b$3bobobo2b2o17b$3bo3bobo19b$2obobobob3obo8b2o5b$obo4bo2bo7b2o2b2o5b$2bob3o4bo3bobobo9b$2bo2bo5bo6bo10b$3bo3bob2o3bo10b2o2b$4b3ob2ob2o7b2o4bo2b$6bo4bo8b2o3bo3b$7b3obo5bo6b2o3b$10bob2o3b2o5bo2bob$9bo2bo6bo8bo$9b2o2b4o2bo7b2o2$13b3o3bo9b$12bo2bobobo9b$12b2o3bob3o7b$13bobo2bo3bo6b$13bob2obo2b2o6b$14bo2bo11b$15b2o!"},
    {"34p7onmerzenichsp31", 38, 24, 90, "22b2o7b2o$22b2o7b2o6$19bobo11bobo$18bo2b2o9b2o2bo$21b3o7b3o$20bo2b2o5b2o2bo$17bo2bob3o5b3obo2bo$6bo5b2o3bo2bob3o5b3obo2bo$7bo4bo2bo4bo2b2o5b2o2bo$2b2o2bo14b3o7b3o$bo2bobob2o8bo2b2o9b2o2bo$o4b2o2b2o4bo3bobo11bobo$6b2obobo2bo$9bo2b2o$o2bo4bo$2b2o5bo2$22b2o7b2o$22b2o7b2o!"},
    {"p120honeyfarmhassler", 52, 43, 90, "19b3o8b3o$19b2o10b2o$20b2o8b2o$20bo10bo$23b2o2b2o$7b2o11b2obo4bob2o11b2o$8bo12bo8bo12bo$8bobo10bo8bo10bobo$9b2o30b2o$4b2o40b2o$2obo44bob2o$2o2bo2bo36bo2bo2b2o$5bobo36bobo$6bo9b3o14b3o9bo$15bo3bo12bo3bo$5b2o7bo5bo10bo5bo7b2o$5b2o7bo5bo10bo5bo7b2o$14bo5bo10bo5bo$15bo3bo12bo3bo$16b3o14b3o4$16b3o14b3o$15bo3bo12bo3bo$14bo5bo10bo5bo$5b2o7bo5bo10bo5bo7b2o$5b2o7bo5bo10bo5bo7b2o$15bo3bo12bo3bo$6bo9b3o14b3o9bo$5bobo36bobo$2o2bo2bo36bo2bo2b2o$2obo44bob2o$4b2o40b2o$9b2o30b2o$8bobo10bo8bo10bobo$8bo12bo8bo12bo$7b2o11b2obo4bob2o11b2o$23b2o2b2o$20bo10bo$20b2o8b2o$19b2o10b2o$19b3o8b3o!"},
    {"p42piheptominohassler4", 35, 41, 90, "14b2ob2o10b2ob2o$14bo3bo10bo3bo$15b3o12b3o3$15b3o12b3o$14bo3bo10bo3bo$14bobo6b2o6bobo$15b3o4bo2bo4b3o$19bo8bo$19b2obo2bob2o$20b2ob2ob2o$19bo8bo5$33b2o$4b2o4bo22bo$4bo4bobo15bo3bobo$6bo2bo2bo13bobo2b2o$2b4obob2obo12bo3bo$bo5bo2bob2o11bo3bo$bo2b2o2bobo3bo10b2ob2o$2obo4bob2ob3o$3bo2bo3bo2b3o$3b2ob2obobo2b2o$6bo3bob3o$3b2o3b2o3b2o$2bobob2obob2o$2bo2bo3bobo$3bobo3bobo6b2o7b2o$4bo5bo6bo3b5o3bo$17bobo3bo3bobo$16b2obobo3bobob2o$18bob3ob3obo$18bo9bo$19b9o$21bo$24b2o$24b2o!"},
    {"p29honeyfarmhassler2", 28, 28, 90, "6b2o5b3o$7bo$7bobo$8b2o10b2o$20bo$18bobo$3bo8b3o3b2o7bo$3b3o5bo3bo9b3o$6bo3bo5bo7bo$5b2o4bo3bo8b2o$12b3o4bo$8bo9bobo$o6bobo7bo3bo$o5bo3bo6bo3bo5bo$o5bo3bo6bo3bo5bo$6bo3bo7bobo6bo$7bobo9bo$8bo4b3o$2b2o8bo3bo4b2o$3bo7bo5bo3bo$3o9bo3bo5b3o$o7b2o3b3o8bo$7bobo$7bo$6b2o10b2o$18bobo$20bo$12b3o5b2o!"},
    {"confusedeaters", 11, 11, 90, "o10b$3o8b$3bo7b$2bo8b$2bo2bo5b$5bo5b$3bobo5b$3b2o2b2o2b$7bobob$9bob$9b2o!"},
    {"f166", 56, 31, 90, "33b2o$34bo$33bo$33b2o3$b2o$3ob2o$b2ob3ob2o$3ob2o2b2o26b2o15bo$2o34b2o15bo$53b3o$55bo4$6b2o$5bobo38b2o$5bo41bo$4b2o25b2o11b3o$31b2o11bo3$17b2o$18bo$15b3o$15bo$27b2o$27bo$28b3o$30bo!"},
    {"hwsssynthesis", 11, 9, 90, "obo$b2o$bo2$8b3o$8bo$3b3o3bo$3bo$4bo!"},
    {"heptapole", 10, 10, 90, "2o8b$obo7b2$2bobo5b2$4bobo3b2$6bobob$9bo$8b2o!"},
    {"rturnerwithoutfirstblinker", 4, 6, 90, "b2o$2obo$3bo$3bo$obo$bo!"},
    {"p45piheptominohassler6", 48, 32, 90, "31bo$17b2o12bo$18bo11bobo$18bob2o9bo$19bobo9bo$31bo$11bo19bo$11b3o16bobo$14bo16bo$13b2o16bo2$16b2ob2o$16bo3bo$17b3o$34bo2bo4bo2bo$2bo2bo4bo2bo18b3o2b6o2b3o$3o2b6o2b3o18bo2bo4bo2bo$2bo2bo4bo2bo$28b3o$27bo3bo$27b2ob2o2$16bo16b2o$16bo16bo$15bobo16b3o$16bo19bo$16bo$16bo9bobo$16bo9b2obo$15bobo11bo$16bo12b2o$16bo!"},
    {"rattlesnakeon32p21", 22, 27, 90, "5b2o$5b2o2$bo$obo$bo3b3o$9bo$5bo4bo$5bo3bo$6bo3bo$5bo4bo$6bo$8b3o3bo4b2o$13bobo2bobo$14bo3bo$17b2o$9b2o$9b2o2$14b2o$14bob2o$9b2obobobobo$9bob2obobo$15bo2b3o$16b2o3bo$18b3o$18bo!"},
    {"p52rpentominohassler", 33, 36, 90, "24bo$23bobo$24bo2$22b5o$22bo4bo$3b2o20bo2bo$3bobo11bo7b2obo2bo$5b3o8bobo3bo5bobobo$4bo3bob2o5bo3bobo4bo2bo$4b2obo5bo7bo2bo2b2o$7bo5bo8b2o$4b2obo5bo$4bo3bob2o$5b3o$3bobo11b3o$3b2o12bobo$19bo2$29b2o$28bobo$26b3o$25bo3bo$21bo2bo2b3o$10b2o9b2obo$5b2o2bo2bo8bo2bo2b3o$2bo2bo4bobo3bo8bo3bo$bobobo5bo3bobo8b3o$2bo2bob2o7bo11bobo$5bo2bo20b2o$6bo4bo$7b5o2$9bo$8bobo$9bo!"},
    {"47575m", 16, 16, 90, "5b2ob2o2bob2o$2bo2bo4b3obo$o2b2obobob2o3bo$bob2o3b2o2b3o$3o8b2o2bo$bob3o4b3ob2o$bob4obob3o$ob2obo2bo3b3o$2b4o2b4o2bo$6b2o2bobob2o$o3bo2bo2b5o$2b4o3b7o$o2b2o2bob2ob3o$o2bo3b2o3bobo$2ob2obob8o$6o3bobo!"},
    {"prepulsarshuttle35", 29, 53, 90, "5b2ob2o$6bobobo$6bo3bo$2bob2obob2obobo$2b2obo2bo2bob2o$5bob2o2bo$5b2ob2obob2o$9bo2bobo$b2o6b3o$bo2b2o2bo$2b2ob7o3b2o6b2o$4bobo4bo3bo8bo$2b2o3b2o7bobo2b3o$2bo3bobo12b2o$4bobo2bo6bo2b4o$3b2obobo3b2o2bobobo$2bo5b2o2bobo2bo5bo2bo$o2b2o8b4o6bo2bo$2obo10b2o5b2ob2ob2o$3bo19bo2bo$3bobo17bo2bo$4b2o12bo2b2ob2ob2o$8b3o6bobo3bo2bo$8bobo7bo4bo2bo$8b3o4$8b3o$8bobo7bo4bo2bo$8b3o6bobo3bo2bo$4b2o12bo2b2ob2ob2o$3bobo17bo2bo$3bo19bo2bo$2obo10b2o5b2ob2ob2o$o2b2o8b4o6bo2bo$2bo5b2o2bobo2bo5bo2bo$3b2obobo3b2o2bobobo$4bobo2bo6bo2b4o$2bo3bobo12b2o$2b2o3b2o7bobo2b3o$4bobo4bo3bo8bo$2b2ob7o3b2o6b2o$bo2b2o2bo$b2o6b3o$9bo2bobo$5b2ob2obob2o$5bob2o2bo$2b2obo2bo2bob2o$2bob2obob2obobo$6bo3bo$6bobobo$5b2ob2o!"},
    {"mangotesttubebaby", 14, 7, 90, "11b2o$2b2o6bo2bo$bo2bo4bo2bo$o2bobo2bob2o$b2o2bo2bo$5bo2bo$6b2o!"},
    {"weekenderp21addremovepuffer", 38, 29, 90, "14bo12bo$13bobo10bobo$12bo3bo8bo3bo$13bo2bo8bo2bo$13bobo4b2o4bobo$14b3o3b2o3b3o$17bo6bo$16bo2b4o2bo$20b2o$17b3o2b3o5$16bobo4bobo$15bo3bo2bo3bo$16bob2o2b2obo10bo$17bob4obo10b2o$35bobo$18bo4bo$18bo4bo$12b3o4b4o4b3o2$3o$2bo10bobo$bo12b2o12bo2$27b2o$28bo!"},
    {"roteightorextension", 32, 32, 90, "11bo20b$11b3o8b2o8b$14bo7bo9b$13b2o5bobo9b$6bo13b2o10b$6b3o23b$9bo5b3o8b2o4b$8bo6bo2bo7bo5b$bo6bo3bo2bo8bobo5b$b3o9bo2bo4bo2b2o6b$4bo5bo2bo8bo9b$3b2o6b3o5bo2bo7b2o$20b3o7bob$28bobob$5b3o20b2o2b$5bo2bo5b3o15b$5bo8bo2bo5b3o6b$2b2o2bo4bo2bo8bo2bo5b$bobo8bo2bo4bo2bo8b$bo7bo2bo8bo2bo3bo3b$2o8b3o5bo2bo6bo3b$19b3o5bo4b$6b2o20b3ob$5bobo22bob$5bo7b3o6b2o8b$4b2o7bo2bo5bo9b$13bo9b3o6b$10b2o2bo3bo6bo6b$9bobo6bo13b$9bo7bo14b$8b2o8b3o11b$20bo!"},
    {"phoenixwithcavity", 9, 8, 90, "3bo$3bobo$bo5bo$6bobo$2o6bo$6b2o$2bobo$4bo!"},
    {"sixls", 7, 8, 90, "3bo3b$b3o2bo$o3b3o$3o4b$4b3o$3o3bo$o2b3ob$3bo!"},
    {"quasar2", 45, 45, 90, "18b3o3b3o2$16bo4bobo4bo$16bo4bobo4bo$16bo4bobo4bo$18b3o3b3o2$16b3o7b3o$10b3o2bo4bo3bo4bo2b3o$15bo4bo3bo4bo$8bo4bobo4bo3bo4bobo4bo$8bo4bo17bo4bo$8bo4bo2b3o7b3o2bo4bo$10b3o19b3o2$8b3o23b3o$2b3o2bo4bo19bo4bo2b3o$7bo4bo19bo4bo$o4bobo4bo19bo4bobo4bo$o4bo33bo4bo$o4bo2b3o23b3o2bo4bo$2b3o35b3o2$2b3o35b3o$o4bo2b3o23b3o2bo4bo$o4bo33bo4bo$o4bobo4bo19bo4bobo4bo$7bo4bo19bo4bo$2b3o2bo4bo19bo4bo2b3o$8b3o23b3o2$10b3o19b3o$8bo4bo2b3o7b3o2bo4bo$8bo4bo17bo4bo$8bo4bobo4bo3bo4bobo4bo$15bo4bo3bo4bo$10b3o2bo4bo3bo4bo2b3o$16b3o7b3o2$18b3o3b3o$16bo4bobo4bo$16bo4bobo4bo$16bo4bobo4bo2$18b3o3b3o!"},
    {"p32piheptominohassler7", 40, 46, 90, "15bo10bo$14bobo2bo2bo2bobo$15b2o2b4o2b2o2$15b2ob2o2b2ob2o$16bob2o2b2obo$15bo2bob2obo2bo$15bobo2b2o2bobo$14b2obo6bob2o$17bob4obo$14b2obo6bob2o$15bobobo2bobobo$15bobobo2bobobo$16bo3b2o3bo2$30bo$29bobo$21b2o7bo6b3o$20bobo6bo7b3o$10b2o8bo7bobo6b3o$10b2o8bobo4bo6b3o$21b2o5bobo3b3o$29bo4b3o$3b3o4bo$3b3o3bobo5b2o$3b3o6bo4bobo8b2o$3o6bobo7bo8b2o$3o7bo6bobo$3o6bo7b2o$8bobo$9bo2$14bo3b2o3bo$13bobobo2bobobo$13bobobo2bobobo$12b2obo6bob2o$15bob4obo$12b2obo6bob2o$13bobo2b2o2bobo$13bo2bob2obo2bo$14bob2o2b2obo$13b2ob2o2b2ob2o2$13b2o2b4o2b2o$12bobo2bo2bo2bobo$13bo10bo!"},
    {"gabrielsp138", 21, 21, 90, "8b3o10b$7bo2bo10b$7bo2bo10b$7b2o12b4$17b3ob$17bo2bo$20bo$3o15b3o$o20b$o2bo17b$b3o17b4$12b2o7b$10bo2bo7b$10bo2bo7b$10b3o!"},
    {"30p3h1v0", 19, 8, 90, "11bo$10b4o$9bo3b2ob2o$7bo5bo2b2o$5b3o7bo2bo$b2ob2o3bo$b2o2bo2bo$o2bo!"},
    {"househungrygsparkcoil", 10, 7, 90, "8b2o$9bo$2o4b3o$obo2bo$2bo2bob2o$obo2bo2bo$2o4b2o!"},
    {"commonsmallmethuselahmakesprocrastinatorandbeehive", 5, 3, 90, "b2o$bobo$o2b2o!"},
    {"mwssonmwss4", 7, 10, 90, "b2o$2ob3o$b5o$2b3o2$4bo$2bo3bo$bo$bo4bo$b5o!"},
    {"hlx69r", 19, 19, 90, "9bo$9b3o$o11bo$3o8b2o$3bo$2b2o7$bo$bobo$b3o$3bo11b2o$15bo$16b3o$18bo!"},
    {"p96winghassler", 50, 34, 90, "41b3o$4b2o35bob2o$3b4o34b2o2bo$2bob2ob2obo26bo3b6o$7b2o2bo24bobo2b2o2bo$2b2o2b2o2b3o24b2o3b3o$2b4obo2b3o$bo2bo3bo2bo25b2o3b3o$3o2bob4o25bobo2b2o2bo$3o2b2o2b2o26bo3b6o$bo2b2o35b2o2bo$2bob2ob2obo30bob2o$6b4o31b3o$7b2o$20b2o$19b2obo$20bo2bo3b2o$21b2o3bo2bo$27bob2o$28b2o$41b2o$6b3o31b4o$5b2obo30bob2ob2obo$4bo2b2o35b2o2bo$3b6o3bo26b2o2b2o2b3o$4bo2b2o2bobo25b4obo2b3o$5b3o3b2o25bo2bo3bo2bo$37b3o2bob4o$5b3o3b2o24b3o2b2o2b2o$4bo2b2o2bobo24bo2b2o$3b6o3bo26bob2ob2obo$4bo2b2o34b4o$5b2obo35b2o$6b3o!"},
    {"p44piheptominohasslereater2s", 33, 40, 90, "21bo$20bobo$20bobo$19b2ob3o$25bo$19b2ob3o$19b2obo$4bo$3bobo$3bobo$b3ob2o$o$b3ob2o$3bob2o2$16b3o12b2o$15bo3bo11b2o$15b2ob2o5$15b2ob2o$15bo3bo11b2o$16b3o12b2o2$3bob2o$b3ob2o$o$b3ob2o$3bobo$3bobo$4bo$19b2obo$19b2ob3o$25bo$19b2ob3o$20bobo$20bobo$21bo!"},
    {"caposcillator", 14, 6, 90, "3b2o4b2o$3bo6bo$2obo6bob2o$o2bob4obo2bo$2b2obo2bob2o$6b2o!"},
    {"queenbeeturningreaction1", 10, 11, 90, "bo8b$2b2o6b$b2o7b2$o9b$obo7b$bobo6b$bo2bo5b$bobo4b2o$obo4b2ob$o8bo!"},
    {"p32honeyfarmrotator", 30, 30, 90, "12b2o9b2o$11bo2bo7bo2bo$11b3o9b3o$14b9o$b2o10bo2b5o2bo$obo10b2o2b3o2b2o$obob2o$bobobo$3bo$3b2o5b3o$3b3o3bo3bo$3b3o2bo5bo12b2o$3b3o2bo5bo12bobo$3b2o3bo5bo9b2obobo$3bo5bo3bo3b3o4bobobo$bobobo4b3o3bo3bo5bo$obob2o9bo5bo3b2o$obo12bo5bo2b3o$b2o12bo5bo2b3o$16bo3bo3b3o$17b3o5b2o$26bo$24bobobo$24b2obobo$6b2o2b3o2b2o10bobo$6bo2b5o2bo10b2o$7b9o$4b3o9b3o$4bo2bo7bo2bo$5b2o9b2o!"},
    {"p12blonktiehassler", 42, 39, 90, "20b2o$16b2obobo$17bobo$17bob2o$16b2obobob2ob2o$15bo3b2o3bobo$16b3o3bobobo$19b7o$16b2o$15bobob2ob6o$15bo5bobo4bo$16b3obobo2b3o$18b2o4b2o5b2o3bo$10bo19bo2bobobo2bo$4bo4bobo18bob2obob4o$4b3o2bobo17b2obo2bo$7bobob2o15bo2bob2ob5o$4b4obo3bo14bo2bo2bobobo2bo$4bo2bobo3bo3b2ob3o5bo5bo2bo2b2o$6b2obo3bo3b2o4b2o3bo3bob2o$2o2bo2bo5bo5b3ob2o3bo3bobo2bo$o2bobobo2bo2bo14bo3bob4o$b5ob2obo2bo15b2obobo$6bo2bob2o17bobo2b3o$b4obob2obo18bobo4bo$bo2bobobo2bo19bo$5bo3b2o5b2o4b2o$14b3o2bobob3o$13bo4bobo5bo$14b6ob2obobo$24b2o$16b7o$15bobobo3b3o$15bobo3b2o3bo$14b2ob2obobob2o$21b2obo$22bobo$20bobob2o$20b2o!"},
    {"p39piheptominohassler", 35, 32, 90, "9b2o$8bobo$8bo$3bob2ob2o$3b2obo$6bo$6b2o5$22b2o3b2o$22bobo2b2o$10b3o10bo$2obo6bobo$ob2o6bobo$24bo$23b2obo$24bobo$23bo$23bobo$22bo3bo$14b2o7bo2bo$14b2o8b2o$19b2o7b2o2b2o$19b2o6bo2bo$27bo4b3o$28bob2obo$29bo2$25b2o$25b2o!"},
    {"p66rpentominodiagonalflipper", 50, 50, 90, "17b2o$13b2obobo$14bobo$14bobo$13b2o3bob2ob2o$12bo3b4obobo$13b3o3bo3bo$16b4ob2o$13b2obo$12bobo2bo2b5o$12bo3bo3bo4bo$13b3o6b3o$10bo4bob4obo$4bo4bobo4b6o$4b3o2bobo5b4o$7bobob2o$4b2obobo2bo$4bo4bobo$5b3obobo14bo$2o2b2obobobo12b2ob2o$o4bobobobo12bo2bo$b3obobo4bo12b2o$6bo2bob2o17b3o$b4obob2obo$bo2bobobo2bo3bobo14bobo4b2o3bo$5bo3b2o4bobo14bobo3bo2bobobo2bo$38bob2obob4o$17b3o17b2obo2bo$23b2o12bo4bobob3o$22bo2bo12bobobobo4bo$21b2ob2o12bobobob2o2b2o$23bo14bobob3o$38bobo4bo$37bo2bobob2o$37b2obobo$29b4o5bobo2b3o$28b6o4bobo4bo$27bob4obo4bo$25b3o6b3o$24bo4bo3bo3bo$25b5o2bo2bobo$33bob2o$27b2ob4o$26bo3bo3b3o$26bobob4o3bo$25b2ob2obo3b2o$33bobo$33bobo$31bobob2o$31b2o!"},
    {"p45singlelumpsofmuckhassler2", 39, 40, 90, "9b3o$9b3o$10bo$10bo$10bo$9bobo3$9bobo11b2o$10bo10bo4bo$10bo9bo6bo$10bo8bo8bo$9b3o7bo8bo$9b3o7bo8bo$20bo6bo$21bo4bo$23b2o$31b8o$17b3o11bob4obo$17bo2b2o9b8o$8o9b2o2bo$ob4obo11b3o$8o$14b2o$12bo4bo$11bo6bo$10bo8bo7b3o$10bo8bo7b3o$10bo8bo8bo$11bo6bo9bo$12bo4bo10bo$14b2o11bobo3$27bobo$28bo$28bo$28bo$27b3o$27b3o!"},
    {"paperclipatpaperclipp2", 10, 10, 90, "b2o$o2bo$2obo$bob2o$bo$2b2o2bo$4bob3o$4bo4bo$5b3obo$7b2o!"},
    {"glidersbythedozenoriginal", 9, 5, 90, "2b2ob2o2b$bobobobob$o2bobo2bo$bobobobob$2b2ob2o!"},
    {"p43piheptominohassler", 51, 27, 90, "26bo$26b3o$10bo18bo$10b3o15b2o$13bo$12b2o25b2o$39b2o8b2o$49bo$47bobo$47b2o$44bo$18bobo23bo$18bobo23bo$18b3o9b3o$6bo23bobo$6bo23bobo$6bo$2b2o$bobo$bo$2o8b2o$10b2o25b2o$37bo$21b2o15b3o$21bo18bo$22b3o$24bo!"},
    {"boattesttubebaby", 10, 6, 90, "2o6bo$obo4bobo$bobo2bob2o$3bo2bo$3bo2bo$4b2o!"},
    {"24p10", 13, 9, 90, "7b2o4b$7bo2bo2b$3bo4bo3bo$4b2o3bob2o2$2obo3b2o4b$o3bo4bo3b$2bo2bo7b$4b2o!"},
    {"squaredancestabilization", 40, 40, 90, "12bob2o4bob2o4bob2o$12b2obo4b2obo4b2obo2$12b3o5b3o5b3o$11bo2bo4bo2bo4bo2bo$11bo7bo7bo$13bo7bo7bo$9b2o6b2o6b2o$2o11b2o6b2o6b2o$o2b2o3bo2bo4bo2bo4bo2bo4bo$bobo2bobo2bo4bo2bo4bo2bo4bo$2obo9b2o6b2o6b2o3b2o$4b2o3b2o6b2o6b2o9bob2o$7bo4bo2bo4bo2bo4bo2bobo2bobo$7bo4bo2bo4bo2bo4bo2bo3b2o2bo$9b2o6b2o6b2o11b2o$2o11b2o6b2o6b2o$o2b2o3bo2bo4bo2bo4bo2bo4bo$bobo2bobo2bo4bo2bo4bo2bo4bo$2obo9b2o6b2o6b2o3b2o$4b2o3b2o6b2o6b2o9bob2o$7bo4bo2bo4bo2bo4bo2bobo2bobo$7bo4bo2bo4bo2bo4bo2bo3b2o2bo$9b2o6b2o6b2o11b2o$2o11b2o6b2o6b2o$o2b2o3bo2bo4bo2bo4bo2bo4bo$bobo2bobo2bo4bo2bo4bo2bo4bo$2obo9b2o6b2o6b2o3b2o$4b2o3b2o6b2o6b2o9bob2o$7bo4bo2bo4bo2bo4bo2bobo2bobo$7bo4bo2bo4bo2bo4bo2bo3b2o2bo$9b2o6b2o6b2o11b2o$13b2o6b2o6b2o$10bo7bo7bo$12bo7bo7bo$9bo2bo4bo2bo4bo2bo$9b3o5b3o5b3o2$8bob2o4bob2o4bob2o$8b2obo4b2obo4b2obo!"},
    {"endemicp146", 32, 24, 90, "29bo$13bo13b3o$2o10b3o11bo$bo24b2o$bobo10bo$2b2o7bo2bo$11b3o5$4b2o$5bo$2b3o23b2o$2bo25bobo$30bo$8b2o3bo16b2o$8b2o2bobo$13b2o8b2obo$23b2ob3o$29bo$23b2ob3o$22bo2b2o$22b2o!"},
    {"p33rlomhassler", 42, 25, 90, "4b3o2bo10b2o$10bo5b2o3bo7b3o$2bob4obo6bo2bo7bo$b2o14b4o6bo4bo$5b2o21bo$4bo10b6o9b2o$4bo2bo6bo2bo2bo10bo$7bo6b2o15bo$2obo3bo23bo3b2o$ob2obo28bo2bo$5b3obo10b3o5b2o4bob2o$b3o2b2o2bo9bobo5b2o2bobo3b2o$bo3b2o12bo2bo12b2o3bo$2b2o3bobo2b2o5bobo9bo2b2o2b3o$4b2obo4b2o5b3o10bob3o$4bo2bo28bob2obo$5b2o3bo23bo3bob2o$10bo15b2o6bo$10bo10bo2bo2bo6bo2bo$10b2o9b6o10bo$13bo21b2o$9bo4bo6b4o14b2o$14bo7bo2bo6bob4obo$10b3o7bo3b2o5bo$20b2o10bo2b3o!"},
    {"lwsshammeredintomwss", 20, 6, 90, "o2bo$4bo3b2o$o3bo2b3o5b4o$b4o2b2obo4bo3bo$8b3o4bo$9bo6bo2bo!"},
    {"92p156", 42, 42, 90, "20b2o$20b2o4$8b2o22b2o$9bo12b2o8bo$9bobo10bo7bobo$5bo4b2o10bo7b2o4bo$5b3o15bo10b3o$8bo24bo$7b2o24b2o7$32bo2bo$33b3o$2o38b2o$2o38b2o$6b3o$6bo2bo7$7b2o24b2o$8bo24bo$5b3o10bo15b3o$5bo4b2o7bo10b2o4bo$9bobo7bo10bobo$9bo8b2o12bo$8b2o22b2o4$20b2o$20b2o!"},
    {"p6piheptominohassler", 39, 39, 90, "23b2o$19b2obobo$20bobo$20bob2o$19b2obobob2ob2o$18bo3b2o3bobo$19b3o3bobobo$10bo11b7o$4bo4bobo7b2obo$4b3o2bobo6bob2o3b6o$7bobob2o5bo3b2o7bo$4b4obo3bo5b3o6b3o$4bo2bobo3bo7bo6bo$6b2obo3bo8b6o$2o2bo2bo5bo$o2bobobo2bo2bo2b2o$b5ob2obo2bo2b5ob2o$6bo2bob2o5bobob2o$b4obob2obo4b2o3b2o5b2o3bo$bo2bobobo2bo4bo5bo4bo2bobobo2bo$5bo3b2o5b2o3b2o4bob2obob4o$15b2obobo5b2obo2bo$15b2ob5o2bo2bob2ob5o$21b2o2bo2bo2bobobo2bo$25bo5bo2bo2b2o$11b6o8bo3bob2o$10bo6bo7bo3bobo2bo$8b3o6b3o5bo3bob4o$7bo7b2o3bo5b2obobo$8b6o3b2obo6bobo2b3o$16bob2o7bobo4bo$10b7o11bo$9bobobo3b3o$9bobo3b2o3bo$8b2ob2obobob2o$15b2obo$16bobo$14bobob2o$14b2o!"},
    {"flyon60p3h1v0dot3", 34, 33, 90, "3bo$2bobo$2bobo$2bo2$b2o$2bobo$bobo$b3o2$2bobo$2b2o$3bo$3bobo$3b2o$b3o22bobo3bo$obo22b2obobo2bo$o2bo7b3o8bo9bo$ob2o7b2o2bob2o3bo2b4o$3bo9b4o2bobo2b2o4b2o$o2bo7bo2bo3b3o5b3o$b2o7bo4bo2b2o2b2o2bo2bo$2bo3bo3bo4bo2b3obobo4b2o$3b2o2bob2o4bo2b4o5bo$3b2o4b2o4bo2b4o5bo$4bo5bo4bo2b3obobo4b2o$3b2o5bo4bo2b2o2b2o2bo2bo$2bo3bo4bo2bo3b3o5b3o$b2ob2o7b4o2bobo2b2o4b2o$2bo8b2o2bob2o3bo2b4o$2b2o7b3o8bo9bo$3bo21b2obobo2bo$4bo21bobo3bo!"},
    {"p45honeyfarmhassler2", 49, 47, 90, "27bo$26bobo3$26b3o$26b3o$27bo3$27bo$26b3o$26b3o3$26bobo$27bo2$28b3o$27bob2o$27bo3bo9b6o$23bo4b3o9bo6bo$22bo2bo2b3o8bo8bo$23bobo14bo6bo$2b6o33b6o$bo6bo14bobo$o8bo8b3o2bo2bo$bo6bo9b3o4bo$2b6o9bo3bo$18b2obo$18b3o2$21bo$20bobo3$20b3o$20b3o$21bo3$21bo$20b3o$20b3o3$20bobo$21bo!"},
    {"p60rpentominohassler2", 43, 23, 90, "7b2o6b2o9b2o6b2o$5bo4bo2bo4bo5bo4bo2bo4bo$5bo4bo2bo4bo5bo4bo2bo4bo$5bo4bo2bo4bo5bo4bo2bo4bo$7b2o6b2o9b2o6b2o6$bo2bob2obo2bo5bo6bo4bo2bob2obo2bo$2o2bo4bo2b2o3b3o3b3o3b2o2bo4bo2b2o$bo2bob2obo2bo4bo6bo5bo2bob2obo2bo6$7b2o6b2o9b2o6b2o$5bo4bo2bo4bo5bo4bo2bo4bo$5bo4bo2bo4bo5bo4bo2bo4bo$5bo4bo2bo4bo5bo4bo2bo4bo$7b2o6b2o9b2o6b2o!"},
    {"brain", 17, 11, 90, "b3o9b3ob$obob2o5b2obobo$obobo7bobobo$bob2ob2ob2ob2obob$5bobobobo5b$3bobobobobobo3b$2b2obobobobob2o2b$2b3o2bobo2b3o2b$2b2o2bo3bo2b2o2b$bo4b2ob2o4bob$bo13bo!"},
    {"p70rpentominohassler", 48, 43, 90, "29b3o$28b4o$21b2o4b2o3b4o$21b2o3b2o2b2ob3o$11b2o3b2o10b4o$10bo7bo$13bobo$11b2o3b2o$28b4o$21b2o3b2o2b2ob3o$21b2o4b2o3b4o$28b4o$29b3o$5b2o$5bo$6b3o4b2o$8bo3bo2bo24b2o$11b2ob2o24bobob2obo$13bo28bobob2o$7b2o33bobo$6bo2bo33b2o$7b2o30b2o$3b2o33bo2bo$3bobo33b2o$2obobo28bo$ob2obobo24b2ob2o$6b2o24bo2bo3bo$33b2o4b3o$42bo$41b2o$16b3o$16b4o$12b4o3b2o4b2o$12b3ob2o2b2o3b2o$16b4o$30b2o3b2o$32bobo$29bo7bo$16b4o10b2o3b2o$12b3ob2o2b2o3b2o$12b4o3b2o4b2o$16b4o$16b3o!"},
    {"p16piheptominohassler4", 19, 25, 90, "16bo$15bobo$14bo3bo$13bo3bo$12bo3bo$11bo3bo$12bobo$13bo4$10b2o$10bobo$11b2o3$8b3o$2o5bo3bo$2o5b2ob2o2$13b2o$4bo8bo$3b2o9b3o$3b2o11bo$3bo!"},
    {"36p3h1v0.2", 13, 12, 90, "4bo$3b4o$2bo3b2ob2o$2bo3bo2b2o$o7bo2bo$o$2bob2o$4b2o$4b2o4b2o$7b2ob2o$7b2o3bo$7b2o!"},
    {"p40piheptominohassler2", 32, 47, 90, "10b4o$6bo2bo4bo2bo$6b4o4b4o2$8b3o2b3o$7bo2bo2bo2bo$7b4o2b4o$10bo2bo$7b4o2b4o$6bo10bo$7b3o4b3o$9bo4bo$o9b4o$3o$3bo$2b2o5$10b3o$9bo3bo$9b2ob2o2$18b2ob2o$18bo3bo$19b3o5$28b2o$28bo$29b3o$18b4o9bo$17bo4bo$15b3o4b3o$14bo10bo$15b4o2b4o$18bo2bo$15b4o2b4o$15bo2bo2bo2bo$16b3o2b3o2$14b4o4b4o$14bo2bo4bo2bo$18b4o!"},
    {"p14biblockhassleroverclocked", 26, 38, 90, "16b2o$12b2o6b2o$11bo10bo$11bobo6bobo$9b3obobo2bobob3o$8bo4b2ob2ob2o4bo$9b3obo6bob3o$11bo4b2o4bo$12bo3b2o3bo$13bo6bo$14b6o$11bo2b6o2bo$9b3o2b2o2b2o2b3o$8bo5b2o2b2o5bo$9b3o2b2o2b2o2b3o$11bo2b6o2bo$14b6o$13bo6bo$12bo3b2o3bo$11bo4b2o4bo$9b3obo6bob3o$8bo4b2ob2ob2o4bo$9b3obobo2bobob3o$11bobo6bobo$11bo10bo$12b2o6b2o$16b2o$2b2o5b2o$2b2o5b2o4bo$15b2o2$2b2o5b2o4b2o$bo2bo3bo2bo3bo$bo3bobo3bo$bo3bobo3bo$o2bobobobo2bo$bobobobobobo$4bo3bo!"},
    {"255p132", 46, 46, 90, "32bo$30b3o$29bo$24b2o4bo$7bo2b2o12b2o5bo$7b4o6bo9b3obo$12b2obobobo5bobob2o$9b2ob3o4bo5bob2o11b2o$9bo9bo20bo$10b3o3b2o9bo9b2obo$12bo13b3o7bobob2o$16bo19bobo2bo$13b3o19b2o3bo$2o32bo2b2o$bo2b2o22bo4b4obo$bobo2bo20bobo4b3o$2bob2obo21bo5b2o2b2o$4bo2b4o12b2o2bo$5bob5o11b3o11bo2bo$4bo3b3o13b2o12bo$3b3o32bo$3b3o21b3o$27b3o$26bobo12bo$26b2o13bo$7bo31bobo$7bo27bo2b2obo$5bo2bo24b3o2b2o$10bo24bo$5b2o3bo28b2o2bo$11b2o26bo2bobo$7bo3b3o26b2o2bo$11bo18b2o12b2o$5b3ob2o$4bo2bobo7b3o12bo$4b2obobo19b3obo$5bob2o7bo3bo7bo4b3o$5bo20bo5bo3bo$4b2o10bo2bo6bo5b5o$15bo2b2o6bobobo2bo$14bobobo2bo6bo4bob4o$14bob3o3bo11b2o2bo$15bobobobo$16bo$13b3o$13bo!"},
    {"p128centuryhassler", 58, 47, 90, "28bo$28b3o$31bo$30b2o$43b2o$43b2o2$17b2o31bo$17b2o24b2o4b3o$42bobo3b3obo$42bo6bo3bo$42bo2bo4bo3bo$17b3o31bob3o$16bo3bo22bo2bo5b3o$15bo5bo22bobo6bo$16b2ob2o24bo$27b2o$10b2o$12bo2$21b2o23b2o2bobo$2o17b2o2bo22b2o2bo$2o2b2o12bo4bo12b3o11bo2bo$5b2o11bo3bo12bo3bo11b2o$4bo2bo11b3o12bo4bo12b2o2b2o$7bo2b2o22bo2b2o17b2o$5bobo2b2o23b2o2$45bo$46b2o$29b2o$12bo24b2ob2o$4bo6bobo22bo5bo$3b3o5bo2bo22bo3bo$2b3obo31b3o$3bo3bo4bo2bo$4bo3bo6bo$5bob3o3bobo$6b3o4b2o24b2o$7bo31b2o2$13b2o$13b2o$26b2o$26bo$27b3o$29bo!"},
    {"55p10variant", 23, 10, 90, "7bo7bo$5bo3bo3bo3bo2$b2obo5bobo5bob2o$bob2ob2o2bobo2b2ob2obo$6bo3bobo3bo$2b2ob2obobobobob2ob2o$2bo3bob2o3b2obo3bo$obo3bo9bo3bobo$2o3b2o9b2o3b2o!"},
    {"66p10h4v0", 15, 20, 90, "4bo5bo$3b3o3b3o$2bo2bo3bo2bo$b3o7b3o$2bobo5bobo$4b2o3b2o$o4bo3bo4bo$5bo3bo$2o3bo3bo3b2o$2bo2bo3bo2bo$4bo5bo2$6b3o$4b2o3b2o$3bo3bo$8b2o2bo$5bo3bo$4b2o3bo3bo$4bo$5bo5b2o!"},
    {"cousins", 13, 7, 90, "5bob2o4b$3b3obobo3b$obo6bo3b$2ob2ob2obob2o$3bobo4bobo$3bobob3o3b$4b2obo!"},
    {"uninterestingp24", 26, 15, 90, "15bo5bo$15bo5bo$15b2o3b2o2$3bo7b3o2b2ob2o2b3o$2b2o9bobobobobobo$bob2o10b2o3b2o$3o2bo$2bobobo8b2o3b2o$3bobobo5bobobobobobo$4bo2b3ob3o2b2ob2o2b3o$5b2obo$6b2o7b2o3b2o$6bo8bo5bo$15bo5bo!"},
    {"fx119suppressed", 27, 38, 90, "20bo$18b3o$17bo$17b2o$2o19b2o$bo19b2o$bobo$2b2o$23bo$22bobo$23bo$24b3o$26bo2$2bo$2bobo$2b3o$4bo18b2o$23b2o11$11b2o11bo$6b2o3b2o9b3o$6b2o14bo$22bo2$5b2o$6bo4b2o$3b3o5b2o$3bo!"},
    {"2fumaroles", 15, 12, 90, "2o13b$o2b2o4bo5b$b2ob2o3bo5b$4b2o3bo5b$4b2o9b$b2ob2o4b2o3b$o2b2o3bo4bob$2o6bo4bob$8bo4bob$9bo2bo2b$7bobo2bobo$7b2o4b2o!"},
    {"dove", 5, 4, 90, "2b2o$bo2bo$o2bo$3o!"},
    {"prepulsarshuttle22", 24, 19, 90, "b2o18b2o$o2bo2b2o8b2o2bo2bo$b2o2bobo8bobo2b2o$3b2o14b2o$3bo16bo$2obo8b3o5bob2o$o2bob2o5bobob3obo2bo$2b2ob2o5b3ob3ob2o4$2b2ob2o5b3ob3ob2o$o2bob2o5bobob3obo2bo$2obo8b3o5bob2o$3bo16bo$3b2o14b2o$b2o2bobo8bobo2b2o$o2bo2b2o8b2o2bo2bo$b2o18b2o!"},
    {"cislightweightemulator", 14, 6, 90, "2b2obo2bob2o$2bo8bo$3b2o4b2o$3o2b4o2b3o$o2bo6bo2bo$b2o8b2o!"},
    {"figureeighton30p25", 29, 20, 90, "18b2o$18bo$16bobo$12bo3b2o$10b2o$10b2o$7bo3bo3bo5b2o$5b3o3bo3bobo$5b3o3b2o6bo3bo$4b3o4b2o6bo4bo$7b2o4b3o5bobobo$7b2o3b3o7bobobo$2bobo3bo3b3o8bo4bo$4bo3bo3bo11bo3bo$8b2o$8b2o15b2o$2b2o3bo$bobo$bo$2o!"},
    {"p30honeyfarmhassler11", 27, 17, 90, "2o9bo$o2b2o5bobo$b2obo4b2ob2o$5bo4bobo$5bo5bo$b2obo$o2b2o8bo5bo$2o8b3obo3bob3o$9bobo3bobo3bobo$7b3o3bobobobo3b3o$6bo4bo3bobo3bo4bo$7b5obobobobob5o$12b2obobob2o$9b2o5bo5b2o$9bo13bo$11bo9bo$10b2o9b2o!"},
    {"octominoiiash", 13, 13, 90, "10bo$10bo$10bo3$6b2o$5bobo$5b2o4b2o$11b2o2$3o$7b2o$7b2o!"},
    {"hrx74b", 14, 24, 90, "4b2o$4b2o2$4bo$3b2o$b2o2bo$bobo$bo3$2o$2o3b2o$5b2o8$4bo$4bobo$4b3o5b2o$6bo5b2o!"},
    {"unixonmerzenichsp31", 24, 28, 90, "8bo6bo$7b4o2b4o$2o4bo3bo2bo3bo4b2o$2o5bob2o2b2obo5b2o$8bo6bo6$8bo6bo$2o5bob2o2b2obo5b2o$2o4bo3bo2bo3bo4b2o$7b4o2b4o$8bo6bo6$6b2o$6b2o2b2o$4b2obo2b2o$4b3o3$5b2o$5b2o!"},
    {"cyclic_synth", 60, 42, 90, "17bo$15b2o$16b2o$11bobo$12b2o$12bo$25bobo$25b2o$26bo3$3bo$4b2o$3b2o22b3o24b2o$27bo25bo2bo$bo26bo24b2obo$b2o48b2obo2b2o$obo47bob2o5bo$50bo5b2obo$51b2o2bob2o$53bob2o$40bo12bo2bo$39b2o13b2o$39bobo2$6b2o$7b2o$6bo6b2o$13bobo$13bo10$22b2o$21b2o$23bo!"},
    {"turtle", 12, 10, 90, "b3o7bo$b2o2bob2ob2o$3b3o4bob$bo2bobo3bob$o4bo4bob$o4bo4bob$bo2bobo3bob$3b3o4bob$b2o2bob2ob2o$b3o7bo!"},
    {"p68lumpsofmuckhassler", 41, 37, 90, "25b2o$26bobo$18b2o3bo5bo$18b2o3b2o3bo2$24bobo$7bo11b2o4bo$6bobo9bo2bo$7bo10bobo$19bo3$35b2o$35b2o2$16b3o$9b2o3b2o2bo$2o6bo5bo2b2o$2o12b3o7b3o12b2o$22b2o2bo5bo6b2o$22bo2b2o3b2o$22b3o2$4b2o$4b2o3$21bo$20bobo10bo$19bo2bo9bobo$15bo4b2o11bo$14bobo2$12bo3b2o3b2o$11bo5bo3b2o$12bobo$14b2o!"},
    {"p82rpentominohassler", 49, 32, 90, "32bo$32bo$32bo2$45bo$44bobo$14b2o29bo$15bo$15bobo$16b2o28bo$4bo40bobo$3bobo28b2o8bobo$3bobo27b2o9b2o$b3ob2o27bo$o$b3ob2o35b2obo$3bob2o35b2ob3o$48bo$14bo27b2ob3o$3b2o9b2o27bobo$2bobo8b2o28bobo$bobo40bo$2bo28b2o$31bobo$33bo$3bo29b2o$2bobo$3bo2$16bo$16bo$16bo!"},
    {"simkinglidergun_synth", 39, 33, 90, "24bo$22b2o$23b2o10$o$b2o2bo$2o3b2o$4bobo27bo$34bobo$34b2o2$b2o17bo8bo$obo18b2o5bo$2bo17b2o6b3o6$28b2o$27bobo$29bo$37bo$36b2o$36bobo!"},
    {"bheptomino", 4, 3, 90, "ob2o$3ob$bo!"},
    {"gardenofeden5x45", 45, 5, 90, "2obobo2bob3obo2b3ob7o2b6o2bobobobo$b2obob2obobobobobob3obobobobobobob3obobobo$2b2ob2o2b4o2b6o2b6o2b5ob5obo$b2obob2obobobobobob3obobobobobobob3obobobo$2obobo2bob3obo2b3ob7o2b6o2bobobobo!"},
    {"p42rpentominohassler2", 47, 29, 90, "13b2o$13b2o$13b2o24b2o4b2o$13bo24bo2bo2bobo$12bobo23b2obo2bo$13bobob3o5bo12bo2bo2bobo$14bob4o3b3o14bo4b2o$2o4b2o7bo6bo11bob2o$obo2bo2bo13b2o11b2o$2bo2bob2o26bo$obo2bo2bo27bobo$2o4bo28bo3bo$9b2obo13bo8bo3bo$10b2o14b3o7bobo$11bo7bo7bo7bo$8bobo7b3o14b2o$7bo3bo8bo13bob2o$7bo3bo28bo4b2o$8bobo27bo2bo2bobo$11bo26b2obo2bo$10b2o11b2o13bo2bo2bobo$9b2obo11bo6bo7b2o4b2o$2o4bo14b3o3b4obo$obo2bo2bo12bo5b3obobo$2bo2bob2o23bobo$obo2bo2bo24bo$2o4b2o24b2o$32b2o$32b2o!"},
    {"nw31periodquadrupler", 44, 29, 90, "19bo$19b3o$22bo$11b2o8b2o$12bo$12bobo$b2o10b2o$2bo$bo$b2o3$42b2o$42b2o2$o3b2o$2o2b2o$b2o$2o9$32b2o$32b2o!"},
    {"moldon86p118", 45, 48, 90, "30bo$30bobo$29bobo$31bo3$28bo$27bobo$27bobo$28bo6$7b2o8bo$7bo8bobo13b2o$5bobo2b3o4bo12bo2bo$4bobo4b3o16bobo9b2o$2o3bo24b3o8bo2bo$2o40bobo$40b2obo$40b3o$40b2o4$39b2o$8b3o24bo3b2o$8bobo16b3o4bobo$7bo2bo12bo4b3o2bobo$7b2o13bobo8bo$23bo8b2o6$12bo$11bobo$11bobo$12bo3$9bo$9bobo$8bobo$10bo!"},
    {"champagneglass", 15, 12, 90, "3b2o5b2o3b$3bo7bo3b$2obo7bob2o$o2b2o5b2o2bo$b2o6bo2b2ob$3b3o4b2o3b$3bo4bo2bo3b$4b7o4b2$6b3o6b$6bo2bo5b$8b2o!"},
    {"americandream", 26, 13, 90, "21bo$20bo$2b3ob3obobobobob2obobo$2bob3o2bobobob4obo$3b2o2b2obob3obob2ob3o$2b2o2bo2bobobo4bo2bo2b2o$3b8obob8ob2o$2b2obob3obobobo2b2obo2bo$2bobo2bobo2b5ob2o2bo$3bob2o2bobobo2b3o2bo$6bobob3obobob2o2bo$9b2obob3obob2o$12b3o!"},
    {"tarantula", 25, 9, 90, "4bo15bo$3b3o13b3o$9b3ob3o$bo6bobo3bobo6bo$obobo3bo7bo3bobobo$3bob2o2b3ob3o2b2obo$o23bo$2o4b2o9b2o4b2o$2o4b2o9b2o4b2o!"},
    {"undecapole", 14, 14, 90, "12b2o$11bobo2$9bobo2$7bobo2$5bobo2$3bobo2$bobo$o$2o!"},
    {"70p2h1v0.1", 12, 21, 90, "o$4o$2b2o$5bo$6o$6bobo$obob6o$ob2o5b2o$4b2o4b2o$5o4b2o2$5o4b2o$4b2o4b2o$ob2o5b2o$obob6o$6bobo$6o$5bo$2b2o$4o$o!"},
    {"p60piheptominohassler", 52, 29, 90, "26b2o3b2o$26bo4bo$27b3obo$29bob2o$3b2o8bo$2b4o7b3o$bobo2bo9bo$b2o2bobo7b2o$6bobo36b2o$8b2o34bobo$7b3o21b2ob2o8b2o$6bobo22bo3bo12b2o$6b2o24b3o13bobo$50bo$2o48b2o$bo$bobo13b3o24b2o$2b2o12bo3bo22bobo$6b2o8b2ob2o21b3o$5bobo34b2o$5b2o36bobo$35b2o7bobo2b2o$35bo9bo2bobo$36b3o7b4o$38bo8b2o$19b2obo$20bob3o$20bo4bo$19b2o3b2o!"},
    {"p45piheptominohassler2", 25, 29, 90, "5b4o$4b6o$3b8o$2b2o6b2o$3b8o$4b6o$5b4o$14b2o6b2o$13bo2bo4bo2bo$b2o10bo2bo4bo2bo$bobo9bo2bo4bo2bo$2bo11b2o6b2o5$5b2o$5bobo$7bo3b2o3bo2bo3b2o$5bobo3b5o4b5o$5b2o4b2o3bo2bo3b2o6$2bo4bo$2ob4ob2o$2bo4bo!"},
    {"39p3h1v0.3", 25, 11, 90, "19bo$17b3ob3o$16b2o6bo$11bo3bo2bo3b2o$10b4o$9bo3bo$7bo4bo2bo$5b3o6bo$b2ob2o3bo$b2o2bo2bo$o2bo!"},
    {"oddtesttubebaby_synth", 45, 22, 90, "12bo$10bobo$11b2o10$6bo17bo$4bobo16bo$5b2o16b3o$b2o24b3o7bo$obo11b2o11bo8bobo4b2o$2bo11bobo11bo8bobo2bobo$14bo24bo2bo$11b2o26bo2bo$10bobo27b2o$12bo!"},
    {"tnosedp4on48p31", 24, 30, 90, "7b2obo2bob2o$2o4bo2bo4bo2bo4b2o$2o5bobo4bobo5b2o$8bo6bo6$8bo6bo$2o5bobo4bobo5b2o$2o4bo2bo4bo2bo4b2o$7b2obo2bob2o8$11b3o$12bo2$11b3o$10bo3bo$9bo5bo$9bobobobo$8b2obobob2o$7bo2b2ob2o2bo$7b2o7b2o!"},
    {"p56honeyfarmhassler", 46, 46, 90, "31bob2ob2o$30b2ob2o2b2o$15b2o13bo$15b2obo18b2o$19bo10b2o5b2o$16bo13b2o$17bob2o17bo$bob2ob2o11b2o9b2o2b2ob2o$2ob2o2b2o22b2ob2obo$o$7b2o$2o5b2o$2o$8bo$2o2b2ob2o13b3o$b2ob2obo13bo3bo16b2o$20bo5bo13bob2o$20bo5bo12bo$20bo5bo15bo$16b3o2bo3bo12b2obo$15bo3bo2b3o2b3o8b2o$14bo5bo5bo3bo$14bo5bo4bo5bo$14bo5bo4bo5bo$15bo3bo5bo5bo$6b2o8b3o2b3o2bo3bo$4bob2o12bo3bo2b3o$3bo15bo5bo$6bo12bo5bo$2b2obo13bo5bo$2b2o16bo3bo13bob2ob2o$21b3o13b2ob2o2b2o$37bo$44b2o$37b2o5b2o$37b2o$45bo$8bob2ob2o22b2o2b2ob2o$7b2ob2o2b2o9b2o11b2ob2obo$7bo17b2obo$14b2o13bo$7b2o5b2o10bo$7b2o18bob2o$15bo13b2o$7b2o2b2ob2o$8b2ob2obo!"},
    {"p24piheptominohassler", 33, 26, 90, "23b3o$23b3o$23b3o$20b3o$20b3o$20b3o$3o$3o$3o$3b3o$3b3o$3b3o12b3o$12bobo3bobo$12bobo3bobo$12b3o12b3o$27b3o$27b3o$30b3o$30b3o$30b3o$10b3o$10b3o$10b3o$7b3o$7b3o$7b3o!"},
    {"bouncerr1", 27, 46, 90, "25bo$24bo$24b3o3$3b2o$3bo$5bo$4b4o$3bo4bo$3b5obo$b2o3bo2bo$o2b3obob2o9b2o$2obobobo8b2o2b2o$3bo2bob2o2b2obobo$3b2obobo7bo$5bobob2o$5bobobo8b2o$6bo2bo8bo$7b2o10b3o$21bo5$25bo$24bo$24b3o4$3b2o$3bo$5bo$4b4o$3bo4bo$3b5obo$b2o3bo2bo10b2o$o2b3obob2o5b2o2b2o$2obobobo7bobo$3bo2bob2o2b2o2bo$3b2obobo$5bobob2o7b2o$5bobobo8bo$6bo2bo9b3o$7b2o12bo!"},
    {"p48rpentominohassler2", 37, 23, 90, "4b2o$4b2o12bo$16b3o$2b6o7bo$bo6bo6b2o14b2o$b2o3b2o23bobo$5bo22b2obobo$17bo10bobobo$4b3o8b2ob2o10bo$4b3o8bo2bo11b2o$3ob3o9b2o12b3o$4b3o23b3o$4b3o12b2o9b3ob3o$5b2o11bo2bo8b3o$6bo10b2ob2o8b3o$4bobobo10bo$3bobob2o22bo$3bobo23b2o3b2o$4b2o14b2o6bo6bo$21bo7b6o$18b3o$18bo12b2o$31b2o!"},
    {"p12cloverleafhassler", 49, 49, 90, "10b2obo21bob2o$14bo3bo11bo3bo$10bo7b2o9b2o7bo$11b2ob2o2bo11bo2b2ob2o$15bo2b2ob2o3b2ob2o2bo$14b2o7bobo7b2o$15bo3bo9bo3bo$20bob2ob2obo3$obo43bobo$o2bo17b3ob3o17bo2bo$3bo41bo$o21bo3bo21bo$bobobo16bo3bo16bobobo$3b4o14b3ob3o14b4o3$b4o17bo3bo17b4o$2bobobo14bobobobo14bobobo$7bo13bobobobo13bo$4bo6bo3bo3b2o2bobo2b2o3bo3bo6bo$4bo2bo3bob3o2bo4bobo4bo2b3obo3bo2bo$5bobo3bo3bo3b4o3b4o3bo3bo3bobo2$5bobo3bo3bo3b4o3b4o3bo3bo3bobo$4bo2bo3bob3o2bo4bobo4bo2b3obo3bo2bo$4bo6bo3bo3b2o2bobo2b2o3bo3bo6bo$7bo13bobobobo13bo$2bobobo14bobobobo14bobobo$b4o17bo3bo17b4o3$3b4o14b3ob3o14b4o$bobobo16bo3bo16bobobo$o21bo3bo21bo$3bo41bo$o2bo17b3ob3o17bo2bo$obo43bobo3$20bob2ob2obo$15bo3bo9bo3bo$14b2o7bobo7b2o$15bo2b2ob2o3b2ob2o2bo$11b2ob2o2bo11bo2b2ob2o$10bo7b2o9b2o7bo$14bo3bo11bo3bo$10b2obo21bob2o!"},
    {"interchange", 14, 7, 90, "2b3o4b3o2b2$o12bo$o12bo$o12bo2$2b3o4b3o!"},
    {"p64rpentominohassler3", 46, 34, 90, "39b2o$37bob2o$36bo$10bo28bo$9bobo23b2obo$8bo3bo22b2o5b3o$9bo3bo$10bo3bo26b2o2bo$11bo3bo29bo$12bobo25bo2bobo$13bo6bo20bo$18b2ob2o18bo$19bo2bo$20b2o20bo$40bobo$41bobo$41bo$4bo$2bobo$3bobo$3bo20b2o$23bo2bo$4bo18b2ob2o$4bo20bo6bo$obo2bo25bobo$o29bo3bo$o2b2o26bo3bo$32bo3bo$b3o5b2o22bo3bo$7bob2o23bobo$6bo28bo$9bo$5b2obo$5b2o!"},
    {"p48piheptominohassler11", 44, 32, 90, "23bo$21b3o$20bo$20b2o4$34bo$32b3o$31bo$31b2o2$39bobo$12b2ob2o21bo$b2o9bo3bo22bo2bo$o2bo9b3o23bobobo$obobo23b3o9bo2bo$bo2bo22bo3bo9b2o$5bo21b2ob2o$2bobo2$11b2o$12bo$9b3o$9bo4$22b2o$23bo$20b3o$20bo!"},
    {"p26twopondandtwoblockreaction", 32, 40, 90, "20bobobobo$19bob2ob2obo$17b3o7b3o$16bo4b2ob2o4bo$16bo2b2obobob2o2bo$15b2obobobobobobob2o$16bobobo5bobobo$16bobo2bo3bo2bobo$17bo4b3o4bo5$22b3o$12b2o$12b2o7bo3bo$21bo3bo$3bo$3b3o6b2o4b2o2bo3bo$6bo4bo2bo2bo2bo5bo$5bo5bo2bo2bo2bo4bo$5bo3bo2b2o4b2o6b3o$28bo$6bo3bo$6bo3bo7b2o$18b2o$7b3o5$2bo4b3o4bo$bobo2bo3bo2bobo$bobobo5bobobo$2obobobobobobob2o$bo2b2obobob2o2bo$bo4b2ob2o4bo$2b3o7b3o$4bob2ob2obo$5bobobobo!"},
    {"21p4.1", 12, 7, 90, "5bo$5bobo$4bo$2b3o3bo$6bob3o$o2b2o4bobo$2o8b2o!"},
    {"p6shuttle", 14, 14, 90, "o$3o$3bo$2b2o2$6bo$5b4o$6bo2bo$7b3o2$10b2o$10bo$11b3o$13bo!"},
    {"p10sandwichhasslerandhalfmiddleweightsparker", 40, 31, 90, "12bo7bo6bo$11bobo8bo3bobo$b2o4b3obo5bo4bo5bob3o4b2o$bo2bo10b2o6b2o10bo2bo$2b4o4b2o3b2o6b2o3b2o4b4o$5bobob3o5bo4bo5b3obobo$2b5obo8bo13bob5o$2bo3bo4b2o6bo7b2o4bo3bo$5b2obob3o14b3obob2o$5bobobobo16bobobobo$6bo2bo20bo2bo$2o7b2o18b2o7b2o$o2bobo2b2o20b2o2bobo2bo$b2ob2o3bo20bo3b2ob2o$2bo3b2o24b2o3bo$o2b4o26b4o2bo$2obo3bobo20bobo3bob2o$bobo2b2o24b2o2bobo$o2b2ob2o24b2ob2o2bo$obo2bo3bo20bo3bo2bobo$bobob4obo18bob4obobo$3bo6bo18bo6bo$3bo3b2ob2o16b2ob2o3bo$b2ob2obobo20bobob2ob2o$2bobo2bobo20bobo2bobo$2bo4bob2o18b2obo4bo$obo2bo2bo2bo16bo2bo2bo2bobo$2ob2ob2o2b2o16b2o2b2ob2ob2o$3bobo28bobo$3bobo28bobo$4bo30bo!"},
    {"beacononlongbookendisomers", 16, 19, 90, "3b2o9b2o$4bo10bo$bo10bo$b2o9b2o2$b4o5b4o$o3bo4bo3bo$2o7b2o4$3b2o9b2o$4bo10bo$bo10bo$b2o9b2o2$b4o5b4o$bo3bo4bo3bo$4b2o7b2o!"},
    {"cisboatuponcandlefrobra", 5, 11, 90, "bo$obo$2o2$4o$o3bo$3bo$3bo$2bo$bobo$2bo!"},
    {"bulletheptomino", 3, 3, 90, "bob$3o$3o!"},
    {"perkinsgtoh", 24, 14, 90, "10bo9bo$10bobo5b2o$10b2o7b2o3$21bo$21bo$3bob2o3b2o9b3o$b3ob2o3b2o11bo$o$b3ob2o$3bobo$3bobo$4bo!"},
    {"simkinsp60withmazings", 33, 35, 90, "16bo$15bobo2$13bo3b2o$12bo5bo$13bobo$15b2o4$10bo$2o3bo4b2o$2o2b2o5b2o$5b2o4bo$6bo3bo6$22bo3bo$21bo4b2o$20b2o5b2o2b2o$21b2o4bo3b2o$22bo4$16b2o$17bobo$14bo5bo$14b2o3bo2$15bobo$16bo!"},
    {"387p132pattern", 50, 50, 90, "15b2o$11b2obobo$12bobo19bo$12bo2bo16b3o$11b2obobob2ob2o8bo$10bo3b2o3bobo4b2o4bo$11b3o5bobo4b2o5bo$14b5obo8b3obo$11b2obo2bo9bobob2o$10bobob2o2b5o4bob2o$10bo3bo3bo4bo15b2o3bo$11b3ob2obob3o6bo8bo2bobobo2bo$13bo6bo7b3o7bob2obob4o$37b2obo2bo$14bo4bo17bo4bob2ob2o$2b2o12b2o19b2o3bobobo2bo$3bo2b2o22bo6b2obobo2bo2b2o$3bobo2bo20bobo5b2obobo$4bob2obo21bo5b2obobo2bo$6bo2b4o12b2o2bo7bo2bo2b3o$7bob5o11b3o9b2obobo$6bo3b3o13b2o10bobo2b3o$5b3o30bobo4bo$5b3o21b3o7bo$29b3o$28bobo12bo$10bo17b2o13bo$4bo4bobo29bobo$4b3o2bobo25bo2b2obo$7bobob2o22b3o2b2o$4b3o2bo2bo24bo$4bo2bobob2o28b2o2bo$7bobob2o28bo2bobo$2o2bo2bobob2o29b2o2bo$o2bobobo3b2o19b2o12b2o$b2ob2obo4bo17bo4bo$6bo2bob2o6b3o$b4obob2obo17bo6bo$bo2bobobo2bo6bo3bo4b3obob2ob3o$5bo3b2o15bo4bo3bo3bo$18bo2bo5b5o2b2obobo$17bo2b2o10bo2bob2o$16bobobo2bo5bob5o$16bob3o3bo3bobo5b3o$17bobobobo4bobo3b2o3bo$18bo8b2ob2obobob2o$15b3o16bo2bo$15bo19bobo$33bobob2o$33b2o!"},
    {"gabrielsp138variant", 29, 29, 90, "5b2o$5b2o3$12b3o$11bo2bo12b2o$11bo2bo12b2o$11b2o4$21b3o$21bo2bo$24bo$4b3o15b3o$4bo$4bo2bo$5b3o4$16b2o$2o12bo2bo$2o12bo2bo$14b3o3$22b2o$22b2o!"},
    {"cisbeacononanvil", 7, 9, 90, "3b2o$4bo$bo$b2o2$b4o$o4bo$b3obo$3bob2o!"},
    {"p18biblockhassler", 15, 20, 90, "4bo$4obo$3obobo$5bobo$6bo$5b2o$5b2o3bo$5b2o2bobob2o$13b2o3$7bo2bo$7bo$6bo4bo$5bobo2b2o$3b2obo3$3bo2bo$5b2o!"},
    {"34p14shuttleon44p38", 29, 40, 90, "19b3o2$17bo5b2o$17bo4bo$17bo$26bo$19b3o2b2obo$19b2o6bo$19b2o6b2o$17b2ob2o$20bobo2$3b2o5b2o9b2o$3b2o5b2o9b2o$18b4o$19b3o$18b3o$3b2o5b2o6b3o$2bo2bo3bo2bo4bo2bo$bo3bo3bo3bo2b6o$5b2ob2o6b6o$o5bobo5bo2bo2bo$bo3bo3bo3bo4b3o$5bo3bo8b3o$2bo9bo6b3o$2bo2bo3bo2bo5b4o$3b2o5b2o9b2o$21b2o2$20bobo$17b2ob2o$19b2o6b2o$19b2o6bo$19b3o2b2obo$26bo$17bo$17bo4bo$17bo5b2o2$19b3o!"},
    {"p25honeyfarmhassler4", 28, 38, 90, "13b2o$9b2o2bo$8bo2bobo$4b2obobobob2o$4bob2obobobo$9b3o3bo$5b4obob3obo$4bo11bo$5b3obobob3o8bo$7b2obob2o8b3o$21bo$4b2o15b2o$4bobo$5bo$2o$bo$bobo$2b2o4b2o8b3o$7bo2bo7bobo$7bobo7bo2bo$7b3o8b2o4b2o$24bobo$26bo$26b2o$22bo$21bobo$5b2o15b2o$6bo$3b3o8b2obob2o$3bo8b3obobob3o$11bo11bo$11bob3obob4o$12bo3b3o$14bobobob2obo$13b2obobobob2o$14bobo2bo$14bo2b2o$13b2o!"},
    {"threequarterstrafficlightcatalyst", 9, 12, 90, "8bo$6b3o$5bo$5b2o4$o5bo$o5bo$o5bo2$2b3o!"},
    {"p21honeyfarmhassler3", 40, 26, 90, "14bo$14b3o14bobo3b2o$17bo12bo2bo2bo2bo$10b2o4b2o11bo9bo$11bo16b4o4bo2bo$11bobo4b3o5b2o3b4o3b2o$12b2o3bo3bo4bo2bo4b4o$16bo5bo3bo9bo$16bo5bo3bo2bo2bo2bo$16bo5bo4b2o3bobo$17bo3bo$18b3o3$19b3o$18bo3bo$5bobo3b2o4bo5bo$4bo2bo2bo2bo3bo5bo$3bo9bo3bo5bo$2b4o4bo2bo4bo3bo3b2o$2o3b4o3b2o5b3o4bobo$o2bo4b4o16bo$o9bo11b2o4b2o$o2bo2bo2bo12bo$b2o3bobo14b3o$25bo!"},
    {"p32lumpsofmuckhassler4", 57, 39, 90, "20b3o15b3o$20b3o14bo$20b3o14bo3bo$23b3o11bo2bobo$23b3o13bobo2bo$23b3o14bo3bo$44bo$4bo3bo32b3o$3bobobobo9bo$4b2ob2o9bobobobo12bo$19bobo3bo2b2o6bobo$22bobo3b2o7bo3b2o3b2o$5o3b5o10bo16b2o4b2o$ob4ob4obo27b2o$2obobobobob2o27b3o$bobobobobobo29b2o$2b3o3b3o20b3o7bo$3bo5bo3b2o16bo2b2o5b4o$13b4o14b2o2bo4bo3bo$13bo2bo4b3o9b3o4bo2bo$12bo3bo4bo2b2o14b4o$12b4o5b2o2bo16b2o3bo5bo$15bo7b3o20b3o3b3o$14b2o29bobobobobobo$14b3o27b2obobobobob2o$15b2o27bob4ob4obo$9b2o4b2o16bo10b5o3b5o$9b2o3b2o3bo7b2o3bobo$18bobo6b2o2bo3bobo$19bo12bobobobo9b2ob2o$37bo9bobobobo$13b3o32bo3bo$12bo$12bo3bo14b3o$12bo2bobo13b3o$14bobo2bo11b3o$15bo3bo14b3o$19bo14b3o$16b3o15b3o!"},
    {"p84lumpsofmuckhassler", 53, 49, 90, "12b2ob2o10b2ob2o$12bo3bo10bo3bo$13b3o12b3o3$13b3o12b3o$12bo2bo12bo2bo$12bob2o5b2o5b2obo$16b3ob4ob3o$13b2ob4o4b4ob2o$16b2o8b2o$18b2o4b2o$19b6o20b2o4b2o$44bo2bo2bobo$44b2obo2bo$44bo2bo2bobo$46bo4b2o$2o4b2o32bob2o$obo2bo2bo5b2o25b2o$2bo2bob2o5b2o25bo$obo2bo2bo33bobo$2o4bo34bo3bo$9b2obo8b3o4b3o10bo3bo$10b2o9bobo4bobo11bobo$11bo9bo2bo3bo2bo9bo$8bobo11bobo4bobo9b2o$7bo3bo10b3o4b3o8bob2o$7bo3bo34bo4b2o$8bobo33bo2bo2bobo$11bo25b2o5b2obo2bo$10b2o25b2o5bo2bo2bobo$9b2obo32b2o4b2o$2o4bo$obo2bo2bo$2bo2bob2o$obo2bo2bo$2o4b2o20b6o$27b2o4b2o$25b2o8b2o$22b2ob4o4b4ob2o$25b3ob4ob3o$21bob2o5b2o5b2obo$21bo2bo12bo2bo$22b3o12b3o3$22b3o12b3o$21bo3bo10bo3bo$21b2ob2o10b2ob2o!"},
    {"mwssonmwss2", 8, 9, 90, "5o$o4bo$o$bo3bo2$3bo3bo$2bo$2bo4bo$2b5o!"},
    {"heavyweightvolcanohickerson", 36, 19, 90, "9bo$8bobo$6b3obo$5bo4b2obo$5bob2o3b2o6b2o$4b2obob2o9bobo$9bob5o6bo2bob2o$2bob2ob2obo5bo4b2obob2obo$5b2o5b4o8bo4bo$o3bobo2bo3bobo4b2obob4ob2o$o3bobo2b2obob2ob2o4bobo4bobo$5b2o3b3ob2obob3obo2b3o3bo$2bob2ob2ob2o13bobo2bobob2o$11bo6bobobobo2b2obobobo$4b2obobob2o6b2obobobo3bobobo$5bob2obo2bo7bob2o2b4ob2o$5bo4bobo8bo3b2o$4b2o4b2o8b2o3bo2bo$27b2o!"},
    {"35p12h6v0", 19, 8, 90, "8b3o$8bo2bo2b3o$2b3o3bo5bo2bo$bo2bo3bo5bo$4bo3bo5bo3bo$o2bo4bo2bo2bo3bo$b2o6b2o3bo$15bobo!"},
    {"65p13.1", 25, 15, 90, "4bo15bo4b$3bobo13bobo3b$3bobo13bobo3b$b3ob2o11b2ob3ob$o23bo$b3ob2o11b2ob3ob$3bob2o11b2obo3b$10bo3bo10b$11bobo11b$10b2ob2o10b$8bo2bobo2bo8b$7bobobobobobo7b$7b2o2bobo2b2o7b$11bobo11b$12bo!"},
    {"caterer", 8, 6, 90, "2bo5b$o3b4o$o3bo3b$o7b$3bo4b$b2o!"},
    {"doubleskewbracketpulsar1", 17, 17, 90, "5bo$5bo$5bo3bo$4b2o3bo$3bobo3bo$5o4b2o$9bobo$10b5o2$2b5o$5bobo$6b2o4b5o$7bo3bobo$7bo3b2o$7bo3bo$11bo$11bo!"},
    {"griddleandblock", 6, 7, 90, "3bo2b$bobo2b$o4bo$6o2$2b2o2b$2b2o!"},
    {"p127rpentominohassler", 55, 45, 90, "41b2o$41bobo2b2o$43bo3bo$39b4ob3o$39bo2bobo$22bo19bobob3o$22b3o18b2obo2bo$25bo22b2o$15b2o7b2o$11b2obobo$12bobo$12bob2o$9b2obo$9bo2b4o$10b2o3bo$12b3o17bo$12bo17b2ob2o$10bobo17bo2bo$10b2o19b2o2$53bo$52bobo$bo51bo$obo$bo2$22b2o19b2o$21bo2bo17bobo$20b2ob2o17bo$22bo17b3o$39bo3b2o$39b4o2bo$42bob2o$39b2obo$40bobo$38bobob2o$29b2o7b2o$5b2o22bo$5bo2bob2o18b3o$6b3obobo19bo$10bobo2bo$8b3ob4o$7bo3bo$7b2o2bobo$12b2o!"},
    {"chemist13x13", 13, 13, 90, "3b2obo$3bob2o$9b2o$4b3o2bo$3bo3bobo$3bo2bo2bob2o$2ob2o3b2ob2o$2obo2bo2bo$3bobo3bo$3bo2b3o$2b2o$6b2obo$6bob2o!"},
    {"p44piheptominohassler4", 39, 40, 90, "9bo$7b3o$6bo$6b2o2$4bo$3b3o$2b5o$b3ob2o10bo12bo$2bo2bo11b3o8b3o$3b2o15bo6bo$19b2o6b2o2$22b2o14bo$21bobo12b3o$21bo13bo$5b2o14bobo11b2o$4bo2bo14b2o$3b2ob3o24bo$3b5o24b3o$4b3o24b5o$5bo24b3ob2o$15b2o14bo2bo$2b2o11bobo14b2o$3bo13bo$3o12bobo$o14b2o2$10b2o6b2o$11bo6bo15b2o$8b3o8b3o11bo2bo$8bo12bo10b2ob3o$32b5o$33b3o$34bo2$31b2o$32bo$29b3o$29bo!"},
    {"loaflipflop", 34, 34, 90, "16bo$15b3o3$15b3o2$15bobo$15bobo2$15b3o3$15b3o$16bo2$bo2bob2obo2bo15b2o$2o2bo4bo2b2o3b2o7bo4bo$bo2bob2obo2bo3bo2bo5bo6bo$16bobo5bo8bo$17bo6bo8bo$24bo8bo$25bo6bo$26bo4bo$28b2o$18b3o$17bo3bo$16bo5bo2$15bo7bo$15bo7bo2$16bo5bo$17bo3bo$18b3o!"},
    {"p40honeyfarmshuttle", 34, 26, 90, "18bo6bo$5b2o11b3o4bobo$6bo2bo4b2o5bo2bobo$3b3o3b3o3bo4b2o4bo$2bo3b3o3bo2bobo14b2o$2b2obo3b3o4b2o14bo$6b2obo20bobo$bob2obobo21b2o$b2ob2o$9bo$8bobo13bo$7bo3bo11bobo$7bo3bo10bo3bo$7bo3bo10bo3bo$8bobo11bo3bo$9bo13bobo$24bo$28b2ob2o$2b2o21bobob2obo$bobo20bob2o$bo14b2o4b3o3bob2o$2o14bobo2bo3b3o3bo$7bo4b2o4bo3b3o3b3o$7bobo2bo5b2o4bo2bo$6bobo4b3o11b2o$8bo6bo!"},
    {"transblockoncuphook", 8, 9, 90, "b2o$b2o2$b4o$o4bo$2o3bo$4bo$5b3o$7bo!"},
    {"p47lumpsofmuckhassler2", 43, 30, 90, "6b2o$5bo2bo$5b3obo12b2o$3b2o4bo12bo$3bo2bobob2obo9bo$o4b2obobob2o8b2o$5o3bo$5b4o$2b3o$2bo2b4o20bo$3b2o3bo6b3o10bobo$5b3o5b2o2bo11bo$5bo7bo2b2o18b2o$2b2obo7b3o20bo$2bob2ob2o25bobo$6bobo25b2ob2obo$6bo20b3o7bob2o$5b2o18b2o2bo7bo$13bo11bo2b2o5b3o$12bobo10b3o6bo3b2o$13bo20b4o2bo$38b3o$34b4o$34bo3b5o$19b2o8b2obobob2o4bo$19bo9bob2obobo2bo$20bo12bo4b2o$19b2o12bob3o$34bo2bo$35b2o!"},
    {"eureka", 18, 11, 90, "bo14bob$obo4bo7bobo$bo3b2ob2o6bob$7bo10b4$7bo10b$bo3b2ob2o6bob$obo4bo7bobo$bo14bo!"},
    {"overweightemulator", 17, 9, 90, "7b3o2$2b2obo5bob2o$2bo11bo$3b2o7b2o$3o2b7o2b3o$o2bo9bo2bo$b2o11b2o$7b3o!"},
    {"scrubber_with_blocks", 11, 11, 90, "4b2o$4b2o2$4b3o$3bo3bob2o$2obo3bob2o$2obo3bo$4b3o2$5b2o$5b2o!"},
    {"transqueenbeeshuttle", 22, 7, 90, "9bo12b$7bobo12b$6bobo11b2o$2o3bo2bo11b2o$2o4bobo13b$7bobo12b$9bo!"},
    {"p45pihassleron30p25", 25, 41, 90, "18b2o$17bobo$18bo4$23bo$23bo$15bo6bobo$14b2o7bo$8b2o3b2o8bo$8b2o4b2o7bo$15bo7bo$22bobo$23bo$23bo6$o$3o$3bo$2bo$2bo2bo2$6b2o$7bo$5bobo$4b2o$14b2o$12bobo$12bo$12b2o2$14bo2bo$17bo$16bo$17b3o$19bo!"},
    {"goban", 33, 32, 90, "10b2o$10bobo$13bo2b2o$11b2obo2bo$10bobob2o$11bo$21b2o$21bo$6bo5b3o4bobo$5bobo3bo3bo3b2o4bo$5b2o3bo5bo7bobo$3b2o5bo5bo7bobo$2bo2b2o3bo5bo6b2ob3o$bobo2bo4bo3bo13bo$o2b2o7b3o8b2ob3o$2o21b2obo$6bob2o21b2o$4b3ob2o8b3o7b2o2bo$3bo13bo3bo4bo2bobo$4b3ob2o6bo5bo3b2o2bo$6bobo7bo5bo5b2o$6bobo7bo5bo3b2o$7bo4b2o3bo3bo3bobo$11bobo4b3o5bo$11bo$10b2o$21bo$17b2obobo$15bo2bob2o$15b2o2bo$20bobo$21b2o!"},
    {"mathematician", 9, 11, 90, "4bo4b$3bobo3b$3bobo3b$2b2ob2o2b$o7bo$3o3b3o2$9o$o7bo$3b4o2b$3bo2b2o!"},
    {"p18lumpsofmuckhassler2", 37, 18, 90, "32b2o$33bo$31bo$7b2o20b4o$6bo2bo18bo4bo$5bobobo17bob5o$5bobob2o16bo2bo3b2o$3b2obobo9b2o6b2obob3o2bo$3bo2bob2o2b2o3bobo9bobobob2o$2obobobo9bobo3b2o2b2obo2bo$o2b3obob2o6b2o9bobob2o$b2o3bo2bo16b2obobo$3b5obo17bobobo$3bo4bo18bo2bo$4b4o20b2o$5bo$3bo$3b2o!"},
    {"pedestle", 11, 17, 90, "5bo5b$4bobo4b$bo2b2o5b$b3o7b$5b3o3b$3b2o3bo2b$2bo4bo2bo$bobobobob2o$bobo3bobob$2obobobobob$o2bo4bo2b$2bo3b2o3b$3b3o5b$7b3ob$5b2o2bob$4bobo4b$5bo!"},
    {"30p6.1", 13, 13, 90, "6b2o$ob2obobo$2obobo$4b2o2$6bo4b2o$5bo3bo2bo$5bo4b2o$6bobo$10b2o$11bo$10bo$10b2o!"},
    {"p14lumpsofmuckhassler", 41, 36, 90, "11bobo16bobo$11b2obo14bob2o$14bo2b2o6b2o2bo$11b2obobobo6bobobob2o$11bo2bobo10bobo2bo$13bo2b2o8b2o2bo$12b2ob2o4b2o4b2ob2o$13bob2o2b6o2b2obo$14b3ob8ob3o$16b2o8b2o$17bo8bo$18b8o$2b2o5b2o8b6o$2b2o5b2o10b2o9bo3bo$30b2obobob2o$28b2o3bobo3b2o$2b2o5b2o7b3o7b3o2bobo2b3o$bob2o3b2obo6bo2b2o5b3ob2ob2ob3o$3ob2ob2ob3o5b2o2bo6bob2o3b2obo$3o2bobo2b3o7b3o7b2o5b2o$2o3bobo3b2o$2b2obobob2o$4bo3bo9b2o10b2o5b2o$16b6o8b2o5b2o$15b8o$14bo8bo$13b2o8b2o$11b3ob8ob3o$10bob2o2b6o2b2obo$9b2ob2o4b2o4b2ob2o$10bo2b2o8b2o2bo$8bo2bobo10bobo2bo$8b2obobobo6bobobob2o$11bo2b2o6b2o2bo$8b2obo14bob2o$8bobo16bobo!"},
    {"90p7h1v0", 29, 25, 90, "bo25bo$obo23bobo$o2bo21bo2bo$b2o23b2o2$o27bo$bo25bo$2o25b2o$o4bo17bo4bo$4bobo15bobo$3bo21bo$4b2o17b2o$3bo21bo$4b3o15b3o2$4b2obo13bob2o$4bobobo11bobobo$6bo2b2o7b2o2bo$5bobo13bobo$7bo13bo$5b2o15b2o$9b2o7b2o$9b2obo3bob2o$10bo7bo$11b3ob3o!"},
    {"jasonsp22on30p25", 20, 42, 90, "o$3o$3bo$2b2o2$5bo$3b2ob2o2$7bo$3b2o2bo6bo$5bo6bo2b2o$12bo2$12b2ob2o$14bo$2bo$2b3o11b2o$5bo10bo$4b2o11b3o$5b3o11bo$6b3o$6b4o$9b2o$9b3o$6b2obo$6b2o6$6b2o$4bob2o$2b3o$3b2o$4b4o$5b3o$6b3o$8b2o$8bo$9b3o$11bo!"},
    {"burloaferimeter", 10, 11, 90, "4b2o4b$5bo4b$4bo5b$3bob3o2b$3bobo2bob$2obo3bobo$2obo4bob$4b4o2b2$4b2o4b$4b2o!"},
    {"rf48h", 28, 9, 90, "6bo18bo$6b2o17bo$5b2o18b3o$27bo2$b2o$o2bo$obo$bo!"},
    {"greatonoffpredecessor", 12, 12, 90, "9b2o$8bo2bo$8bo2bo$8b3o2$2b3o2$o5bo$o5bo$o5bo2$2b3o!"},
    {"p55prepulsarshuttle", 29, 37, 90, "24b2o$25bo$17b2o4bobob2o$17bo4b3obobo$14b2obo2bo5bo$15bob2o2b4obo$10b2o2bo10bo$10bo4b3o4b3o$2o2b2ob2obo6bo4bo$o2bobobobo8b4o$bobo3bo$2ob2o2b2o3$9b3o$9bobo$9b3o4$9b3o$9bobo$9b3o3$2ob2o2b2o$bobo3bo$o2bobobobo8b4o$2o2b2ob2obo6bo4bo$10bo4b3o4b3o$10b2o2bo10bo$15bob2o2b4obo$14b2obo2bo5bo$17bo4b3obobo$17b2o4bobob2o$25bo$24b2o!"},
    {"rauccisp102", 41, 27, 90, "17b2o$18bo$15b3o$15bo2$36bo2bo$36bo$35bo4bo$34bobo2b2o$32b2obo3$32bo2bo$5b2o11b3o13b2o$5b2o14b2o$5b2o10bo3b2o$6bo9bo2bob2o$5bobo7bo4bo$3obobo9b3o$4obo$4bo3$25bo$23b3o$22bo$22b2o!"},
    {"l156", 29, 47, 90, "19b2o$19bo$17b3o16$17b2o$17b2o2$8b2obo$8bob2o$26b2o$26bo$24bobo$24b2o2$9bo$9b3o$o11bo$3o8b2o14bo$3bo22bobo$2b2o23bo7$bo20b2o$bobo18bobo$b3o20bo$3bo11b2o7b2o$15bo$16b3o$18bo!"},
    {"silversp5", 11, 7, 90, "2o9b$o10b$bo2bo6b$3b2o6b$3bo3bob2o$2bo4b2obo$2b2o!"},
    {"tumbleronrichsp16", 18, 13, 90, "5b2o$4bo2bo$5bo2bo5b2o$bo6bo4bo$obo3bo2bo4bob2o$b2o3b3o6bobo2$b2o3b3o6bobo$obo3bo2bo4bob2o$bo6bo4bo$5bo2bo5b2o$4bo2bo$5b2o!"},
    {"p23rpentominohassler", 30, 31, 90, "10b2o$5b2o2bobo$5bo3bo4bo$6b3ob5o$8bo$2bo5bobob3o$2b3o4bo2bo2bo$5bo4b2o2b2o$4b2o$23bo$21b3o$12bo7bo$10b2ob2o5b2o$10bo2bo14b2o$2b2o7b2o15bo$bobo22bobo$bo15b2o7b2o$2o14bo2bo$8b2o5b2ob2o$9bo7bo$6b3o$6bo$24b2o$14b2o2b2o4bo$14bo2bo2bo4b3o$15b3obobo5bo$21bo$15b5ob3o$15bo4bo3bo$18bobo2b2o$18b2o!"},
    {"p14piheptominohassler", 57, 46, 90, "5bo$5b3o$8bo$7b2o2$10b2o$9bobo$9b2o4$8bo$8b2o9bo$5bo4bo7bobo$5bo4bo8bo26bo$10bo3b2o15b2o13b3o$2o3bo25bo17bo$5bo4bo4b4o10bobo16b2o$5bo4bo4bo3bo5b2o2b2o5bo5bo$6b2o6bo5bo4bobo8b2o3b2o8b2o$7bo7bo3bo7bo8b2o3b2o7bobo$16b3o6bobo9bo3bo8b2o$25b2o$30b2o$5b2o8bo3bo9bobo6b3o$4bobo7b2o3b2o8bo7bo3bo7bo$4b2o8b2o3b2o8bobo4bo5bo6b2o$14bo5bo5b2o2b2o5bo3bo4bo4bo$7b2o16bobo10b4o4bo4bo$7bo17bo25bo3b2o$8b3o13b2o15b2o3bo$10bo26bo8bo4bo$36bobo7bo4bo$37bo9b2o$48bo4$46b2o$45bobo$45b2o2$48b2o$48bo$49b3o$51bo!"},
    {"boattoqueenbee", 13, 8, 90, "11bo$10bo$10b3o3$2o$obo$b2o!"},
    {"charitysp16", 12, 12, 90, "4b3o3b2o$bo2b3o3b2o$obo2b2o$bo3$6b2o$4bob2o$3bo$6bo$2b2obo$2b2o!"},
    {"83p7h1v1", 26, 26, 90, "11b3o$13bo$8b2o2bo$8b2o$12b2o$11b2o$10bo2bo2$8bo2bo$7bo3bo$6bob3o$5bo$5bo13bobo2b2o$6bo13b2obobo$b2o13b2o2bo4bo$o2b2o2b2o6bo3bo$5bo2bo6bo6b2o$9b2o4bobo4b2o$2bo3bo3bo5bo$6b2o4bo2bo$bobo5bo3b2o$2o8bo$5bo4bo$7bo3bo$4b2o5bo$4bo5bo!"},
    {"p46edgeshooter", 42, 32, 90, "2o12b2o2bo4b2o2b2o$2o12bob2o6b2ob2o$15bo6bobo$15b3o4b2o2$15b3o4b2o$15bo6bobo$2o12bob2o6b2o$2o12b2o2bo4b2o7$31b3o3b3o$30bo3bobo3bo$29bo3b2ob2o3bo$29bob2o5b2obo$31bo7bo11$31b2o5b2o$31b2o5b2o!"},
    {"jasonsp11", 25, 25, 90, "8bob2ob2obo$8b2obobob2o2$8b3o3b3o$7bo3bobo3bo$7bobobobobobo$11bobo$4b2o2b3o3b3o2b2o$2obo3bo9bo3bob2o$bobobobo9bobobobo$o2bo3bo9bo3bo2bo$2o2b3o11b3o2b2o2$2o2b3o11b3o2b2o$o2bo3bo9bo3bo2bo$bobobobo9bobobobo$2obo3bo9bo3bob2o$4b2o2b3o3b3o2b2o$11bobo$7bobobobobobo$7bo3bobo3bo$8b3o3b3o2$8b2obobob2o$8bob2ob2obo!"},
    {"bunnies9", 8, 7, 90, "bo6b$2o5bo$6bob$6bob$5bo2b$4bo3b$4bo!"},
    {"p104gun", 39, 21, 90, "b2o8b2o$b2o9bo7bo$b2o9bob2o3bobo12b2o$bo11bo6bo13b3o$obo6b2o6bo16b2obo$ob2o5b2o4bo20bobo$16bo18bo2bo$36b2o$b2o$b2o$15b2o$16b2o18b2o$16bo19b2o$b2o6b3o24b2o$o2bo7bo24bo$obo25b2o5bobo$bob2o23b2o5bob2o$2b3o13bo$3b2o12bobo$18bo17b2o$36b2o!"},
    {"blockkeeper1", 47, 36, 90, "16bo$16b3o5b2o$19bo4b2o$18b2o6$32b2o$31bobo$32bo3$7b2o$8bo$8bobo$9b2o7$9bo35b2o$9bobo33b2o$9b3o$11bo3$26b2o$26b2o$2b2o$3bo$3o9b2o$o11b2o!"},
    {"p70piheptominohassler", 53, 56, 90, "17bo$12b2o3b2o$12b2o3b2o$17bo$15bo2bo$15bob3o$14b2o3bo$13bo3b2o$13b3obo$14bo2bo$15bo$14b2o3b2o$14b2o3b2o$15bo$b2o$b2o4b2o$6bob2ob2o$4b3obob4o2$4obob3o$b2ob2obo$5b2o4b2o$11b2o5b3o$17bo3bo$17b2ob2o7$31b2ob2o$31bo3bo$32b3o5b2o$40b2o4b2o$45bob2ob2o$43b3obob4o2$39b4obob3o$40b2ob2obo$44b2o4b2o$50b2o$37bo$32b2o3b2o$32b2o3b2o$37bo$35bo2bo$35bob3o$34b2o3bo$33bo3b2o$33b3obo$34bo2bo$35bo$34b2o3b2o$34b2o3b2o$35bo!"},
    {"p30honeyfarmhassler1", 29, 22, 90, "17b2o$17bobo$19bo$15b4ob2o$15bo2bobobo$20bobo$20bo2b2o$4bo14b2o4bo$4obo15b5o$3obobo14bo4b2o$5bobo16b2o2bo$6bo18bob2o$5b2o7b2ob3o5bo$5b2o7b2o8b2o$5b2o4$18b2o$18bo$19b3o$21bo!"},
    {"newf176", 50, 32, 90, "24b2o$25bo6b2o$25bobo4b2o$26b2o$22bo$22b3o$14b2o9bo$14b2o8b2o4bo$30b2o15bo$32bo14bo$31bo4b2o9b3o$36b2o11bo$2o$bo$bobo$2b2o$25b2o$27bo$25b2o2$40bo3b2o$39bobo3bo$2bo36b2o3bo$2bobo26b2ob2o7bo$2b3o27bobobo2b5obo$4bo26bo4bo2bo4bobo$31bob3o5bo2bobo$14b2o8b2o3b2o2bo6b2o3bo$14b2o2b2o5bo2bo2b2o$18bobob3o3b2o$20bobo$20b2o!"},
    {"foxandclockcatalystexamples", 33, 33, 90, "28bo$7b2o18bobo$6bo2bo16bo2bo$7b2o18b2o2$6bo4bo14bo4bo$2bobobo2bobo10bobobo2bobo$4bobo3bobo11bobo3bobo$2o8bo9b2o8bo$2bo2bo16bo2bo$4bo19bo$4bo19bo10$7b2o13bob2ob2o$8bo13b2obobo$7bo19bo$7b2o18b2o2$6bo4bo14bo4bo$2bobobo2bobo10bobobo2bobo$4bobo3bobo11bobo3bobo$2o8bo9b2o8bo$2bo2bo16bo2bo$4bo19bo$4bo19bo!"},
    {"34p7onjasonsp22", 40, 15, 90, "26b2o5bo$24bo2bo4bo$33bo2b2o$30b2obobo2bo$24bo4b2o2b2o4bo$2o23bo2bobob2o$bo24b2o2bo$bobo13b3o11bo4bo2bo$2b2o3bo8bo3bo9bo5b2o$6bob2o6bo4bo$5bo4bo6b2obo$6bo3bo8bo3b2o$7b3o13bobo$25bo$25b2o!"},
    {"lwsslwssbounce", 55, 4, 90, "o2bo16bo2bo7bo2bo16bo2bo$4bo19bo5bo19bo$o3bo15bo3bo5bo3bo15bo3bo$b4o16b4o5b4o16b4o!"},
    {"brainperturbsglider", 22, 14, 90, "b3o9b3o$obob2o5b2obobo$obobo7bobobo$bob2ob2ob2ob2obo$5bobobobo$3bobobobobobo$2b2obobobobob2o$2b3o2bobo2b3o$2b2o2bo3bo2b2o$bo4b2ob2o4bo$bo13bo$19b2o$19bobo$19bo!"},
    {"symmetricalsynapsepredecessor", 29, 7, 90, "24b3o$7b3o$b2o3bo3bo11bo5bo$o2bobo5bo10bo5bo$b2o3bo3bo11bo5bo$7b3o$24b3o!"},
    {"rephaser", 20, 13, 90, "2bo14bo$obo14bobo$b2o14b2o9$9b2o$9b2o!"},
    {"octagon2onp68centuryhassler", 31, 24, 90, "10b2o$10b2o2$10b4o$10bo2bo4$bo$b3o12bo$4bo12bo$3b2o9bo2bo$14b3o9b2o$25bo2bo$24bo4bo$23bo6bo$2b2o19bo6bo$bobo20bo4bo$bo23bo2bo$2o24b2o$19b2o$19bo$20b3o$22bo!"},
    {"p48longbunhassler", 22, 25, 90, "o7bo4bo4b2o$3o3b2o5bobo2bo2bo$3bo4b2o2bobo$2b2o3bo6bo3bo2bo$17bo2bo$17bobo$18bo2$4b3o11b2o$4b3o11b2o$3bo3bo$3bo2bo$3bo2bo$16b2o$16bobo$18bo$18b2o$13b2o$11b2o2bo$9b2o4bo$9b2obo3b2o$14bobo2bo$8bob5o3b2o$8b2obo3bo$14b2o!"},
    {"cisheavyweightemulator", 16, 7, 90, "7b2o$2b2obo4bob2o$2bo10bo$3b2o6b2o$3o2b6o2b3o$o2bo8bo2bo$b2o10b2o!"},
    {"angel_synth", 46, 15, 90, "41bo$9bo30bo$8bo31b3o$8b3o7$43b2o$43bobo$b2o40bo$obo$2bo!"},
    {"p5bouncer", 46, 48, 90, "29b2o$28bo2bo$23b2o2bob2obo$23bo3bo2bobo$24b3obo3b2o$26bo3bo2bo$27bob4o$29bo$17b2o11b3o2b2o$17bo8bob3o2bo2bo$20b2o5b2o3b2obo$19b3o5b2o5bob3o$19b3o2b2o8bo4bo$19bo4b2o7b2ob2ob3o$19b2o12bo2bobo3bo$27bo6bo5bo2bo$26bobo5b2o3b3obo$22b2o2b2o5bo2b3o4bobo$22b2o10bobobo2b2ob2o$33bo2bobo3bo$25b3o6b2o2bobobo$27bo7bobobobo$26bo8bobo2bo$36b2o3$19b2o$20b2o$19bo11$6b3o$8bo$7bo4$2o$b2o$o!"},
    {"flybydeletiontub", 33, 16, 90, "23bo$22bobo$23bo4$16b3o$3o13bo2bo$o2bo4b3o5bo11b3o$o7bo2bo4bo3bo7bo2bo$o3bo2bo3bo4bo3bo7bo$o6bobo3bo2bo11bo3bo$bo2b2o8bobo11bo3bo$b5o8bo13bo$4b2o6bo3b3o10bobo$b2o!"},
    {"p44picenturyhassler", 45, 45, 90, "20b2o10b2o$20bo12bo$22bo8bo$18b5o2bo2bo2b5o$17bo7b4o7bo$18b6o6b6o$23b8o$19b2obo2bo2bo2bob2o$19bo2bo8bo2bo2$22bo8bo$20b2o10b2o$22bo8bo4bobo$22b2o6b2o3bo$24b6o6bo2bo$24b6o6bobobo$25b4o8bo2bo$4bo33b2o$3bobo15b2o$3bobob2o13bo$2obobobo3bo10bobo$o2bobo5bo6bo4b2o$2b2obob2obob2o4b3o11b3o$5b2o6bo7bo9bo3bo$6bo7b2o4b2o9b2ob2o5bob2o$3b2ob2o6b3o24b2obo$4bobo7b3o$4bobo7b3o$3b2ob2o6b3o$6bo7b2o$5b2o6bo$2b2obob2obob2o9b2o9b2o$o2bobo5bo10bobo9bo$2obobobo3bo10bo12b3o$3bobob2o13bobo6b2o4bo$3bobo7bo9b2o6bobo$4bo7bob2o17bo$16bo16b2o$12bo2bobo$14bo2bo$15b2o$24b2o$25bo$24bo$24b2o!"},
    {"p246glidergunrelative", 42, 39, 90, "14bo$14b3o$17bo19bo$16b2o18bob4o$35bobob3o$34bobo$35bo$35b2o$35b2o$35b2o11$17b3o$16b3obo$15bo3b2o8b3o$15bob3o9b2o$16b3o$17bo4$5b2o$5bo2bo3$5bob2o$2o2bobo$o4bo18b2o$4bo19bo$bo2bo20b3o$27bo!"},
    {"unixon41p7.2", 18, 18, 90, "bo2bo13b$4bo13b$o4bo12b$2o2bobo11b$5bob2o5b2o2b$14bo3b$15bo2b$5bo2bo5b2o2b$5b2o6bo4b$14b2o2b$13bo2bob$8bob5o2bo$6b3obo4b2ob$5bo4bobobo3b$6b4o4bo3b$10b4o4b$8bo2bo6b$8b2o!"},
    {"p6thumbonbeluchenkosp13", 25, 17, 90, "9b2o$9b2o2$4bo2bo$bo6bo$o7bo$bob2o3bo6b2o$5b3o7b2o$10b3o6bo$9bo3bo5b3o$9bo7b2o3bo$9bo6bo3b2obo$10bo2bo3b3obobo$10bo7bo2bob2o$21bo$10bobo6bobo$11bo6b2ob2o!"},
    {"p76piheptominohassler4", 47, 43, 90, "26bo$17b2o5b3o$9b2o6b2o4bo$10bo12b2o$10bobo$11b2o$22b2o$22b2o2$2o$bo$bobo23b2o$2b2o23bobo$29bo$17bo10b2ob2obo$bo14b3o12bob2o$bobo11bo3bo11bo$obo12b2ob2o10b2o$2bo6$44bo$15b2o10b2ob2o12bobo$15bo11bo3bo11bobo$12b2obo12b3o14bo$12bob2ob2o10bo$17bo$17bobo23b2o$18b2o23bobo$45bo$45b2o2$23b2o$23b2o$34b2o$34bobo$22b2o12bo$23bo4b2o6b2o$20b3o5b2o$20bo!"},
    {"p144lumpsofmuckhassler", 41, 44, 90, "22b2o10b2o$21bo2bo8bo2bo$21b3o2b6o2b3o$24b2o6b2o$23bo10bo$23b2obo4bob2o$28b2o5$8bo$8b3o$11bo$bo8b2o$o3b3o$bob5o$5bo$5b2o$5b2o$18b3o$18bo2b2o$18b2o2bo$20b3o$34b2o$34b2o$35bo$33b5obo$34b3o3bo$29b2o8bo$29bo$30b3o$32bo5$11b2o$6b2obo4bob2o$6bo10bo$7b2o6b2o$4b3o2b6o2b3o$4bo2bo8bo2bo$5b2o10b2o!"},
    {"max155", 25, 23, 90, "16b2o$11bo5b2o3b2o$4b2o6b2o4b2o$2bo5bobo2b4ob3o2bo$3b3o3b2o2bo8bo$15bo3bo3bo$4o7bo3bobobobo$o2bo4b3o10bobo$6bobobob2o6bo2b2o$4bobobo3bobo7bo$3obo2b2ob2o3bo$bobo4bobobobobo4bobo$9bo3b2ob2o2bob3o$2bo7bobo3bobobo$2o2bo6b2obobobo$bobo10b3o4bo2bo$3bobobobo3bo7b4o$bo3bo3bo$2bo8bo2b2o3b3o$bo2b3ob4o2bobo5bo$5b2o4b2o6b2o$b2o3b2o5bo$7b2o!"},
    {"twinbeesshuttleon22p4.3", 41, 14, 90, "17b2o$2o15bobo7b2o$2o17bo7b2o$17b3o2$34b2o$34bobo$17b3o18b2o$2o17bo15bo2bo$2o15bobo18b2o$17b2o14bobobo2bo$35b2o2b2o$32bob2o$33bo!"},
    {"p48piheptominohassler5", 54, 41, 90, "13b2o$13b2o$19b2o$19bo$17bobo$17b2o$36bo$35bobo$14bo20bobo$8b2o3bobo18b2ob3o$7bobo2bo2bo24bo$7bo5b2o19b2ob3o$6b2o26b2obo2$2o15b3o$bo14bo3bo$bobo11bo5bo$2b2o11bo5bo$6b2o7b3ob3o$5bobo$5b2o40b2o$46bobo$32b3ob3o7b2o$32bo5bo11b2o$32bo5bo11bobo$33bo3bo14bo$34b3o15b2o2$16bob2o26b2o$14b3ob2o19b2o5bo$13bo24bo2bo2bobo$14b3ob2o18bobo3b2o$16bobo20bo$16bobo$17bo$35b2o$34bobo$34bo$33b2o$39b2o$39b2o!"},
    {"fourblinkersaroundfourblocks", 10, 10, 90, "2b3o2$2b2o2b2obo$2bo4bobo$9bo$o$obo4bo$ob2o2b2o2$5b3o!"},
    {"p48glidergunwithboatbit", 31, 20, 90, "b2o$2bo13b2o$2bobo11b2o$3b2o3$21b2o4bobo$8b2o11b3o3b2obo$10bo14b3obo$9b2o10bo3b2o$8b2o$3b2o17b2o3bo$2bobo19b2obo$2bo10bo5b2o6bo$b2o10bo5b2o4$2obo$ob2o!"},
    {"unixoncharitysp16", 24, 16, 90, "4b2o$2obo$2o2bo2bo$5bobo$6bo5b2o$12b2o$5b2o$5b2o$18b2o$12b3o3b2obo$12b3o7bo$12b2o5bo$20bob2o$14bo7b2o$13bobo$14bo!"},
    {"tripole", 6, 6, 90, "2o4b$obo3b2$2bobob$5bo$4b2o!"},
    {"max151", 27, 23, 90, "17b2o$17bob2o$12b3o3b2obob2o$11bo2b3o2bobobo$4b2o4bo3b2o5b3o$4bo5bo5bobobo2bo$b4o7bo5bo$bo7bobo9bo2bobo$3bo2b2ob3ob2o6bobobo$o4bo3bobobo$bobo3bobo2bo2b2o7bo$2bob2o2bo2bobobo2bo2b2obo$2bo7b2o2bo2bobo3bobo$13bobobo3bo4bo$bobobo6b2ob3ob2o2bo$obo2bo9bobo7bo$8bo5bo7b4o$3bo2bobobo5bo5bo$3b3o5b2o3bo4b2o$3bobobo2b3o2bo$2b2obob2o3b3o$6b2obo$8b2o!"},
    {"mwssandhwssdraggingblock", 10, 14, 90, "3bo$bo3bo$o$o4bo$5o2$5b2o$5b2o2$6b2o$4bo4bo$3bo$3bo5bo$3b6o!"},
    {"justyna_synth", 55, 41, 90, "4$19bo$20b2o$19b2o9$7bo$5bobo5bo11b2o3b3o$6b2o6b2o8b2o4bo$3b2o8b2o11bo4bo$2bobo$4bo23b2o$28bobo$28bo$24b3o$26bo$25bo5$13bo$13b2o$12bobo23b2o$20b3o15bobo$22bo15bo$21bo!"},
    {"xp2_6a88baiczx32", 8, 7, 90, "4bo$2o2b3o$o6bo$b5obo$6bo$3bo$3b2o!"},
    {"34p64", 21, 21, 90, "5b2o$5b2o3$8b2o$9b2o8b2o$19b2o2$10bobo$9bo3bo$8bo3bo$7bo3bo$8bobo2$2o$2o8b2o$11b2o3$14b2o$14b2o!"},
    {"coeship", 10, 9, 90, "4b6o$2b2o5bo$2obo5bo$4bo3bob$6bo3b$6b2o2b$5b4ob$5b2ob2o$7b2o!"},
    {"moldonfirespitting", 15, 8, 90, "5b2o$5bobo2bobo$b2o6bo2bo$o2bo3bo5bo$obo2bo3b3obo$bo12bo$2b2obo5b3o$4bo6bo!"},
    {"smallerp28gun", 31, 23, 90, "15b2o$3bo11b2o$3b3o21b2o$6bo20bobo$5bo18bo4bo$5bo3bo5bo8bob2ob2o$9bo5b2o7bo3bo$6bobo5bo2bo6bobobo$6b2o8b3o4b2ob2o$6b2o6b3o7b2o$4bo2bo6b3o6bo3b3o$bo2bob2o6bobo6b2obo2bo$b3o3bo6b3o6bo2bo$5b2o7b3o6b2o$3b2ob2o4b3o8b2o$2bobobo6bo2bo5bobo$2bo3bo7b2o5bo$2ob2obo8bo5bo3bo$bo4bo18bo$bobo7b2o11bo$2b2o8bo7bo4b3o$9b3o9bo5bo$9bo9b3o!"},
    {"p246glidershuttle", 60, 50, 90, "10bo11b4o8b4o11bo10b$9bobo9bo4bo6bo4bo9bobo9b$10bo9bobo3bo6bo3bobo9bo10b$19bobo3bo8bo3bobo19b$8b5o6bo20bo6b5o8b$7bo4bo6bo20bo6bo4bo7b$6bob2o9bo2bo14bo2bo9b2obo6b$3bo2bobo11b2o16b2o11bobo2bo3b$2bobobo9bo26bo9bobobo2b$3bo2bo4b3o3b2o22b2o3b3o4bo2bo3b$6b2o3b2o3b2o24b2o3b2o3b2o6b$11bo36bo11b2$29b2o29b$10bobo16b2o16bobo10b$5b2o4b2o34b2o4b2o5b$4bo2bo3bo36bo3bo2bo4b$7bo44bo7b$7bo44bo7b$bo3bobo44bobo3bob$o3bobo46bobo3bo$o4bo48bo4bo$b4o50b4ob2$29b2o29b$29b2o29b2$4b2o48b2o4b$2o2b2o48b2o2b2o$2o2bob2o44b2obo2b2o$5b3o44b3o5b3$5b2o46b2o5b$5b2o46b2o5b$29b2o29b$29b2o29b2$11b2o34b2o11b$6b2o2bo2bo32bo2bo2b2o6b$3bo2bo4bobo32bobo4bo2bo3b$2bobobo5bo34bo5bobobo2b$3bo2bob2o10b2o16b2o10b2obo2bo3b$6bo2bo10b2o16b2o10bo2bo6b$7bo4bo34bo4bo7b$8b5o34b5o8b$19b3o16b3o19b$10bo8b2obo2b2o6b2o2bob2o8bo10b$9bobo9b2o2b2o6b2o2b2o9bobo9b$10bo10b2o14b2o10bo!"},
    {"pressurecooker", 11, 12, 90, "5bo5b$4bobo4b$4bobo4b$3b2ob2o3b$obo5bobo$2obobobob2o$3bo3bo3b$3bo3bo3b$4b3o4b2$3bob2o4b$3b2obo!"},
    {"p160piheptominohassler", 35, 35, 90, "21b2o$8b2o11b2o$9bo$9bobo$10b2o4$bo$b3o$4bo$3b2o$24b2o7b2o$23b2o8b2o$24b2o6$9b2o$2o8b2o$2o7b2o$30b2o$30bo$31b3o$33bo4$23b2o$23bobo$25bo$12b2o11b2o$12b2o!"},
    {"catereron36p22", 33, 13, 90, "27bo5b$25bo3b4o$25bo3bo3b$2o23bo7b$bo26bo4b$bobo13b3o6b2o5b$2b2o3bo8bo3bo12b$6bob2o6bo4bo11b$5bo4bo6b2obo12b$6bo3bo8bo3b2o8b$7b3o13bobo7b$25bo7b$25b2o!"},
    {"p20honeyfarmhassler7", 31, 31, 90, "19b2o4b2o$19b2o4bobo$12b2o13bo$11bo2bo2b6o4bob2o$11b3o2b7obo2bob2o$14b9o2bobo$13bo11bobo$13b2o11bo4$3b2o13b3o$2bobo12bo3bo$2bobob2o8bo5bob2o$3bobobo9bo3bo2b2o$5bo12b3o$4b2o7bo$3b3o6bobo$3b3o5bo3bo$2ob3o5bo3bo$2ob3o5bo3bo$3b3o6bobo$3b3o7bo2$4bo8b2o$2o3b2o6b2o$o6bo$b6o2$3b2o$3b2o!"},
    {"180p8", 35, 20, 90, "17b2o$6bo2bo2bo3bo2bob2o$6b7o2bob3obo$2o13bo6b3o$bo2b11ob6o2bo$bobo4bo5bobobo4bo$2obobo4b2o3bo3b2o$o5bo2bo2bo4b2o8b5obo$b2ob2o6bo5b2o3bob2o$2bobo7bo8bo2bo9bo$2bobo7bo8bo2bo9bo$b2ob2o6bo5b2o3bob2o$o5bo2bo2bo4b2o8b5obo$2obobo4b2o3bo3b2o$bobo4bo5bobobo4bo$bo2b11ob6o2bo$2o13bo6b3o$6b7o2bob3obo$6bo2bo2bo3bo2bob2o$17b2o!"},
    {"diehard30273", 32, 32, 90, "3b3obob3o$7b2o3b3o$b3obo2bo3bo$3b3o2b2o4bo$12b2o$2bo5b4obo2bobo2b3o$bob4o3b3o3bobob2o2bo$5bo5bobo3bo2b2obo$22bo$16bo8b3o$6b2o8b3o6b2ob2o$2b2obo2bo7bo2bo6bobob2o$2b2ob2obo8b2o6b2o3b2o$6bob2o7b2o6b2obob2o$6bo2bo3b2o12b3o$3b2ob2o5b2o10bo$3bo2bo10b2o5b2o$bobo2bobo7bobo2bo4bo$b2o4b2o3bo3b2o3bo4b2o$11bobo8b5o$12bo12bo3$12b2o4bo2bo2bobo2bo$12bobo2bobo2bobob3o$14bo3bo2b3o5b2o$ob2ob3o6b2o3b2obo3b2o$o2b2ob2o10bo2b2ob3ob3o$2b5o12bo2bobo4b2o$3o3bo6b2ob2obob6ob4o$obo2b2o6b2ob4obo2b3o2b2o$2b3o!"},
    {"p6shuttlewithblocks", 17, 17, 90, "5bobo$b2ob2o$b2o6bo2$7b3o$2o7bobo$2o8b2o$10bo$3b2o8b2o$2b2o9bobo$4b2obo7bo$5bo9b2o$5bo3bo$9bo$8bo$9b3o$11bo!"},
    {"p78lumhassler", 53, 52, 90, "18b2ob2o10b2ob2o$18bo3bo10bo3bo$19b3o12b3o3$19b3o12b3o$18bo2bo12bo2bo$18bob2o5b2o5b2obo$22b3ob4ob3o$19b2ob4o4b4ob2o$22b2o8b2o$24b2o4b2o$2o4b2o17b6o$obo2bo2bo$2bo2bob2o$obo2bo2bo$2o4bo$9b2obo$10b2o$11bo$8bobo16b3o4b2o9b2o4b2o$7bo3bo13b2o2bo4b2o8bo2bo2bobo$7bo3bo13bo2b2o14b2obo2bo$8bobo14b3o16bo2bo2bobo$11bo34bo4b2o$10b2o28bob2o$9b2obo28b2o$2o4bo34bo$obo2bo2bo16b3o14bobo$2bo2bob2o14b2o2bo13bo3bo$obo2bo2bo8b2o4bo2b2o13bo3bo$2o4b2o9b2o4b3o16bobo$41bo$41b2o$40bob2o$46bo4b2o$44bo2bo2bobo$44b2obo2bo$44bo2bo2bobo$22b6o17b2o4b2o$21b2o4b2o$19b2o8b2o$16b2ob4o4b4ob2o$19b3ob4ob3o$15bob2o5b2o5b2obo$15bo2bo12bo2bo$16b3o12b3o3$16b3o12b3o$15bo3bo10bo3bo$15b2ob2o10b2ob2o!"},
    {"p111rpentominohassler", 49, 49, 90, "24b2o$11bo7b2o2bobo$6b2o3b3o5bo3bo4bo9bo$6b2o6bo5b3ob5o8bobo$13b2o7bobo11bobo2bo$22bobob3o5b3o2b2obo$5b2o16b2obo2bo3bo3b2o3bo2b2o$4bo2bo20b2o4b3o2b3o3b2o$5bobo28bobo$3bobobobo27bobo$2bobobobobo27bo$3bo2bo2bo36b2o$4b2ob2o8bo28bo$5bobo8b3o25bobo$5bobo8bo27b2o$6bo$34b2o$35b2o$35bo$6b2o38b2o$2b2obobo37bobo$3bobo39bo$3bob2o36b3o$2obo38bo3b2o$o2b4o35b4o2bo$b2o3bo38bob2o$3b3o36b2obo$3bo39bobo$bobo37bobob2o$b2o38b2o$13bo$12b2o$13b2o$42bo$3b2o27bo8bobo$2bobo25b3o8bobo$2bo28bo8b2ob2o$b2o36bo2bo2bo$10bo27bobobobobo$9bobo27bobobobo$10bobo28bobo$2b2o3b3o2b3o4b2o20bo2bo$2b2o2bo3b2o3bo3bo2bob2o16b2o$6bob2o2b3o5b3obobo$7bo2bobo11bobo7b2o$9bobo8b5ob3o5bo6b2o$10bo9bo4bo3bo5b3o3b2o$23bobo2b2o7bo$23b2o!"},
    {"p36trafficjam", 36, 21, 90, "25b2o$9b2o13bo2bo$8bo2bo12bobobo$7bobobo13bo2bo$7bo2bo18bo$6bo19bobo$7bobo2$25bo4b3o$3b3o4bo12b2ob2o$8b2ob2o12bo3bo3bo$2bo3bo3bo18bo3bo$2bo3bo$29bo3bo$2bo3bo21bob3obo$bob3obo20bo5bo$bo5bo19b2obobob2o$2obobob2o18bo2b2obo$2bob2o2bo20bo3bo$2bo3bo21b2o3b2o$b2o3b2o!"},
    {"p48toadsucker", 37, 54, 90, "3b2o9b2o2b2o9b2o6b$4bo9bo4bo9bo7b$3bo11bo2bo11bo6b$3b2o9b2o2b2o9b2o6b$4bo4bo4bo4bo4bo4bo7b$b3ob9ob4ob9ob3o4b$o2bo3bobobo3bo2bo3bobobo3bo2bo3b$2o30b2o3b$6b2o3b2o8b2o3b2o9b2$4b2ob2ob2ob2o4b2ob2ob2ob2o7b$3bo5bo5bo2bo5bo5bo6b$3b2obo5bob2o2b2obo5bob2o6b2$9bo14bo12b2$16b2o19b$10bo4bo2bo4bo13b$10bo5b2o5bo13b$9bobo10bobo12b$10bo12bo13b$10bo12bo13b$27b2o8b$4b3o19bobo8b$4b3o19b2o9b$4b3o11bo14b3ob$b3o13bo2bo12b3ob$b3o13bo2bo12b3ob$b3o15bo10b3o4b$9b2o19b3o4b$8bobo19b3o4b$8b2o27b$13bo12bo10b$13bo12bo10b$12bobo10bobo9b$13bo5b2o5bo10b$13bo4bo2bo4bo10b$19b2o16b2$12bo14bo9b2$6b2obo5bob2o2b2obo5bob2o3b$6bo5bo5bo2bo5bo5bo3b$7b2ob2ob2ob2o4b2ob2ob2ob2o4b2$9b2o3b2o8b2o3b2o6b$3b2o30b2o$3bo2bo3bobobo3bo2bo3bobobo3bo2bo$4b3ob9ob4ob9ob3ob$7bo4bo4bo4bo4bo4bo4b$6b2o9b2o2b2o9b2o3b$6bo11bo2bo11bo3b$7bo9bo4bo9bo4b$6b2o9b2o2b2o9b2o!"},
    {"eve", 16, 10, 90, "14bo$14bo$15bo$9bo3b2o$7bo4b3o$7bo3bo$9b2o$bo$3o$obo!"},
    {"34p14shuttleon34p20", 20, 28, 90, "11bo$10bob2o$14bo$10bo3bo$7bobobob2o$6bo3bobo$7bo3bo$7bo2bo3bo$8b3o2bobo2b2o$14bo3b2o3$14b2o$14b2o4$5b2o$2o2b2obo5b2o$2o3bobo5b2o$7bo$9bo2$9bo$7bo$2o3bobo5b2o$2o2b2obo5b2o$5b2o!"},
    {"grandfatherproblemsolved", 24, 23, 90, "8ob5ob4ob3o$obo2b2o2b3o2b4ob2o2bo$2obob4ob4ob2obo2b3o$3obobobobo2bob3ob3o$ob2o6bo2b5o3b2o$bobob9obobo$obob2o4bo2bob4obo$obobo2b3ob3ob2o$4o2b2ob3ob4o4bo$4ob6o2bo6bo$obob3ob2ob2ob3ob2o3bo$ob3obob6ob4obo$2b6obob2o2b3o$2o2bobobob4o$b4ob4o2b6o4b2o$obobobo2b2ob2o2b2o2b3o$o3b2ob2o2b3ob2o3bo$2ob2o4b2o4b3o$3obob5o3b4obobobo$ob4o2b2o3bobo4bo2bo$2ob2o4b2o3bo5b2obo$b4obo2bobo4bob2o2b2o$3o3b2ob3o2bobo6bo!"},
    {"p21honeyfarmhassler120p7", 53, 43, 90, "5b2o2bobo2b2o$5bobobobobobo$4bo2bobobobo2bo$5b2obo3bob2o$2bo3bo7bo3bo$2obo13bob2o$o2b2o2bo5bo2b2o2bo$b2o3bobo3bobo3b2o$3bo3bo5bo3bo$3o15b3o$34bo$3o15b3o11b3o$3bo3bo5bo3bo13bo$b2o3bobo3bobo3b2o11b2o$o2b2o2bo5bo2b2o2bo16b2o$2obo13bob2o16bo$2bo3bo7bo3bo9b3o4bobo$5b2obo3bob2o11bo3bo3b2o$4bo2bobobobo2bo9bo5bo$5bobobobobobo10bo5bo$5b2o2bobo2b2o6b3obo5bo$21bo3bobo3bo$20bo5bob3o6b2o2bobo2b2o$20bo5bo10bobobobobobo$20bo5bo9bo2bobobobo2bo$16b2o3bo3bo11b2obo3bob2o$15bobo4b3o9bo3bo7bo3bo$15bo16b2obo13bob2o$14b2o16bo2b2o2bo5bo2b2o2bo$20b2o11b2o3bobo3bobo3b2o$21bo13bo3bo5bo3bo$18b3o11b3o15b3o$18bo$32b3o15b3o$35bo3bo5bo3bo$33b2o3bobo3bobo3b2o$32bo2b2o2bo5bo2b2o2bo$32b2obo13bob2o$34bo3bo7bo3bo$37b2obo3bob2o$36bo2bobobobo2bo$37bobobobobobo$37b2o2bobo2b2o!"},
    {"54p94", 37, 28, 90, "13b2o$13b2o5$29b2o$29b2o$35b2o$3b2o30bo$3bo7b3o19bobo$13b2o18b2o$11bo2bo$12b2o$23b2o$22bo2bo$2b2o18b2o$bobo19b3o7bo$bo30b2o$2o$6b2o$6b2o5$22b2o$22b2o!"},
    {"54p3h1v0", 13, 13, 90, "3bobo$5bo$obo3b2ob2o$2o4b2o3bo$bo3bob2o3bo$bo3bob2o2bo$bo4bobo$b7ob3o$2bo7b2o$4b6o$2b2o$2bo2b2o$2bo2b2o!"},
    {"p38blinkerhassler", 42, 31, 90, "7bo22bo$5b3o22b3o$4bo28bo$4b2o26b2o2$16bo4bo$14b2o6b2o$b3o9b3o6b3o9b3o$bobo7b3o10b3o7bobo$b3o6bo2bobobo2bobobo2bo6b3o$9bo4b3o4b3o4bo$10bobo12bobo4$19b2o$19bo2bo$19bo2bo$4bo14bo2bo14bo$4b2o14b2o14b2o2$5bobo3b2o16b2o3bobo$3o2bobo2bo2bo14bo2bo2bobo2b3o$11bobo14bobo$12b2o14b2o3$6b2o26b2o$6bo28bo$7b3o22b3o$9bo22bo!"},
    {"p15biblockhassler", 19, 24, 90, "6b2o$5bo2bo$o2bo2bobo$5obob2o$6b2o3bo$2b3o2b2o$bobo2bobo3bo$bob2o2b2o5b2ob2o$2bo3b2o3bo2b2ob2o$3b2obob2o$4bobobo$4bobobo$5bobo$6bo3b2o2b2o$7b4ob2ob3o$18bo$9b3o2b4o$8bo2bo2bo$8b2o6b2o$11bo2bo2bo$8b4o2b3o$7bo$8b3ob2ob4o$10b2o2b2o2bo!"},
    {"26p40", 17, 14, 90, "2o8b2o5b$2o7bo7b$12bo4b$8b2obo5b$8b2o7b5$7b2o8b$5bob2o8b$4bo12b$7bo7b2o$5b2o8b2o!"},
    {"longpiston", 14, 5, 90, "2o10b2o$obo2bo2bo2bobo$2b4o2b4o$obo2bo2bo2bobo$2o10b2o!"},
    {"104p32", 49, 17, 90, "6bo35bo$5bob2o12b2o3b2o12b2obo$4bo3bo12bobobobo12bo3bo$4bo5bo12bobo12bo5bo$bo2bo5bo11b2ob2o11bo5bo2bo$obo7bo27bo7bobo$b2o2b4o11bo7bo11b4o2b2o$19bobo5bobo$b2o2b4o9bo3bo3bo3bo9b4o2b2o$obo7bo7bo3bo3bo3bo7bo7bobo$bo2bo5bo7bo3bo3bo3bo7bo5bo2bo$4bo5bo8bobo5bobo8bo5bo$4bo3bo11bo7bo11bo3bo$5bob2o31b2obo$6bo35bo$13b2o19b2o$13b2o19b2o!"},
    {"44p10", 14, 14, 90, "12bo$3o7bobo$5bo4bobo$b2obob2o$4bo4b2o$6bo4bo$3bo4bobo$3bobo4bo$2bo4bo$3b2o4bo$6b2obob2o$bobo4bo$bobo7b3o$bo!"},
    {"p44trafficlighthassler", 36, 53, 90, "25b2o9b$24bo2bo8b$24bobobo7b$25bo2bo7b$29bo6b$6b2o18bobo7b$5bobo28b$5b2o29b$25bo4b3o3b$10bo12b2ob2o8b$8b2ob2o12bo3bo3bo2b$10bo18bo3bo2b2$29bo3bo2b$28bob3obob$28bo5bob$4bo22b2obobob2o$3bobo23bob2o2bo$3bobo2b5obo14bo3bo2b$2obo2bob4obobo12b2o3b2ob$2obo4bo6b2obo17b$3bo7bob2ob3o17b$3bobo4bo2bo3bo18b$4b2o3bob3o22b$8bobo2bob2ob3o15b$8bobo4bo2b2obo14b$7b2obob2obo2b3obo13b$7bo2bo2bo7bobo12b$9bo3b2o7bo13b$10b3obo3bo17b$13bo2bob2o16b$10b2o3b2obobob2o12b$10bo4b2obob2obo12b$7b2obo8bo16b$7bobob7obo16b$9bobob2o2bob2o15b$9bob2o3bo3bo15b$8b2obobo2bob2o16b$5b2o7b2o2bo17b$5bob3o8bo17b$7bo5bob3o18b$5bo2b3o3bo21b$5b2obo2b2o3b2o18b$8bo6bobo18b$8b2o7bob2o15b$14b2obo2bo15b$12b3obobo17b$8b2o3bo3bo18b$8bo5b3o19b$9b5o22b$14bo21b$11bobo22b$11b2o!"},
    {"pufferfish_synth", 59, 51, 90, "33bo$31bobo$32b2o22bo$55bo$55b3o$15bobo$16b2o$16bo3$34b2o$35b2o$34bo3bobo$38b2o$39bo10bobo$50b2o$51bo3$45b2o$44b2o$46bo6$18b2o37b2o$12b2o5b2o35b2o$13b2o3bo39bo$12bo24b3o$39bo$19b3o16bo$21bo$20bo2$39b2o$39bobo$17b3o19bo$19bo$18bo8$bo$b2o$obo!"},
    {"258p3", 28, 25, 90, "3bo3bobob6obobo3bo$2bob2obo2bobo2bobo2bob2obo$2bo7b2o4b2o7bo$b2o2bo3bo2b4o2bo3bo2b2o$o2b6ob2o4b2ob6o2bo$2o6b2ob6ob2o6b2o$2b2obo16bob2o$2o2bo8b2o8bo2b2o$bobo2b3o3bo2bo3b3o2bobo$o2b3o5b2o2b2o5b3o2bo$b2o3bob2obo4bob2obo3b2o$2bobo2bob3o4b3obo2bobo$2bob2obo3b6o3bob2obo$b2o2bobobobo4bobobobo2b2o$o2bo7b6o7bo2bo$b2o3bo14bo3b2o$5bo3b4o2b4o3bo$4bob2obo2bo2bo2bob2obo$4bo2b3o8b3o2bo$b2obo2b3o2bo2bo2b3o2bob2o$b2obob2o4b4o4b2obob2o$5bo3bo8bo3bo$6bobo10bobo$4bobobobo6bobobobo$4b2o3b2o6b2o3b2o!"},
    {"pipsquirter3", 15, 13, 90, "2$6b3o$5bobobo$3b3o3b3o$2bo4bo4bo$bobo7bobo$o2bo7bo2bo$2o2b3ob3o2b2o3$4b2o3b2o$4b2o3b2o!"},
    {"catereron42p7.1", 17, 14, 90, "3b2o5b2o$2o2bo7bo$bobo5bo$bob2o4bo3bo$2o7bo3b4o$2b2o7bo$2bo2bo$3b3o$6b2o$3b2obo3bob2o$3b2obobob2obo$7b2o$9b4o$9bo2bo!"},
    {"prepulsarshuttle29v2", 27, 18, 90, "10b2o3b2o10b$9bo2bobo2bo9b$5b2o3b2o3b2o3b2o5b$5bo15bo5b$2b2obo15bob2o2b$o2bob2o13b2obo2bo$2obo19bob2o$3bo19bo3b$3b2o17b2o3b$9b3o3b3o9b$9bobo3bobo9b$9b3o3b3o9b4$9bo7bo9b$8bobo5bobo8b$9bo7bo!"},
    {"transbeaconuponlongbookend", 6, 8, 90, "4b2o$5bo$2bo$2b2o2$4o$o3bo$3b2o!"},
    {"138p7sparker", 29, 19, 90, "5b2o$6bo8b2o$5bo5b2o2bo2bo4bobo$5b2o4bobobob2o3bob2o$13bobo6bo$8b2o5bob2o2b2ob4o$b3o11bobobo4bo3bo$6bob2o3bobobob2obo3bobo$5b2ob2o2bobob2o2bobob4o$o2bo4b2o7b3o$5b2ob2o2bobob2o2bobob4o$6bob2o3bobobob2obo3bobo$b3o11bobobo4bo3bo$8b2o5bob2o2b2ob4o$13bobo6bo$5b2o4bobobob2o3bob2o$5bo5b2o2bo2bo4bobo$6bo8b2o$5b2o!"},
    {"moldon34p14shuttle", 15, 19, 90, "3b2o$2bo2bo$o2bobo$4bo$ob2o$bo3$5b2o$2o2b2obo5b2o$2o3bobo5b2o$7bo$9bo2$9bo$7bo$2o3bobo5b2o$2o2b2obo5b2o$5b2o!"},
    {"p80honeyfarmhassler2", 59, 27, 90, "29b2o11b2o$20b2o7b2o8bo2bo$18b2o17b3o3b3o$18b2ob2o13bo3b3o3bo$17bo13bo5b3o3bob2o$16bo4bo8bobo6bob2o$17bo13bo8bobob2obo$18bo24b2ob2o$38b3o$2o35bo3bo$bo34bo5bo$bobo7b2o23bo5bo9b2o$2b2o7b2o5b3o15bo5bo8bobo$6b2o9bo3bo15bo3bo9b2o$5bobo8bo5bo15b3o5b2o7b2o$5b2o9bo5bo23b2o7bobo$16bo5bo34bo$17bo3bo35b2o$18b3o$11b2ob2o24bo$11bob2obobo8bo13bo$16b2obo6bobo8bo4bo$12b2obo3b3o5bo13bo$12bo3b3o3bo13b2ob2o$13b3o3b3o17b2o$16bo2bo8b2o7b2o$15b2o11b2o!"},
    {"p28twopondandtwoblockreaction", 42, 22, 90, "30b2o5b2o$30b2o5b2o4$17b2o11b2o5b2o$17b2o10bo2bo3bo2bo$3b2o5b2o16bo3bo3bo3bo$2bo2bo3bo2bo19b2ob2o$2bo9bo4b2o4b2o2bo5bobo5bo$5bo3bo6bo2bo2bo2bo2bo3bo3bo3bo$bo3bo3bo3bo2bo2bo2bo2bo6bo3bo$o5bobo5bo2b2o4b2o4bo9bo$5b2ob2o19bo2bo3bo2bo$bo3bo3bo3bo16b2o5b2o$2bo2bo3bo2bo10b2o$3b2o5b2o11b2o4$3b2o5b2o$3b2o5b2o!"},
    {"p7pipsquirterreflector", 21, 25, 90, "17bo3b$17bobob$17b2o2b$6b2o13b$6bobo12b$8bo10b2o$3bo2bob2o5b2o2b2o$3b4o3bo3bobo4b$7bob2o4bo5b$3b4o3bo10b$2bo5b2o7b2o2b$o2b2obobo8bo3b$2obo4bo9b3o$3bobobob2o9bo$3bobobobo11b$b2ob2obobo11b$2bo2b3o2b2o9b$2bo5bobo10b$b2ob5obo10b$2bobo4bo11b$2bo3b3o12b$3b2obo14b$8b3o10b$b7o2bo10b$bo2bo2bo!"},
    {"period45glidergun2", 33, 21, 90, "24bo$23bobo$22bo3bo$22bo3bo$8bo4bo8bo3bo$6b2ob4ob2o6bo3bo$8bo4bo8bo3bo$22bo3bo$23bobo$2o22bo$obo$bo28b2o$29bo2bo$8b2ob2o15bobobo$9b3o14b3o2bo$10bo$22bo5b2o$23b2o4bo$22b2o$9b2o$9b2o!"},
    {"x66_half", 9, 11, 90, "2bo$2o$o2b3o2bo$o4b3o$b3o2b2o2$3b2o$bo4bo$o$o5bo$6o!"},
    {"p36honeyfarmhassler2", 49, 31, 90, "18b2o$16bo2bo13b2o$32bo2bo$35bo$16b2obo15bo$18bobo2b2o4bo3bobo4b2o$19bo4bo3bo3bobo5bobo$20bo7bo4bo9bo$12b2o6bo2bo5b4o8b2obob2o$11bobo23b4o3b2obo$11bobob2o18bo2bo3b2o$12bobobo17bo2bo2b3ob3o$14bo6b3o10b2o5b2o3bo$b2o11b2o4bo3bo9b3o5b4o$o2bo2b2o6b3o2bo5bo8b3o4bo4b3o$3o2bobo6b3o2bo5bo8b3o4b2o2bo2bo$3b2o9b3o2bo5bo8b2o10b2o$2bo2bo8b2o4bo3bo9bo$2b2o3bo5bo7b3o8bobobo$5bob2obob2o18b2obobo$bob2obo4bo23bobo$b2obob2o3bo4b4o15b2o$5bo9bo4bo8b2o$6bobo5bobo3bo7b4o$7b2o4bobo3bo7bobo2bo$13bo13b2o2bobo$13bo18bobo$13bo2bo17b2o$14b2o17b3o$32bobo$32b2o!"},
    {"p12honeyfarmhassler", 32, 24, 90, "7b2o10b2o$6bo2bo8bo2bo$6b3o2b6o2b3o$9b2o6b2o$8bo10bo$2o6b2obo4bob2o$obo10b2o$2b3o25b2o$bo3bo23bobo$b5o3bo6bo10b3o$4b2o3b3o3bobo8bo3bo$b5o3bo4b2obo4b5o2b2o$bo3bo9b2o4b3ob2o$2b3o17b5o2b2o$obo23bo3bo$2o5b2o18b3o$7bo6b2obo11bobo$4b2obo5b3ob3o10b2o$4bob2ob2o2bo5bo$9bobo3b2ob2o$9bob4obobo$10bo3bobobo$11bo3bobo$10b2o4bo!"},
    {"p20honeyfarmhassler4", 27, 29, 90, "8b2o3b2o$9bo4bo$9bob3o$6b2obobo$6bo2bo7bo$8b2o5b3o$14bo$14b2o2$3b2o6b3o5b2o$3bo6bo3bo4bobo$2obo5bo5bo5bo2b2o$o2b3o4bo3bo5b2obobo$b2o3bo4b3o9bo$3b4o13b4o$3bo9b3o4bo3b2o$bobob2o5bo3bo4b3o2bo$b2o2bo5bo5bo5bob2o$5bobo4bo3bo6bo$6b2o5b3o6b2o2$11b2o$12bo$9b3o5b2o$9bo7bo2bo$15bobob2o$13b3obo$12bo4bo$12b2o3b2o!"},
    {"86p5h1v1", 23, 23, 90, "9b3o11b$8bo14b$7bo15b$11b2o10b$8b2obo11b$14b3o6b$11bo2b2o2b2o3b$2bo8b2obo3b2o3b$bo2bo6bo2b2o7b$o3bo18b$o11bo2bo7b$o2b2ob3o3bo3b2ob2o2b$3bo3bo2b2o2bo2bo5b$17b2o2bob$5b4o3bo5bo3bo$5b2obobo10bob$5bo5bo6b2o3b$11b3o9b$6b2o5b2obo6b$6b2o3bo4bo6b$11bo11b$13bobo7b$14bo!"},
    {"twoprelhasslers", 24, 16, 90, "4b2o12b2o4b$2obo2bob2o4b2obo2bob2o$2o2bo4bo4bo4bo2b2o$5bo12bo5b$6bobo6bobo6b$10bo13b$9bobo12b$8bo5bo9b$9bo5bo8b$12bobo9b$13bo10b$6bobo6bobo6b$5bo12bo5b$2o2bo4bo4bo4bo2b2o$2obo2bob2o4b2obo2bob2o$4b2o12b2o!"},
    {"p23piheptominohassler202304", 32, 23, 90, "13b2o$2b2o3bo6bo$2bobo2b3o4bob2o$4bo5bo4bobo$4b2o3b2o6bob2obo$16b2obob2o$2b3obo$2bo2bo22bo$3bo22b3o$3o8b3o11bo$o10bobo11b2o$11bobo4bobo$5b2o11bobo10bo$6bo11b3o8b3o$3b3o22bo$3bo22bo2bo$25bob3o$9b2obob2o$9bob2obo6b2o3b2o$14bobo4bo5bo$14b2obo4b3o2bobo$17bo6bo3b2o$17b2o!"},
    {"p104lumpsofmuckshuttle", 54, 41, 90, "18b2o$17b4o$16bob2ob2obo$21b2o2bo$16b2o2b2o2b3o7b3o$16b4obo2b3o10bo$15bo2bo3bo2bo7bo3bo$14b3o2bob4o7bobo2bo$14b3o2b2o2b2o5bo2bobo9b2o$15bo2b2o10bo3bo10bobo$16bob2ob2obo5bo17bo$20b4o7b3o8bo3b2obob2o$21b2o19bo4bob2obo$40b2obob2obo$33bo6bo5bo3b2o$25b3o5bo4b2o8bo2bo$25bobo9b3o9b2o$4b2o6b2o10bo2bo9b3o6bobo2b3o$4b2o5bobo10bobo10b3o6b2o2bo2bo$11bobob2o7b3o10b3o11b2o$12bobobo21b2o$14bo24bo$14b2o21bobobo$b2o11b3o20b2obobo$o2bo2b2o6b3o23bobo5b2o$3o2bobo6b3o23b2o6b2o$3b2o9b3o$2bo2bo8b2o$2b2o3bo5bo$5bob2obob2o$bob2obo4bo$b2obob2o3bo$5bo15b2o8bo2bobo$6bobo10bob2o6b2obob3o$7b2o9bo11bo6bo$21bo7b2o5bo$17b2obo$17b2o11bo5b2o$29bo6bo$30b3obob2o$30bobo2bo!"},
    {"xwsstagalong", 25, 19, 90, "21bo3b$18b4o3b$13bo2bob2o5b$13bo11b$4o8bo3bob2o5b$o3bo5b2ob2obobob5o$o9b2obobobo2b5o$bo2bo2b2o2bo3b3o2bob2ob$6bo2bob2o12b$6bo4b2o12b$6bo2bob2o12b$bo2bo2b2o2bo3b3o2bob2ob$o9b2obobobo2b5o$o3bo5b2ob2obobob5o$4o8bo3bob2o5b$13bo11b$13bo2bob2o5b$18b4o3b$21bo!"},
    {"87p26", 17, 16, 90, "11b2o$6b2o4bo$4b3o3bobob2o$bobo4bob2obobo$b2ob4obo3bo$4bo4bo3bo$4bob2obobob3o$3b2o2bobob2o3bo$5bo2b2o4b2o$b3o2b3o2b3o$obo3bobo2b2o$o3b2o2bo5b2o$b3o4bob4o2bo$3bo5bo5b2o$11bo$10b2o!"},
    {"p30lumpsofmuckhassler3", 35, 29, 90, "4b2o$4b2o2$4b4o$3bo4bo$3b5obo$b2o4bobo12b2o$o2bo5b2o11b2o$2obobobo2bo$3bo2bob3o$3b2obo3bo5b3o14bo$5bobob2o5bo2b2o12bo$5bobobo6b2o2bo11bobo$6bo2bo8b3o12bo$7b2o24bo$3b2o28bo$4bo28bo$4bob2o24bobo$5b2obo24bo$7bo25bo$7bo10b3o$7b2o7b2o2bo$5bobob2o5bo2b2o$3b3ob2o7b3o$2bo3bo3b2o$3b2obobob2o$5bobobo12b2o$5bobo14b2o$6b2o!"},
    {"p79picenturyhassler", 50, 53, 90, "24bo$23bobo$24bo2$22b5o7b2o$21bo4bo7bo2b2o$20bo2bo11b2ob3o$17bo2bob2o17bo$16bobobo5bo8b2ob3o$17bo2bo4bobo7b2obo$20b2o2bo2bo$25b2o2$20b2o$20bobo10bo$21b2o11bo$31bob2o$30bo2bo$31bobo$7b2o$6bo2bob2o$6bob2obobo31bo$2b2ob2obo4bo14b2ob2o11bobo$3bobo2bob3o15bo3bo11bobo$3bo2b3obo18b3o11b2obobo$bobo36bo6bobo$obob6o30b6obobo$obo6bo36bobo$bobob2o11b3o18bob3o2bo$3bobo11bo3bo15b3obo2bobo$3bobo11b2ob2o14bo4bob2ob2o$4bo31bobob2obo$37b2obo2bo$41b2o$16bobo$16bo2bo$15b2obo$15bo11b2o$16bo10bobo$28b2o2$23b2o$22bo2bo2b2o$11bob2o7bobo4bo2bo$9b3ob2o8bo5bobobo$8bo17b2obo2bo$9b3ob2o11bo2bo$11b2o2bo7bo4bo$14b2o7b5o2$25bo$24bobo$25bo!"},
    {"3c10piwave", 45, 29, 90, "4bo17bo17bo$3bobo15bobo15bobo$3bobo15bobo15bobo$3bobo15bobo15bobo4$3bobo15bobo15bobo2$2bo3bo13bo3bo13bo3bo$3b3o15b3o15b3o4$b2o3b2o11b2o3b2o11b2o3b2o$bo5bo11bo5bo11bo5bo$2b5o13b5o13b5o$2bobobo13bobobo13bobobo$bo5bo11bo5bo11bo5bo$bob3obo11bob3obo11bob3obo$bo5bo11bo5bo11bo5bo$4bo17bo17bo$4bo17bo17bo$4bo17bo17bo4$o7bo9bo7bo9bo7bo$o7bo9bo7bo9bo7bo!"},
    {"barbershopreaction", 20, 16, 90, "10bobo$11b2o$bo9bo5bo$2bo14bobo$3o14b2o4$17bo$16b2o$16bobo$8b2o$7bobo2$5bobo$5b2o!"},
    {"cappedp42glidergun", 32, 23, 90, "11b2o$11bo3bob2o$7b2o3b5obo$7bo2bobo$9b2o2bo2b2o$11b2o2bobo$11bobo$12bo$b2o5b2o19bo$2bo5bo18b3o$26bo$18b2o6b2o$3b2ob2o9b2o$18bo$2bobobobo$bo7bo$o2bo3bo2bo$3o5b3o$28b2o$28bo$29b3o$b2o5b2o21bo$b2o5b2o!"},
    {"p49bumperloop", 40, 40, 90, "12bo$12b3o13bo3bo$3bo11bo8bo2bobobobo2bo$2b2o10b2o8bobo2bobo2bobo$10b2o13bo2b2ob2o2bo$bobo2b3ob2o17bobo$bo5bo12b2o4b2o5b2o$2b5o12b3o4bo7bo$19bo8bo3bo$2b5o12b2o$bo5bo17bo2bo3bo2bo$bobo2b3ob2o14b2o5b2o$10b2o$2b2o34b2o$3bo34bo$36bobo$36b2o$7bo$5b2o2bo$8b2o$30b2o$30bo2b2o$32bo$2b2o$bobo$bo34bo$2o34b2o$28b2o$5b2o5b2o14b2ob3o2bobo$4bo2bo3bo2bo17bo5bo$19b2o12b5o$7bo3bo8bo$5bo7bo4b3o12b5o$5b2o5b2o4b2o12bo5bo$8bobo17b2ob3o2bobo$4bo2b2ob2o2bo13b2o$3bobo2bobo2bobo8b2o10b2o$3bo2bobobobo2bo8bo11bo$7bo3bo13b3o$27bo!"},
    {"p91piheptominohassler", 44, 42, 90, "2b2o$b4o$obob2o$2o3b2o$5bo$7bo$4b3o18bo9bo$3b2o2b2o16b3o5b3o$2o2b2o22bo3bo$2b3o22b2o3b2o$bo$3bo35b2o$2b2o3b2o30bo$3b2obobo31bo$4b4o31b2o$5b2o2$42b2o$42b2o$12bobo$12bobo14b3o$12b3o14bobo$29bobo$2o$2o2$37b2o$3b2o31b4o$3bo31bobob2o$4bo30b2o3b2o$3b2o35bo$42bo$10b2o3b2o22b3o$11bo3bo22b2o2b2o$8b3o5b3o16b2o2b2o$8bo9bo18b3o$36bo$38bo$37b2o3b2o$38b2obobo$39b4o$40b2o!"},
    {"tubeater1", 29, 23, 90, "8bo$7b2o$7bobo2$10b2o$10b2o$23b3o$bo6b2o3bo9bo$2o5bo2bobobo9bo$obo3b2obo3bobo10b3o$4bo9bobo$3bo11bobo5b2o$3bo2bo9bobo4bobobo$17bobo3bo3b2o$18bo5bo$19bo2b2o2bo$21bob4o$22b3o3bo$26b2o$27bo$27b2o$26bo$27b2o!"},
    {"frutterfly", 12, 5, 90, "3o6b3o$3b2o2b2o2$b10o$5b2o!"},
    {"p5reflectorwithgliders", 29, 25, 90, "21bo7b$8b2o6b2o2bo8b$5bo2bobo4b2o3b3o6b$4bobobobo6bo11b$3bobobo2b2o17b$3bobobobo2bo16b$2ob2ob2obob3o8b2o5b$obo10bo4b2o2b2o5b$2bob2obobo3bo3bobo9b$2bo2bo7bo4bo10b$3bo3bobo3bo11b2o2b$4b3ob2ob2o6bobo2bo2bob$6bo4bo9b4o4b$7b3obo11b3o3b$10bob2o2b2obo7bob$9bo2bo3bobo7bobo$9b2o2b3ob2o8b2o$18bo10b$13b2o14b$12bo2bobobo9b$12b2ob3ob3o7b$13bobo2bo3bo6b$13bob2obo2b2o6b$14bo2bo11b$15b2o!"},
    {"piportraitor", 24, 24, 90, "11b2o11b$6b2obo4bob2o6b$6bo10bo6b$7b2o6b2o7b$4b3o2b6o2b3o4b$4bo2bo8bo2bo4b$b2obobo10bobob2ob$bobobo12bobobob$3bo16bo3b$bo2bo14bo2bob$4bo7b3o4bo4b$o3bo7bobo4bo3bo$o3bo7bobo4bo3bo$4bo14bo4b$bo2bo14bo2bob$3bo16bo3b$bobobo12bobobob$b2obobo10bobob2ob$4bo2bo8bo2bo4b$4b3o2b6o2b3o4b$7b2o6b2o7b$6bo10bo6b$6b2obo4bob2o6b$11b2o!"},
    {"p25singlelumpsofmuckhassler", 47, 32, 90, "7b2o6b2o$bob2obobo6bobob2obo$b2obobo10bobob2o$7bo8bo$6b2o8b2o$6b4o4b4o$9bo4bo$9b6o2$4b2o12b2o$4b2ob2o6b2ob2o3b2o4b2o$8b8o8bo4bobo4b2o3b2o$9b6o9bob2obo2bo3bobobobo$10b4o9b2obobob2o6bobo2b2o$21bo4bobobo5bobob2obo$21bob2o5bo5bobo2bobo$5b2o8bobo2b2o2b3o4b2ob4o2b2ob2o$5bobo8bo3b3o5b2o4bo6bobo2bo$6b2o12b3o6b2o12bob2o$2b2o16b2o2b3o3b5o4bobobo$bobo8b3o6bob2o4bo5bo3bo3bo$bo10bobo6bo4bobob5o5b3o$2o10bo2bo7b2obob2o8bobo$13bobo8bob2o3b2o5b2o$13b3o8bo4b2obo$7bob2o6b2obo4b3obo$5b3ob2o6b2ob3o4bobo$4bo18bo4bo$5b3ob2o6b2ob3o$7bobo8bobo$7bobo8bobo$8bo10bo!"},
    {"foxclockcatalystexamples", 33, 33, 90, "28bo$7b2o18bobo$6bo2bo16bo2bo$7b2o18b2o2$6bo4bo14bo4bo$2bobobo2bobo10bobobo2bobo$4bobo3bobo11bobo3bobo$2o8bo9b2o8bo$2bo2bo16bo2bo$4bo19bo$4bo19bo10$7b2o13bob2ob2o$8bo13b2obobo$7bo19bo$7b2o18b2o2$6bo4bo14bo4bo$2bobobo2bobo10bobobo2bobo$4bobo3bobo11bobo3bobo$2o8bo9b2o8bo$2bo2bo16bo2bo$4bo19bo$4bo19bo!"},
    {"queenbeeturningreaction", 10, 11, 90, "bo8b$2b2o6b$b2o7b2$o9b$obo7b$bobo6b$bo2bo5b$bobo4b2o$obo4b2ob$o8bo!"},
    {"backrake1puffer2phase", 27, 15, 90, "5b3o11b3o$4bo3bo9bo3bo$3b2o4bo7bo4b2o$2bobob2ob2o5b2ob2obobo$b2obo4bob2ob2obo4bob2o$o4bo3bo2bobo2bo3bo4bo$12bobo$2o7b2obobob2o7b2o$12bobo$6b3o9b3o$6bo3bo5bo3bo$6bobo8bo3bo$21bo$17bo2bo$18b3o!"},
    {"cribbage", 32, 21, 90, "4b2o$4bo$b2obo10bo$bo2b2o9b3o$3bo2bo11bo$bob3obo9b2o$obo4bo$o2b3o15bo$b2o2bo5bo8b2o7b2o$3b2o6bo16bobo$3bo7bo8bo7bo$bobo16bo6b2o$b2o7b2o8bo5bo2b2o$10bo15b3o2bo$24bo4bobo$13b2o9bob3obo$13bo11bo2bo$14b3o9b2o2bo$16bo10bob2o$27bo$26b2o!"},
    {"p140uturnerloop", 53, 53, 90, "16bo$11b2o3b2o$11b2o3b2o$16bo$14bo2bo$14bob3o$13b2o3bo$12bo3b2o$12b3obo$13bo2bo13bo$14bo14bobo$13b2o3b2o10bo19b2o$13b2o3b2o24b2o4b2o$14bo25b2ob2obo$39b4obob3o2$43b3obob4o$45bob2ob2o$40b2o4b2o$40b2o2$10bo$9bobo$10bo6b2o$16bobo$15b3o$15b3o17b3o$35b3o$34bobo$34b2o6bo$41bobo$42bo2$11b2o$5b2o4b2o$b2ob2obo$4obob3o2$4b3obob4o$6bob2ob2o25bo$b2o4b2o24b2o3b2o$b2o19bo10b2o3b2o$21bobo14bo$22bo13bo2bo$36bob3o$35b2o3bo$34bo3b2o$34b3obo$35bo2bo$36bo$35b2o3b2o$35b2o3b2o$36bo!"},
};
static const LifeRule LIFE_LIB3_RULES[LIFE_LIB3_SEED_KIND_COUNT] = {
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
    {0x008, 0x00C}, /* B3/S23 */
};
static_assert(sizeof(LIFE_LIB3_SEEDS) / sizeof(LIFE_LIB3_SEEDS[0]) == LIFE_LIB3_SEED_KIND_COUNT,
              "Update LIFE_LIB3_SEED_KIND_COUNT when adding a pattern");
static_assert(sizeof(LIFE_LIB3_RULES) / sizeof(LIFE_LIB3_RULES[0]) == LIFE_LIB3_SEED_KIND_COUNT,
              "Each library-3 pattern needs one rule");

/* Tiled copies of the tile-safe lib3 patterns (kinds 441-578). Same tiled
   verification as tiled2; sources are lib3-relative indices. */
static const int LIFE_TILED3_SOURCES[LIFE_TILED3_KIND_COUNT] = {
    0, 1, 4, 5, 9, 10, 14, 15, 17, 18, 19, 26, 28, 32, 34, 35, 36, 38, 40, 43, 46, 47, 49, 50, 52, 53, 54, 59, 64, 65, 67, 68, 69, 70, 72, 74, 75, 77, 81, 82, 92, 93, 94, 96, 97, 99, 101, 102, 103, 105, 111, 115, 117, 118, 121, 123, 131, 132, 135, 136, 137, 138, 139, 140, 141, 144, 145, 147, 150, 154, 156, 158, 160, 161, 162, 163, 166, 167, 168, 172, 174, 175, 176, 177, 178, 181, 182, 185, 186, 188, 190, 191, 196, 201, 203, 209, 211, 212, 215, 216, 217, 218, 219, 223, 225, 227, 231, 232, 234, 237, 238, 240, 241, 244, 245, 246, 252, 257, 259, 260, 263, 264, 265, 266, 267, 269, 270, 274, 275, 276, 279, 284, 288, 289, 293, 294, 295, 298
};
static_assert(sizeof(LIFE_TILED3_SOURCES) / sizeof(LIFE_TILED3_SOURCES[0]) == LIFE_TILED3_KIND_COUNT,
              "Update LIFE_TILED3_KIND_COUNT when adding a tiled copy");

// Peak generations for the oscillator kinds, recovered from the curation
// manifests (the period was already measured there — no re-simulation).
// An oscillator shows its full character within one period; two periods
// plus a margin guarantees the peak lands on screen. Active evolvers keep
// the 400-generation budget below.
static const struct { int kind; int gens; } LIFE_PEAK_GENS[] = {
    {141, 220},
    {142, 32},
    {143, 230},
    {145, 98},
    {146, 208},
    {147, 116},
    {149, 52},
    {150, 24},
    {151, 26},
    {154, 290},
    {155, 98},
    {156, 24},
    {158, 256},
    {159, 84},
    {160, 258},
    {162, 116},
    {163, 24},
    {164, 276},
    {167, 30},
    {168, 24},
    {169, 28},
    {170, 132},
    {173, 24},
    {175, 26},
    {176, 30},
    {177, 454},
    {178, 260},
    {179, 104},
    {180, 78},
    {181, 28},
    {184, 24},
    {186, 110},
    {187, 482},
    {188, 124},
    {190, 90},
    {191, 24},
    {193, 36},
    {194, 24},
    {195, 26},
    {196, 26},
    {197, 84},
    {198, 296},
    {199, 78},
    {200, 24},
    {201, 204},
    {202, 184},
    {203, 144},
    {204, 212},
    {205, 108},
    {206, 26},
    {207, 24},
    {208, 84},
    {209, 44},
    {210, 98},
    {211, 152},
    {212, 110},
    {213, 24},
    {215, 106},
    {216, 24},
    {217, 40},
    {218, 24},
    {219, 312},
    {220, 86},
    {221, 188},
    {222, 332},
    {223, 32},
    {225, 110},
    {226, 140},
    {228, 160},
    {229, 52},
    {231, 100},
    {232, 48},
    {233, 284},
    {234, 276},
    {235, 40},
    {237, 26},
    {238, 68},
    {240, 40},
    {241, 24},
    {242, 64},
    {243, 28},
    {244, 420},
    {245, 80},
    {246, 24},
    {248, 392},
    {249, 24},
    {251, 156},
    {252, 184},
    {256, 104},
    {258, 492},
    {259, 64},
    {262, 24},
    {264, 140},
    {265, 110},
    {267, 24},
    {268, 268},
    {269, 132},
    {270, 68},
    {272, 116},
    {273, 44},
    {274, 24},
    {275, 148},
    {276, 116},
    {277, 72},
    {278, 28},
    {279, 32},
    {280, 40},
    {281, 24},
    {282, 26},
    {283, 24},
    {285, 140},
    {286, 284},
    {287, 296},
    {288, 24},
    {289, 56},
    {290, 552},
    {291, 70},
    {292, 24},
    {293, 48},
    {294, 84},
    {295, 188},
    {297, 30},
    {299, 46},
    {300, 26},
    {301, 26},
    {302, 24},
    {303, 274},
    {304, 30},
    {305, 108},
    {306, 50},
    {307, 100},
    {308, 26},
    {309, 114},
    {310, 80},
    {311, 28},
    {313, 80},
    {314, 470},
    {315, 58},
    {316, 30},
    {317, 56},
    {318, 30},
    {319, 32},
    {320, 48},
    {323, 34},
    {325, 24},
    {326, 130},
    {327, 224},
    {329, 30},
    {330, 244},
    {331, 66},
    {332, 48},
    {333, 24},
    {334, 52},
    {337, 42},
    {341, 160},
    {342, 80},
    {344, 24},
    {345, 328},
    {351, 116},
    {352, 28},
    {353, 24},
    {356, 108},
    {357, 512},
    {358, 104},
    {359, 176},
    {360, 172},
    {361, 308},
    {363, 204},
    {364, 116},
    {365, 32},
    {366, 212},
    {367, 116},
    {368, 24},
    {372, 24},
    {373, 148},
    {375, 44},
    {377, 512},
    {378, 26},
    {379, 340},
    {380, 152},
    {381, 60},
    {382, 36},
    {384, 32},
    {385, 176},
    {386, 242},
    {387, 92},
    {388, 116},
    {390, 300},
    {392, 62},
    {393, 208},
    {395, 96},
    {396, 50},
    {397, 100},
    {398, 24},
    {399, 84},
    {400, 40},
    {401, 108},
    {403, 26},
    {404, 30},
    {405, 62},
    {406, 78},
    {407, 24},
    {408, 34},
    {409, 76},
    {410, 180},
    {411, 76},
    {415, 92},
    {416, 44},
    {417, 60},
    {419, 52},
    {420, 66},
    {421, 228},
    {423, 72},
    {424, 80},
    {425, 178},
    {427, 24},
    {428, 104},
    {429, 118},
    {430, 202},
    {432, 28},
    {434, 84},
    {435, 70},
    {436, 24},
    {437, 24},
    {439, 58},
    {440, 300},
};

// How long a life kind runs. The old fixed 18 s (+ jitter) cut slow patterns
// off before the interesting thing happened: at 90 ms/generation a period-100
// oscillator needs 9 s per cycle, and the long-period hasslers (p240) need
// 21.6 s for ONE cycle. Seed kinds now run long enough for at least three
// full periods (or 400 generations for active evolvers), capped at 90 s so
// the clock still moves on. Rule kinds and tiled copies keep the base length.
Uint32 life_kind_duration_ms(int kind) {
  const LifeSeed *s = NULL;
  if (kind >= LIFE_RULE_KIND_COUNT && kind < LIFE_EXTRA_FIRST) {
    s = &LIFE_SEEDS[kind - LIFE_RULE_KIND_COUNT];
  } else if (kind >= LIFE_LATE_SEED_FIRST && kind < LIFE_B2S_FIRST) {
    s = &LIFE_LATE_SEEDS[kind - LIFE_LATE_SEED_FIRST];
  } else if (kind >= LIFE_B2S_FIRST && kind < LIFE_MIRROR_FIRST) {
    s = &LIFE_B2S_SEEDS[kind - LIFE_B2S_FIRST];
  } else if (kind >= LIFE_MIRROR_FIRST && kind < LIFE_LIB_FIRST) {
    s = &LIFE_MIRROR_SEEDS[kind - LIFE_MIRROR_FIRST];
  } else if (kind >= LIFE_LIB_FIRST && kind < LIFE_TILED_FIRST) {
    s = &LIFE_LIB_SEEDS[kind - LIFE_LIB_FIRST];
  } else if (kind >= LIFE_LIB2_FIRST && kind < LIFE_TILED2_FIRST) {
    s = &LIFE_LIB2_SEEDS[kind - LIFE_LIB2_FIRST];
  } else if (kind >= LIFE_LIB3_FIRST && kind < LIFE_TILED3_FIRST) {
    s = &LIFE_LIB3_SEEDS[kind - LIFE_LIB3_FIRST];
  }
  if (!s) return 18000;  // rule kinds and tiled copies: the base length
  // Oscillators: two full periods + margin, so the peak is never missed.
  // Active evolvers: 400 generations (verified alive at 300 in curation).
  int gens = 400;
  for (size_t i = 0; i < sizeof(LIFE_PEAK_GENS) / sizeof(LIFE_PEAK_GENS[0]); i++) {
    if (LIFE_PEAK_GENS[i].kind == kind) { gens = LIFE_PEAK_GENS[i].gens; break; }
  }
  Uint32 ms = (Uint32)s->generation_ms * (Uint32)gens;
  // Both directions: slow patterns get long enough to peak, fast ones don't
  // overstay — a period-2 blinker has told its whole story in a few seconds.
  // Floor 8 s (a glance), cap 90 s (the clock moves on).
  if (ms < 8000u) ms = 8000u;
  if (ms > 90000u) ms = 90000u;
  return ms;
}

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
  enum { MAX_SIDE = 256, MAX_CELLS = MAX_SIDE * MAX_SIDE, RULE_GENERATION_MS = 280, TRAIL_STEP = 90 };
  // Preserve generations between paint frames; catch up in fixed time steps.
  static Uint8 boards[2][MAX_CELLS];
  // Brightness of a cell that has just died, counting down to zero (rule kinds only).
  static Uint8 trails[MAX_CELLS];
  static int cached_kind = -1, cached_cols = 0, cached_rows = 0, cached_board = 0;
  static Uint32 cached_seed = 0, cached_generation = 0;
  if (kind < 0 || kind >= LIFE_GALLERY_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;
  // Three tiled bands, each repeating a source band's patterns across a fine
  // grid: tiled (86-96) of the rule kinds, tiled2 (127-140) of lib2, tiled3
  // (441-578) of lib3. Only tile-safe sources are listed (verified bounded).
  const bool tiled = kind >= LIFE_TILED_FIRST && kind < LIFE_LIB2_FIRST;
  const bool tiled2 = kind >= LIFE_TILED2_FIRST && kind < LIFE_LIB3_FIRST;
  const bool tiled3 = kind >= LIFE_TILED3_FIRST;
  const bool any_tiled = tiled || tiled2 || tiled3;
  const int base = tiled ? LIFE_TILED_SOURCES[kind - LIFE_TILED_FIRST]
                 : tiled2 ? LIFE_LIB2_FIRST + LIFE_TILED2_SOURCES[kind - LIFE_TILED2_FIRST]
                 : tiled3 ? LIFE_LIB3_FIRST + LIFE_TILED3_SOURCES[kind - LIFE_TILED3_FIRST]
                 : kind;

  const LifeSeed *life_seed = NULL;
  if (kind >= LIFE_RULE_KIND_COUNT && kind < LIFE_EXTRA_FIRST) {
    life_seed = &LIFE_SEEDS[kind - LIFE_RULE_KIND_COUNT];
  } else if (kind >= LIFE_LATE_SEED_FIRST && kind < LIFE_B2S_FIRST) {
    life_seed = &LIFE_LATE_SEEDS[kind - LIFE_LATE_SEED_FIRST];
  } else if (kind >= LIFE_B2S_FIRST && kind < LIFE_MIRROR_FIRST) {
    life_seed = &LIFE_B2S_SEEDS[kind - LIFE_B2S_FIRST];
  } else if (kind >= LIFE_MIRROR_FIRST && kind < LIFE_LIB_FIRST) {
    life_seed = &LIFE_MIRROR_SEEDS[kind - LIFE_MIRROR_FIRST];
  } else if (tiled2) {
    life_seed = &LIFE_LIB2_SEEDS[LIFE_TILED2_SOURCES[kind - LIFE_TILED2_FIRST]];
  } else if (tiled3) {
    life_seed = &LIFE_LIB3_SEEDS[LIFE_TILED3_SOURCES[kind - LIFE_TILED3_FIRST]];
  } else if (kind >= LIFE_LIB3_FIRST && kind < LIFE_TILED3_FIRST) {
    life_seed = &LIFE_LIB3_SEEDS[kind - LIFE_LIB3_FIRST];
  } else if (kind >= LIFE_LIB2_FIRST && kind < LIFE_TILED2_FIRST) {
    life_seed = &LIFE_LIB2_SEEDS[kind - LIFE_LIB2_FIRST];
  } else if (kind >= LIFE_LIB_FIRST && !tiled) {
    life_seed = &LIFE_LIB_SEEDS[kind - LIFE_LIB_FIRST];
  }
  // Rule kinds use finer cells than seeds, which are drawn large. Tiled seed
  // copies (tiled2/tiled3) use the SAME fine grid as the old tiled rule kinds:
  // many small copies, high resolution, not one big stretched pattern.
  const bool fine_grid = !life_seed || tiled2 || tiled3;
  int cell_size = scale / (fine_grid ? 160 : 96);
  int min_cell = fine_grid ? 3 : 4;
  if (cell_size < min_cell) cell_size = min_cell;
  if (life_seed && !fine_grid) {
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
    memset(trails, 0, (size_t)columns * rows);
    const LifeStart *start = life_seed ? NULL : life_rule_start(base);
    if (life_seed && any_tiled) {
      // Tile copies of the seed pattern across the grid, with a gap between
      // copies (tiled2/tiled3). Only tile-safe sources are listed: each copy
      // stays bounded, verified for 300 generations by the curation tools.
      enum { TILE_GAP = 4 };
      int step_x = life_seed->width + TILE_GAP, step_y = life_seed->height + TILE_GAP;
      for (int ty = 0; ty < rows; ty += step_y) {
        for (int tx = 0; tx < columns; tx += step_x) {
          life_seed_rle(board, columns, rows, tx, ty, life_seed->rle);
        }
      }
    } else if (life_seed) {
      // Center the pattern's ACTUAL ink, not its declared box: some RLE
      // headers carry empty margin rows/columns (one lib3 pattern has 12
      // empty columns on the right), which would push the ink off-center.
      int min_x = life_seed->width, min_y = life_seed->height, max_x = -1, max_y = -1;
      {
        int x = 0, y = 0, run = 0;
        for (const char *cursor = life_seed->rle; *cursor; cursor++) {
          char ch = *cursor;
          if (isdigit((unsigned char)ch)) {
            run = run * 10 + (ch - '0');
          } else if (ch == 'b' || ch == 'o') {
            int count = run ? run : 1;
            if (ch == 'o') {
              if (x < min_x) min_x = x;
              if (x + count - 1 > max_x) max_x = x + count - 1;
              if (y < min_y) min_y = y;
              if (y > max_y) max_y = y;
            }
            x += count;
            run = 0;
          } else if (ch == '$') {
            y += run ? run : 1;
            x = 0;
            run = 0;
          } else if (ch == '!') {
            break;
          }
        }
      }
      if (max_x < 0) { min_x = 0; min_y = 0; max_x = life_seed->width - 1; max_y = life_seed->height - 1; }
      int ink_w = max_x - min_x + 1, ink_h = max_y - min_y + 1;
      life_seed_rle(board, columns, rows, (columns - ink_w) / 2 - min_x,
                    (rows - ink_h) / 2 - min_y, life_seed->rle);
    } else if (start && tiled) {
      // Tile copies of the pattern across the grid, with a gap between copies.
      enum { TILE_GAP = 4 };
      int step_x = start->width + TILE_GAP, step_y = start->height + TILE_GAP;
      for (int ty = 0; ty < rows; ty += step_y) {
        for (int tx = 0; tx < columns; tx += step_x) {
          life_seed_rle(board, columns, rows, tx, ty, start->rle);
        }
      }
    } else if (start && start->width <= 64 && start->height <= 64) {
      // Stretch the pattern to fill the whole grid. Decode it once into a small buffer, then
      // sample that buffer for every cell, so the start covers the screen edge to edge.
      static Uint8 pattern[64 * 64];
      memset(pattern, 0, sizeof(pattern));
      life_seed_rle(pattern, start->width, start->height, 0, 0, start->rle);
      for (int y = 0; y < rows; y++) {
        int src_y = y * start->height / rows;
        for (int x = 0; x < columns; x++) {
          int src_x = x * start->width / columns;
          board[y * columns + x] = pattern[src_y * start->width + src_x];
        }
      }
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

  int generation_ms = life_seed ? life_seed->generation_ms : RULE_GENERATION_MS;
  Uint32 target_generation = phase / generation_ms;
  while (cached_generation < target_generation) {
    int next_board = 1 - cached_board;
    const Uint8 *current = boards[cached_board];
    Uint8 *next = boards[next_board];
    // All library bands (lib, lib2, lib3 and their tiled copies) run B3/S23;
    // the tiled bands resolve to their source kind first.
    const int rule_kind = any_tiled ? base : kind;
    const LifeRule rule = life_seed ? (rule_kind >= LIFE_LIB3_FIRST ? LIFE_LIB3_RULES[rule_kind - LIFE_LIB3_FIRST]
                                       : rule_kind >= LIFE_LIB2_FIRST ? LIFE_LIB2_RULES[rule_kind - LIFE_LIB2_FIRST]
                                       : rule_kind >= LIFE_LIB_FIRST ? LIFE_LIB_RULES[rule_kind - LIFE_LIB_FIRST]
                                       : rule_kind >= LIFE_MIRROR_FIRST ? LIFE_MIRROR_RULES[rule_kind - LIFE_MIRROR_FIRST]
                                       : rule_kind >= LIFE_B2S_FIRST ? B2S_LIFE_RULE : CONWAY_LIFE_RULE)
                                    : life_rule_for(base);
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
        Uint8 next_age = survives ? (age == 255 ? age : age + 1) : born ? 1 : 0;
        next[y * columns + x] = next_age;
        Uint8 *trail = &trails[y * columns + x];
        if (next_age) {
          *trail = 0;
        } else if (alive) {
          *trail = 255;  // just died: start the fade-out
        } else if (*trail > TRAIL_STEP) {
          *trail -= TRAIL_STEP;
        } else {
          *trail = 0;
        }
      }
    }
    cached_board = next_board;
    cached_generation++;
  }

  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 5, 9, 22,
          (Uint8)(32.0 * fade));
  int cell_w = (surface->w + columns - 1) / columns;
  int cell_h = (surface->h + rows - 1) / rows;
  // Rule kinds leave a one-pixel gap between cells so the grid reads as cells. Seeds stay solid.
  int gap = (!life_seed && cell_w >= 4 && cell_h >= 4) ? 1 : 0;
  const Uint8 *board = boards[cached_board];
  for (int y = 0; y < rows; y++) {
    for (int x = 0; x < columns; x++) {
      Uint8 age = board[y * columns + x];
      Uint8 trail = trails[y * columns + x];
      if (!age && (life_seed || !trail)) continue;
      int left = x * cell_w, top = y * cell_h;
      int right = left + cell_w - 1 - gap, bottom = top + cell_h - 1 - gap;
      if (right >= surface->w) right = surface->w - 1;
      if (bottom >= surface->h) bottom = surface->h - 1;
      if (!age) {
        // A cell that has just died fades out over a few generations instead of vanishing.
        Uint8 red, green, blue;
        life_color(kind * 0.071 + phase / 36000.0, &red, &green, &blue);
        boxRGBA(surface, left, top, right, bottom, red, green, blue,
                (Uint8)(trail * 0.6 * fade));
        continue;
      }
      // Seeds stay in a narrow gold-to-red band that shifts gently with age and time.
      // Seeds each get their own hue: the golden-ratio step spreads neighbouring kinds apart on the
      // colour wheel, with the same slow drift as before.
      double hue = life_seed ? fmod(kind * 0.61803398875 + 0.03 * sin(age * 0.045) + 0.02 * sin(phase / 12000.0) + 1.0, 1.0)
                             : kind * 0.071 + age * 0.009 + phase / 36000.0;
      Uint8 red, green, blue;
      life_color(hue, &red, &green, &blue);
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
