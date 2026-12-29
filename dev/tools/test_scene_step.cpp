// Focused checks for Left/Right navigation in a forced -effect list.
#include "../../src/gluqlo.h"
#include "../../src/scene_core.h"

static int failures = 0;

static void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

static void expect_kind(int direction, const EffectSpec *spec, int kind, const char *what) {
  NextEvent scene;
  bool stepped = scene_step(direction, &scene);
  check(stepped && scene.spec == spec && scene.kind == kind && scene.in_ms == 0, what);
  EffectWindow window;
  check(effect_window(spec, scene_time(), &window) && forced_kind == kind,
        "playback selects the stepped list item");
}

int main(void) {
  if (!SDL_Init(0)) return 1;
  const EffectSpec *fish = find_effect("fish");
  check(fish != NULL, "find_effect(fish)");
  SequenceItem items[] = {{fish, 0}, {fish, 1}, {fish, 2}};
  set_event_sequence(items, 3, 1000, 4000, false, 0);
  scene_offset = (Uint32)(0 - SDL_GetTicks());

  expect_kind(1, fish, 1, "Right advances from fish:0 to fish:1");
  expect_kind(1, fish, 2, "Right advances from fish:1 to fish:2");
  expect_kind(1, fish, 0, "Right wraps the list into its next pass");
  expect_kind(-1, fish, 2, "Left returns to fish:2 in the previous pass");
  expect_kind(-1, fish, 1, "Left returns from fish:2 to fish:1");
  expect_kind(-1, fish, 0, "Left returns from fish:1 to fish:0");
  expect_kind(-1, fish, 2, "Left at the initial item wraps to the last item");

  set_event_sequence(items, 3, 1000, 4000, true, 12345);
  scene_offset = (Uint32)(0 - SDL_GetTicks());
  EffectWindow initial_window;
  effect_window(fish, scene_time(), &initial_window);
  int initial_kind = forced_kind;
  NextEvent first, second;
  check(scene_step(1, &first), "shuffled Right finds a list item");
  check(scene_step(-1, &second) && second.kind == initial_kind, "Left undoes a shuffled step");
  check(scene_step(1, &second) && second.kind == first.kind,
        "Right repeats the same shuffled order");
  check(scene_step(1, &first) && scene_step(1, &second), "step into the next shuffled pass");
  check(scene_step(-1, &second) && second.kind == first.kind,
        "Left restores the previous item across a shuffled pass boundary");

  clear_event_sequence();

  // The "Next:" display reports the next MAIN scene, never a sky/battle layer:
  // across an hour of schedule time every answer must be a takeover scene,
  // and it must agree with where Right actually steps.
  {
    int sky_answers = 0, mismatches = 0, samples = 0;
    for (Uint32 t = 0; t < 3600000; t += 30000) {
      scene_offset = (Uint32)(t - SDL_GetTicks());
      NextEvent next;
      if (!next_scheduled_event(&next)) continue;
      samples++;
      if (next.spec->group != GROUP_TAKEOVER) sky_answers++;
      Uint32 saved_offset = scene_offset;
      NextEvent stepped;
      if (scene_step(1, &stepped) &&
          (stepped.spec != next.spec || stepped.kind != next.kind))
        mismatches++;
      scene_offset = saved_offset;
    }
    check(samples > 0, "scheduled Next answers exist across the sweep");
    check(sky_answers == 0, "Next never reports a sky/battle layer");
    check(mismatches == 0, "Next agrees with the Right scene step");
  }

  SDL_Quit();
  printf(failures ? "SCENE STEP TESTS FAILED (%d)\n" : "SCENE STEP TESTS PASSED\n", failures);
  return failures ? 1 : 0;
}
