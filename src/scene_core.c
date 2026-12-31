#include "scene_core.h"
#include "diagnostics.h"
#include "gfx_primitives.h"
#include "scene_gallery.h"
#include <time.h>

double hash_noise(int x, int y, Uint32 seed) {
  Uint32 value = (Uint32)x * 374761393u + (Uint32)y * 668265263u + seed * 2246822519u;
  value = (value ^ (value >> 13)) * 1274126177u;
  value ^= value >> 16;
  return value / 4294967295.0;
}


double smooth_noise(double x, double y, Uint32 seed) {
  int x0 = (int)floor(x);
  int y0 = (int)floor(y);
  double fx = x - x0;
  double fy = y - y0;
  fx = fx * fx * (3.0 - 2.0 * fx);
  fy = fy * fy * (3.0 - 2.0 * fy);
  double top = hash_noise(x0, y0, seed) * (1.0 - fx) + hash_noise(x0 + 1, y0, seed) * fx;
  double bottom = hash_noise(x0, y0 + 1, seed) * (1.0 - fx) + hash_noise(x0 + 1, y0 + 1, seed) * fx;
  return top * (1.0 - fy) + bottom * fy;
}


Uint8 blend_channel(Uint8 from, Uint8 to, double amount) {
  if (amount < 0.0) amount = 0.0;
  if (amount > 1.0) amount = 1.0;
  return (Uint8)(from + (to - from) * amount);
}


double smooth_step(double edge0, double edge1, double value) {
  double t = (value - edge0) / (edge1 - edge0);
  if (t < 0.0) t = 0.0;
  if (t > 1.0) t = 1.0;
  return t * t * (3.0 - 2.0 * t);
}


// Height of the three ground ridges as a fraction of the screen height at
// horizontal position nx (0..1). Effects use it to sit things on the ground.
double ridge_height(int layer, double nx) {
  Uint32 hill_seed = scene_offset ^ ridge_offset;
  double far_shift = (hill_seed % 9973) * 0.13;
  double mid_shift = ((hill_seed / 7) % 9967) * 0.17;
  double near_shift = ((hill_seed / 13) % 9949) * 0.19;
  switch (layer) {
    case RIDGE_FAR:
      return 0.68 + (smooth_noise(nx * 3.6 + far_shift, 1.0, 907) - 0.5) * 0.13;
    case RIDGE_MIDDLE:
      return 0.79 + (smooth_noise(nx * 5.2 + 8.0 + mid_shift, 2.0, 1013) - 0.5) * 0.10;
    default:
      return 0.88 + (smooth_noise(nx * 8.0 - 3.0 + near_shift, 3.0, 1123) - 0.5) * 0.09;
  }
}

/*
 * Scheduled effects
 *
 * Time is split into slots of `cycle` ms. Each slot gets a seed and may be
 * gated off (it only runs when seed % gate == 0). When a slot is active the
 * effect runs for `duration` ms (plus seeded jitter), either from the start
 * of the slot or at a seeded offset inside it, fading in and out.
 *
 * Effects that share a non-zero `group` never overlap: when their runs
 * collide, the one with the lowest `priority` number plays and the others
 * skip that slot entirely (so nothing pops in half way through). `accept`
 * lets an effect declare that a slot has nothing to show, which keeps empty
 * slots from blocking other effects.
 *
 * Effects call effect_window() and draw only if it returns true. With
 * `-effect NAME[:KIND]` only that effect runs, back to back, ignoring gates.
 *
 * To add an effect: write render_xxx() starting with effect_window(), add an
 * EffectSpec below, add it to effect_table[], and call it from
 * render_backdrop() (or render_clock() for overlays drawn over the cards).
 */

typedef struct {
  Uint32 seed;
  Uint32 duration;
  Uint64 start;  // absolute start time (ms)
} EffectRun;

// Rare sky kinds from RARE_SKY_CLASSIC_KINDS up are the rarer ones: only 1 slot
// in 7 shows them.
static bool rare_sky_accept(Uint32 slot, Uint32 seed) {
  int kind = (seed >> 24) % RARE_SKY_KINDS;
  if (kind < RARE_SKY_CLASSIC_KINDS) return true;
  return (slot * 2654435761u + 0x9e3779b9u) % 7 == 0;
}


enum {
  ATMOSPHERE_KINDS = 4,
  CLASSIC_DEMOSCENE_KINDS = 32, /* demoscene kinds 0-31: classic effects */
  DEMOSCENE_KINDS = CLASSIC_DEMOSCENE_KINDS + DEMOSCENE_GALLERY_KIND_COUNT,
  FRACTAL_TORUS_SKY_KIND = 143,
  LONG_VISUAL_DURATION = 28000,
  RETRO_VISUAL_DURATION = 90000
};

enum {
  DEMOSCENE_START = ATMOSPHERE_KINDS,
  FRACTAL_START = ATMOSPHERE_KINDS + DEMOSCENE_KINDS,
  LIFE_START = FRACTAL_START + FRACTAL_KIND_COUNT,
  RETRO_START = LIFE_START + LIFE_GALLERY_KIND_COUNT,
  TREES_START = RETRO_START + RETRO_GALLERY_KIND_COUNT,
  FISH_START = TREES_START + TREES_GALLERY_KIND_COUNT,
  MOON_START = FISH_START + FISH_GALLERY_KIND_COUNT,
  SCHEDULED_VISUAL_KINDS = MOON_START + MOON_GALLERY_KIND_COUNT
};

// Family schedule weights. The flat kind space alone would give each family
// a share proportional to its kind count, so a big gallery (Life's pattern
// library, above all) would swallow the clock as it grows. Instead the slot
// first picks a FAMILY by weight, then a kind uniformly inside it: adding
// kinds to a family changes which of its scenes play, never how often the
// family plays. Weights are relative; tune them here, nowhere else.
// Life is a RARE treat (~5% of scenes) even though its pattern library is
// the biggest kind space: the automata are seasoning, not the meal. The
// demoscene and fractals keep their broad share; the long cinematic
// families (retro/trees/fish/moon) keep theirs.
enum {
  VISUAL_WEIGHT_ATMOSPHERE = 2,
  VISUAL_WEIGHT_DEMOSCENE = 20,
  VISUAL_WEIGHT_FRACTAL = 19,
  VISUAL_WEIGHT_LIFE = 4,
  VISUAL_WEIGHT_RETRO = 9,
  VISUAL_WEIGHT_TREES = 7,
  VISUAL_WEIGHT_FISH = 14,
  VISUAL_WEIGHT_MOON = 8,
  VISUAL_WEIGHT_TOTAL = VISUAL_WEIGHT_ATMOSPHERE + VISUAL_WEIGHT_DEMOSCENE +
                        VISUAL_WEIGHT_FRACTAL + VISUAL_WEIGHT_LIFE +
                        VISUAL_WEIGHT_RETRO + VISUAL_WEIGHT_TREES +
                        VISUAL_WEIGHT_FISH + VISUAL_WEIGHT_MOON
};

// The family a slot's seed rolls, by weight alone.
static int visual_family_roll(Uint32 seed) {
  int pick = (int)((seed >> 16) % VISUAL_WEIGHT_TOTAL);
  if (pick < VISUAL_WEIGHT_ATMOSPHERE) return 0;
  if ((pick -= VISUAL_WEIGHT_ATMOSPHERE) < VISUAL_WEIGHT_DEMOSCENE) return 1;
  if ((pick -= VISUAL_WEIGHT_DEMOSCENE) < VISUAL_WEIGHT_FRACTAL) return 2;
  if ((pick -= VISUAL_WEIGHT_FRACTAL) < VISUAL_WEIGHT_LIFE) return 3;
  if ((pick -= VISUAL_WEIGHT_LIFE) < VISUAL_WEIGHT_RETRO) return 4;
  if ((pick -= VISUAL_WEIGHT_RETRO) < VISUAL_WEIGHT_TREES) return 5;
  if ((pick -= VISUAL_WEIGHT_TREES) < VISUAL_WEIGHT_FISH) return 6;
  return 7;
}

static bool accepted_visual_slot(Uint32 seed) {
  return (seed >> 5) % 6 < 4;
}

// The seed of a visual slot, exactly as effect_run derives it (same formula,
// same mix). Shared so the anti-clump walk below sees the same dice.
static Uint32 visual_slot_seed(Uint32 slot) {
  Uint32 seed = slot * 2654435761u + 0x9e3779b9u;
  seed ^= seed >> 15;
  seed *= 2246822519u;
  seed ^= seed >> 13;
  return seed;
}

// Life never plays twice in a row, however the dice fall: if the previous
// ACCEPTED visual slot was life, this life roll yields to the demoscene.
// Rejected slots don't count — two life rolls separated by empty slots are
// not back-to-back on screen. The walk is bounded (the acceptance gate passes
// 2 slots in 3, so a handful of steps always finds an accepted one) and pure
// in `slot`, so the Next box and the tour see the same answer.
static int scheduled_visual_kind_slot(Uint32 slot, Uint32 seed) {
  int family = visual_family_roll(seed);
  if (family == 3 && accepted_visual_slot(seed)) {
    for (Uint32 back = slot; back > 0 && back > slot - 64;) {
      back--;
      Uint32 prev = visual_slot_seed(back);
      if (!accepted_visual_slot(prev)) continue;
      if (visual_family_roll(prev) == 3) family = 1;
      break;
    }
  }
  // Two independent slices of the seed: the family pick and the kind pick.
  int within = (int)((seed >> 4) & 0xfff);
  int base, count;
  switch (family) {
    case 0: base = 0; count = ATMOSPHERE_KINDS; break;
    case 1: base = DEMOSCENE_START; count = DEMOSCENE_KINDS; break;
    case 2: base = FRACTAL_START; count = FRACTAL_KIND_COUNT; break;
    case 3: base = LIFE_START; count = LIFE_GALLERY_KIND_COUNT; break;
    case 4: base = RETRO_START; count = RETRO_GALLERY_KIND_COUNT; break;
    case 5: base = TREES_START; count = TREES_GALLERY_KIND_COUNT; break;
    case 6: base = FISH_START; count = FISH_GALLERY_KIND_COUNT; break;
    default: base = MOON_START; count = MOON_GALLERY_KIND_COUNT; break;
  }
  return base + within % count;
}


static bool atmosphere_accept(Uint32 slot, Uint32 seed) {
  return accepted_visual_slot(seed) && scheduled_visual_kind_slot(slot, seed) < ATMOSPHERE_KINDS;
}


static bool demoscene_accept(Uint32 slot, Uint32 seed) {
  int kind = scheduled_visual_kind_slot(slot, seed);
  return accepted_visual_slot(seed) && kind >= DEMOSCENE_START && kind < FRACTAL_START;
}


static bool fractal_accept(Uint32 slot, Uint32 seed) {
  int kind = scheduled_visual_kind_slot(slot, seed);
  return accepted_visual_slot(seed) && kind >= FRACTAL_START && kind < LIFE_START;
}


static bool life_accept(Uint32 slot, Uint32 seed) {
  int kind = scheduled_visual_kind_slot(slot, seed);
  return accepted_visual_slot(seed) && kind >= LIFE_START && kind < RETRO_START;
}


static bool retro_accept(Uint32 slot, Uint32 seed) {
  int kind = scheduled_visual_kind_slot(slot, seed);
  if (!accepted_visual_slot(seed) || kind < RETRO_START || kind >= TREES_START) return false;
  /* The intruder alerts (kinds 5-8) are NEVER part of the normal schedule:
     they fire only on SIGUSR1/SIGUSR2, or an explicit menu play / -effect
     item. Their slots stay genuinely empty so they block nothing. */
  int retro_kind = kind - RETRO_START;
  return retro_kind < RETRO_INTRUDERS_ALERT_KIND || retro_kind > RETRO_INTRUDERS_CRITICAL_KIND;
}


static bool trees_accept(Uint32 slot, Uint32 seed) {
  int kind = scheduled_visual_kind_slot(slot, seed);
  return accepted_visual_slot(seed) && kind >= TREES_START && kind < FISH_START;
}


static bool fish_accept(Uint32 slot, Uint32 seed) {
  int kind = scheduled_visual_kind_slot(slot, seed);
  return accepted_visual_slot(seed) && kind >= FISH_START && kind < MOON_START;
}

static bool moon_accept(Uint32 slot, Uint32 seed) {
  return accepted_visual_slot(seed) && scheduled_visual_kind_slot(slot, seed) >= MOON_START;
}

static const EffectSpec EFFECT_ALIEN_WEATHER = {
    "alien_weather", 300000, 0,    4, false,          2246822519u, 52000, 18000, 8,
    false,           5000,   7000, 5, GROUP_TAKEOVER, 1,           NULL};
static const EffectSpec EFFECT_WORLD_JUMP = {
    "world_jump", 360000, 0,   5, false,          2654435761u, 7800, 0, 0,
    false,        350,    450, 4, GROUP_TAKEOVER, 0,           NULL};
const EffectSpec EFFECT_LONG_SCENE = {
    "long_scene", 210000, 0,    5, false,          2246822519u, 72000, 28000, 8,
    true,         6000,   7000, 7, GROUP_TAKEOVER, 2,           NULL};
static const EffectSpec EFFECT_ATMOSPHERE = {
    "atmosphere", 90000, 1, 0, false, 0, 6500, 4000, 9, true, 1300, 1200, ATMOSPHERE_KINDS,
    GROUP_TAKEOVER, 3, atmosphere_accept};
static const EffectSpec EFFECT_DEMOSCENE = {
    "demoscene", 90000, 1, 0, false, 0, 6500, 4000, 9, true, 1300, 1200, DEMOSCENE_KINDS,
    GROUP_TAKEOVER, 3, demoscene_accept};
static const EffectSpec EFFECT_FRACTAL = {
    "fractal", 90000, 1, 0, false, 0, 6500, 4000, 9, true, 1300, 1200, FRACTAL_KIND_COUNT,
    GROUP_TAKEOVER, 3, fractal_accept};
static const EffectSpec EFFECT_LIFE = {
    "life", 90000, 1, 0, false, 0, 18000, 6000, 9, true, 1800, 2200,
    LIFE_GALLERY_KIND_COUNT,
    GROUP_TAKEOVER, 3, life_accept};
/* Retro game scenes: whole-screen homages to classic games. They are longer
   scenes, so they run on a slower cycle with a longer duration than the other
   takeover effects, and their kinds are drawn from the tail of the visual
   kind space like the life kinds. */
const EffectSpec EFFECT_RETRO = {
    "retro", 300000, 1, 0, false, 0, 90000, 30000, 9, true, 4000, 5000,
    RETRO_GALLERY_KIND_COUNT,
    GROUP_TAKEOVER, 3, retro_accept};
/* Trees: whole-screen tree scenes, five in 2D and five in 3D. Like retro they take the
   tail of the visual kind space and run on a slow cycle. */
const EffectSpec EFFECT_TREES = {
    "trees", 300000, 1, 0, false, 0, 60000, 20000, 9, true, 3000, 4000,
    TREES_GALLERY_KIND_COUNT,
    GROUP_TAKEOVER, 3, trees_accept};
/* Fish: whole-screen underwater scenes, from kelp forests to the abyssal dark.
   Like trees they take the tail of the visual kind space on a slow cycle. */
const EffectSpec EFFECT_FISH = {
    "fish", 300000, 1, 0, false, 0, 60000, 20000, 9, true, 3000, 4000,
    FISH_GALLERY_KIND_COUNT,
    GROUP_TAKEOVER, 3, fish_accept};
/* Moon: whole-screen night scenes, the moon as subject — phases, eclipse,
   moonrise, earthshine. Like fish they take the tail of the visual kind
   space on a slow cycle. */
const EffectSpec EFFECT_MOON = {
    "moon", 300000, 1, 0, false, 0, 60000, 20000, 9, true, 3000, 4000,
    MOON_GALLERY_KIND_COUNT,
    GROUP_TAKEOVER, 3, moon_accept};
const EffectSpec EFFECT_FLEET_BATTLE = {"fleet_battle", 240000, 1,    6, false,     0, 60000, 0, 0,
                                        false,          1400,   2200, 6, GROUP_SKY, 0, NULL};
const EffectSpec EFFECT_BACKGROUND_BATTLE = {
    "background_battle", 90000, 1,   9, false, 0, 32000, 0, 0, false, 900, 1700, 5,
    GROUP_SKY,           1,     NULL};
const EffectSpec EFFECT_RARE_SKY = {
    "rare_sky", 48000, 0,   3,   true,           2246822519u, 4200, 3200,
    8,          true,  350, 400, RARE_SKY_KINDS, GROUP_SKY,   2,    rare_sky_accept};
const EffectSpec EFFECT_BATTLE_FLYBY = {"battle_flyby", 60000, 1,    6, false,     0, 14000, 0, 0,
                                        false,          900,   1100, 6, GROUP_SKY, 4, NULL};
const EffectSpec EFFECT_DOGFIGHT = {"dogfight", 75000, 1,   4,    false, 0,         18000, 0,
                                    0,          true,  900, 1100, 6,     GROUP_SKY, 3,     NULL};
/* The stair walker on its own timed slot: one run per 40-minute slot, a random
   start within the slot, and priority 0 so no other effect can block it. It lasts
   50 s. This is its ONLY scheduled appearance — the random hill pool no longer
   deals kind 300 — so the walker keeps its once-per-40-minutes appointment. */
const EffectSpec EFFECT_STAIR_WALK = {
    "stair_walk", 2400000, 0, 0, false, 0, 50000, 0, 0, true, 4000, 5000, 1, GROUP_TAKEOVER, 0,
    NULL};
const EffectSpec EFFECT_HILL_EVENT = {
    "hill_event",     120000,         0, 2,   false, 2654435761u, 36000, 22000, 8, true, 4000, 5000,
    HILL_EVENT_KINDS, GROUP_TAKEOVER, 4, NULL};
const EffectSpec EFFECT_FOREGROUND = {
    "foreground", 180000, 1,   2, false,      2246822519u, 6500, 0, 0,
    false,        650,    900, 4, GROUP_NONE, 0,           NULL};
const EffectSpec EFFECT_SCREEN_FADE = {"screen_fade", 300000, 1,    4, false,      0, 12000, 0, 0,
                                       true,          1800,   1800, 0, GROUP_NONE, 0, NULL};

const EffectSpec *const effect_table[] = {
    &EFFECT_ALIEN_WEATHER,     &EFFECT_WORLD_JUMP,   &EFFECT_LONG_SCENE,  &EFFECT_RARE_SKY,
    &EFFECT_ATMOSPHERE,        &EFFECT_DEMOSCENE,    &EFFECT_FRACTAL,     &EFFECT_LIFE,
    &EFFECT_RETRO,             &EFFECT_TREES,        &EFFECT_FISH,        &EFFECT_MOON,
    &EFFECT_FOREGROUND,        &EFFECT_SCREEN_FADE,
    &EFFECT_BATTLE_FLYBY,      &EFFECT_BACKGROUND_BATTLE, &EFFECT_FLEET_BATTLE,
    &EFFECT_DOGFIGHT,          &EFFECT_HILL_EVENT,        &EFFECT_STAIR_WALK};
const size_t effect_count = sizeof(effect_table) / sizeof(effect_table[0]);

static RunningEffect running_effects[sizeof(effect_table) / sizeof(effect_table[0])];
static bool observing_effects = false;

void observe_effects_begin(bool enabled) {
  observing_effects = enabled;
  if (enabled) memset(running_effects, 0, sizeof(running_effects));
}

const RunningEffect *observed_effects(size_t *count) {
  *count = effect_count;
  return running_effects;
}

static RunningEffect *observed_effect(const EffectSpec *spec) {
  if (!observing_effects) return NULL;
  for (size_t i = 0; i < effect_count; i++)
    if (effect_table[i] == spec) return &running_effects[i];
  return NULL;
}

const EffectSpec *forced_effect = NULL;
int forced_kind = -1;

/* -effect LIST: the events shown one after another, each for its own length
   (cut off after sequence_limit_ms if that is set) and then a pause, looping.
   With -shuffle each pass of the list is in a different random order. */
static SequenceItem *sequence_items = NULL;
static Uint32 *sequence_lengths = NULL;  // each item's time on screen plus its pause
static size_t *sequence_order = NULL;    // the items in the order this pass shows them
static Uint64 *sequence_starts = NULL;   // where each position of the order begins
static size_t sequence_count = 0;
static Uint64 sequence_total = 0;
static Uint32 sequence_limit_ms = 0;
static bool sequence_shuffle = false;
static Uint32 sequence_shuffle_seed = 0;
static Uint64 sequence_order_loop = UINT64_MAX;  // the pass the order above is for
static bool sequence_hold = false;  // the signal alert: staged, timed, no fades

/* The intruder-alert latch (SIGUSR1/SIGUSR2). Each stage lasts exactly three
   minutes on the raw SDL tick clock — immune to scene_offset changes and to
   the 49.7-day tick wrap (unsigned subtraction). A red alert (SIGUSR1) runs
   red for 3 minutes, then steps down to the orange alert for 3 more minutes,
   then releases back to the schedule. An orange alert (SIGUSR2) runs orange
   for 3 minutes and releases. Another signal restarts the whole sequence. */
static const Uint32 ALERT_STAGE_MS = 180000;
static Uint32 alert_stage_started = 0;  // SDL_GetTicks() when this stage began
static bool alert_step_down = false;    // red stage: orange follows before release
static Uint32 alert_saved_offset = 0;   // scene time to return to on release

/*
 * Scene time is the clock every effect, season and weather runs on. It is the
 * SDL tick count plus a per-launch offset, so each launch starts at a
 * different point of the season/weather/effect schedule. -seed N makes the
 * offset reproducible; -effect NAME starts it at 0.
 */
Uint32 scene_offset = 0;
Uint32 ridge_offset = 0;
static const Uint32 SCENE_OFFSET_RANGE = 3600000;

Uint32 scene_time(void) { return SDL_GetTicks() + scene_offset; }

void randomize_hills(Uint32 seed) {
  seed ^= ridge_offset * 2654435761u + 0x9e3779b9u;
  seed ^= seed >> 16;
  seed *= 2246822519u;
  seed ^= seed >> 13;
  ridge_offset = seed ? seed : 1u;
}

Uint32 scene_offset_from_seed(Uint32 seed) {
  seed ^= seed >> 16;
  seed *= 2246822519u;
  seed ^= seed >> 13;
  return seed % SCENE_OFFSET_RANGE;
}


Uint32 random_scene_offset(void) {
  struct timespec now;
  clock_gettime(CLOCK_REALTIME, &now);
  return scene_offset_from_seed((Uint32)now.tv_nsec ^ ((Uint32)now.tv_sec * 2654435761u));
}


const EffectSpec *find_effect(const char *name) {
  for (size_t i = 0; i < effect_count; i++) {
    if (strcmp(effect_table[i]->name, name) == 0) return effect_table[i];
  }
  return NULL;
}


// Returns `kind`, or the kind the running -effect item asks for.
int effect_kind(const EffectSpec *spec, int kind) {
  if (forced_effect == spec && forced_kind >= 0) kind = forced_kind;
  RunningEffect *observed = observed_effect(spec);
  if (observed && observed->spec)
    observed->kind = kind >= 0 && kind < spec->kind_count ? kind : -2;
  return kind;
}


static Uint32 effect_base_duration(const EffectSpec *spec, Uint32 slot, Uint32 seed, bool forced) {
  if (spec == &EFFECT_DEMOSCENE || spec == &EFFECT_FRACTAL) return LONG_VISUAL_DURATION;
  if (spec == &EFFECT_LIFE) {
    /* Seed patterns run long enough to show their interesting phase; rule
       kinds and tiled copies keep the base 18 s. */
    int kind = forced && forced_kind >= 0 ? forced_kind
                                          : scheduled_visual_kind_slot(slot, seed) - LIFE_START;
    if (kind < 0 || kind >= LIFE_GALLERY_KIND_COUNT) kind = 0;
    return life_kind_duration_ms(kind);
  }
  if (spec == &EFFECT_RETRO) {
    /* Each retro kind carries its own scripted length; the seed picks the kind
       the same way scheduled_visual_kind_slot does. */
    int kind = forced && forced_kind >= 0 ? forced_kind
                                          : scheduled_visual_kind_slot(slot, seed) - RETRO_START;
    if (kind < 0 || kind >= RETRO_GALLERY_KIND_COUNT) kind = 0;
    return retro_kind_duration_ms(kind);
  }
  if (spec == &EFFECT_TREES) {
    int kind = forced && forced_kind >= 0 ? forced_kind
                                          : scheduled_visual_kind_slot(slot, seed) - TREES_START;
    if (kind < 0 || kind >= TREES_GALLERY_KIND_COUNT) kind = 0;
    return trees_kind_duration_ms(kind);
  }
  if (spec == &EFFECT_FISH) {
    int kind = forced && forced_kind >= 0 ? forced_kind
                                          : scheduled_visual_kind_slot(slot, seed) - FISH_START;
    if (kind < 0 || kind >= FISH_GALLERY_KIND_COUNT) kind = 0;
    return fish_kind_duration_ms(kind);
  }
  if (spec == &EFFECT_MOON) {
    int kind = forced && forced_kind >= 0 ? forced_kind
                                          : scheduled_visual_kind_slot(slot, seed) - MOON_START;
    if (kind < 0 || kind >= MOON_GALLERY_KIND_COUNT) kind = 0;
    return moon_kind_duration_ms(kind);
  }
  if (spec == &EFFECT_RARE_SKY) {
    int kind = forced && forced_kind >= 0 ? forced_kind : (seed >> 24) % RARE_SKY_KINDS;
    if (kind == FRACTAL_TORUS_SKY_KIND) return LONG_VISUAL_DURATION;
  }
  return spec->duration;
}


// How long the -effect item `spec`/`kind` is on screen.
static Uint32 sequence_item_duration(const EffectSpec *spec, int kind) {
  const EffectSpec *saved_effect = forced_effect;
  int saved_kind = forced_kind;
  forced_effect = spec;
  forced_kind = kind;
  Uint32 duration = effect_base_duration(spec, 0, 0, true);
  forced_effect = saved_effect;
  forced_kind = saved_kind;
  if (sequence_limit_ms && duration > sequence_limit_ms) duration = sequence_limit_ms;
  return duration;
}


void set_event_sequence(const SequenceItem *items, size_t count, Uint32 pause_ms,
                        Uint32 limit_ms, bool shuffle, Uint32 shuffle_seed) {
  free(sequence_items);
  free(sequence_lengths);
  free(sequence_order);
  free(sequence_starts);
  sequence_items = (SequenceItem *)malloc(count * sizeof(SequenceItem));
  sequence_lengths = (Uint32 *)malloc(count * sizeof(Uint32));
  sequence_order = (size_t *)malloc(count * sizeof(size_t));
  sequence_starts = (Uint64 *)malloc(count * sizeof(Uint64));
  if (!sequence_items || !sequence_lengths || !sequence_order || !sequence_starts) {
    diagnostic_error("Out of memory for the -effect list\n");
    exit(1);
  }
  memcpy(sequence_items, items, count * sizeof(SequenceItem));
  sequence_count = count;
  sequence_hold = false;
  configure_event_sequence(pause_ms, limit_ms, shuffle, shuffle_seed);
  forced_effect = items[0].spec;
  forced_kind = items[0].kind;
}

// The signal alert (SIGUSR1/SIGUSR2): clear whatever was queued and show this
// one kind at FULL strength from the first frame — no fade-in, no pause, no
// fade-out. It is timed, not indefinite: each stage lasts ALERT_STAGE_MS.
// A red alert steps down to the orange alert for a second stage before the
// schedule returns; an orange alert releases straight back. Another signal
// restarts the sequence from t=0. set_event_sequence / clear_event_sequence
// (menu play / reset) also release it early.
void hold_event(const EffectSpec *spec, int kind) {
  SequenceItem item = {spec, kind};
  if (!sequence_hold) alert_saved_offset = scene_offset;
  set_event_sequence(&item, 1, 0, 0, false, 0);
  sequence_hold = true;
  alert_stage_started = SDL_GetTicks();
  alert_step_down = kind == RETRO_INTRUDERS_ALERT_KIND;
}

// Advance the alert stages on the raw tick clock. Called from the main loop
// (every timer tick) and from effect_window, so the stage boundary lands
// within one frame no matter which path renders. Returns true when the alert
// has just finished and the caller should restore the schedule and repaint.
bool alert_hold_tick(void) {
  if (!sequence_hold) return false;
  if (SDL_GetTicks() - alert_stage_started < ALERT_STAGE_MS) return false;
  if (alert_step_down) {
    // Red is over: chop straight into the yellow alert — the same instant-on
    // path as a fresh signal, so there is never a between-events frame.
    hold_event(forced_effect, RETRO_INTRUDERS_ORANGE_KIND);
    scene_offset = (Uint32)(0 - SDL_GetTicks());  // yellow restarts at t=0
    return false;
  }
  // The last stage is over: back to whatever was showing before the signal.
  Uint32 restore = alert_saved_offset;
  clear_event_sequence();
  scene_offset = restore;
  return true;
}

void configure_event_sequence(Uint32 pause_ms, Uint32 limit_ms, bool shuffle, Uint32 shuffle_seed) {
  if (!sequence_count) return;
  sequence_limit_ms = limit_ms;
  sequence_shuffle = shuffle;
  sequence_shuffle_seed = shuffle_seed;
  sequence_order_loop = UINT64_MAX;
  sequence_total = 0;
  for (size_t i = 0; i < sequence_count; i++) {
    sequence_lengths[i] = sequence_item_duration(sequence_items[i].spec, sequence_items[i].kind) + pause_ms;
    sequence_total += sequence_lengths[i];
  }
}


bool event_sequence_active(void) { return sequence_count > 0; }

void clear_event_sequence(void) {
  free(sequence_items);
  free(sequence_lengths);
  free(sequence_order);
  free(sequence_starts);
  sequence_items = NULL;
  sequence_lengths = NULL;
  sequence_order = NULL;
  sequence_starts = NULL;
  sequence_count = 0;
  sequence_total = 0;
  sequence_limit_ms = 0;
  sequence_hold = false;
  forced_effect = NULL;
  forced_kind = -1;
}


// Works out the order and start times of pass `loop` of the list: as written,
// or shuffled differently for every pass.
static void sequence_layout(Uint64 loop) {
  if (loop == sequence_order_loop) return;
  sequence_order_loop = loop;
  for (size_t i = 0; i < sequence_count; i++) sequence_order[i] = i;
  if (sequence_shuffle) {
    Uint32 state = sequence_shuffle_seed ^ ((Uint32)loop * 2654435761u) ^ (Uint32)(loop >> 32);
    for (size_t i = sequence_count - 1; i > 0; i--) {
      state = state * 1664525u + 1013904223u;
      size_t j = (state >> 8) % (i + 1);
      size_t swapped = sequence_order[i];
      sequence_order[i] = sequence_order[j];
      sequence_order[j] = swapped;
    }
  }
  Uint64 at = 0;
  for (size_t i = 0; i < sequence_count; i++) {
    sequence_starts[i] = at;
    at += sequence_lengths[sequence_order[i]];
  }
}


// Points forced_effect/forced_kind at the item showing at `ticks`. Returns the
// time since that item started, and its running number (which seeds it, so a
// repeat of the list looks different).
static Uint32 sequence_advance(Uint32 ticks, Uint32 *slot) {
  Uint64 loop = ticks / sequence_total, t = ticks % sequence_total;
  sequence_layout(loop);
  size_t position = 0;
  while (position + 1 < sequence_count && t >= sequence_starts[position + 1]) position++;
  const SequenceItem *item = &sequence_items[sequence_order[position]];
  forced_effect = item->spec;
  forced_kind = item->kind;
  *slot = (Uint32)(loop * sequence_count + position);
  return (Uint32)(t - sequence_starts[position]);
}


// Works out whether `slot` of `spec` runs, and when. A forced run (the -effect
// list) ignores gating and starts at time 0 of its own window.
static bool effect_run(const EffectSpec *spec, Uint32 slot, bool forced, EffectRun *run) {
  Uint32 cycle = spec->cycle;
  Uint32 seed =
      spec->seed_style ? slot * 2654435761u + 0x9e3779b9u : slot * 2246822519u + 3266489917u;
  if (!forced && spec->gate && !spec->gate_after_mix && seed % spec->gate != 0) return false;
  if (spec->mix_mul) {
    seed ^= seed >> 15;
    seed *= spec->mix_mul;
    seed ^= seed >> 13;
  }
  if (!forced && spec->gate && spec->gate_after_mix && seed % spec->gate != 0) return false;
  if (!forced && spec->accept && !spec->accept(slot, seed)) return false;

  Uint32 duration = effect_base_duration(spec, slot, seed, forced);
  if (forced && sequence_limit_ms && duration > sequence_limit_ms) duration = sequence_limit_ms;
  if (spec->jitter && !forced) {
    duration += (seed >> spec->jitter_shift) % spec->jitter;
  }
  Uint32 start = 0;
  if (!forced && spec->random_start && cycle > duration) {
    start = (seed >> 16) % (cycle - duration);
  }
  run->seed = seed;
  run->duration = duration;
  run->start = forced ? 0 : (Uint64)slot * cycle + start;
  return true;
}


// True if a higher priority effect of the same group runs at any point during
// `run`.
static bool effect_blocked(const EffectSpec *spec, const EffectRun *run) {
  if (spec->group == GROUP_NONE) return false;
  Uint64 end = run->start + run->duration;
  for (size_t i = 0; i < effect_count; i++) {
    const EffectSpec *other = effect_table[i];
    if (other == spec || other->group != spec->group || other->priority >= spec->priority) continue;
    // A run never leaves its own slot, so only the slots the window touches
    // matter.
    Uint64 first_slot = run->start / other->cycle;
    Uint64 last_slot = (end - 1) / other->cycle;
    for (Uint64 slot = first_slot; slot <= last_slot; slot++) {
      EffectRun other_run;
      if (effect_run(other, (Uint32)slot, false, &other_run) && other_run.start < end &&
          other_run.start + other_run.duration > run->start && !effect_blocked(other, &other_run)) {
        return true;
      }
    }
  }
  return false;
}


bool effect_window(const EffectSpec *spec, Uint32 ticks, EffectWindow *window) {
  Uint32 slot = 0;
  alert_hold_tick();  // stage boundaries land within one frame on any path
  if (sequence_hold) {
    // The signal alert: one kind at FULL strength from the first frame — no
    // fade-in either. A real alarm slams on; it does not ease in. Each stage
    // runs ALERT_STAGE_MS (red steps down to orange, then the schedule
    // returns); `ticks` is the time since the current stage began.
    if (forced_effect != spec) return false;
    window->slot = 0;
    window->seed = 0x9e3779b9u;
    window->phase = ticks;
    window->duration = ALERT_STAGE_MS;
    window->progress = (double)ticks / ALERT_STAGE_MS;
    window->fade = 1.0;
    return true;
  }
  if (sequence_count > 0) ticks = sequence_advance(ticks, &slot);
  bool forced = forced_effect == spec;
  if (forced_effect && !forced) return false;

  if (!forced) slot = ticks / spec->cycle;
  EffectRun run;
  if (!effect_run(spec, slot, forced, &run)) return false;
  if (ticks < run.start || ticks >= run.start + run.duration) return false;
  if (!forced && effect_blocked(spec, &run)) return false;

  Uint32 phase = (Uint32)(ticks - run.start);
  window->slot = slot;
  window->seed = run.seed;
  window->phase = phase;
  window->duration = run.duration;
  window->progress = (double)phase / run.duration;
  // An event cut short by -time keeps its fades in proportion instead of never
  // getting to full strength.
  double fade_in = spec->fade_in, fade_out = spec->fade_out;
  if (forced && sequence_limit_ms && fade_in + fade_out > run.duration / 2.0) {
    double squeeze = (run.duration / 2.0) / (fade_in + fade_out);
    fade_in *= squeeze;
    fade_out *= squeeze;
  }
  window->fade = smooth_step(0.0, fade_in, phase) *
                 (1.0 - smooth_step(run.duration - fade_out, run.duration, phase));
  RunningEffect *observed = observed_effect(spec);
  if (observed) {
    if (!observed->spec) observed->kind = spec->kind_count == 0 ? -1 :
                                             spec == &EFFECT_STAIR_WALK ? 0 : -2;
    observed->spec = spec;
    observed->window = *window;
  }
  return true;
}


// The kind a run of `spec` will show, derived from its slot and seed exactly
// the way the render functions do (this mirrors their math; keep the two in
// step). Returns -1 for effects whose kinds are not seed-derived.
static int scheduled_kind_for(const EffectSpec *spec, Uint32 slot, Uint32 seed) {
  if (spec == &EFFECT_ATMOSPHERE) return (int)(scheduled_visual_kind_slot(slot, seed));
  if (spec == &EFFECT_DEMOSCENE) return (int)(scheduled_visual_kind_slot(slot, seed) - ATMOSPHERE_KINDS);
  if (spec == &EFFECT_FRACTAL) return (int)(scheduled_visual_kind_slot(slot, seed) - FRACTAL_START);
  if (spec == &EFFECT_LIFE) return (int)(scheduled_visual_kind_slot(slot, seed) - LIFE_START);
  if (spec == &EFFECT_RETRO) return (int)(scheduled_visual_kind_slot(slot, seed) - RETRO_START);
  if (spec == &EFFECT_TREES) return (int)(scheduled_visual_kind_slot(slot, seed) - TREES_START);
  if (spec == &EFFECT_FISH) return (int)(scheduled_visual_kind_slot(slot, seed) - FISH_START);
  if (spec == &EFFECT_MOON) return (int)(scheduled_visual_kind_slot(slot, seed) - MOON_START);
  if (spec == &EFFECT_RARE_SKY) return (int)((seed >> 24) % RARE_SKY_KINDS);
  if (spec == &EFFECT_HILL_EVENT) {
    // The stair walker (kind 300) lives only on its own timed slot now;
    // the random hill pool deals out the other 320 kinds uniformly.
    int other = (int)((seed >> 10) % (Uint32)(HILL_EVENT_KINDS - 1));
    return other < 300 ? other : other + 1;
  }
  if (spec == &EFFECT_STAIR_WALK) return 0;
  if (spec == &EFFECT_LONG_SCENE) return (int)(seed % 7);
  if (spec == &EFFECT_BATTLE_FLYBY) return (int)((seed >> 8) % 6);
  if (spec == &EFFECT_DOGFIGHT) return (int)((seed >> 6) % 6);
  if (spec == &EFFECT_BACKGROUND_BATTLE) return (int)((seed >> 7) % 5);
  if (spec == &EFFECT_FLEET_BATTLE) return (int)((seed >> 7) % 6);
  if (spec == &EFFECT_FOREGROUND) return (int)(seed % 4);
  return -1;
}


static bool soonest_run_after(Uint32 after, Uint64 *start, const EffectSpec **spec_out,
                              Uint32 *slot_out, Uint32 *seed_out);

// The next event, decided ahead of time. Every slot's outcome is a pure
// function of (spec, slot), so the schedule can be walked forward from `now`
// and the soonest future run reported with its kind. In a forced -effect list
// the next item of the list is the answer instead.
bool next_scheduled_event(NextEvent *next) {
  Uint32 now = scene_time();
  if (sequence_count > 0) {
    Uint64 loop = now / sequence_total, t = now % sequence_total;
    sequence_layout(loop);
    size_t position = 0;
    while (position + 1 < sequence_count && t >= sequence_starts[position + 1]) position++;
    Uint64 next_at;
    size_t next_pos;
    if (position + 1 < sequence_count) {
      next_pos = position + 1;
      next_at = loop * sequence_total + sequence_starts[next_pos];
    } else {
      sequence_layout(loop + 1);
      next_pos = 0;
      next_at = (loop + 1) * sequence_total + sequence_starts[0];
      sequence_layout(loop);  // leave the cached order as the current pass
    }
    const SequenceItem *item = &sequence_items[sequence_order[next_pos]];
    next->spec = item->spec;
    next->kind = item->kind;
    next->in_ms = (Uint32)(next_at - now);
    return true;
  }
  // "Next" means the next main scene, exactly like the Left/Right tour:
  // sky events, battles and foreground particles layer OVER a scene and
  // several can run at once, so reporting one of them hid the next takeover
  // scene behind a stream of short sky blips.
  Uint64 start = 0;
  const EffectSpec *spec = NULL;
  Uint32 slot = 0, seed = 0;
  if (!soonest_run_after(now, &start, &spec, &slot, &seed)) return false;
  next->spec = spec;
  next->kind = scheduled_kind_for(spec, slot, seed);
  next->in_ms = (Uint32)(start - now);
  return true;
}


// --- Scene tour: Left/Right step through the schedule ----------------------
// --- Scene tour: Left/Right step through the schedule ----------------------
// Every run's outcome is a pure function of its slot, so "the next scene" is
// found by walking the schedule forward from now, and "the previous scene"
// by walking backward. Stepping moves scene time itself (scene_offset), so
// the scene plays from its own start with its normal fades, and stepping
// again continues from there. The intruder alerts are never scheduled, so
// the tour never lands on one.
//
// Only GROUP_TAKEOVER effects count as scenes. Sky events, battles and
// foreground particles layer OVER a scene and several can run at once; if
// they counted, "back" would often land on a 4-second sky blip inside the
// same main scene and look like nothing happened.

// The soonest takeover run that starts strictly after `after`, or false if
// none was found within the walk horizon (4096 slots per effect covers years).
static bool soonest_run_after(Uint32 after, Uint64 *start, const EffectSpec **spec_out,
                              Uint32 *slot_out, Uint32 *seed_out) {
  bool found = false;
  Uint64 best = UINT64_MAX;
  for (size_t i = 0; i < effect_count; i++) {
    const EffectSpec *spec = effect_table[i];
    if (spec->group != GROUP_TAKEOVER) continue;
    Uint64 slot = (Uint64)after / spec->cycle;
    for (int step = 0; step < 4096; step++, slot++) {
      EffectRun run;
      if (!effect_run(spec, (Uint32)slot, false, &run)) continue;
      if (run.start <= after) continue;
      if (effect_blocked(spec, &run)) continue;
      if (run.start < best) {
        best = run.start;
        *spec_out = spec;
        *slot_out = (Uint32)slot;
        *seed_out = run.seed;
        found = true;
      }
      break;  // this effect's soonest future run is found
    }
  }
  *start = best;
  return found;
}

// The latest takeover run that starts strictly before `before`: walk each
// effect's slots backward until one runs. Runs that started long enough ago
// to have finished are still the answer — the tour replays them from start.
static bool latest_run_before(Uint32 before, Uint64 *start, const EffectSpec **spec_out,
                              Uint32 *slot_out, Uint32 *seed_out) {
  bool found = false;
  Uint64 best = 0;
  for (size_t i = 0; i < effect_count; i++) {
    const EffectSpec *spec = effect_table[i];
    if (spec->group != GROUP_TAKEOVER) continue;
    Uint64 slot = (Uint64)before / spec->cycle;
    for (int step = 0; step < 4096; step++) {
      EffectRun run;
      if (effect_run(spec, (Uint32)slot, false, &run) && run.start < before &&
          !effect_blocked(spec, &run)) {
        if (!found || run.start > best) {
          best = run.start;
          *spec_out = spec;
          *slot_out = (Uint32)slot;
          *seed_out = run.seed;
          found = true;
        }
        break;  // this effect's latest past run is found
      }
      if (slot == 0) break;
      slot--;
    }
  }
  *start = best;
  return found;
}

// The start of the takeover scene showing at `now`, if any. Group exclusivity
// means at most one takeover scene is on screen, so the first hit is the one.
static bool active_takeover_start(Uint32 now, Uint64 *start) {
  for (size_t i = 0; i < effect_count; i++) {
    const EffectSpec *spec = effect_table[i];
    if (spec->group != GROUP_TAKEOVER) continue;
    EffectRun run;
    if (!effect_run(spec, now / spec->cycle, false, &run)) continue;
    if (now < run.start || now >= run.start + run.duration) continue;
    if (effect_blocked(spec, &run)) continue;
    *start = run.start;
    return true;
  }
  return false;
}

// Jump scene time to the start of the next (+1) or previous (-1) scheduled
// scene and report it. "Back" skips the scene already on screen: it steps
// from that scene's start, so Left always reaches a DIFFERENT scene (Right
// after Left returns to where you were). Returns false when there is nothing
// to step to (or a signal alert owns the screen — no interrupting an alarm).
bool scene_step(int direction, NextEvent *scene) {
  if (sequence_hold) return false;
  if (sequence_count) {
    Uint64 now = scene_time();
    Uint64 loop = now / sequence_total, t = now % sequence_total;
    sequence_layout(loop);
    size_t position = 0;
    while (position + 1 < sequence_count && t >= sequence_starts[position + 1]) position++;
    Uint64 target_loop = loop;
    size_t target_position;
    if (direction >= 0) {
      target_position = position + 1;
      if (target_position == sequence_count) {
        target_position = 0;
        target_loop++;
      }
    } else if (position > 0) {
      target_position = position - 1;
    } else {
      target_position = sequence_count - 1;
      if (loop > 0) target_loop--;
    }
    sequence_layout(target_loop);
    const SequenceItem *item = &sequence_items[sequence_order[target_position]];
    Uint64 start = target_loop * sequence_total + sequence_starts[target_position];
    scene_offset += (Uint32)(start - now);
    if (scene) {
      scene->spec = item->spec;
      scene->kind = item->kind;
      scene->in_ms = 0;
    }
    return true;
  }
  Uint32 now = scene_time();
  Uint64 start = 0;
  const EffectSpec *spec = NULL;
  Uint32 slot = 0, seed = 0;
  bool found;
  if (direction >= 0) {
    found = soonest_run_after(now, &start, &spec, &slot, &seed);
  } else {
    Uint64 before = now, current;
    if (active_takeover_start(now, &current)) before = current;
    found = latest_run_before((Uint32)before, &start, &spec, &slot, &seed);
  }
  if (!found) return false;
  scene_offset += (Uint32)(start - (Uint64)now);
  if (scene) {
    scene->spec = spec;
    scene->kind = scheduled_kind_for(spec, slot, seed);
    scene->in_ms = 0;
  }
  return true;
}


// Rain and snow must never fall together. When a change swaps one for the
// other, the old one fades out over the first part of the change, the air is
// dry for a moment, and only then does the new one fade in. Changes that keep
// the same kind of precipitation (light rain to heavy rain) just blend.
static double precipitation_level(const double *previous, const double *current, int channel,
                                  int other_channel, double blend) {
  double from = previous[channel];
  double to = current[channel];
  if (previous[other_channel] <= 0.02 && current[other_channel] <= 0.02) {
    return from + (to - from) * blend;
  }
  return from * (1.0 - smooth_step(0.0, 0.42, blend)) + to * smooth_step(0.58, 1.0, blend);
}


// Weather 0 in weather_levels[] is the orange sunset. It is a treat, so only
// one pick in SUNSET_ONE_IN keeps it; the others become one of the later
// weathers. Raise SUNSET_ONE_IN to see it less often.
#define WEATHER_SUNSET 0
#define SUNSET_ONE_IN 5

static int pick_weather(Uint32 seed, int count) {
  int pick = seed % count;
  if (pick == WEATHER_SUNSET && (seed >> 12) % SUNSET_ONE_IN != 0) {
    pick = 2 + (seed >> 5) % (count - 2);
  }
  return pick;
}


SceneWeather get_scene_weather(Uint32 ticks) {
  static const double weather_levels[][11] = {
      {0.10, 0.00, 0.00, 0.95, 0.02, 0.08, 0.00, 0.00, 255, 173, 45},
      {0.25, 0.00, 0.00, 0.72, 0.12, 0.15, 0.00, 0.00, 198, 47, 28},
      {0.78, 0.00, 0.00, 0.10, 0.20, 0.18, 0.00, 0.00, 67, 92, 116},
      {0.74, 0.36, 0.00, 0.12, 0.26, 0.34, 0.00, 0.00, 67, 112, 139},
      {0.90, 0.52, 0.00, 0.02, 0.14, 0.38, 0.00, 0.00, 54, 104, 137},
      {1.00, 0.92, 0.00, 0.00, 0.04, 0.95, 0.90, 0.00, 73, 80, 112},
      {0.72, 0.00, 0.72, 0.12, 0.24, 0.40, 0.00, 0.00, 145, 171, 192},
      {0.97, 0.00, 1.00, 0.00, 0.54, 0.88, 0.04, 0.00, 176, 197, 211},
      {0.36, 0.00, 0.12, 0.00, 0.13, 0.25, 0.00, 0.90, 62, 132, 142},
      {0.88, 0.08, 0.00, 0.15, 1.00, 0.05, 0.00, 0.00, 132, 156, 155}};
  const Uint32 season_duration = 300000;
  const Uint32 season_transition = 20000;
  const Uint32 weather_duration = 65000;
  const Uint32 weather_transition = 12000;
  const int weather_count = sizeof(weather_levels) / sizeof(weather_levels[0]);
  SceneWeather scene = {{0.0, 0.0, 0.0, 0.0}, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, {0, 0, 0}};

  Uint32 season_elapsed = ticks % (season_duration * 4);
  int season = season_elapsed / season_duration;
  Uint32 season_phase = season_elapsed % season_duration;
  double season_blend =
      smooth_step(season_duration - season_transition, season_duration, season_phase);
  scene.season[season] = 1.0 - season_blend;
  scene.season[(season + 1) % 4] = season_blend;

  Uint32 weather_slot = ticks / weather_duration;
  Uint32 current_seed = weather_slot * 2654435761u + 0x9e3779b9u;
  Uint32 previous_seed = (weather_slot - 1) * 2246822519u + 3266489917u;
  int current = pick_weather(current_seed, weather_count);
  int previous = pick_weather(previous_seed, weather_count);
  if (previous == current) {
    // Any other weather, but never the sunset (that would bypass its rarity).
    int other = 1 + (current_seed >> 8) % (weather_count - 1);
    if (other == current) other = other % (weather_count - 1) + 1;
    previous = other;
  }
  Uint32 weather_phase = ticks % weather_duration;
  double weather_blend = smooth_step(0.0, weather_transition, weather_phase);
  scene.cloud = weather_levels[previous][0] +
                (weather_levels[current][0] - weather_levels[previous][0]) * weather_blend;
  scene.rain =
      precipitation_level(weather_levels[previous], weather_levels[current], 1, 2, weather_blend);
  scene.snow =
      precipitation_level(weather_levels[previous], weather_levels[current], 2, 1, weather_blend);
  scene.sunshine = weather_levels[previous][3] +
                   (weather_levels[current][3] - weather_levels[previous][3]) * weather_blend;
  scene.fog = weather_levels[previous][4] +
              (weather_levels[current][4] - weather_levels[previous][4]) * weather_blend;
  scene.wind = weather_levels[previous][5] +
               (weather_levels[current][5] - weather_levels[previous][5]) * weather_blend;
  scene.lightning = weather_levels[previous][6] +
                    (weather_levels[current][6] - weather_levels[previous][6]) * weather_blend;
  scene.aurora = weather_levels[previous][7] +
                 (weather_levels[current][7] - weather_levels[previous][7]) * weather_blend;
  for (int channel = 0; channel < 3; channel++) {
    scene.palette[channel] =
        weather_levels[previous][8 + channel] +
        (weather_levels[current][8 + channel] - weather_levels[previous][8 + channel]) *
            weather_blend;
  }
  return scene;
}


// Three drifting aurora ribbons; `strength` is 0..1. Used by the aurora weather
// and by the fullscreen aurora event.
static void draw_aurora(RenderTarget *surface, Uint32 ticks, int scale, double strength) {
  if (strength <= 0.01) return;
  for (int band = 0; band < 3; band++) {
    int previous_x = 0;
    int previous_y = surface->h * (19 + band * 12) / 100;
    for (int segment = 1; segment <= 24; segment++) {
      int x = surface->w * segment / 24;
      double nx = (double)x / surface->w;
      int y = surface->h * (19 + band * 12) / 100 +
              (int)(sin(nx * 6.28318530718 + ticks / (1100.0 + band * 270) + band * 1.9) * scale *
                    (0.03 + band * 0.008));
      Uint8 alpha = (Uint8)(strength * (28 - band * 5));
      thickLineRGBA(surface, previous_x, previous_y, x, y, 2, (Uint8)(70 + band * 24),
                    (Uint8)(164 + band * 18), (Uint8)(137 + band * 30), alpha);
      previous_x = x;
      previous_y = y;
    }
  }
}


void render_weather_effects(RenderTarget *surface, Uint32 ticks, const SceneWeather *weather,
                            int scale) {
  draw_aurora(surface, ticks, scale, weather->aurora);

  if (weather->fog > 0.01) {
    for (int band = 0; band < 3; band++) {
      int y = surface->h * (57 + band * 12) / 100 +
              (int)(sin(ticks / (2900.0 + band * 530)) * scale * 0.012);
      int height = scale / (30 + band * 8);
      if (height < 1) height = 1;
      Uint8 alpha = (Uint8)(weather->fog * (21 - band * 4));
      boxRGBA(surface, 0, y, surface->w - 1, y + height, 150, 177, 181, alpha);
    }
  }

  if (weather->lightning > 0.01) {
    Uint32 phase = ticks % 6400;
    double flash = 0.0;
    if (phase < 220)
      flash = 1.0 - phase / 220.0;
    else if (phase >= 390 && phase < 530)
      flash = 0.55 * (1.0 - (phase - 390) / 140.0);
    if (flash > 0.0) {
      Uint8 alpha = (Uint8)(weather->lightning * 72 * flash);
      boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 188, 205, 225, alpha);
      unsigned int seed = ticks / 7200 * 2654435761u + 0x9e3779b9u;
      int x = surface->w * (18 + seed % 64) / 100;
      int y = surface->h * 27 / 100;
      for (int segment = 0; segment < 7; segment++) {
        int next_x = x + (int)((seed >> (segment % 16)) % (scale / 16 + 1)) - scale / 32;
        int next_y = y + scale / 24;
        thickLineRGBA(surface, x, y, next_x, next_y, 2, 207, 220, 244, (Uint8)(alpha * 0.9));
        if (segment == 3) {
          thickLineRGBA(surface, x, y, x - scale / 30, y + scale / 11, 1, 180, 203, 236, alpha);
        }
        x = next_x;
        y = next_y;
        seed = seed * 1664525u + 1013904223u;
      }
    }
  }
}


void render_world_jump(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_WORLD_JUMP, ticks, &window)) return;
  Uint32 seed = window.seed;
  Uint32 phase = window.phase;
  double progress = window.progress;
  double fade = window.fade;
  int center_x = surface->w / 2 + (int)(sin(ticks / 115.0) * scale * 0.012);
  int center_y = surface->h * 43 / 100;
  double tunnel_open = sin(progress * 3.14159265359);
  int portal_x_radius = scale * (0.045 + tunnel_open * 0.22);
  int portal_y_radius = scale * (0.035 + tunnel_open * 0.15);
  Uint8 tunnel_alpha = (Uint8)(118 * fade * (0.35 + tunnel_open * 0.65));

  for (int ring = 0; ring < 9; ring++) {
    double ring_scale = 0.34 + ring * 0.105;
    int radius_x = (int)(portal_x_radius * ring_scale);
    int radius_y = (int)(portal_y_radius * ring_scale);
    Uint8 ring_alpha = (Uint8)(tunnel_alpha * (1.0 - ring * 0.065));
    ellipseRGBA(surface, center_x, center_y, radius_x, radius_y, (Uint8)(100 + ring * 14),
                (Uint8)(151 + ring * 9), (Uint8)(218 + ring * 4), ring_alpha);
  }
  for (int streak = 0; streak < 48; streak++) {
    unsigned int streak_seed = seed + streak * 2246822519u;
    double angle = (streak_seed % 6283) / 1000.0 + ticks / 700.0;
    double travel = fmod((streak_seed >> 8) / 4294967295.0 + progress * 1.8, 1.0);
    double distance = portal_x_radius + travel * scale * 0.38;
    int star_x = center_x + (int)(cos(angle) * distance);
    int star_y = center_y + (int)(sin(angle) * distance * 0.68);
    int tail_x = center_x + (int)(cos(angle) * (distance - scale * 0.035));
    int tail_y = center_y + (int)(sin(angle) * (distance - scale * 0.035) * 0.68);
    thickLineRGBA(surface, tail_x, tail_y, star_x, star_y, 1, (Uint8)(155 + streak % 5 * 18),
                  (Uint8)(182 + streak % 4 * 16), 235, (Uint8)(tunnel_alpha * 0.62));
  }

  double destination_mix =
      smooth_step(3900.0, 5150.0, phase) * (1.0 - smooth_step(5850.0, 7200.0, phase));
  static const Uint8 destination_palette[4][3] = {
      {36, 90, 112}, {128, 66, 75}, {74, 103, 68}, {98, 79, 132}};
  int destination = effect_kind(&EFFECT_WORLD_JUMP, seed % 4);
  Uint8 sky_alpha = (Uint8)(84 * destination_mix * fade);
  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, destination_palette[destination][0],
          destination_palette[destination][1], destination_palette[destination][2], sky_alpha);
  for (int layer = 0; layer < 3; layer++) {
    int base_y = surface->h * (66 + layer * 9) / 100;
    Uint8 terrain_alpha = (Uint8)(148 * destination_mix * fade * (0.85 - layer * 0.16));
    Uint8 terrain_red = (Uint8)(14 + destination * 13 + layer * 5);
    Uint8 terrain_green = (Uint8)(31 + destination * 9 + layer * 4);
    Uint8 terrain_blue = (Uint8)(43 + destination * 14 + layer * 3);
    for (int segment = 0; segment < 18; segment++) {
      int x1 = surface->w * segment / 18;
      int x2 = surface->w * (segment + 1) / 18;
      int y1 = base_y + (int)(sin(segment * 1.4 + destination) * scale * 0.035);
      int y2 = base_y + (int)(sin((segment + 1) * 1.4 + destination) * scale * 0.035);
      filledTrigonRGBA(surface, x1, y1, x2, y2, x2, surface->h, terrain_red, terrain_green,
                       terrain_blue, terrain_alpha);
      filledTrigonRGBA(surface, x1, y1, x2, surface->h, x1, surface->h, terrain_red, terrain_green,
                       terrain_blue, terrain_alpha);
    }
  }
  Uint32 return_phase = phase > 5900 ? phase - 5900 : 0;
  if (return_phase < 900) {
    double return_flash = (1.0 - return_phase / 900.0) * fade;
    boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 225, 233, 241,
            (Uint8)(150 * return_flash));
  }
}


void render_alien_weather(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_ALIEN_WEATHER, ticks, &window)) return;
  Uint32 seed = window.seed;
  Uint32 phase = window.phase;
  double fade = window.fade;
  int kind = effect_kind(&EFFECT_ALIEN_WEATHER, seed % 5);
  static const Uint8 sky_colors[5][3] = {
      {66, 142, 106}, {99, 81, 157}, {62, 113, 156}, {158, 83, 91}, {157, 125, 62}};
  Uint8 red = sky_colors[kind][0];
  Uint8 green = sky_colors[kind][1];
  Uint8 blue = sky_colors[kind][2];
  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, red, green, blue, (Uint8)(18 * fade));

  if (kind == 2) {
    int planet_x = surface->w * (25 + (seed >> 12) % 50) / 100;
    int planet_y = surface->h * 28 / 100;
    int radius = scale / 11;
    filledCircleRGBA(surface, planet_x, planet_y, radius, 32, 38, 51, (Uint8)(150 * fade));
    circleRGBA(surface, planet_x, planet_y, radius + scale / 30, 134, 194, 210,
               (Uint8)(100 * fade));
  }

  int count = surface->w * surface->h / 12000;
  if (count < 24) count = 24;
  if (count > 180) count = 180;
  for (int particle = 0; particle < count; particle++) {
    Uint32 particle_seed = (Uint32)particle * 1664525u + seed;
    int start_x = particle_seed % surface->w;
    int start_y = (particle_seed >> 9) % surface->h;
    int speed = 3 + (particle_seed >> 20) % 7;
    // Every kind falls the way the normal rain does (down, leaning right), so
    // the two never cross at different angles. Each particle moves along its
    // streak.
    double direction_x = 0.25;
    double direction_y = 1.0;
    double streak = scale * (kind == 0 ? 0.023 : 0.017);
    double travel = ticks * 2.0 / (35 + speed * 7);
    double path = sqrt(direction_x * direction_x + direction_y * direction_y);
    double wrapped_x = fmod(start_x + travel * direction_x, (double)surface->w);
    double wrapped_y = fmod(start_y + travel * direction_y, (double)surface->h);
    if (wrapped_x < 0.0) wrapped_x += surface->w;
    if (wrapped_y < 0.0) wrapped_y += surface->h;
    int x = (int)wrapped_x, y = (int)wrapped_y;
    int end_x = x - (int)(direction_x / path * streak);
    int end_y = y - (int)(direction_y / path * streak);
    Uint8 alpha = (Uint8)((18 + (particle_seed >> 24) % 30) * fade);
    thickLineRGBA(surface, x, y, end_x, end_y, 1, red, green, blue, alpha);
    if (particle % 9 == 0)
      filledCircleRGBA(surface, x, y, 1, (Uint8)(red + 25), (Uint8)(green + 25), (Uint8)(blue + 25),
                       alpha);
  }

  if (kind == 3) {
    Uint32 flash_phase = phase % 8400;
    if (flash_phase < 140) {
      Uint8 flash = (Uint8)(45 * fade * (1.0 - flash_phase / 140.0));
      boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 211, 183, 226, flash);
    }
  }
}


static double fullscreen_edge_emphasis(const RenderTarget *surface, int scale, double x,
                                       double y) {
  double dx = (x - surface->w * 0.5) / scale;
  double dy = (y - surface->h * 0.5) / scale;
  return 0.25 + 0.75 * smooth_step(0.42, 0.9, sqrt(dx * dx + dy * dy));
}


static void draw_demoscene_plasma(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  enum { COLS = 24, ROWS = 14 };
  SDL_Vertex vertices[(COLS + 1) * (ROWS + 1)];
  int indices[COLS * ROWS * 6];
  double time = phase / 1300.0;

  for (int row = 0; row <= ROWS; row++) {
    double ny = (double)row / (double)ROWS;
    for (int col = 0; col <= COLS; col++) {
      double nx = (double)col / (double)COLS;
      double wave = sin(nx * SCENE_TAU * 1.7 + time) +
                    cos(ny * SCENE_TAU * 1.25 - time * 0.83) +
                    sin((nx + ny) * SCENE_TAU * 1.15 + time * 0.62);
      double hue = (wave + 3.0) / 6.0 + phase / 10000.0;
      double angle = hue * SCENE_TAU;
      double emphasis = fullscreen_edge_emphasis(surface, scale, nx * surface->w, ny * surface->h);
      float alpha = (float)((0.18 + 0.24 * (0.5 + 0.5 * sin(wave * 1.7))) * emphasis * fade);
      SDL_Vertex *vertex = &vertices[row * (COLS + 1) + col];
      vertex->position = {(float)(nx * surface->w), (float)(ny * surface->h)};
      vertex->color = {(float)(0.5 + 0.5 * sin(angle)),
                       (float)(0.5 + 0.5 * sin(angle + 2.0943951)),
                       (float)(0.5 + 0.5 * sin(angle + 4.1887902)), alpha};
      vertex->tex_coord = {0.0f, 0.0f};
    }
  }

  int index = 0;
  for (int row = 0; row < ROWS; row++) {
    for (int col = 0; col < COLS; col++) {
      int top_left = row * (COLS + 1) + col;
      int top_right = top_left + 1;
      int bottom_left = top_left + COLS + 1;
      int bottom_right = bottom_left + 1;
      indices[index++] = top_left;
      indices[index++] = top_right;
      indices[index++] = bottom_left;
      indices[index++] = top_right;
      indices[index++] = bottom_right;
      indices[index++] = bottom_left;
    }
  }

  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(surface->renderer, NULL, vertices, (COLS + 1) * (ROWS + 1), indices,
                     COLS * ROWS * 6);
}


static void draw_demoscene_star_tunnel(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade, Uint32 seed) {
  static const Uint8 colors[3][3] = {{72, 220, 255}, {255, 88, 220}, {255, 206, 100}};
  const int cx = surface->w / 2, cy = surface->h / 2;
  double time = phase / 1900.0;

  for (int ring = 0; ring < 6; ring++) {
    double depth = fmod(ring / 6.0 + time / 2.6, 1.0);
    double radius = 0.035 + depth * depth * 0.78;
    double rotation = phase / 4500.0 + ring * 0.13 + (seed % 1000) * 0.001;
    Uint8 alpha = (Uint8)((40.0 + depth * 145.0) * fade);
    int color = ring % 3;
    double px = cx + cos(rotation) * surface->w * 0.5 * radius;
    double py = cy + sin(rotation) * surface->h * 0.5 * radius;
    for (int segment = 1; segment <= 40; segment++) {
      double angle = rotation + segment * SCENE_TAU / 40.0;
      double nx = cx + cos(angle) * surface->w * 0.5 * radius;
      double ny = cy + sin(angle) * surface->h * 0.5 * radius;
      lineRGBA(surface, (int)px, (int)py, (int)nx, (int)ny, colors[color][0],
               colors[color][1], colors[color][2], alpha);
      px = nx;
      py = ny;
    }
  }

  for (int star = 0; star < 104; star++) {
    double travel = fmod(star * 0.61803398875 + time * 0.52, 1.0);
    if (travel < 0.06) continue;
    double angle = star * 2.39996322973 + phase / 6200.0 + (seed % 997) * 0.004;
    double old_travel = travel > 0.12 ? travel - 0.12 : 0.0;
    double x1 = cx + cos(angle) * surface->w * 0.49 * travel * travel;
    double y1 = cy + sin(angle) * surface->h * 0.49 * travel * travel;
    double x0 = cx + cos(angle) * surface->w * 0.49 * old_travel * old_travel;
    double y0 = cy + sin(angle) * surface->h * 0.49 * old_travel * old_travel;
    int color = star % 3;
    Uint8 alpha = (Uint8)((65.0 + 175.0 * travel) * fade);
    thickLineRGBA(surface, (int)x0, (int)y0, (int)x1, (int)y1, travel > 0.82 ? 2 : 1,
                  colors[color][0], colors[color][1], colors[color][2], alpha);
    if (travel > 0.7) {
      filledCircleRGBA(surface, (int)x1, (int)y1, scale / 280 > 1 ? scale / 280 : 1,
                       210, 245, 255, (Uint8)(alpha * 0.8));
    }
  }
}


static void draw_demoscene_torus(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  enum { MAJOR_SEGMENTS = 24, MINOR_SEGMENTS = 10 };
  double point_x[MAJOR_SEGMENTS][MINOR_SEGMENTS];
  double point_y[MAJOR_SEGMENTS][MINOR_SEGMENTS];
  double spin = phase / 2300.0;
  double tilt = 0.72 + 0.24 * sin(phase / 4100.0);
  double major_radius = scale * 0.31;
  double minor_radius = scale * 0.135;
  double focal_length = scale * 2.8;
  double cos_tilt = cos(tilt), sin_tilt = sin(tilt);
  double cos_spin = cos(spin), sin_spin = sin(spin);
  double cos_roll = cos(spin * 0.37), sin_roll = sin(spin * 0.37);

  for (int major = 0; major < MAJOR_SEGMENTS; major++) {
    double u = major * SCENE_TAU / (double)MAJOR_SEGMENTS + spin;
    for (int minor = 0; minor < MINOR_SEGMENTS; minor++) {
      double v = minor * SCENE_TAU / (double)MINOR_SEGMENTS;
      double ring = major_radius + minor_radius * cos(v);
      double x = ring * cos(u);
      double y = ring * sin(u);
      double z = minor_radius * sin(v);
      double tilted_y = y * cos_tilt - z * sin_tilt;
      double tilted_z = y * sin_tilt + z * cos_tilt;
      double rotated_x = x * cos_spin + tilted_z * sin_spin;
      double rotated_z = -x * sin_spin + tilted_z * cos_spin;
      double rolled_x = rotated_x * cos_roll - tilted_y * sin_roll;
      double rolled_y = rotated_x * sin_roll + tilted_y * cos_roll;
      double perspective = focal_length / (focal_length - rotated_z);
      point_x[major][minor] = surface->w * 0.5 + rolled_x * perspective;
      point_y[major][minor] = surface->h * 0.5 + rolled_y * perspective;
    }
  }

  for (int major = 0; major < MAJOR_SEGMENTS; major++) {
    int next_major = (major + 1) % MAJOR_SEGMENTS;
    for (int minor = 0; minor < MINOR_SEGMENTS; minor++) {
      int next_minor = (minor + 1) % MINOR_SEGMENTS;
      double hue = minor / (double)MINOR_SEGMENTS + phase / 7600.0;
      Uint8 red = (Uint8)(100 + 155 * (0.5 + 0.5 * cos(hue * SCENE_TAU)));
      Uint8 green = (Uint8)(100 + 155 * (0.5 + 0.5 * cos((hue - 0.33) * SCENE_TAU)));
      Uint8 blue = (Uint8)(100 + 155 * (0.5 + 0.5 * cos((hue - 0.67) * SCENE_TAU)));
      double mid_x = (point_x[major][minor] + point_x[next_major][minor]) * 0.5;
      double mid_y = (point_y[major][minor] + point_y[next_major][minor]) * 0.5;
      Uint8 alpha = (Uint8)(190.0 * fade *
                            fullscreen_edge_emphasis(surface, scale, mid_x, mid_y));
      lineRGBA(surface, (int)point_x[major][minor], (int)point_y[major][minor],
               (int)point_x[next_major][minor], (int)point_y[next_major][minor], red, green, blue,
               alpha);
      lineRGBA(surface, (int)point_x[major][minor], (int)point_y[major][minor],
               (int)point_x[major][next_minor], (int)point_y[major][next_minor], red, green, blue,
               alpha);
    }
  }
}


static void draw_demoscene_raster_waves(RenderTarget *surface, Uint32 phase, int scale,
                                        double fade) {
  static const Uint8 colors[3][3] = {{48, 225, 255}, {255, 66, 205}, {255, 186, 72}};
  const int segments = 36;
  int core_width = scale / 150;
  if (core_width < 2) core_width = 2;
  if (core_width > 8) core_width = 8;
  double time = phase / 1250.0;

  for (int band = 0; band < 3; band++) {
    double x0 = 0.0;
    double y0 = surface->h * (0.18 + band * 0.32) +
                sin(time + band * 1.8) * surface->h * 0.025;
    for (int segment = 1; segment <= segments; segment++) {
      double nx = segment / (double)segments;
      double x1 = nx * surface->w;
      double y1 = surface->h * (0.18 + band * 0.32) +
                  sin(nx * SCENE_TAU * 1.05 + time + band * 1.8) * surface->h * 0.075;
      for (int layer = -1; layer <= 1; layer++) {
        double offset = layer * scale * 0.018;
        double mid_x = (x0 + x1) * 0.5;
        double mid_y = (y0 + y1) * 0.5 + offset;
        double emphasis = fullscreen_edge_emphasis(surface, scale, mid_x, mid_y);
        Uint8 alpha = (Uint8)((layer == 0 ? 205.0 : 55.0) * fade * emphasis);
        int width = layer == 0 ? core_width : core_width * 3;
        thickLineRGBA(surface, (int)x0, (int)(y0 + offset), (int)x1, (int)(y1 + offset), width,
                      colors[band][0], colors[band][1], colors[band][2], alpha);
      }
      x0 = x1;
      y0 = y1;
    }
  }
}


static void draw_demoscene_grid(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  const double horizon = surface->h * (0.43 + 0.018 * sin(phase / 3100.0));
  const int vertical_lines = 19, vertical_segments = 12, horizontal_rows = 13;

  for (int line = 0; line < vertical_lines; line++) {
    double bottom_x = surface->w * (-0.12 + line * 1.24 / (vertical_lines - 1));
    double previous_x = surface->w * 0.5;
    double previous_y = horizon;
    for (int segment = 1; segment <= vertical_segments; segment++) {
      double t = segment / (double)vertical_segments;
      double curve = t * t;
      double x = surface->w * 0.5 + (bottom_x - surface->w * 0.5) * curve +
                 sin(phase / 1700.0 + t * 5.0 + line * 0.37) * scale * 0.009 * t;
      double y = horizon + (surface->h - horizon) * t;
      double emphasis = fullscreen_edge_emphasis(surface, scale, (x + previous_x) * 0.5,
                                                  (y + previous_y) * 0.5);
      Uint8 alpha = (Uint8)((35.0 + 105.0 * t) * fade * emphasis);
      lineRGBA(surface, (int)previous_x, (int)previous_y, (int)x, (int)y,
               line % 2 ? 80 : 65, line % 2 ? 225 : 170, 255, alpha);
      previous_x = x;
      previous_y = y;
    }
  }

  for (int row = 0; row < horizontal_rows; row++) {
    double depth = fmod(row / (double)horizontal_rows + phase / 5200.0, 1.0);
    double base_y = horizon + depth * depth * (surface->h - horizon);
    double previous_x = 0.0;
    double previous_y = base_y;
    for (int segment = 1; segment <= 32; segment++) {
      double nx = segment / 32.0;
      double x = nx * surface->w;
      double y = base_y + sin(nx * SCENE_TAU + phase / 1800.0) * scale * 0.006 * depth;
      double emphasis = fullscreen_edge_emphasis(surface, scale, (x + previous_x) * 0.5,
                                                  (y + previous_y) * 0.5);
      Uint8 alpha = (Uint8)((24.0 + 145.0 * depth) * fade * emphasis);
      lineRGBA(surface, (int)previous_x, (int)previous_y, (int)x, (int)y, 75, 215, 255, alpha);
      previous_x = x;
      previous_y = y;
    }
  }

  lineRGBA(surface, 0, (int)horizon, surface->w, (int)horizon, 255, 96, 220,
           (Uint8)(125.0 * fade));
}


static void draw_demoscene_scope(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  const int vertical_divisions = 16, horizontal_divisions = 8, segments = 96;
  const double time = phase / 1700.0;

  for (int col = 0; col <= vertical_divisions; col++) {
    int x = col * surface->w / vertical_divisions;
    lineRGBA(surface, x, 0, x, surface->h, 112, 75, 38, (Uint8)(24.0 * fade));
  }
  for (int row = 0; row <= horizontal_divisions; row++) {
    int y = row * surface->h / horizontal_divisions;
    lineRGBA(surface, 0, y, surface->w, y, 112, 75, 38, (Uint8)(24.0 * fade));
  }

  for (int trace = 0; trace < 2; trace++) {
    double x0 = 0.0;
    double y0 = surface->h * (trace == 0 ? 0.25 : 0.75);
    for (int segment = 1; segment <= segments; segment++) {
      double nx = segment / (double)segments;
      double x1 = nx * surface->w;
      double base_y = surface->h * (trace == 0 ? 0.25 : 0.75);
      double wave = sin(nx * SCENE_TAU * 1.25 + time + trace * 1.4) * 0.075 +
                    sin(nx * SCENE_TAU * 3.0 - time * 0.68 + trace) * 0.022;
      double y1 = base_y + wave * surface->h;
      double emphasis = fullscreen_edge_emphasis(surface, scale, (x0 + x1) * 0.5,
                                                  (y0 + y1) * 0.5);
      thickLineRGBA(surface, (int)x0, (int)y0, (int)x1, (int)y1, 5, 255, 132, 43,
                    (Uint8)(35.0 * fade * emphasis));
      thickLineRGBA(surface, (int)x0, (int)y0, (int)x1, (int)y1, 2, 255, 197, 112,
                    (Uint8)(175.0 * fade * emphasis));
      x0 = x1;
      y0 = y1;
    }
  }
}


static void draw_demoscene_terrain(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  enum { COLS = 22, ROWS = 13 };
  double point_x[ROWS + 1][COLS + 1];
  double point_y[ROWS + 1][COLS + 1];
  double time = phase / 2600.0;

  for (int row = 0; row <= ROWS; row++) {
    double depth = row / (double)ROWS;
    double spread = 0.18 + depth * 1.03;
    for (int col = 0; col <= COLS; col++) {
      double nx = (col / (double)COLS - 0.5) * 2.0;
      double terrain = sin(nx * 6.4 + time) * cos(depth * 7.0 - time * 0.72) +
                       0.36 * sin(nx * 14.0 - depth * 4.0 + time * 0.5);
      point_x[row][col] = surface->w * 0.5 + nx * surface->w * spread * 0.5;
      point_y[row][col] = surface->h * (0.19 + depth * 0.7) -
                          terrain * scale * (0.012 + depth * 0.027);
    }
  }

  for (int row = 0; row <= ROWS; row++) {
    double depth = row / (double)ROWS;
    for (int col = 0; col < COLS; col++) {
      double mid_x = (point_x[row][col] + point_x[row][col + 1]) * 0.5;
      double mid_y = (point_y[row][col] + point_y[row][col + 1]) * 0.5;
      double emphasis = fullscreen_edge_emphasis(surface, scale, mid_x, mid_y);
      Uint8 alpha = (Uint8)((38.0 + 108.0 * depth) * fade * emphasis);
      lineRGBA(surface, (int)point_x[row][col], (int)point_y[row][col],
               (int)point_x[row][col + 1], (int)point_y[row][col + 1], 104, 183, 255, alpha);
    }
  }
  for (int col = 0; col <= COLS; col++) {
    for (int row = 0; row < ROWS; row++) {
      double depth = (row + 0.5) / (double)ROWS;
      double mid_x = (point_x[row][col] + point_x[row + 1][col]) * 0.5;
      double mid_y = (point_y[row][col] + point_y[row + 1][col]) * 0.5;
      double emphasis = fullscreen_edge_emphasis(surface, scale, mid_x, mid_y);
      Uint8 alpha = (Uint8)((38.0 + 108.0 * depth) * fade * emphasis);
      lineRGBA(surface, (int)point_x[row][col], (int)point_y[row][col],
               (int)point_x[row + 1][col], (int)point_y[row + 1][col], 104, 183, 255, alpha);
    }
  }
}


static void draw_demoscene_cube_tunnel(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade) {
  const int frames = 8;
  const int cx = surface->w / 2, cy = surface->h / 2;
  double time = phase / 3400.0;

  for (int frame = 0; frame < frames; frame++) {
    double depth = fmod(frame / (double)frames + time / 2.8, 1.0);
    double radius = scale * (0.075 + depth * 0.54);
    double back_radius = radius * 0.78;
    double angle = time * 0.55 + frame * 0.16;
    double alpha_scale = fade * (0.3 + depth * 0.7);
    int front_x[4], front_y[4], back_x[4], back_y[4];

    for (int corner = 0; corner < 4; corner++) {
      double a = SCENE_TAU * corner / 4.0 + SCENE_TAU / 8.0;
      double x = cos(a) * radius, y = sin(a) * radius;
      front_x[corner] = cx + (int)(x * cos(angle) - y * sin(angle));
      front_y[corner] = cy + (int)(x * sin(angle) + y * cos(angle));

      double back_angle = angle + 0.12;
      x = cos(a) * back_radius;
      y = sin(a) * back_radius;
      back_x[corner] = cx + (int)(x * cos(back_angle) - y * sin(back_angle));
      back_y[corner] = cy + (int)(x * sin(back_angle) + y * cos(back_angle));
    }

    Uint8 alpha = (Uint8)((58.0 + 142.0 * depth) * alpha_scale);
    for (int corner = 0; corner < 4; corner++) {
      int next = (corner + 1) % 4;
      double emphasis = fullscreen_edge_emphasis(
          surface, scale, (front_x[corner] + front_x[next]) * 0.5,
          (front_y[corner] + front_y[next]) * 0.5);
      lineRGBA(surface, front_x[corner], front_y[corner], front_x[next], front_y[next],
               142, 224, 255, (Uint8)(alpha * emphasis));
      lineRGBA(surface, back_x[corner], back_y[corner], back_x[next], back_y[next],
               91, 178, 221, (Uint8)(alpha * 0.65 * emphasis));
      lineRGBA(surface, front_x[corner], front_y[corner], back_x[corner], back_y[corner],
               142, 224, 255, (Uint8)(alpha * 0.75 * emphasis));
    }
  }
}


static void draw_demoscene_boing(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                 Uint32 seed) {
  // The Boing ball: the Amiga's signature bouncing sphere, a red-and-white
  // spiral of wedges that rotates as the ball bounces, with a soft drop shadow
  // that shrinks as it climbs. Per-pixel sphere shading, no textures.
  (void)seed;
  double t = phase / 1000.0;
  int R = (int)(scale * 0.17);
  if (R < 8) R = 8;
  double cx = surface->w * 0.5;
  double bounce = fabs(sin(t * 1.7));
  double floor_y = surface->h * 0.80;
  double cy = floor_y - bounce * surface->h * 0.42 - R;
  double spin = t * 1.9;
  int wedges = 12;
  Uint8 af = (Uint8)(255 * fade);
  // Ground shadow: a dark ellipse that tightens and pales as the ball rises.
  double sh_scale = 1.0 - bounce * 0.45;
  int sh_rx = (int)(R * 1.1 * sh_scale), sh_ry = (int)(R * 0.28 * sh_scale);
  for (int sy = -sh_ry; sy <= sh_ry; sy++) {
    for (int sx = -sh_rx; sx <= sh_rx; sx++) {
      if ((double)sx * sx / ((double)sh_rx * sh_rx) + (double)sy * sy / ((double)sh_ry * sh_ry) >
          1.0)
        continue;
      double fall = 1.0 - hypot((double)sx / sh_rx, (double)sy / sh_ry);
      pixelRGBA(surface, (int)cx + sx, (int)(floor_y + R * 0.15) + sy, 6, 10, 20,
                (Uint8)(110 * fall * fade));
    }
  }
  for (int py = -R; py <= R; py++) {
    for (int px = -R; px <= R; px++) {
      double d2 = (double)px * px + (double)py * py;
      if (d2 > (double)R * R) continue;
      double z = sqrt((double)R * R - d2);  // front hemisphere
      double nx = (double)px / R, ny = (double)py / R, nz = z / R;
      // Longitude drives the wedge pattern; foreshortening at the rim is free.
      double phi = atan2(nx, nz);
      int wedge = (int)floor((phi / SCENE_TAU + spin / SCENE_TAU) * wedges);
      double light = 0.35 + 0.65 * (nx * -0.5 + ny * -0.55 + nz * 0.66);  // lit from upper-left
      if (light < 0.0) light = 0.0;
      if (light > 1.0) light = 1.0;
      int red, green, blue;
      if (wedge & 1) {  // red band
        red = (int)(210 * light);
        green = (int)(40 * light);
        blue = (int)(44 * light);
      } else {  // white band
        red = (int)(238 * light);
        green = (int)(238 * light);
        blue = (int)(232 * light);
      }
      // Specular sheen near the light.
      double spec = pow(nz * 0.6 - nx * 0.4 - ny * 0.5, 18.0);
      if (spec > 0.0) {
        red = red + (int)(120 * spec) > 255 ? 255 : red + (int)(120 * spec);
        green = green + (int)(120 * spec) > 255 ? 255 : green + (int)(120 * spec);
        blue = blue + (int)(120 * spec) > 255 ? 255 : blue + (int)(120 * spec);
      }
      pixelRGBA(surface, (int)cx + px, (int)cy + py, (Uint8)red, (Uint8)green, (Uint8)blue, af);
    }
  }
}


static void draw_demoscene_copper_bars(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade) {
  static const Uint8 colors[4][3] = {
      {122, 24, 45}, {230, 57, 34}, {255, 139, 42}, {255, 228, 145}};
  int stripe_gap = scale / 180;
  if (stripe_gap < 2) stripe_gap = 2;
  double time = phase / 1700.0;

  for (int band = 0; band < 6; band++) {
    double center = surface->h * (0.13 + band * 0.145) +
                    sin(time + band * 0.72) * scale * 0.032;
    for (int stripe = -3; stripe <= 3; stripe++) {
      int layer = stripe < 0 ? -stripe : stripe;
      double emphasis = fullscreen_edge_emphasis(surface, scale, surface->w * 0.5,
                                                  center + stripe * stripe_gap);
      Uint8 alpha = (Uint8)((layer == 0 ? 205.0 : 155.0 - layer * 24.0) * fade * emphasis);
      const Uint8 *color = colors[3 - layer];
      int y = (int)center + stripe * stripe_gap;
      lineRGBA(surface, 0, y, surface->w, y, color[0], color[1], color[2], alpha);
    }
  }
}


static void draw_demoscene_vectorball(RenderTarget *surface, Uint32 phase, int scale,
                                      double fade) {
  const int latitudes = 11, longitudes = 26;
  double spin = phase / 2100.0;
  double tilt = 0.62 + 0.22 * sin(phase / 3900.0);
  int cx = surface->w / 2, cy = surface->h / 2;

  for (int lat = 1; lat < latitudes; lat++) {
    double phi = SCENE_TAU * 0.5 * lat / latitudes;
    for (int lon = 0; lon < longitudes; lon++) {
      double theta = SCENE_TAU * lon / longitudes + spin;
      double x = sin(phi) * cos(theta);
      double y = sin(phi) * sin(theta);
      double z = cos(phi);
      double tilted_y = y * cos(tilt) - z * sin(tilt);
      double tilted_z = y * sin(tilt) + z * cos(tilt);
      double rx = x * cos(spin * 0.61) + tilted_z * sin(spin * 0.61);
      double rz = -x * sin(spin * 0.61) + tilted_z * cos(spin * 0.61);
      double perspective = 1.7 / (1.7 - rz * 0.48);
      double px = cx + rx * scale * 0.31 * perspective;
      double py = cy + tilted_y * scale * 0.31 * perspective;
      double hue = theta + phase / 5000.0;
      Uint8 red = (Uint8)(128 + 127 * cos(hue));
      Uint8 green = (Uint8)(128 + 127 * cos(hue - 2.0943951));
      Uint8 blue = (Uint8)(128 + 127 * cos(hue - 4.1887902));
      double emphasis = fullscreen_edge_emphasis(surface, scale, px, py);
      int radius = 1 + (int)((rz + 1.0) * scale / 700.0);
      filledCircleRGBA(surface, (int)px, (int)py, radius, red, green, blue,
                       (Uint8)((105.0 + 145.0 * (rz + 1.0) * 0.5) * fade * emphasis));
    }
  }
}


static void draw_demoscene_checker_floor(RenderTarget *surface, Uint32 phase, double fade) {
  const int cols = 16, rows = 10;
  const int indices[6] = {0, 1, 2, 1, 3, 2};
  double horizon = surface->h * (0.41 + 0.018 * sin(phase / 2800.0));
  double drift = sin(phase / 2100.0) * 0.035;

  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);
  for (int row = 0; row < rows; row++) {
    double near0 = row / (double)rows;
    double near1 = (row + 1.0) / rows;
    double depth0 = 0.08 + near0 * near0;
    double depth1 = 0.08 + near1 * near1;
    double y0 = horizon + depth0 * (surface->h - horizon);
    double y1 = horizon + depth1 * (surface->h - horizon);
    double half0 = surface->w * (0.045 + depth0 * 0.61);
    double half1 = surface->w * (0.045 + depth1 * 0.61);

    for (int col = 0; col < cols; col++) {
      double left = -1.0 + 2.0 * col / cols + drift;
      double right = -1.0 + 2.0 * (col + 1) / cols + drift;
      float tint_r = (row + col) & 1 ? 0.12f : 0.78f;
      float tint_g = (row + col) & 1 ? 0.50f : 0.15f;
      float tint_b = (row + col) & 1 ? 0.95f : 0.72f;
      float tint_a = (float)(((row + col) & 1 ? 0.44 : 0.40) * fade);
      SDL_Vertex vertices[4];
      vertices[0].position = {(float)(surface->w * 0.5 + left * half0), (float)y0};
      vertices[1].position = {(float)(surface->w * 0.5 + right * half0), (float)y0};
      vertices[2].position = {(float)(surface->w * 0.5 + left * half1), (float)y1};
      vertices[3].position = {(float)(surface->w * 0.5 + right * half1), (float)y1};
      for (int corner = 0; corner < 4; corner++) {
        vertices[corner].color = {tint_r, tint_g, tint_b, tint_a};
        vertices[corner].tex_coord = {0.0f, 0.0f};
      }
      SDL_RenderGeometry(surface->renderer, NULL, vertices, 4, indices, 6);
    }
  }
  lineRGBA(surface, 0, (int)horizon, surface->w, (int)horizon, 255, 91, 214,
           (Uint8)(155.0 * fade));
}


static void draw_demoscene_rotozoom(RenderTarget *surface, Uint32 phase, double fade) {
  enum { COLS = 24, ROWS = 16, TILE_COUNT = COLS * ROWS };
  SDL_Vertex vertices[TILE_COUNT * 4];
  int indices[TILE_COUNT * 6];
  double angle = phase / 3600.0;
  double zoom = 0.82 + 0.28 * sin(phase / 2300.0);
  double cs = cos(angle), sn = sin(angle);
  int vertex = 0, index = 0;
  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);

  for (int row = 0; row < ROWS; row++) {
    for (int col = 0; col < COLS; col++) {
      double x0 = ((col / (double)COLS) - 0.5) * surface->w * 2.0 * zoom;
      double x1 = (((col + 1.0) / (double)COLS) - 0.5) * surface->w * 2.0 * zoom;
      double y0 = ((row / (double)ROWS) - 0.5) * surface->h * 2.0 * zoom;
      double y1 = (((row + 1.0) / (double)ROWS) - 0.5) * surface->h * 2.0 * zoom;
      double warp = sin(col * 0.31 + row * 0.23 + phase / 2100.0) * surface->h * 0.018;
      double px[4] = {x0, x1, x0, x1};
      double py[4] = {y0, y0, y1, y1};
      bool bright = ((row + col) & 1) == 0;
      float red = bright ? 0.9f : 0.12f;
      float green = bright ? 0.16f : 0.58f;
      float blue = bright ? 0.64f : 0.98f;
      float alpha = (float)((bright ? 0.34 : 0.27) * fade);

      for (int corner = 0; corner < 4; corner++) {
        double x = px[corner];
        double y = py[corner] + warp;
        SDL_Vertex *v = &vertices[vertex++];
        v->position = {(float)(surface->w * 0.5 + (x * cs - y * sn)),
                       (float)(surface->h * 0.5 + (x * sn + y * cs))};
        v->color = {red, green, blue, alpha};
        v->tex_coord = {0.0f, 0.0f};
      }
      indices[index++] = vertex - 4;
      indices[index++] = vertex - 3;
      indices[index++] = vertex - 2;
      indices[index++] = vertex - 3;
      indices[index++] = vertex - 1;
      indices[index++] = vertex - 2;
    }
  }
  SDL_RenderGeometry(surface->renderer, NULL, vertices, vertex, indices, index);
}


static void draw_demoscene_fire(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  const int cols = 32, rows = 22;
  int cell_w = (surface->w + cols - 1) / cols;
  int cell_h = (surface->h + rows - 1) / rows;
  double time = phase / 800.0;

  for (int row = 0; row < rows; row++) {
    double height = (row + 0.5) / rows;
    for (int col = 0; col < cols; col++) {
      double nx = col / (double)cols;
      double turbulence = sin(nx * 17.0 + time) * 0.42 +
                          cos(nx * 31.0 - time * 0.73) * 0.26 +
                          sin(nx * 53.0 + time * 0.43) * 0.12;
      double heat = height - 0.16 + turbulence * (1.0 - height) * 0.92;
      if (heat <= 0.0) continue;
      heat = heat / 0.88;
      if (heat > 1.0) heat = 1.0;
      double emphasis = fullscreen_edge_emphasis(
          surface, scale, (col + 0.5) * cell_w, (row + 0.5) * cell_h);
      Uint8 red, green, blue;
      if (heat < 0.33) {
        red = (Uint8)(90 + 460 * heat);
        green = (Uint8)(8 + 36 * heat);
        blue = 8;
      } else if (heat < 0.68) {
        red = 255;
        green = (Uint8)(50 + 410 * (heat - 0.33));
        blue = 8;
      } else {
        red = 255;
        green = 194;
        blue = (Uint8)(12 + 205 * (heat - 0.68));
      }
      Uint8 alpha = (Uint8)((78.0 + 145.0 * heat) * fade * emphasis);
      int x1 = col * cell_w, y1 = row * cell_h;
      boxRGBA(surface, x1, y1, x1 + cell_w, y1 + cell_h, red, green, blue, alpha);
    }
  }
}


static void draw_demoscene_lightning_branch(RenderTarget *surface, int x1, int y1, int x2, int y2,
                                             int depth, int scale, double fade, Uint32 seed) {
  if (depth <= 0) {
    thickLineRGBA(surface, x1, y1, x2, y2, 5, 65, 135, 255, (Uint8)(76.0 * fade));
    thickLineRGBA(surface, x1, y1, x2, y2, 1, 202, 235, 255, (Uint8)(225.0 * fade));
    return;
  }

  double jitter = (hash_noise(x1 + depth * 97, y1 - depth * 53, seed) - 0.5) * scale * 0.16;
  int mx = (x1 + x2) / 2 + (int)jitter;
  int my = (y1 + y2) / 2 +
          (int)((hash_noise(y2 + depth * 31, x2 - depth * 71, seed) - 0.5) * scale * 0.08);

  if (depth > 2 && hash_noise(mx + depth, my - depth, seed ^ 0x9e3779b9u) > 0.72) {
    int branch_x = mx + (int)((hash_noise(mx, my, seed + depth) - 0.5) * scale * 0.32);
    int branch_y = my + (y2 - my) * 2 / 3;
    draw_demoscene_lightning_branch(surface, mx, my, branch_x, branch_y, depth - 2, scale, fade,
                                    seed + depth * 7919u);
  }
  draw_demoscene_lightning_branch(surface, x1, y1, mx, my, depth - 1, scale, fade, seed + 17u);
  draw_demoscene_lightning_branch(surface, mx, my, x2, y2, depth - 1, scale, fade, seed + 31u);
}


static void draw_demoscene_lightning(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                     Uint32 seed) {
  Uint32 strike_seed = seed + (phase / 95) * 2246822519u;
  double flash = 0.5 + 0.5 * sin(phase / 130.0);
  if (flash > 0.92) {
    boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 155, 202, 255,
            (Uint8)((flash - 0.92) * 42.0 * fade));
  }
  int start_x = surface->w * (20 + strike_seed % 12) / 100;
  int end_x = surface->w * (35 + (strike_seed >> 8) % 25) / 100;
  draw_demoscene_lightning_branch(surface, start_x, 0, end_x, surface->h * 9 / 10, 7, scale, fade,
                                  strike_seed);
  start_x = surface->w * (70 + (strike_seed >> 16) % 15) / 100;
  end_x = surface->w * (45 + (strike_seed >> 24) % 25) / 100;
  draw_demoscene_lightning_branch(surface, start_x, surface->h / 12, end_x, surface->h * 4 / 5,
                                  6, scale, fade, strike_seed ^ 0xa511e9b3u);
}


static void draw_demoscene_moire_rings(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade) {
  const int ring_count = 15;
  double max_radius = scale * 0.62;
  double ring_gap = scale / 15.0;
  double travel = fmod(phase * 0.12, ring_gap);

  for (int source = 0; source < 2; source++) {
    int cx = surface->w * (source == 0 ? 34 : 66) / 100;
    int cy = surface->h * (source == 0 ? 44 : 56) / 100;
    for (int ring = 0; ring < ring_count; ring++) {
      double radius_value = fmod(travel + ring * ring_gap, max_radius);
      int radius = (int)radius_value;
      double emphasis = fullscreen_edge_emphasis(surface, scale, cx + radius, cy);
      Uint8 alpha = (Uint8)((155.0 - 92.0 * radius_value / max_radius) * fade * emphasis);
      if ((ring + source) & 1) {
        circleRGBA(surface, cx, cy, radius, 83, 218, 255, alpha);
      } else {
        circleRGBA(surface, cx, cy, radius, 255, 74, 196, alpha);
      }
    }
  }
}


static void draw_demoscene_helix(RenderTarget *surface, Uint32 phase, int scale, double fade) {
  const int segments = 96;
  double time = phase / 1700.0;
  int stroke = scale / 280;
  if (stroke < 2) stroke = 2;
  double x0 = 0.0, y0a = surface->h * 0.5, y0b = y0a;

  for (int segment = 1; segment <= segments; segment++) {
    double nx = segment / (double)segments;
    double angle = nx * SCENE_TAU * 1.65 + time;
    double x1 = nx * surface->w;
    double y1a = surface->h * 0.5 + sin(angle) * scale * 0.18;
    double y1b = surface->h * 0.5 + sin(angle + SCENE_TAU * 0.5) * scale * 0.18;
    double depth_a = 0.5 + 0.5 * cos(angle);
    double depth_b = 1.0 - depth_a;
    double emphasis_a = fullscreen_edge_emphasis(surface, scale, (x0 + x1) * 0.5,
                                                  (y0a + y1a) * 0.5);
    double emphasis_b = fullscreen_edge_emphasis(surface, scale, (x0 + x1) * 0.5,
                                                  (y0b + y1b) * 0.5);
    thickLineRGBA(surface, (int)x0, (int)y0a, (int)x1, (int)y1a, stroke * 3, 32, 165, 255,
                  (Uint8)((48.0 + 65.0 * depth_a) * fade * emphasis_a));
    thickLineRGBA(surface, (int)x0, (int)y0a, (int)x1, (int)y1a, stroke, 97, 226, 255,
                  (Uint8)((95.0 + 155.0 * depth_a) * fade * emphasis_a));
    thickLineRGBA(surface, (int)x0, (int)y0b, (int)x1, (int)y1b, stroke * 3, 198, 35, 198,
                  (Uint8)((48.0 + 65.0 * depth_b) * fade * emphasis_b));
    thickLineRGBA(surface, (int)x0, (int)y0b, (int)x1, (int)y1b, stroke, 255, 116, 218,
                  (Uint8)((95.0 + 155.0 * depth_b) * fade * emphasis_b));
    if (segment % 6 == 0) {
      lineRGBA(surface, (int)x1, (int)y1a, (int)x1, (int)y1b, 255, 220, 121,
               (Uint8)(118.0 * fade));
    }
    x0 = x1;
    y0a = y1a;
    y0b = y1b;
  }
}


static void draw_demoscene_starburst(RenderTarget *surface, Uint32 phase, int scale, double fade,
                                     Uint32 seed) {
  static const Uint8 colors[3][3] = {{255, 205, 91}, {99, 211, 255}, {255, 110, 178}};
  const int rays = 54, bursts = 3;
  double time = phase / 2200.0;

  for (int burst = 0; burst < bursts; burst++) {
    double progress = fmod(phase / 2400.0 + burst * 0.34, 1.0);
    double cx = surface->w * (0.5 + 0.22 * cos(time * 0.4 + burst * 2.1));
    double cy = surface->h * (0.5 + 0.16 * sin(time * 0.52 + burst * 1.8));
    double radius = scale * (0.11 + 0.55 * progress);
    const Uint8 *color = colors[burst];

    for (int ray = 0; ray < rays; ray++) {
      double angle = ray * SCENE_TAU / rays + burst * 0.11 + time * 0.08;
      double variation = 0.62 + 0.38 * hash_noise(ray, burst, seed);
      double end_radius = radius * variation;
      double x1 = cx + cos(angle) * end_radius;
      double y1 = cy + sin(angle) * end_radius;
      double x0 = cx + cos(angle) * end_radius * 0.24;
      double y0 = cy + sin(angle) * end_radius * 0.24;
      double emphasis = fullscreen_edge_emphasis(surface, scale, (x0 + x1) * 0.5,
                                                  (y0 + y1) * 0.5);
      Uint8 alpha = (Uint8)((90.0 + 145.0 * (1.0 - progress)) * fade * emphasis);
      thickLineRGBA(surface, (int)x0, (int)y0, (int)x1, (int)y1, 3,
                    color[0], color[1], color[2], (Uint8)(alpha * 0.42));
      lineRGBA(surface, (int)x0, (int)y0, (int)x1, (int)y1,
               255, 240, 205, alpha);
    }
  }
}


static void draw_demoscene_kaleidoscope(RenderTarget *surface, Uint32 phase, int scale,
                                        double fade) {
  enum { SECTORS = 16, BANDS = 5, TILES = SECTORS * BANDS };
  SDL_Vertex vertices[TILES * 4];
  int indices[TILES * 6];
  int vertex = 0, index = 0;
  double rotation = phase / 4300.0;
  double cx = surface->w * 0.5, cy = surface->h * 0.5;
  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);

  for (int band = 0; band < BANDS; band++) {
    double inner = scale * (0.08 + band * 0.09);
    double outer = inner + scale * 0.09;
    double twist = sin(phase / 1900.0 + band * 0.7) * 0.16;
    for (int sector = 0; sector < SECTORS; sector++) {
      double a0 = rotation + sector * SCENE_TAU / (double)SECTORS;
      double a1 = rotation + (sector + 1) * SCENE_TAU / (double)SECTORS;
      double x[4] = {cx + cos(a0) * inner, cx + cos(a1) * inner,
                     cx + cos(a1 + twist) * outer, cx + cos(a0 + twist) * outer};
      double y[4] = {cy + sin(a0) * inner, cy + sin(a1) * inner,
                     cy + sin(a1 + twist) * outer, cy + sin(a0 + twist) * outer};
      double hue = (sector / (double)SECTORS + band * 0.13 + phase / 9000.0) * SCENE_TAU;
      float red = (float)(0.5 + 0.5 * cos(hue));
      float green = (float)(0.5 + 0.5 * cos(hue - 2.0943951));
      float blue = (float)(0.5 + 0.5 * cos(hue - 4.1887902));

      for (int corner = 0; corner < 4; corner++) {
        SDL_Vertex *v = &vertices[vertex++];
        v->position = {(float)x[corner], (float)y[corner]};
        v->color = {red, green, blue, (float)(0.48 * fade)};
        v->tex_coord = {0.0f, 0.0f};
      }
      indices[index++] = vertex - 4;
      indices[index++] = vertex - 3;
      indices[index++] = vertex - 2;
      indices[index++] = vertex - 4;
      indices[index++] = vertex - 2;
      indices[index++] = vertex - 1;
    }
  }
  SDL_RenderGeometry(surface->renderer, NULL, vertices, vertex, indices, index);
}


static void draw_demoscene_fractal_branch_3d(RenderTarget *surface, double x, double y, double z,
                                             double yaw, double pitch, double length, int depth,
                                             int max_depth, double camera_yaw, Uint32 phase,
                                             int scale, double fade) {
  if (depth <= 0 || length < 0.008) return;

  double dx = sin(yaw) * cos(pitch);
  double dy = sin(pitch);
  double dz = cos(yaw) * cos(pitch);
  double x2 = x + dx * length;
  double y2 = y + dy * length;
  double z2 = z + dz * length;
  double camera_cos = cos(camera_yaw), camera_sin = sin(camera_yaw);
  double x0r = x * camera_cos + z * camera_sin;
  double z0r = -x * camera_sin + z * camera_cos;
  double x1r = x2 * camera_cos + z2 * camera_sin;
  double z1r = -x2 * camera_sin + z2 * camera_cos;
  double perspective0 = 2.8 / (2.8 - z0r);
  double perspective1 = 2.8 / (2.8 - z1r);
  double px0 = surface->w * 0.5 + x0r * scale * 0.82 * perspective0;
  double py0 = surface->h * 0.8 - y * scale * 0.72 * perspective0;
  double px1 = surface->w * 0.5 + x1r * scale * 0.82 * perspective1;
  double py1 = surface->h * 0.8 - y2 * scale * 0.72 * perspective1;
  double growth = 1.0 - depth / (double)max_depth;
  double emphasis = fullscreen_edge_emphasis(surface, scale, (px0 + px1) * 0.5,
                                              (py0 + py1) * 0.5);
  Uint8 red = (Uint8)(110.0 + growth * 145.0);
  Uint8 green = (Uint8)(218.0 - growth * 95.0);
  Uint8 blue = (Uint8)(255.0 - growth * 42.0);
  Uint8 alpha = (Uint8)((155.0 + growth * 100.0) * fade * emphasis);
  int width = depth > 6 ? 5 : depth > 4 ? 3 : 2;
  thickLineRGBA(surface, (int)px0, (int)py0, (int)px1, (int)py1, width, red, green, blue, alpha);

  double sway = sin(phase / 2300.0 + depth * 0.6) * 0.1;
  draw_demoscene_fractal_branch_3d(surface, x2, y2, z2, yaw - 0.78 + sway,
                                  pitch - 0.08 + sway * 0.3, length * 0.72, depth - 1,
                                  max_depth, camera_yaw, phase, scale, fade);
  draw_demoscene_fractal_branch_3d(surface, x2, y2, z2, yaw + 0.78 - sway,
                                  pitch - 0.08 - sway * 0.3, length * 0.72, depth - 1,
                                  max_depth, camera_yaw, phase, scale, fade);
}


static void draw_demoscene_fractal_tree_3d(RenderTarget *surface, Uint32 phase, int scale,
                                           double fade) {
  double camera_yaw = phase / 6000.0;
  draw_demoscene_fractal_branch_3d(surface, -0.56, -0.22, 0.0, -0.25, 1.32, 0.28,
                                   8, 8, camera_yaw, phase, scale, fade);
  draw_demoscene_fractal_branch_3d(surface, 0.56, -0.22, 0.0, 0.25, 1.32, 0.28,
                                   8, 8, camera_yaw, phase, scale, fade);
}


static void append_demoscene_fractal_edge(SDL_Vertex *vertices, int *vertex_count, int *indices,
                                          int *index_count, double x0, double y0, double x1,
                                          double y1, float red, float green, float blue,
                                          float alpha, double half_width) {
  double dx = x1 - x0, dy = y1 - y0;
  double length = sqrt(dx * dx + dy * dy);
  if (length < 0.01) return;
  double ox = -dy * half_width / length, oy = dx * half_width / length;
  int first_vertex = *vertex_count;
  SDL_Vertex *quad = &vertices[first_vertex];
  quad[0].position = {(float)(x0 + ox), (float)(y0 + oy)};
  quad[1].position = {(float)(x1 + ox), (float)(y1 + oy)};
  quad[2].position = {(float)(x1 - ox), (float)(y1 - oy)};
  quad[3].position = {(float)(x0 - ox), (float)(y0 - oy)};
  for (int corner = 0; corner < 4; corner++) {
    quad[corner].color = {red, green, blue, alpha};
    quad[corner].tex_coord = {0.0f, 0.0f};
  }
  indices[(*index_count)++] = first_vertex;
  indices[(*index_count)++] = first_vertex + 1;
  indices[(*index_count)++] = first_vertex + 2;
  indices[(*index_count)++] = first_vertex;
  indices[(*index_count)++] = first_vertex + 2;
  indices[(*index_count)++] = first_vertex + 3;
  *vertex_count += 4;
}


static void draw_demoscene_sierpinski_tetrahedron(RenderTarget *surface,
                                                   const double vertices[4][3], int depth,
                                                   double camera_yaw, double camera_pitch,
                                                   double camera_roll, double pulse, Uint32 phase,
                                                   int scale, double fade, Uint32 seed, bool glow,
                                                   SDL_Vertex *mesh_vertices, int *vertex_count,
                                                   int *indices, int *index_count) {
  if (depth == 0) {
    static const int edges[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
    double px[4], py[4], average_x = 0.0, average_y = 0.0, average_z = 0.0;
    double cos_yaw = cos(camera_yaw), sin_yaw = sin(camera_yaw);
    double cos_pitch = cos(camera_pitch), sin_pitch = sin(camera_pitch);
    double cos_roll = cos(camera_roll), sin_roll = sin(camera_roll);
    for (int vertex = 0; vertex < 4; vertex++) {
      double x = vertices[vertex][0] * cos_yaw + vertices[vertex][2] * sin_yaw;
      double z = -vertices[vertex][0] * sin_yaw + vertices[vertex][2] * cos_yaw;
      double y = vertices[vertex][1] * cos_pitch - z * sin_pitch;
      z = vertices[vertex][1] * sin_pitch + z * cos_pitch;
      double rx = x * cos_roll - y * sin_roll;
      double ry = x * sin_roll + y * cos_roll;
      double perspective = 3.6 / (3.6 - z * 0.72);
      px[vertex] = surface->w * 0.5 + rx * scale * 0.47 * pulse * perspective;
      py[vertex] = surface->h * 0.5 - ry * scale * 0.47 * pulse * perspective;
      average_x += rx * 0.25;
      average_y += ry * 0.25;
      average_z += z * 0.25;
    }

    double hue = phase / 7600.0 + atan2(average_y, average_x) * 0.65 +
                 (average_z + 1.0) * 0.72 + (seed & 255u) / 255.0;
    float red = (float)(0.5 + 0.5 * cos(hue));
    float green = (float)(0.5 + 0.5 * cos(hue - 2.0943951));
    float blue = (float)(0.5 + 0.5 * cos(hue - 4.1887902));
    double emphasis = 0.7 + 0.3 * (average_z + 1.0) * 0.5;
    float alpha = (float)((glow ? 0.12 : 0.68) * fade * emphasis);
    double half_width = glow ? scale * 0.0055 : (scale > 500 ? 1.1 : 0.75);
    for (int edge = 0; edge < 6; edge++) {
      int a = edges[edge][0], b = edges[edge][1];
      append_demoscene_fractal_edge(mesh_vertices, vertex_count, indices, index_count, px[a],
                                    py[a], px[b], py[b], red, green, blue, alpha, half_width);
    }
    return;
  }

  double mid[6][3];
  for (int axis = 0; axis < 3; axis++) {
    mid[0][axis] = (vertices[0][axis] + vertices[1][axis]) * 0.5;
    mid[1][axis] = (vertices[0][axis] + vertices[2][axis]) * 0.5;
    mid[2][axis] = (vertices[0][axis] + vertices[3][axis]) * 0.5;
    mid[3][axis] = (vertices[1][axis] + vertices[2][axis]) * 0.5;
    mid[4][axis] = (vertices[1][axis] + vertices[3][axis]) * 0.5;
    mid[5][axis] = (vertices[2][axis] + vertices[3][axis]) * 0.5;
  }

  double children[4][4][3];
  for (int axis = 0; axis < 3; axis++) {
    children[0][0][axis] = vertices[0][axis];
    children[0][1][axis] = mid[0][axis];
    children[0][2][axis] = mid[1][axis];
    children[0][3][axis] = mid[2][axis];

    children[1][0][axis] = mid[0][axis];
    children[1][1][axis] = vertices[1][axis];
    children[1][2][axis] = mid[3][axis];
    children[1][3][axis] = mid[4][axis];

    children[2][0][axis] = mid[1][axis];
    children[2][1][axis] = mid[3][axis];
    children[2][2][axis] = vertices[2][axis];
    children[2][3][axis] = mid[5][axis];

    children[3][0][axis] = mid[2][axis];
    children[3][1][axis] = mid[4][axis];
    children[3][2][axis] = mid[5][axis];
    children[3][3][axis] = vertices[3][axis];
  }
  for (int child = 0; child < 4; child++) {
    draw_demoscene_sierpinski_tetrahedron(surface, children[child], depth - 1, camera_yaw,
                                           camera_pitch, camera_roll, pulse, phase, scale, fade,
                                           seed, glow, mesh_vertices, vertex_count, indices,
                                           index_count);
  }
}


static void draw_demoscene_sierpinski_fractal(RenderTarget *surface, Uint32 phase, int scale,
                                               double fade, Uint32 seed) {
  enum { DEPTH = 4, LEAF_COUNT = 256, EDGE_COUNT = 6, VERTICES_PER_EDGE = 4 };
  SDL_Vertex mesh_vertices[LEAF_COUNT * EDGE_COUNT * VERTICES_PER_EDGE];
  int indices[LEAF_COUNT * EDGE_COUNT * 6];
  const double vertices[4][3] = {
      {0.0, 0.0, 1.0},
      {0.0, 0.942809, -0.333333},
      {-0.816497, -0.471405, -0.333333},
      {0.816497, -0.471405, -0.333333}};
  double camera_yaw = phase / 5200.0;
  double camera_pitch = 0.28 + 0.24 * sin(phase / 6100.0);
  double camera_roll = phase / 9700.0;
  double pulse = 0.94 + 0.07 * sin(phase / 2300.0);

  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 4, 8, 23, (Uint8)(30 * fade));
  filledCircleRGBA(surface, surface->w / 2, surface->h / 2, scale / 3, 38, 58, 140,
                   (Uint8)(19 * fade));
  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);
  for (int pass = 0; pass < 2; pass++) {
    int vertex_count = 0, index_count = 0;
    draw_demoscene_sierpinski_tetrahedron(
        surface, vertices, DEPTH, camera_yaw, camera_pitch, camera_roll, pulse, phase, scale, fade,
        seed, pass == 0, mesh_vertices, &vertex_count, indices, &index_count);
    SDL_RenderGeometry(surface->renderer, NULL, mesh_vertices, vertex_count, indices, index_count);
  }
}


static void draw_demoscene_menger_cube(RenderTarget *surface, const double center[3],
                                        double size, int depth, double camera_yaw,
                                        double camera_pitch, double camera_roll, double pulse,
                                        Uint32 phase, int scale, double fade, Uint32 seed,
                                        bool glow, SDL_Vertex *mesh_vertices, int *vertex_count,
                                        int *indices, int *index_count) {
  if (depth == 0) {
    static const int edges[12][2] = {
        {0, 1}, {0, 2}, {0, 4}, {1, 3}, {1, 5}, {2, 3},
        {2, 6}, {3, 7}, {4, 5}, {4, 6}, {5, 7}, {6, 7}};
    double px[8], py[8], average_x = 0.0, average_y = 0.0, average_z = 0.0;
    double half = size * 0.5;
    double cos_yaw = cos(camera_yaw), sin_yaw = sin(camera_yaw);
    double cos_pitch = cos(camera_pitch), sin_pitch = sin(camera_pitch);
    double cos_roll = cos(camera_roll), sin_roll = sin(camera_roll);
    for (int vertex = 0; vertex < 8; vertex++) {
      double x = center[0] + ((vertex & 1) ? half : -half);
      double y = center[1] + ((vertex & 2) ? half : -half);
      double z = center[2] + ((vertex & 4) ? half : -half);
      double rx = x * cos_yaw + z * sin_yaw;
      double rz = -x * sin_yaw + z * cos_yaw;
      double ry = y * cos_pitch - rz * sin_pitch;
      rz = y * sin_pitch + rz * cos_pitch;
      double screen_x = rx * cos_roll - ry * sin_roll;
      double screen_y = rx * sin_roll + ry * cos_roll;
      double perspective = 4.0 / (4.0 - rz * 0.72);
      px[vertex] = surface->w * 0.5 + screen_x * scale * 0.43 * pulse * perspective;
      py[vertex] = surface->h * 0.5 - screen_y * scale * 0.43 * pulse * perspective;
      average_x += rx * 0.125;
      average_y += ry * 0.125;
      average_z += rz * 0.125;
    }

    double hue = phase / 9300.0 + atan2(average_y, average_x) * 0.58 +
                 average_z * 0.92 + (seed & 255u) / 255.0;
    float red = (float)(0.5 + 0.5 * cos(hue));
    float green = (float)(0.5 + 0.5 * cos(hue - 2.0943951));
    float blue = (float)(0.5 + 0.5 * cos(hue - 4.1887902));
    float alpha = (float)((glow ? 0.1 : 0.56) * fade);
    double half_width = glow ? scale * 0.0045 : (scale > 500 ? 0.9 : 0.65);
    for (int edge = 0; edge < 12; edge++) {
      int a = edges[edge][0], b = edges[edge][1];
      append_demoscene_fractal_edge(mesh_vertices, vertex_count, indices, index_count, px[a],
                                    py[a], px[b], py[b], red, green, blue, alpha, half_width);
    }
    return;
  }

  double child_size = size / 3.0;
  for (int z = 0; z < 3; z++) {
    for (int y = 0; y < 3; y++) {
      for (int x = 0; x < 3; x++) {
        int center_axes = (x == 1) + (y == 1) + (z == 1);
        if (center_axes >= 2) continue;
        double child_center[3] = {center[0] + (x - 1) * child_size,
                                  center[1] + (y - 1) * child_size,
                                  center[2] + (z - 1) * child_size};
        draw_demoscene_menger_cube(surface, child_center, child_size, depth - 1, camera_yaw,
                                   camera_pitch, camera_roll, pulse, phase, scale, fade, seed,
                                   glow, mesh_vertices, vertex_count, indices, index_count);
      }
    }
  }
}


static void draw_demoscene_menger_sponge(RenderTarget *surface, Uint32 phase, int scale,
                                          double fade, Uint32 seed) {
  enum { DEPTH = 2, LEAF_COUNT = 400, EDGE_COUNT = 12 };
  SDL_Vertex mesh_vertices[LEAF_COUNT * EDGE_COUNT * 4];
  int indices[LEAF_COUNT * EDGE_COUNT * 6];
  const double center[3] = {0.0, 0.0, 0.0};
  double camera_yaw = phase / 5700.0;
  double camera_pitch = 0.34 + 0.2 * sin(phase / 6800.0);
  double camera_roll = phase / 10800.0;
  double pulse = 0.94 + 0.08 * sin(phase / 2500.0);

  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 5, 8, 24, (Uint8)(25 * fade));
  filledCircleRGBA(surface, surface->w / 2, surface->h / 2, scale / 3, 38, 58, 140,
                   (Uint8)(16 * fade));
  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);
  for (int pass = 0; pass < 2; pass++) {
    int vertex_count = 0, index_count = 0;
    draw_demoscene_menger_cube(surface, center, 2.15, DEPTH, camera_yaw, camera_pitch,
                               camera_roll, pulse, phase, scale, fade, seed, pass == 0,
                               mesh_vertices, &vertex_count, indices, &index_count);
    SDL_RenderGeometry(surface->renderer, NULL, mesh_vertices, vertex_count, indices, index_count);
  }
}


static void draw_demoscene_icosahedron(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade) {
  const double phi = 1.61803398875;
  const double radius = sqrt(1.0 + phi * phi);
  const double raw[12][3] = {
      {-1, phi, 0}, {1, phi, 0}, {-1, -phi, 0}, {1, -phi, 0},
      {0, -1, phi}, {0, 1, phi}, {0, -1, -phi}, {0, 1, -phi},
      {phi, 0, -1}, {phi, 0, 1}, {-phi, 0, -1}, {-phi, 0, 1}};
  double x[12], y[12], z[12];
  int px[12], py[12];
  double spin = phase / 2400.0, tilt = phase / 3700.0;

  for (int vertex = 0; vertex < 12; vertex++) {
    double vx = raw[vertex][0] / radius;
    double vy = raw[vertex][1] / radius;
    double vz = raw[vertex][2] / radius;
    double rotated_x = vx * cos(spin) + vz * sin(spin);
    double rotated_z = -vx * sin(spin) + vz * cos(spin);
    y[vertex] = vy * cos(tilt) - rotated_z * sin(tilt);
    z[vertex] = vy * sin(tilt) + rotated_z * cos(tilt);
    x[vertex] = rotated_x;
    double perspective = 2.8 / (2.8 - z[vertex] * 0.72);
    px[vertex] = (int)(surface->w * 0.5 + x[vertex] * scale * 0.37 * perspective);
    py[vertex] = (int)(surface->h * 0.5 - y[vertex] * scale * 0.37 * perspective);
  }

  for (int a = 0; a < 12; a++) {
    for (int b = a + 1; b < 12; b++) {
      double dx = raw[a][0] - raw[b][0];
      double dy = raw[a][1] - raw[b][1];
      double dz = raw[a][2] - raw[b][2];
      if (dx * dx + dy * dy + dz * dz > 4.01) continue;
      double depth = (z[a] + z[b]) * 0.5;
      double emphasis = fullscreen_edge_emphasis(surface, scale, (px[a] + px[b]) * 0.5,
                                                  (py[a] + py[b]) * 0.5);
      Uint8 alpha = (Uint8)((105.0 + 130.0 * (depth + 1.0) * 0.5) * fade * emphasis);
      thickLineRGBA(surface, px[a], py[a], px[b], py[b], 4, 55, 116, 255,
                    (Uint8)(alpha * 0.42));
      lineRGBA(surface, px[a], py[a], px[b], py[b], 116, 223, 255, alpha);
    }
  }
  for (int vertex = 0; vertex < 12; vertex++) {
    double emphasis = fullscreen_edge_emphasis(surface, scale, px[vertex], py[vertex]);
    filledCircleRGBA(surface, px[vertex], py[vertex], scale / 180 > 2 ? scale / 180 : 2,
                     255, 234, 173, (Uint8)(220.0 * fade * emphasis));
  }
}


static void draw_demoscene_dot_tunnel(RenderTarget *surface, Uint32 phase, int scale,
                                      double fade) {
  const int rings = 14, dots_per_ring = 30;
  double cx = surface->w * 0.5, cy = surface->h * 0.5;
  double time = phase / 2200.0;

  for (int ring = 0; ring < rings; ring++) {
    double depth = fmod(ring / (double)rings + time / 2.8, 1.0);
    double radius = 0.025 + depth * depth * 0.86;
    double rotation = time * 0.26 + ring * 0.19;
    int dot_radius = 1 + (int)(depth * scale / 230.0);
    for (int dot = 0; dot < dots_per_ring; dot++) {
      double angle = dot * SCENE_TAU / dots_per_ring + rotation;
      double ripple = 1.0 + 0.045 * sin(angle * 5.0 + time + ring * 0.3);
      double x = cx + cos(angle) * surface->w * 0.5 * radius * ripple;
      double y = cy + sin(angle) * surface->h * 0.5 * radius * ripple;
      double emphasis = fullscreen_edge_emphasis(surface, scale, x, y);
      double hue = depth * SCENE_TAU + angle * 0.12;
      Uint8 red = (Uint8)(128 + 127 * cos(hue));
      Uint8 green = (Uint8)(128 + 127 * cos(hue - 2.0943951));
      Uint8 blue = (Uint8)(128 + 127 * cos(hue - 4.1887902));
      Uint8 alpha = (Uint8)((55.0 + 195.0 * depth) * fade * emphasis);
      filledCircleRGBA(surface, (int)x, (int)y, dot_radius, red, green, blue, alpha);
    }
  }
}

static void draw_demoscene_particle_swarm(RenderTarget *surface, Uint32 phase, int scale,
                                         double fade) {
  const int particles = 180;
  double time = phase / 2600.0;
  double cx = surface->w * 0.5, cy = surface->h * 0.5;
  const Uint8 colors[3][3] = {{72, 218, 255}, {255, 166, 83}, {202, 132, 255}};

  for (int i = 0; i < particles; i++) {
    int group = i % 3;
    double group_phase = group * SCENE_TAU / 3.0;
    double orbit = i * 2.39996323 + time * (0.72 + (i % 7) * 0.055);
    double orbit_radius = 0.18 + 0.17 * (0.5 + 0.5 * sin(i * 0.37 + time * 1.6));
    double center_angle = time * 0.34 + group_phase;
    double center_x = cos(center_angle) * 0.48;
    double center_y = sin(center_angle) * 0.22;
    double center_z = sin(center_angle * 0.72) * 0.36;
    double x = center_x + cos(orbit) * orbit_radius;
    double y = center_y + sin(orbit) * orbit_radius * 0.72;
    double z = center_z + sin(orbit * 2.0 + time * 0.55) * 0.22;
    double old_orbit = orbit - 0.11;
    double old_x = center_x + cos(old_orbit) * orbit_radius;
    double old_y = center_y + sin(old_orbit) * orbit_radius * 0.72;
    double old_z = center_z + sin(old_orbit * 2.0 + time * 0.55 - 0.12) * 0.22;
    double perspective = 1.8 / (1.8 - z * 0.35);
    double old_perspective = 1.8 / (1.8 - old_z * 0.35);
    double px = cx + x * scale * 0.37 * perspective;
    double py = cy + y * scale * 0.37 * perspective;
    double old_px = cx + old_x * scale * 0.37 * old_perspective;
    double old_py = cy + old_y * scale * 0.37 * old_perspective;
    double emphasis = fullscreen_edge_emphasis(surface, scale, px, py);
    Uint8 red = colors[group][0], green = colors[group][1], blue = colors[group][2];
    Uint8 trail_alpha = (Uint8)((30.0 + 32.0 * (z + 0.6)) * fade * emphasis);
    Uint8 particle_alpha = (Uint8)((85.0 + 120.0 * (z + 0.6)) * fade * emphasis);
    int radius = 1 + (int)((z + 0.8) * scale / 700.0);

    lineRGBA(surface, (int)old_px, (int)old_py, (int)px, (int)py,
             red, green, blue, trail_alpha);
    filledCircleRGBA(surface, (int)px, (int)py, radius, red, green, blue, particle_alpha);
  }
}

static void draw_demoscene_polar_rose(RenderTarget *surface, Uint32 phase, int scale,
                                      double fade) {
  const int segments = 280, petals = 7;
  double cx = surface->w * 0.5, cy = surface->h * 0.5;
  double spin = phase / 5200.0;
  double radius_scale = scale * 0.39;
  double previous_x = cx + radius_scale * cos(spin);
  double previous_y = cy + radius_scale * sin(spin) * 0.78;

  for (int segment = 1; segment <= segments; segment++) {
    double angle = segment * SCENE_TAU / segments;
    double radius = cos(petals * angle + spin);
    double x = cx + cos(angle + spin) * radius * radius_scale;
    double y = cy + sin(angle + spin) * radius * radius_scale * 0.78;
    double emphasis = fullscreen_edge_emphasis(surface, scale, (x + previous_x) * 0.5,
                                                (y + previous_y) * 0.5);
    double hue = sin(petals * angle + spin) > 0.0 ? 0.0 : 1.0;
    Uint8 red = hue ? 239 : 75;
    Uint8 green = hue ? 100 : 225;
    Uint8 blue = hue ? 192 : 255;
    lineRGBA(surface, (int)previous_x, (int)previous_y, (int)x, (int)y,
             red, green, blue, (Uint8)(192.0 * fade * emphasis));
    previous_x = x;
    previous_y = y;
  }
}

static void draw_demoscene_glyph_scroller(RenderTarget *surface, Uint32 phase, int scale,
                                          double fade) {
  static const Uint8 glyphs[5][7] = {
      {14, 17, 16, 23, 17, 17, 14},  // G
      {16, 16, 16, 16, 16, 16, 31},  // L
      {17, 17, 17, 17, 17, 17, 14},  // U
      {14, 17, 17, 17, 21, 18, 13},  // Q
      {14, 17, 17, 17, 17, 17, 14},  // O
  };
  static const int message[6] = {0, 1, 2, 3, 1, 4};
  const int cell = scale / 66 > 3 ? scale / 66 : 3;
  const int message_width = 36 * cell;
  double time = phase / 2200.0;
  double scroll = fmod(time * scale * 0.34, message_width);
  double center_y = surface->h * 0.5;
  // Enough copies to tile the whole width edge to edge, so the greeting
  // crosses the entire screen rather than sitting on one side of it.
  int repeats = surface->w / message_width + 2;

  for (int repeat = 0; repeat < repeats; repeat++) {
    double start_x = -scroll + repeat * message_width;
    for (int character = 0; character < 6; character++) {
      for (int column = 0; column < 5; column++) {
        double x = start_x + (character * 6 + column) * cell;
        if (x < -cell || x >= surface->w + cell) continue;
        double wave = sin(x * 0.008 + time) * scale * 0.105 +
                      sin(x * 0.003 - time * 0.7) * scale * 0.045;
        for (int row = 0; row < 7; row++) {
          if (!(glyphs[message[character]][row] & (1 << (4 - column)))) continue;
          double y = center_y + (row - 3) * cell + wave;
          double emphasis = fullscreen_edge_emphasis(surface, scale, x, y);
          int radius = 1 + (int)(0.5 * (1.0 + sin(x * 0.015 + time)) * cell * 0.16);
          Uint8 alpha = (Uint8)((155.0 + 90.0 * sin(x * 0.01 + time)) * fade * emphasis);
          filledCircleRGBA(surface, (int)x, (int)y, radius, 105, 226, 255, alpha);
        }
      }
    }
  }
}

static void draw_demoscene_lens_rings(RenderTarget *surface, Uint32 phase, int scale,
                                      double fade) {
  const int ring_count = 10;
  double time = phase / 3600.0;
  int cx = surface->w * (0.5 + 0.18 * sin(time * 0.43));
  int cy = surface->h * (0.5 + 0.12 * cos(time * 0.57));
  int streak = scale * 0.32;

  for (int ring = ring_count - 1; ring >= 0; ring--) {
    double phase_offset = time * 0.7 + ring * 0.42;
    int radius_x = (int)(scale * (0.1 + ring * 0.041) *
                         (1.0 + 0.035 * sin(phase_offset)));
    int radius_y = (int)(radius_x * (0.34 + 0.09 * cos(phase_offset * 0.8)));
    int ring_x = cx + (int)(sin(phase_offset) * scale * 0.012);
    int ring_y = cy + (int)(cos(phase_offset * 0.65) * scale * 0.009);
    double emphasis = fullscreen_edge_emphasis(surface, scale, ring_x + radius_x, ring_y);
    Uint8 red = (Uint8)(76 + ring * 13);
    Uint8 green = (Uint8)(198 - ring * 7);
    Uint8 blue = (Uint8)(255 - ring * 5);
    Uint8 alpha = (Uint8)((112 + (ring_count - ring) * 7) * fade * emphasis);
    ellipseRGBA(surface, ring_x, ring_y, radius_x, radius_y, red, green, blue, alpha);
  }

  thickLineRGBA(surface, cx - streak, cy, cx + streak, cy, 2, 170, 231, 255,
                (Uint8)(62 * fade));
  filledCircleRGBA(surface, cx, cy, scale / 24, 118, 208, 255, (Uint8)(85 * fade));
  filledCircleRGBA(surface, cx, cy, scale / 68, 238, 251, 255, (Uint8)(220 * fade));
  lineRGBA(surface, cx - scale / 28, cy - scale / 28, cx + scale / 28, cy + scale / 28,
           223, 246, 255, (Uint8)(140 * fade));
  lineRGBA(surface, cx - scale / 28, cy + scale / 28, cx + scale / 28, cy - scale / 28,
           223, 246, 255, (Uint8)(140 * fade));
}

static void draw_demoscene_spectral_grid(RenderTarget *surface, Uint32 phase, int scale,
                                        double fade) {
  const int columns = 16, rows = 9;
  double px[rows + 1][columns + 1], py[rows + 1][columns + 1];
  double heights[rows + 1][columns + 1];
  double horizon = surface->h * 0.31;
  double time = phase / 2100.0;
  double cx = surface->w * 0.5;

  for (int row = 0; row <= rows; row++) {
    double depth = row / (double)rows;
    double half_width = surface->w * (0.035 + depth * 0.47);
    for (int column = 0; column <= columns; column++) {
      double across = column / (double)columns * 2.0 - 1.0;
      double wave = sin(across * 7.0 + time) * cos(depth * 8.0 - time * 0.7) +
                    0.28 * sin((across + depth) * 13.0 + time * 1.2);
      px[row][column] = cx + across * half_width;
      py[row][column] = horizon + depth * surface->h * 0.59 + wave * scale * 0.045;
      heights[row][column] = wave;
    }
  }

  for (int row = 0; row <= rows; row++) {
    for (int column = 0; column <= columns; column++) {
      for (int direction = 0; direction < 2; direction++) {
        int next_row = row + direction;
        int next_column = column + 1 - direction;
        if (next_row > rows || next_column > columns) continue;
        double across = (column + 0.5) / columns * 2.0 - 1.0;
        double hue = (across + 1.0) * 3.14159265 +
                     0.24 * (heights[row][column] + heights[next_row][next_column]);
        Uint8 red = (Uint8)(128 + 127 * cos(hue));
        Uint8 green = (Uint8)(128 + 127 * cos(hue - 2.0943951));
        Uint8 blue = (Uint8)(128 + 127 * cos(hue - 4.1887902));
        double x = (px[row][column] + px[next_row][next_column]) * 0.5;
        double y = (py[row][column] + py[next_row][next_column]) * 0.5;
        double emphasis = fullscreen_edge_emphasis(surface, scale, x, y);
        double depth = (row + next_row) / (2.0 * rows);
        Uint8 alpha = (Uint8)((72.0 + 62.0 * depth) * fade * emphasis);
        lineRGBA(surface, (int)px[row][column], (int)py[row][column],
                 (int)px[next_row][next_column], (int)py[next_row][next_column],
                 red, green, blue, alpha);
      }
    }
  }
}

static void draw_demoscene_pinwheel(RenderTarget *surface, Uint32 phase, int scale,
                                    double fade) {
  const int blades = 8, segments = 14;
  const Uint8 colors[2][3] = {{62, 207, 255}, {255, 143, 74}};
  double time = phase / 2400.0;
  double rotation = time * 0.62;
  double cx = surface->w * 0.5, cy = surface->h * 0.5;

  for (int blade = 0; blade < blades; blade++) {
    double base_angle = blade * SCENE_TAU / blades + rotation;
    for (int segment = 0; segment < segments; segment++) {
      double t0 = segment / (double)segments;
      double t1 = (segment + 1.0) / segments;
      double r0 = 0.075 + t0 * 0.68;
      double r1 = 0.075 + t1 * 0.68;
      double a0 = base_angle + 0.34 * t0 * t0;
      double a1 = base_angle + 0.34 * t1 * t1;
      double half0 = 0.05 * (0.45 + 0.55 * sin(t0 * 3.14159265));
      double half1 = 0.05 * (0.45 + 0.55 * sin(t1 * 3.14159265));
      double side0 = half0 / r0;
      double side1 = half1 / r1;
      int inner_left_x = (int)(cx + cos(a0 - side0) * r0 * scale * 0.48);
      int inner_left_y = (int)(cy + sin(a0 - side0) * r0 * scale * 0.48);
      int inner_right_x = (int)(cx + cos(a0 + side0) * r0 * scale * 0.48);
      int inner_right_y = (int)(cy + sin(a0 + side0) * r0 * scale * 0.48);
      int outer_left_x = (int)(cx + cos(a1 - side1) * r1 * scale * 0.48);
      int outer_left_y = (int)(cy + sin(a1 - side1) * r1 * scale * 0.48);
      int outer_right_x = (int)(cx + cos(a1 + side1) * r1 * scale * 0.48);
      int outer_right_y = (int)(cy + sin(a1 + side1) * r1 * scale * 0.48);
      int color_group = blade % 2;
      Uint8 red = (Uint8)(colors[color_group][0] * (0.72 + 0.28 * t0));
      Uint8 green = (Uint8)(colors[color_group][1] * (0.72 + 0.28 * t0));
      Uint8 blue = (Uint8)(colors[color_group][2] * (0.72 + 0.28 * t0));
      Uint8 alpha = (Uint8)((120 + 50 * t0) * fade);

      filledTrigonRGBA(surface, inner_left_x, inner_left_y, outer_left_x, outer_left_y,
                       outer_right_x, outer_right_y, red, green, blue, alpha);
      filledTrigonRGBA(surface, inner_left_x, inner_left_y, outer_right_x, outer_right_y,
                       inner_right_x, inner_right_y, red, green, blue, alpha);
    }
  }

  filledCircleRGBA(surface, (int)cx, (int)cy, scale / 17, 26, 37, 61, (Uint8)(220 * fade));
  filledCircleRGBA(surface, (int)cx, (int)cy, scale / 28, 243, 246, 255, (Uint8)(235 * fade));
}

static void draw_demoscene_vector_city(RenderTarget *surface, Uint32 phase, int scale,
                                       double fade, Uint32 seed) {
  double time = phase / 5200.0;
  double cx = surface->w * 0.5;
  double horizon = surface->h * 0.43;

  for (int lane = -2; lane <= 2; lane++) {
    double spread = lane * scale * 0.16;
    lineRGBA(surface, (int)cx, (int)horizon, (int)(cx + spread), surface->h,
             73, 173, 221, (Uint8)(95 * fade));
  }
  for (int marker = 0; marker < 7; marker++) {
    double depth = (marker + 1.0) / 8.0;
    int y = (int)(horizon + depth * (surface->h - horizon));
    int half_width = (int)(scale * depth * 0.82);
    int dash = (int)(scale * (0.008 + depth * 0.015));
    lineRGBA(surface, (int)cx - dash, y, (int)cx + dash, y,
             115, 207, 255, (Uint8)(120 * fade));
    if (marker % 2 == 0) {
      lineRGBA(surface, (int)cx - half_width, y, (int)cx + half_width, y,
               51, 114, 160, (Uint8)(35 * fade));
    }
  }

  for (int layer = 0; layer < 3; layer++) {
    double depth = 0.15 + layer * 0.29;
    double perspective = 0.54 + depth * 0.8;
    double base_y = horizon + depth * surface->h * 0.58;
    for (int side = -1; side <= 1; side += 2) {
      for (int building = 0; building < 4; building++) {
        Uint32 hash = seed ^ (0x9e3779b9u * (1 + layer * 8 + (side + 1) * 4 + building));
        hash ^= hash >> 16;
        hash *= 0x7feb352du;
        hash ^= hash >> 15;
        double random_height = (hash & 0xffffu) / 65535.0;
        double random_width = ((hash >> 16) & 0xffffu) / 65535.0;
        double sway = sin(time * 0.28 + layer * 0.7 + building) * scale * 0.008;
        double center_x = cx + side * scale * (0.15 + building * 0.17) * perspective + sway;
        double width = scale * (0.075 + random_width * 0.045) * perspective;
        double height = scale * (0.18 + random_height * 0.34) * perspective;
        double top = base_y - height;
        double left = center_x - width * 0.5;
        double right = center_x + width * 0.5;
        double offset = side * width * 0.28;
        Uint8 red = (building + layer) % 2 ? 80 : 247;
        Uint8 green = (building + layer) % 2 ? 202 : 165;
        Uint8 blue = (building + layer) % 2 ? 255 : 86;
        Uint8 outline_alpha = (Uint8)((90 + layer * 48) * fade);
        Uint8 window_alpha = (Uint8)((55 + layer * 46) * fade);
        int floors = 2 + (int)(random_height * 4);
        int windows = 2 + (int)(random_width * 2);

        lineRGBA(surface, (int)left, (int)top, (int)right, (int)top, red, green, blue,
                 outline_alpha);
        lineRGBA(surface, (int)left, (int)top, (int)left, (int)base_y, red, green, blue,
                 outline_alpha);
        lineRGBA(surface, (int)right, (int)top, (int)right, (int)base_y, red, green, blue,
                 outline_alpha);
        lineRGBA(surface, (int)left, (int)base_y, (int)right, (int)base_y, red, green, blue,
                 outline_alpha);
        lineRGBA(surface, (int)right, (int)top, (int)(right + offset),
                 (int)(top - height * 0.08), red, green, blue, outline_alpha);
        lineRGBA(surface, (int)(right + offset), (int)(top - height * 0.08),
                 (int)(right + offset), (int)base_y, red, green, blue, outline_alpha);
        lineRGBA(surface, (int)right, (int)base_y, (int)(right + offset), (int)base_y,
                 red, green, blue, outline_alpha);
        for (int window = 1; window <= windows; window++) {
          double x = left + width * window / (windows + 1.0);
          for (int floor = 1; floor <= floors; floor++) {
            double y = top + height * floor / (floors + 1.0);
            if (sin(time * 1.4 + layer + building + floor + window) > -0.75) {
              filledCircleRGBA(surface, (int)x, (int)y, 1, red, green, blue, window_alpha);
            }
          }
        }
      }
    }
  }
}

static double mandelbulb_distance(double cx, double cy, double cz, double power,
                                  int *iteration_out, double *angle_out) {
  double zx = 0.0, zy = 0.0, zz = 0.0, derivative = 1.0, radius = 0.0;
  const int iterations = 8;
  int iteration = 0;

  for (; iteration < iterations; iteration++) {
    radius = sqrt(zx * zx + zy * zy + zz * zz);
    if (radius > 2.0) break;
    double safe_radius = radius < 1e-8 ? 1e-8 : radius;
    double theta = acos(fmax(-1.0, fmin(1.0, zz / safe_radius)));
    double phi = atan2(zy, zx);
    double radius_power_minus_one = pow(radius, power - 1.0);
    double radius_power = radius_power_minus_one * radius;
    derivative = power * radius_power_minus_one * derivative + 1.0;
    theta *= power;
    phi *= power;
    double sine = sin(theta);
    zx = radius_power * sine * cos(phi) + cx;
    zy = radius_power * sine * sin(phi) + cy;
    zz = radius_power * cos(theta) + cz;
  }

  *iteration_out = iteration;
  *angle_out = atan2(zy, zx);
  if (iteration == iterations) return 0.0;
  return 0.5 * log(fmax(radius, 1e-8)) * radius / derivative;
}


static void draw_demoscene_mandelbulb(RenderTarget *surface, Uint32 phase, int scale,
                                      double fade, double power, double zoom) {
  int columns = scale / 8;
  if (columns < 40) columns = 40;
  if (columns > 96) columns = 96;
  int rows = columns * surface->h / surface->w;
  if (rows < 30) rows = 30;
  int block_w = (surface->w + columns - 1) / columns;
  int block_h = (surface->h + rows - 1) / rows;
  double aspect = surface->w / (double)surface->h;
  double time = phase / 26000.0;
  double rotation_y = 0.35 + time * 0.45;
  double rotation_x = -0.18 + sin(time * 0.8) * 0.22;
  double camera_z = -3.1 / zoom + 0.18 * sin(time * SCENE_TAU);
  double cos_y = cos(rotation_y), sin_y = sin(rotation_y);
  double cos_x = cos(rotation_x), sin_x = sin(rotation_x);

  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 5, 9, 20, (Uint8)(24 * fade));
  filledCircleRGBA(surface, surface->w / 2, surface->h / 2, scale / 3, 32, 90, 142,
                   (Uint8)(22 * fade));

  for (int row = 0; row < rows; row++) {
    double screen_y = (1.25 - 2.5 * (row + 0.5) / rows) / zoom;
    for (int column = 0; column < columns; column++) {
      double screen_x = (2.5 * (column + 0.5) / columns - 1.25) * aspect / zoom;
      double direction_length = sqrt(screen_x * screen_x + screen_y * screen_y + 2.25);
      double dx = screen_x / direction_length;
      double dy = screen_y / direction_length;
      double dz = 1.5 / direction_length;
      double distance_along_ray = 0.0;
      double hit_x = 0.0, hit_y = 0.0, hit_z = 0.0, hit_angle = 0.0;
      int hit_iteration = 0;
      bool hit = false;

      for (int step = 0; step < 26; step++) {
        double x = dx * distance_along_ray;
        double y = dy * distance_along_ray;
        double z = camera_z + dz * distance_along_ray;
        double rotated_x = x * cos_y + z * sin_y;
        double rotated_z = -x * sin_y + z * cos_y;
        double fractal_y = y * cos_x - rotated_z * sin_x;
        double fractal_z = y * sin_x + rotated_z * cos_x;
        double estimate = mandelbulb_distance(rotated_x, fractal_y, fractal_z, power,
                                              &hit_iteration, &hit_angle);
        if (estimate < 0.006) {
          hit_x = rotated_x;
          hit_y = fractal_y;
          hit_z = fractal_z;
          hit = true;
          break;
        }
        distance_along_ray += fmax(estimate * 0.68, 0.012);
        if (distance_along_ray > 6.0) break;
      }

      if (!hit) continue;
      double normal_length = sqrt(hit_x * hit_x + hit_y * hit_y + hit_z * hit_z);
      double lighting = 0.32;
      if (normal_length > 0.0) {
        lighting += 0.68 * fmax(0.0, (0.45 * hit_x - 0.55 * hit_y - 0.7 * hit_z) /
                                        normal_length);
      }
      double spiral = 0.5 + 0.5 * sin(hit_angle * 4.0 + hit_iteration * 0.7 + phase / 4100.0);
      double brightness = 0.32 + 0.68 * lighting;
      Uint8 red = (Uint8)(18 + 58 * spiral * brightness);
      Uint8 green = (Uint8)(74 + 181 * brightness + 16 * spiral);
      Uint8 blue = (Uint8)(22 + 54 * brightness + 15 * (1.0 - spiral));
      int x = column * block_w, y = row * block_h;
      int right = x + block_w - 1;
      int bottom = y + block_h - 1;
      if (right >= surface->w) right = surface->w - 1;
      if (bottom >= surface->h) bottom = surface->h - 1;
      double emphasis = fullscreen_edge_emphasis(surface, scale, x + block_w * 0.5,
                                                  y + block_h * 0.5);
      Uint8 alpha = (Uint8)((175 + 80 * lighting) * fade * emphasis);
      boxRGBA(surface, x, y, right, bottom, red, green, blue, alpha);
    }
  }
}


void render_atmosphere_event(RenderTarget *surface, Uint32 ticks, int scale,
                             const SceneWeather *weather) {
  EffectWindow window;
  if (!effect_window(&EFFECT_ATMOSPHERE, ticks, &window)) return;
  Uint32 seed = window.seed;
  Uint32 phase = window.phase;
  double fade = window.fade;
  int kind = scheduled_visual_kind_slot(window.slot, seed);
  if (forced_effect == &EFFECT_ATMOSPHERE && forced_kind < 0) {
    kind = (seed >> 16) % ATMOSPHERE_KINDS;
  }
  kind = effect_kind(&EFFECT_ATMOSPHERE, kind);
  if (kind < 0 || kind >= ATMOSPHERE_KINDS) return;
  if (kind == 0) {
    boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 62, 94, 132, (Uint8)(10 * fade));
    // Top up to full strength without doubling up when the aurora weather is
    // on.
    draw_aurora(surface, ticks, scale, fade * (1.0 - weather->aurora));
  } else if (kind == 1) {
    Uint32 flash_phase = phase % 3400;
    double flash =
        smooth_step(0.0, 90.0, flash_phase) * (1.0 - smooth_step(170.0, 430.0, flash_phase));
    Uint8 alpha = (Uint8)(24 * fade * flash);
    if (alpha > 0) {
      boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 170, 192, 220, alpha);
    }
  } else if (kind == 2) {
    boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 17, 25, 44, (Uint8)(28 * fade));
    int radius = scale / 8;
    int moon_x = surface->w * (25 + (seed >> 12) % 50) / 100;
    int moon_y = surface->h * (18 + (seed >> 20) % 24) / 100;
    filledCircleRGBA(surface, moon_x, moon_y, radius + scale / 18, 119, 158, 194,
                     (Uint8)(24 * fade));
    filledCircleRGBA(surface, moon_x, moon_y, radius, 171, 183, 190, (Uint8)(190 * fade));
    filledCircleRGBA(surface, moon_x + radius / 3, moon_y, radius - radius / 7, 22, 27, 38,
                     (Uint8)(220 * fade));
  } else if (kind == 3) {
    int flare_x = surface->w * (28 + (seed >> 12) % 44) / 100;
    int flare_y = surface->h * (18 + (seed >> 20) % 25) / 100;
    int radius = scale / 13;
    boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 177, 82, 45, (Uint8)(13 * fade));
    filledCircleRGBA(surface, flare_x, flare_y, radius, 245, 137, 75, (Uint8)(45 * fade));
    filledCircleRGBA(surface, flare_x, flare_y, radius / 3, 255, 222, 169, (Uint8)(90 * fade));
    for (int ray = 0; ray < 12; ray++) {
      double angle = ray * 0.52359877559 + ticks / 9000.0;
      int end_x = flare_x + (int)(cos(angle) * scale * 0.42);
      int end_y = flare_y + (int)(sin(angle) * scale * 0.30);
      thickLineRGBA(surface, flare_x, flare_y, end_x, end_y, 1, 251, 174, 105, (Uint8)(18 * fade));
    }
  }
}


void render_demoscene_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_DEMOSCENE, ticks, &window)) return;
  Uint32 seed = window.seed;
  Uint32 phase = window.phase;
  double fade = window.fade;
  int kind = scheduled_visual_kind_slot(window.slot, seed) - ATMOSPHERE_KINDS;
  if (forced_effect == &EFFECT_DEMOSCENE && forced_kind < 0) {
    kind = (seed >> 16) % DEMOSCENE_KINDS;
  }
  kind = effect_kind(&EFFECT_DEMOSCENE, kind);
  if (kind < 0 || kind >= DEMOSCENE_KINDS) return;
  // Kinds from CLASSIC_DEMOSCENE_KINDS up are the line-art gallery (gallery 0 to DEMOSCENE_GALLERY_KIND_COUNT - 1).
  if (kind >= CLASSIC_DEMOSCENE_KINDS) {
    render_demoscene_gallery(surface, kind - CLASSIC_DEMOSCENE_KINDS, phase, scale, fade, seed);
    return;
  }
  if (kind == 0) {
    draw_demoscene_plasma(surface, phase, scale, fade);
  } else if (kind == 1) {
    draw_demoscene_star_tunnel(surface, phase, scale, fade, seed);
  } else if (kind == 2) {
    draw_demoscene_torus(surface, phase, scale, fade);
  } else if (kind == 3) {
    draw_demoscene_raster_waves(surface, phase, scale, fade);
  } else if (kind == 4) {
    draw_demoscene_grid(surface, phase, scale, fade);
  } else if (kind == 5) {
    draw_demoscene_scope(surface, phase, scale, fade);
  } else if (kind == 6) {
    draw_demoscene_terrain(surface, phase, scale, fade);
  } else if (kind == 7) {
    draw_demoscene_cube_tunnel(surface, phase, scale, fade);
  } else if (kind == 8) {
    draw_demoscene_boing(surface, phase, scale, fade, seed);
  } else if (kind == 9) {
    draw_demoscene_copper_bars(surface, phase, scale, fade);
  } else if (kind == 10) {
    draw_demoscene_vectorball(surface, phase, scale, fade);
  } else if (kind == 11) {
    draw_demoscene_checker_floor(surface, phase, fade);
  } else if (kind == 12) {
    draw_demoscene_rotozoom(surface, phase, fade);
  } else if (kind == 13) {
    draw_demoscene_fire(surface, phase, scale, fade);
  } else if (kind == 14) {
    draw_demoscene_lightning(surface, phase, scale, fade, seed);
  } else if (kind == 15) {
    draw_demoscene_moire_rings(surface, phase, scale, fade);
  } else if (kind == 16) {
    draw_demoscene_helix(surface, phase, scale, fade);
  } else if (kind == 17) {
    draw_demoscene_starburst(surface, phase, scale, fade, seed);
  } else if (kind == 18) {
    draw_demoscene_kaleidoscope(surface, phase, scale, fade);
  } else if (kind == 19) {
    draw_demoscene_fractal_tree_3d(surface, phase, scale, fade);
  } else if (kind == 20) {
    draw_demoscene_icosahedron(surface, phase, scale, fade);
  } else if (kind == 21) {
    draw_demoscene_dot_tunnel(surface, phase, scale, fade);
  } else if (kind == 22) {
    draw_demoscene_particle_swarm(surface, phase, scale, fade);
  } else if (kind == 23) {
    draw_demoscene_polar_rose(surface, phase, scale, fade);
  } else if (kind == 24) {
    draw_demoscene_glyph_scroller(surface, phase, scale, fade);
  } else if (kind == 25) {
    draw_demoscene_lens_rings(surface, phase, scale, fade);
  } else if (kind == 26) {
    draw_demoscene_spectral_grid(surface, phase, scale, fade);
  } else if (kind == 27) {
    draw_demoscene_pinwheel(surface, phase, scale, fade);
  } else if (kind == 28) {
    draw_demoscene_vector_city(surface, phase, scale, fade, seed);
  } else if (kind == 29) {
    double power = 8.0 + 2.0 * sin(phase / 9000.0 * SCENE_TAU);
    double zoom = 1.08 + 0.18 * sin(phase / 4500.0);
    draw_demoscene_mandelbulb(surface, phase, scale, fade, power, zoom);
  } else if (kind == 30) {
    draw_demoscene_sierpinski_fractal(surface, phase, scale, fade, seed);
  } else {
    draw_demoscene_menger_sponge(surface, phase, scale, fade, seed);
  }
}


void render_fractal_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_FRACTAL, ticks, &window)) return;
  Uint32 seed = window.seed;
  int kind = scheduled_visual_kind_slot(window.slot, seed) - FRACTAL_START;
  if (forced_effect == &EFFECT_FRACTAL && forced_kind < 0) {
    kind = (seed >> 16) % FRACTAL_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_FRACTAL, kind);
  if (kind < 0 || kind >= FRACTAL_KIND_COUNT) return;
  render_fractal_gallery(surface, kind, window.phase, scale, window.fade, seed);
}


void render_life_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_LIFE, ticks, &window)) return;
  int kind = scheduled_visual_kind_slot(window.slot, window.seed) - LIFE_START;
  if (forced_effect == &EFFECT_LIFE && forced_kind < 0) {
    kind = (window.seed >> 16) % LIFE_GALLERY_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_LIFE, kind);
  if (kind < 0 || kind >= LIFE_GALLERY_KIND_COUNT) return;
  render_life_gallery(surface, kind, window.phase, scale, window.fade, window.seed);
}


// The kind number of the retro scene on screen right now, or -1 when no retro
// event is showing. The cinematic (kind 2) is framed as a pixel-exact game
// screen, so it suppresses the date line and the bird flocks; the older
// reference kinds (0 and 1) are open-world scenes that keep both.
int retro_event_kind(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_RETRO, ticks, &window)) return -1;
  int kind = scheduled_visual_kind_slot(window.slot, window.seed) - RETRO_START;
  if (forced_effect == &EFFECT_RETRO && forced_kind < 0) {
    kind = (window.seed >> 16) % RETRO_GALLERY_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_RETRO, kind);
  if (kind < 0 || kind >= RETRO_GALLERY_KIND_COUNT) return -1;
  return kind;
}

// The kind number of the trees scene on screen right now, or -1 when none is showing.
int trees_event_kind(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_TREES, ticks, &window)) return -1;
  int kind = scheduled_visual_kind_slot(window.slot, window.seed) - TREES_START;
  if (forced_effect == &EFFECT_TREES && forced_kind < 0) {
    kind = (window.seed >> 16) % TREES_GALLERY_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_TREES, kind);
  if (kind < 0 || kind >= TREES_GALLERY_KIND_COUNT) return -1;
  return kind;
}

// The kind number of the fish scene on screen right now, or -1 when none is showing.
int fish_event_kind(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_FISH, ticks, &window)) return -1;
  int kind = scheduled_visual_kind_slot(window.slot, window.seed) - FISH_START;
  if (forced_effect == &EFFECT_FISH && forced_kind < 0) {
    kind = (window.seed >> 16) % FISH_GALLERY_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_FISH, kind);
  if (kind < 0 || kind >= FISH_GALLERY_KIND_COUNT) return -1;
  return kind;
}

// How strongly the fish scene owns the view right now (0..1, the scheduler's
// fade). The fish water covers the whole screen, so every sky layer — weather,
// sun, stars, falling leaves and petals, sky battles and rare sky events —
// dims by this much while it shows, and eases back with the fade-out.
double fish_event_fade(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_FISH, ticks, &window)) return 0.0;
  if (fish_event_kind(ticks) < 0) return 0.0;
  return window.fade;
}

// The kind number of the moon scene on screen right now, or -1 when none is showing.
int moon_event_kind(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_MOON, ticks, &window)) return -1;
  int kind = scheduled_visual_kind_slot(window.slot, window.seed) - MOON_START;
  if (forced_effect == &EFFECT_MOON && forced_kind < 0) {
    kind = (window.seed >> 16) % MOON_GALLERY_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_MOON, kind);
  if (kind < 0 || kind >= MOON_GALLERY_KIND_COUNT) return -1;
  return kind;
}

// How strongly the moon scene owns the view right now (0..1). Like the fish
// water, the moon night covers the whole screen, so the sky layers stand
// down while it shows and ease back with the fade-out.
double moon_event_fade(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_MOON, ticks, &window)) return 0.0;
  if (moon_event_kind(ticks) < 0) return 0.0;
  return window.fade;
}

// How strongly an intruder-alert retro scene (kinds 5-8) owns the view right
// now (0..1). Only the backdrop's orange sunset/sunshine wash is suppressed
// by this: a security alert must not go warm and cosy. All the other sky
// layers — rain, snow, stars, battles, rare sky events — keep running over
// it, like the other recent full-screen scenes.
double retro_alert_fade(Uint32 ticks) {
  EffectWindow window;
  if (!effect_window(&EFFECT_RETRO, ticks, &window)) return 0.0;
  int kind = retro_event_kind(ticks);
  if (kind < 5) return 0.0;
  return window.fade;
}

void render_fish_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_FISH, ticks, &window)) return;
  int kind = fish_event_kind(ticks);
  if (kind < 0) return;
  render_fish_gallery(surface, kind, window.phase, scale, window.fade, window.seed);
}

void render_moon_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_MOON, ticks, &window)) return;
  int kind = moon_event_kind(ticks);
  if (kind < 0) return;
  render_moon_gallery(surface, kind, window.phase, scale, window.fade, window.seed);
}

void render_trees_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_TREES, ticks, &window)) return;
  int kind = trees_event_kind(ticks);
  if (kind < 0) return;
  render_trees_gallery(surface, kind, window.phase, scale, window.fade, window.seed);
}

void render_retro_event(RenderTarget *surface, Uint32 ticks, int scale) {
  EffectWindow window;
  if (!effect_window(&EFFECT_RETRO, ticks, &window)) return;
  int kind = scheduled_visual_kind_slot(window.slot, window.seed) - RETRO_START;
  if (forced_effect == &EFFECT_RETRO && forced_kind < 0) {
    kind = (window.seed >> 16) % RETRO_GALLERY_KIND_COUNT;
  }
  kind = effect_kind(&EFFECT_RETRO, kind);
  if (kind < 0 || kind >= RETRO_GALLERY_KIND_COUNT) return;
  /* The cinematic (kind 2) is a framed game screen: it takes the scheduler's
     fade and blends the whole frame over the backdrop with it, so it eases in
     and out across the landscape rather than through black. */
  render_retro_gallery(surface, kind, window.phase, scale, window.fade, window.seed);
}


void draw_bird(RenderTarget *surface, int x, int y, int size, int wing_lift) {
  const Uint8 shade = 23, alpha = 185;
  int body_length = size;
  int wing_span = size;
  if (wing_lift < 1) wing_lift = 1;

  thickLineRGBA(surface, x - body_length / 2, y, x + body_length / 2, y, 2, shade, 30, 43, alpha);
  filledCircleRGBA(surface, x + body_length / 2, y - 1, 1, shade, 30, 43, alpha);
  thickLineRGBA(surface, x + body_length / 2 + 1, y - 1, x + body_length / 2 + 3, y, 1, shade, 30,
                43, alpha);
  thickLineRGBA(surface, x - body_length / 2, y, x - body_length / 2 - size / 2, y - size / 3, 1,
                shade, 30, 43, alpha);
  thickLineRGBA(surface, x - body_length / 2, y, x - body_length / 2 - size / 2, y + size / 3, 1,
                shade, 30, 43, alpha);

  int shoulder_x = x - size / 5;
  int far_tip_x = x - wing_span;
  int near_tip_x = x - wing_span * 3 / 4;
  int far_tip_y = y - wing_lift;
  int near_tip_y = y + wing_lift * 3 / 4;
  thickLineRGBA(surface, shoulder_x, y, x - size / 2, y - wing_lift / 2, 2, shade, 30, 43, alpha);
  thickLineRGBA(surface, x - size / 2, y - wing_lift / 2, far_tip_x, far_tip_y, 2, shade, 30, 43,
                alpha);
  thickLineRGBA(surface, shoulder_x, y, x - size / 2, y + wing_lift / 3, 2, shade, 30, 43, alpha);
  thickLineRGBA(surface, x - size / 2, y + wing_lift / 3, near_tip_x, near_tip_y, 2, shade, 30, 43,
                alpha);
}


// Sleek, aerodynamic bird silhouette with swept cambered wings, tapered body,
// forked/fanned tail, and optional rim highlight. `dir` is +1 (right) or -1
// (left); `flap` ranges roughly -1.0 (downstroke) to +1.0 (upstroke); `pitch`
// tilts the flight vector in radians.
void draw_sleek_bird(RenderTarget *surface, double cx, double cy, double span, int dir, double flap,
                     double pitch, Uint8 r, Uint8 g, Uint8 b, Uint8 alpha, bool rim_light) {
  if (span < 3.0 || alpha == 0) return;
  double ca = cos(pitch), sa = sin(pitch);
  double fx = dir * ca, fy = dir * sa;  // forward unit vector
  double ux = -sa, uy = ca;             // up-ish normal (screen y is down)
  if (dir < 0) {
    ux = sa;
    uy = -ca;
  }
  double body_len = span * 0.62;
  double head_x = cx + fx * body_len * 0.52;
  double head_y = cy + fy * body_len * 0.52;
  double tail_x = cx - fx * body_len * 0.55;
  double tail_y = cy - fy * body_len * 0.55;
  double beak_x = head_x + fx * span * 0.16;
  double beak_y = head_y + fy * span * 0.16;

  // Tapered fuselage + sleek head/beak
  int body_w = span > 18.0 ? 3 : 2;
  thickLineRGBA(surface, (int)(tail_x), (int)(tail_y), (int)head_x, (int)head_y, body_w, r, g, b,
                alpha);
  lineRGBA(surface, (int)head_x, (int)head_y, (int)beak_x, (int)beak_y, r, g, b, alpha);

  // Forked / swept tail feathers
  double t_spread = span * 0.14;
  double t_back = span * 0.24;
  lineRGBA(surface, (int)tail_x, (int)tail_y, (int)(tail_x - fx * t_back - ux * t_spread),
           (int)(tail_y - fy * t_back - uy * t_spread), r, g, b, (Uint8)(alpha * 0.85));
  lineRGBA(surface, (int)tail_x, (int)tail_y, (int)(tail_x - fx * t_back + ux * t_spread),
           (int)(tail_y - fy * t_back + uy * t_spread), r, g, b, (Uint8)(alpha * 0.85));

  // Swept articulated wings (near wing + far wing for 3/4 depth)
  double sh_x = cx + fx * body_len * 0.10;
  double sh_y = cy + fy * body_len * 0.10;
  int wing_w = span > 20.0 ? 2 : 1;

  // Far wing (higher/further in perspective)
  double f_mid_x = sh_x - fx * span * 0.24 - ux * span * (0.28 + 0.22 * flap);
  double f_mid_y = sh_y - fy * span * 0.24 - uy * span * (0.28 + 0.22 * flap);
  double f_tip_x = sh_x - fx * span * 0.72 - ux * span * (0.14 + 0.34 * flap);
  double f_tip_y = sh_y - fy * span * 0.72 - uy * span * (0.14 + 0.34 * flap);
  thickLineRGBA(surface, (int)sh_x, (int)sh_y, (int)f_mid_x, (int)f_mid_y, wing_w, r, g, b, alpha);
  lineRGBA(surface, (int)f_mid_x, (int)f_mid_y, (int)f_tip_x, (int)f_tip_y, r, g, b, alpha);

  // Near wing (swept lower/closer)
  double n_mid_x = sh_x - fx * span * 0.18 + ux * span * (0.18 - 0.24 * flap);
  double n_mid_y = sh_y - fy * span * 0.18 + uy * span * (0.18 - 0.24 * flap);
  double n_tip_x = sh_x - fx * span * 0.62 + ux * span * (0.10 - 0.36 * flap);
  double n_tip_y = sh_y - fy * span * 0.62 + uy * span * (0.10 - 0.36 * flap);
  thickLineRGBA(surface, (int)sh_x, (int)sh_y, (int)n_mid_x, (int)n_mid_y, wing_w, r, g, b, alpha);
  lineRGBA(surface, (int)n_mid_x, (int)n_mid_y, (int)n_tip_x, (int)n_tip_y, r, g, b, alpha);

  if (rim_light) {
    Uint8 rim_a = (Uint8)(alpha * 0.45);
    lineRGBA(surface, (int)sh_x, (int)sh_y - 1, (int)f_mid_x, (int)f_mid_y - 1, 175, 205, 240,
             rim_a);
    lineRGBA(surface, (int)f_mid_x, (int)f_mid_y - 1, (int)f_tip_x, (int)f_tip_y - 1, 175, 205, 240,
             rim_a);
  }
}
