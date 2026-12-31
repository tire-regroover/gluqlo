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
  const bool tiled = kind >= LIFE_TILED_FIRST && kind < LIFE_LIB2_FIRST;
  const int base = tiled ? LIFE_TILED_SOURCES[kind - LIFE_TILED_FIRST] : kind;

  const LifeSeed *life_seed = NULL;
  if (kind >= LIFE_RULE_KIND_COUNT && kind < LIFE_EXTRA_FIRST) {
    life_seed = &LIFE_SEEDS[kind - LIFE_RULE_KIND_COUNT];
  } else if (kind >= LIFE_LATE_SEED_FIRST && kind < LIFE_B2S_FIRST) {
    life_seed = &LIFE_LATE_SEEDS[kind - LIFE_LATE_SEED_FIRST];
  } else if (kind >= LIFE_B2S_FIRST && kind < LIFE_MIRROR_FIRST) {
    life_seed = &LIFE_B2S_SEEDS[kind - LIFE_B2S_FIRST];
  } else if (kind >= LIFE_MIRROR_FIRST && kind < LIFE_LIB_FIRST) {
    life_seed = &LIFE_MIRROR_SEEDS[kind - LIFE_MIRROR_FIRST];
  } else if (kind >= LIFE_LIB2_FIRST) {
    life_seed = &LIFE_LIB2_SEEDS[kind - LIFE_LIB2_FIRST];
  } else if (kind >= LIFE_LIB_FIRST && !tiled) {
    life_seed = &LIFE_LIB_SEEDS[kind - LIFE_LIB_FIRST];
  }
  // Rule kinds use finer cells than seeds, which are drawn large.
  int cell_size = scale / (life_seed ? 96 : 160);
  int min_cell = life_seed ? 4 : 3;
  if (cell_size < min_cell) cell_size = min_cell;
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
    memset(trails, 0, (size_t)columns * rows);
    const LifeStart *start = life_seed ? NULL : life_rule_start(base);
    if (life_seed) {
      life_seed_rle(board, columns, rows, (columns - life_seed->width) / 2,
                    (rows - life_seed->height) / 2, life_seed->rle);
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
    const LifeRule rule = life_seed ? (kind >= LIFE_LIB2_FIRST ? LIFE_LIB2_RULES[kind - LIFE_LIB2_FIRST]
                                       : kind >= LIFE_LIB_FIRST ? LIFE_LIB_RULES[kind - LIFE_LIB_FIRST]
                                       : kind >= LIFE_MIRROR_FIRST ? LIFE_MIRROR_RULES[kind - LIFE_MIRROR_FIRST]
                                       : kind >= LIFE_B2S_FIRST ? B2S_LIFE_RULE : CONWAY_LIFE_RULE)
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
