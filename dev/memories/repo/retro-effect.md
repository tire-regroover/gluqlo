# Retro effect (added 2026-12-17)

- New effect type `retro` for whole-screen classic-game homages with LONGER scenes: 90-120 s runs
  (RETRO_VISUAL_DURATION = 90000 in scene_core.c) on a 300 s cycle, GROUP_TAKEOVER priority 3.
- Scene code lives in `src/retro_gallery.c`; kind count is `RETRO_GALLERY_KIND_COUNT` in scene_gallery.h
  (plain enum constant, no static_assert needed since it's the only definition). New scenes append at the
  end; dispatch in `render_retro_gallery()`.
- Kind space: retro kinds come from the TAIL of scheduled_visual_kind() (RETRO_START = LIFE_START +
  LIFE_GALLERY_KIND_COUNT), like life. Adding kinds means bumping RETRO_GALLERY_KIND_COUNT only.
- Kind 0 = The Faery Tale Adventure (MicroIllusions 1987): top-down island, Amiga 32-colour EHB palette
  (retro_ehb table), value-noise terrain (smooth_noise), day/night cycle over 60 s, hero walks a 4-waypoint
  loop over 45 s, drifting clouds, compass rose. Night wash kept at alpha 95 so the world stays readable
  behind the clock cards (150 was too dark).
- Offscreen harness: `dev/tools/draw_retro.sh FIRST LAST [PHASE_MS]` — like draw_life.sh but needs
  SDL_VIDEODRIVER=dummy (no Xvfb), because the harness main() fails SDL_Init without it. draw_life.sh
  harnesses run fine without it only when a display exists; dummy is the safe default.
- test_kinds.sh needs Xvfb :90 running first (pgrep -f "Xvfb :90" || start it), else every kind reports
  CRASHED with "Unable to init SDL".
- gen_catalogue.py: retro is NOT in its generated blocks (only CATALOGUE counts pick it up automatically
  from -effect list). Section 6a and the schedule-table row are hand-written.
- Committed as d342201 "retro effect: Faery Tale Adventure scene [skip ci]" on l-space.
