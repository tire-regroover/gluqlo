# Moon gallery (src/moon_gallery.c) — added 2026-12-26, after v1.2.5

- 12 kinds (0-11), MOON_GALLERY_KIND_COUNT in scene_gallery.h. Theme: "honest lunar studies" —
  real night scenes, the moon as subject, nothing cute, honest slow motion. Same house style as
  the fish gallery (cold/real). Moving things enter/leave off the screen edges; nothing teleports.
- Kinds: 0 full moon over sea, 1 phase cycle (150 s, synodic month in 120 s), 2 harvest moon over
  wheat, 3 torn cloud banks + silver linings, 4 earthshine + Venus, 5 supermoon over city,
  6 wolf moon (howl on 26 s clock), 7 lunar eclipse (150 s, 90 s umbra clock, copper totality +
  turquoise ozone fringe), 8 moonrise time-lapse (night in 100 s), 9 tidal moon (60 s tide, boat
  rises/tips), 10 bats over ruined abbey arch, 11 cold moon over frozen lake (fox tracks, mist).
  moon_kind_duration_ms(): 150000 for kinds 1 & 7, else 60000.
- The moon() helper is phase-correct: terminator a true ellipse (cos(2π·phase) per row), maria
  near-side placement, lit crater rims, Tycho rays, limb darkening, libration wobble, earthshine.
  Shared helpers: night (banded gradient), stars (glare-dimmed twinkle), halo, cloud_bank, ridge,
  sea (broken glint path), bat, pine.
- Pure-function gallery like fish/trees: M ctx {s,u,fade,t,seed}; render_moon_gallery(rt, kind,
  phase, scale, fade, seed). No persistent state.
- Wiring mirrors fish exactly: MOON_START = FISH_START + FISH_GALLERY_KIND_COUNT (scene_core.c),
  moon_accept, EFFECT_MOON (300 s cycle, takeover, priority 3), moon_event_kind/moon_event_fade,
  render_moon_event in backdrop.c after fish; sky_visibility = 1 - max(fish_fade, moon_fade);
  birds hidden. scheduled_kind_for() HAS the EFFECT_MOON branch (was missing in first WIP pass —
  "Next:" info needs it). MOON_NEW_KINDS=0 in gluqlo.h (whole gallery new since v1.2.5);
  -new currently "moon:0-11"; -unreleased includes moon.
- Docs: GLUQLO.md §6d "Moon scenes" (between fish 6c and retro 6a), schedule + counts rows,
  change history 2026-12-26. gen_effect_info.py knows moon ("## 6d. Moon scenes" block);
  run gen_effect_info.py + gen_catalogue.py after kind changes, --check to verify.
- Harness: dev/tools/draw_moon.sh FIRST LAST [PHASES_MS] [WxH], OUT=dev/captures/moon
  (compiles moon_gallery.c privately as C++, links src/*.o, SDL dummy driver, PIL contact sheet).
  Captures: dev/captures/moon/ (all 12 kinds @20 s and @60 s + sheet_moon_0_11.png).
- Gotcha fixed at finish: the moon schedule row originally OVERWROTE the fish row in §4 (fish row
  had been missing even before); both now present, durations "per kind".