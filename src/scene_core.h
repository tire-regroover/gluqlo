#ifndef GLUQLO_SCENE_CORE_H
#define GLUQLO_SCENE_CORE_H

#include "gluqlo.h"

enum { GROUP_NONE = 0, GROUP_TAKEOVER, GROUP_SKY };

typedef struct {
  const char *name;
  Uint32 cycle;
  int seed_style;
  Uint32 gate;
  bool gate_after_mix;
  Uint32 mix_mul;
  Uint32 duration;
  Uint32 jitter;
  int jitter_shift;
  bool random_start;
  double fade_in;
  double fade_out;
  int kind_count;
  int group;
  int priority;
  bool (*accept)(Uint32 slot, Uint32 seed);
} EffectSpec;

typedef struct {
  Uint32 slot;
  Uint32 seed;
  Uint32 phase;
  Uint32 duration;
  double progress;
  double fade;
} EffectWindow;

typedef struct {
  double season[4];
  double cloud;
  double rain;
  double snow;
  double fog;
  double wind;
  double lightning;
  double aurora;
  double sunshine;
  Uint8 palette[3];
} SceneWeather;

extern const EffectSpec *const effect_table[];
extern const size_t effect_count;
extern const EffectSpec *forced_effect;
extern int forced_kind;
extern Uint32 scene_offset;
extern Uint32 ridge_offset;

// One event of the -effect list. kind is -1 for an effect that has no kinds.
typedef struct {
  const EffectSpec *spec;
  int kind;
} SequenceItem;

// Show the items in order, forever: each for its own length (at most limit_ms
// if that is not 0), then pause_ms with nothing on screen. With shuffle, every
// pass of the list is in a different order, drawn from shuffle_seed.
void set_event_sequence(const SequenceItem *items, size_t count, Uint32 pause_ms,
                        Uint32 limit_ms, bool shuffle, Uint32 shuffle_seed);
void configure_event_sequence(Uint32 pause_ms, Uint32 limit_ms, bool shuffle, Uint32 shuffle_seed);
bool event_sequence_active(void);
void clear_event_sequence(void);
// The signal alert: clear the queue and hold one kind at full strength, no
// fades. Timed stages of three minutes: a red alert steps down to orange for
// a second stage, then the schedule returns; orange releases directly.
// set_event_sequence / clear_event_sequence also release it early.
void hold_event(const EffectSpec *spec, int kind);
// Advance the alert stages; true when the alert just finished and the caller
// should repaint (the schedule is already restored).
bool alert_hold_tick(void);

typedef struct {
  const EffectSpec *spec;
  int kind;
  EffectWindow window;
} RunningEffect;

void observe_effects_begin(bool enabled);
const RunningEffect *observed_effects(size_t *count);

// The next main scene the schedule has already decided on: every slot's
// outcome is a pure function of its slot number, so the next run is known
// ahead of time. Only GROUP_TAKEOVER scenes count — sky events and battles
// layer over a scene and never hide the next one. `in_ms` is how long until
// it starts. In a forced -effect list it is the next item of the list.
// Returns false when nothing is queued.
typedef struct {
  const EffectSpec *spec;
  int kind;
  Uint32 in_ms;
} NextEvent;
bool next_scheduled_event(NextEvent *next);

// Scene tour: jump scene time to the next (+1) or previous (-1) scene and
// report it in `scene` (may be NULL). A forced -effect list steps through its
// own order, including shuffle and loop boundaries; otherwise the schedule is
// used. Returns false when there is nothing to step to, or a signal alert owns
// the screen.
bool scene_step(int direction, NextEvent *scene);

extern const EffectSpec EFFECT_FLEET_BATTLE;
extern const EffectSpec EFFECT_BACKGROUND_BATTLE;
extern const EffectSpec EFFECT_RARE_SKY;
extern const EffectSpec EFFECT_BATTLE_FLYBY;
extern const EffectSpec EFFECT_DOGFIGHT;
extern const EffectSpec EFFECT_HILL_EVENT;
extern const EffectSpec EFFECT_STAIR_WALK;
extern const EffectSpec EFFECT_FOREGROUND;
extern const EffectSpec EFFECT_SCREEN_FADE;
extern const EffectSpec EFFECT_LONG_SCENE;
extern const EffectSpec EFFECT_RETRO;
extern const EffectSpec EFFECT_TREES;
extern const EffectSpec EFFECT_FISH;
extern const EffectSpec EFFECT_MOON;

int retro_event_kind(Uint32 ticks);
int trees_event_kind(Uint32 ticks);
int fish_event_kind(Uint32 ticks);
int moon_event_kind(Uint32 ticks);
double fish_event_fade(Uint32 ticks);
double moon_event_fade(Uint32 ticks);
double retro_alert_fade(Uint32 ticks);
Uint32 scene_time(void);
Uint32 scene_offset_from_seed(Uint32 seed);
Uint32 random_scene_offset(void);
void randomize_hills(Uint32 seed);
const EffectSpec *find_effect(const char *name);
int effect_kind(const EffectSpec *spec, int kind);
bool effect_window(const EffectSpec *spec, Uint32 ticks, EffectWindow *window);

SceneWeather get_scene_weather(Uint32 ticks);
void render_weather_effects(RenderTarget *surface, Uint32 ticks, const SceneWeather *weather,
                            int scale);
void render_world_jump(RenderTarget *surface, Uint32 ticks, int scale);
void render_alien_weather(RenderTarget *surface, Uint32 ticks, int scale);
void render_atmosphere_event(RenderTarget *surface, Uint32 ticks, int scale,
                             const SceneWeather *weather);
void render_demoscene_event(RenderTarget *surface, Uint32 ticks, int scale);
void render_fractal_event(RenderTarget *surface, Uint32 ticks, int scale);
void render_life_event(RenderTarget *surface, Uint32 ticks, int scale);
void render_retro_event(RenderTarget *surface, Uint32 ticks, int scale);
void render_trees_event(RenderTarget *surface, Uint32 ticks, int scale);
void render_fish_event(RenderTarget *surface, Uint32 ticks, int scale);
void render_moon_event(RenderTarget *surface, Uint32 ticks, int scale);

void draw_bird(RenderTarget *surface, int x, int y, int size, int wing_lift);
void draw_sleek_bird(RenderTarget *surface, double cx, double cy, double span, int dir, double flap,
                     double pitch, Uint8 r, Uint8 g, Uint8 b, Uint8 alpha, bool rim_light);

#endif
