// Headless probe for the staged intruder alert (SIGUSR1/SIGUSR2 semantics).
// Drives the real scene_core state machine on the SDL tick clock:
//   red (USR1) 3 min -> orange 3 min -> schedule restored;
//   orange (USR2) 3 min -> schedule restored; re-trigger restarts;
//   alert kinds 5-8 never chosen by the normal schedule.
// Build/run: bash dev/tools/alert_probe.sh
#include "../../src/gluqlo.h"
#include "../../src/scene_core.h"
#include "../../src/scene_gallery.h"

static int failures = 0;

static void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

// The kind the retro render path would show right now (mirrors
// render_retro_event / retro_event_kind).
static int retro_kind_now(Uint32 ticks) {
  EffectWindow w;
  if (!effect_window(&EFFECT_RETRO, ticks, &w)) return -1;
  int kind = (int)((w.seed >> 16) % 257) - 215;  // SCHEDULED_VISUAL_KINDS / RETRO_START
  if (forced_effect == &EFFECT_RETRO && forced_kind < 0)
    kind = (w.seed >> 16) % RETRO_GALLERY_KIND_COUNT;
  return effect_kind(&EFFECT_RETRO, kind);
}

int main(void) {
  if (!SDL_Init(0)) return 1;
  const EffectSpec *retro = find_effect("retro");
  check(retro != NULL, "find_effect(retro)");

  // --- USR1: red 3 min -> orange 3 min -> schedule restored ---------------
  scene_offset = 777000;  // pretend mid-schedule scene time
  Uint32 saved = scene_offset;
  hold_event(retro, RETRO_INTRUDERS_ALERT_KIND);
  scene_offset = (Uint32)(0 - SDL_GetTicks());  // what the signal handler does
  Uint32 t0 = SDL_GetTicks();
  EffectWindow w;
  check(effect_window(retro, scene_time(), &w) && w.fade == 1.0, "red slams on at full strength");
  check(retro_kind_now(scene_time()) == 5, "stage 1 kind is red (5)");
  SDL_Delay(250);
  check(retro_kind_now(scene_time()) == 5 && !alert_hold_tick(), "red still on before 3 min");
  while (SDL_GetTicks() - t0 < 180000) SDL_Delay(50);
  check(!alert_hold_tick(), "stage boundary does not release");
  check(event_sequence_active(), "sequence still active after step-down");
  check(retro_kind_now(scene_time()) == 6, "stage 2 kind is orange (6)");
  check(effect_window(retro, scene_time(), &w) && w.phase < 1000 && w.fade == 1.0,
        "orange restarts at t=0, full strength");
  Uint32 t1 = SDL_GetTicks();
  SDL_Delay(250);
  check(retro_kind_now(scene_time()) == 6, "orange still on before its 3 min");
  while (SDL_GetTicks() - t1 < 180000) SDL_Delay(50);
  check(alert_hold_tick(), "final stage releases");
  check(!event_sequence_active() && forced_effect == NULL, "sequence cleared on release");
  check(scene_offset == saved, "pre-alert scene time restored");

  // --- Re-trigger restarts the whole sequence ------------------------------
  hold_event(retro, RETRO_INTRUDERS_ALERT_KIND);
  scene_offset = (Uint32)(0 - SDL_GetTicks());
  SDL_Delay(200);
  hold_event(retro, RETRO_INTRUDERS_ALERT_KIND);  // second USR1 mid-red
  scene_offset = (Uint32)(0 - SDL_GetTicks());
  Uint32 t2 = SDL_GetTicks();
  check(retro_kind_now(scene_time()) == 5, "re-trigger back to red");
  while (SDL_GetTicks() - t2 < 180000) SDL_Delay(50);
  alert_hold_tick();
  check(retro_kind_now(scene_time()) == 6, "re-triggered red steps down after ITS 3 min");
  clear_event_sequence();  // menu reset releases early
  check(!event_sequence_active(), "menu reset releases the alert");

  // --- USR2: orange only, 3 min, straight back -----------------------------
  scene_offset = 555000;
  saved = scene_offset;
  hold_event(retro, RETRO_INTRUDERS_ORANGE_KIND);
  scene_offset = (Uint32)(0 - SDL_GetTicks());
  Uint32 t3 = SDL_GetTicks();
  check(retro_kind_now(scene_time()) == 6, "USR2 shows orange");
  while (SDL_GetTicks() - t3 < 180000) SDL_Delay(50);
  check(alert_hold_tick(), "USR2 releases after 3 min (no red stage)");
  check(!event_sequence_active() && scene_offset == saved, "USR2 restores schedule");

  // --- Menu play releases the latch early ----------------------------------
  hold_event(retro, RETRO_INTRUDERS_ALERT_KIND);
  SequenceItem item = {retro, 2};
  set_event_sequence(&item, 1, 4000, 0, false, 0);
  check(!alert_hold_tick() && forced_kind == 2, "menu play replaces the alert");
  clear_event_sequence();

  // --- Normal schedule NEVER picks kinds 5-8 -------------------------------
  // Sweep ~4.6 days of 300 s retro slots; collect the scheduled kinds. Runs
  // start at a random offset inside the slot, so sample several phases.
  bool seen[9] = {false};
  int alert_hits = 0;
  for (Uint32 slot = 0; slot < 4000; slot++) {
    for (Uint32 off = 5000; off < 300000; off += 20000) {
      Uint32 ticks = slot * 300000u + off;
      EffectWindow win;
      if (!effect_window(retro, ticks, &win)) continue;
      int kind = (int)((win.seed >> 16) % 257) - 215;
      if (kind >= 5 && kind <= 8) alert_hits++;
      if (kind >= 0 && kind < 9) seen[kind] = true;
    }
  }
  check(alert_hits == 0, "no alert kind in 4000 scheduled retro slots");
  check(seen[0] && seen[1] && seen[2] && seen[3] && seen[4], "kinds 0-4 still scheduled");
  printf("scheduled kinds seen:");
  for (int k = 0; k < 9; k++) if (seen[k]) printf(" %d", k);
  printf("\n");

  // --- Scene tour: Right/Left step through the schedule --------------------
  scene_offset = 1000000;
  NextEvent scene;
  check(scene_step(1, &scene), "Right finds a next scene");
  check(scene.in_ms == 0, "tour lands at the scene's start");
  Uint32 forward_time = scene_time();
  check(scene_step(-1, &scene), "Left finds a previous scene");
  check(scene_time() < forward_time, "Left moves scene time backward");
  Uint32 back_time = scene_time();
  check(scene_step(1, &scene) && scene_time() == forward_time,
        "Right after Left returns to the same scene");
  check(scene_step(1, &scene) && scene_time() > forward_time, "Right again advances");
  // Left from the MIDDLE of a scene must skip that scene (several effects can
  // layer over one scene; back means the previous takeover scene, not a blip).
  scene_offset += forward_time - scene_time() + 1000;  // 1 s into that scene
  check(scene_time() == forward_time + 1000, "positioned mid-scene");
  check(scene_step(-1, &scene) && scene_time() < forward_time,
        "Left mid-scene skips the current scene");
  // Stepping never lands on an intruder alert (they are unscheduled).
  bool tour_alert = false;
  for (int i = 0; i < 200; i++) {
    if (!scene_step(1, &scene)) break;
    if (scene.spec == retro && scene.kind >= 5 && scene.kind <= 8) tour_alert = true;
  }
  check(!tour_alert, "200 forward steps never land on an alert kind");
  // A signal alert owns the screen: the tour must not interrupt it.
  hold_event(retro, RETRO_INTRUDERS_ALERT_KIND);
  check(!scene_step(1, NULL) && !scene_step(-1, NULL), "tour blocked during an alert");
  clear_event_sequence();
  (void)back_time;

  SDL_Quit();
  printf(failures ? "PROBE FAILED (%d)\n" : "PROBE PASSED\n", failures);
  return failures ? 1 : 0;
}