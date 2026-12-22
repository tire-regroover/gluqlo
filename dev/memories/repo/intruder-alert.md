# Intruder alert family (retro:5-8, added 2026-12-22)

- retro:5 red INTRUDERS DETECTED; 6 orange INTRUDER ALERT 0.65x tempo; 7 = 6 offset t+1.9s
  (multi-screen never flashes in lockstep); 8 red INTRUDER ALERT 1.5x tempo. One renderer
  `draw_retro_intruders_level` + `IaScheme` colour struct in src/retro_gallery.c.
  USER DIRECTION: dead serious, NO gags/narration — the console message is just the alert text.
  A real burglar deterrent; the user wires the signals to his security system himself.
- NO sweeping spotlight beams (user: real alarm, not the Batman premiere) — the klaxon domes
  have rotating hot spots + tight dithered glows. Batman (kind 4) keeps his searchlights.
- cine_palette raised to 160 (CP_COUNT=132); 4 CP_ALERT_ORANGE* roles appended after kind 5's.
- `retro_alert_fade()` (scene_core) suppresses ONLY the backdrop's orange sunset/sunshine wash
  during kinds 5-8; all other sky effects keep running over the alert (user wanted them).

## Signals (the security-system hook)
- SIGUSR1 = red retro:5, SIGUSR2 = orange retro:6. From any machine:
  `ssh you@clockbox 'pkill -USR1 -x gluqlo'`
- LATCHES INDEFINITELY via `hold_event()` (scene_core): queue cleared, fade=1.0 from the first
  frame (NO fade-in — it slams on), no duration/pause/fade-out. Only a menu play or reset to
  the schedule releases it. The signal also hides the info overlay; the clock cards STAY
  ("the time ticking calmly over the alarm is the frightening part").
- Handler records the kind; update_time timer forwards an SDL event (user.code=kind); the main
  loop does the switch. ~0.1 s latency. Scheduled (non-signal) runs = 180 s, 50 s script loops.
- Gotcha: the signal CLOSES old binaries (default SIGUSR action = terminate). Pull, make,
  RESTART the app; if autostart uses the installed copy, `sudo make install` too. Check
  `/proc/$(pgrep -x gluqlo)/exe` to see which binary actually runs.
- USER-CONFIRMED working on the real clock (USR1 + USR2, escalation, latch, instant-on).

## Design law (user, 2026-12-22)
The screensaver NEVER has audio. Music is implied through visuals — pulse rates are tempi,
scene rhythms are the score, the viewer's brain supplies the music. "We've been good
conductors." Any real alarm sound is the user's own buzzers/Arduinos, not the program.

## Release state
v1.2.3 "Intruder Alert": the repository_dispatch build ran (user: let it run), but the tag was
deleted during cleanup of the premature dispatch — the release may exist tagless. Restore the
tag at the v1.2.3 commit ONLY on the user's explicit word. HARD RULE: no tags/dispatches/
cancels without a fresh, explicit release request (a "wait" revokes an earlier one).

## Queued idea
A subway train scene based on The Taking of Pelham One Two Three (1974) — "in the near
future". Retro pixel-art fit: stalled car in a tunnel, 70s MTA palette, hijack beats, the
David Shire score implied in the motion. ~28 palette slots free.

Captures: dev/captures/alert/ (beats, levels, signal proofs). Harness:
`OUT=dev/captures/alert bash dev/tools/draw_retro.sh KIND KIND PHASE_MS`.
