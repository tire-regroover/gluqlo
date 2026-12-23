# Intruder alert family (retro:5-8, added 2026-12-22)

- retro:5 red INTRUDERS DETECTED; 6 YELLOW INTRUDER ALERT 0.65x tempo; 7 = 6 offset t+1.9s
  (multi-screen never flashes in lockstep); 8 red INTRUDER ALERT 1.5x tempo. One renderer
  `draw_retro_intruders_level` + `IaScheme` colour struct in src/retro_gallery.c.
- COLOURS (user, 2026-12-23): red must be PURE red (old hi 255,84,64 / beam 255,150,120 read
  orange on one screen -> now 255,48,48 / 255,80,80, main 216,16,24). Lower level is YELLOW
  not orange (232,184,20 / 255,224,64) with its OWN room tint: IaScheme carries
  bg/bg_low/grid/panel/steel per level (CP_ALERT_Y* appended, palette 160 still fits).
  Shared red-tinted room roles were washing the yellow scene orange. Amber countdown shared.
  USER DIRECTION: dead serious, NO gags/narration — the console message is just the alert text.
  A real burglar deterrent; the user wires the signals to his security system himself.
- NO sweeping spotlight beams (user: real alarm, not the Batman premiere) — the klaxon domes
  have rotating hot spots + tight dithered glows. Batman (kind 4) keeps his searchlights.
- cine_palette raised to 160 (CP_COUNT=132); 4 CP_ALERT_ORANGE* roles appended after kind 5's.
- `retro_alert_fade()` (scene_core) suppresses ONLY the backdrop's orange sunset/sunshine wash
  during kinds 5-8; all other sky effects keep running over the alert (user wanted them).

## Signals (the security-system hook) — TIMED STAGES since 2026-12-23
- SIGUSR1 = red retro:5, SIGUSR2 = orange retro:6. From any machine:
  `ssh you@clockbox 'pkill -USR1 -x gluqlo'`
- NO LONGER an indefinite latch (user order 2026-12-23). `hold_event()` still slams on at
  fade=1.0 from t=0 (no fade-in), queue cleared, info overlay hidden, clock cards STAY — but
  stages are TIMED on raw SDL_GetTicks (ALERT_STAGE_MS=180000, wrap-safe subtraction):
  USR1: red 3 min -> orange (kind 6) 3 min -> release; USR2: orange 3 min -> release.
  `alert_hold_tick()` (scene_core, called from effect_window + main loop) does the step-down
  and release; release restores alert_saved_offset (the pre-signal scene time). Re-signal
  restarts from t=0 (can escalate orange->red). Menu play/reset still release early.
- Kinds 5-8 NEVER scheduled: retro_accept rejects retro kinds 5..8 (slots stay empty, block
  nothing). Only signals or explicit menu play / -effect show them (played run = 180 s).
- Main loop renders every 100 ms tick while event_sequence_active() (any forced sequence),
  so stage boundaries land within ~0.1 s and -effect playback animates smoothly.
- Handler records the kind; update_time timer forwards an SDL event (user.code=kind); the main
  loop does the switch. ~0.1 s latency. Kind constants live in gluqlo.h now.
- Probe: `bash dev/tools/alert_probe.sh` (headless, ~9 real min; dev/logs/alert_probe.txt).
  Sweep of 4000 retro slots proves 0-4 scheduled, 5-8 never. probe3 = ALL PASS.
- LIVE-VERIFIED 2026-12-23 (dev/captures/alert_live_*.png): USR1 -> red instantly (cards
  stay), +3:05 orange INTRUDER ALERT, +6:05 normal landscape + date + birds back.
  Menu keys/hints + scene tour also live-verified (menu_keys_*.png).
- Gotcha: the signal CLOSES old binaries (default SIGUSR action = terminate). Pull, make,
  RESTART the app; if autostart uses the installed copy, `sudo make install` too. Check
  `/proc/$(pgrep -x gluqlo)/exe` to see which binary actually runs.
- USER-CONFIRMED working on the real clock (USR1 + USR2, escalation, latch, instant-on).

## Design law (user, 2026-12-22)
The screensaver NEVER has audio. Music is implied through visuals — pulse rates are tempi,
scene rhythms are the score, the viewer's brain supplies the music. "We've been good
conductors." Any real alarm sound is the user's own buzzers/Arduinos, not the program.

## Release state
v1.2.4 "Clockwork Jollo" (2026-12-23): tag pushed at l-space tip, repository_dispatch
release-build run 51224050645 started; on completion set release title to
'v1.2.4 "Clockwork Jollo"' (gh release edit v1.2.4 --title ...). Ships timed staged alerts,
signal-only kinds 5-8, crimson red / true yellow palettes, menu key shortcuts + hints,
scene tour. Markers bumped: RETRO_NEW_KINDS=9, FISH_NEW_KINDS=23.
Supersedes the tagless v1.2.3 "Intruder Alert" build (its indefinite latch is gone).
HARD RULE: no tags/dispatches/cancels without a fresh, explicit release request (a "wait"
revokes an earlier one).

## Queued idea
A subway train scene based on The Taking of Pelham One Two Three (1974) — "in the near
future". Retro pixel-art fit: stalled car in a tunnel, 70s MTA palette, hijack beats, the
David Shire score implied in the motion. ~28 palette slots free.

Captures: dev/captures/alert/ (beats, levels, signal proofs). Harness:
`OUT=dev/captures/alert bash dev/tools/draw_retro.sh KIND KIND PHASE_MS`.
