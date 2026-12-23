# Session state 2026-12-23 — COMPLETE, all verified and pushed

Everything below is DONE and live-verified; this file is a historical record.
- Staged alerts: probe3 ALL PASS + live captures alert_live_red/orange/normal.png
  (USR1 red instant -> orange at +3:05 -> normal schedule at +6:05, date/birds back).
- Menu keys + hints + scene tour: live captures menu_keys_menu3/toggles/scene_rows/
  scene_next2/scene_prev2.png. All committed+pushed to l-space.
- If resuming: nothing pending except optional USR2-only live capture (probe covers it).

## DONE (built clean, committed+pushed to l-space before restart)
1. **Staged intruder alerts** (user orders, in sequence):
   - USR1 red retro:5 = 3 min red -> 3 min orange (kind 6) -> back to schedule.
   - USR2 orange retro:6 = 3 min -> straight back to schedule.
   - Re-signal restarts from t=0 (can escalate orange->red). Menu play/reset release early.
   - Release restores alert_saved_offset (pre-signal scene time).
   - Kinds 5-8 NEVER in normal schedule (retro_accept rejects them).
   - Impl: scene_core.c ALERT_STAGE_MS=180000, alert_hold_tick() (raw SDL_GetTicks,
     wrap-safe), hold_event() sets alert_step_down/alert_saved_offset; effect_window
     latch branch calls alert_hold_tick, duration=ALERT_STAGE_MS. Main loop renders
     every 100ms tick while event_sequence_active(). Kind constants in gluqlo.h.
   - VERIFIED: dev/logs/alert_probe.txt — all 19 alert checks ok (red->orange->release,
     re-trigger, USR2-only, menu release, 0 alert kinds in 4000 slots). One probe bug
     (mid-slot sampling missed 40s kinds 0-2) FIXED in alert_probe.cpp (15 phases/slot);
     probe3 rerun was in flight at restart — check dev/logs/alert_probe3.txt.
2. **Menu key shortcuts + hints** (menu.c row_keys[] table, shortcut_key()):
   s shuffle, f fullscreen, a ampm, z leadingzero, l flip, c clock, t date,
   i/d/q info (existing), p play selected, k play all, e play list, n scheduled,
   b prev scene, g next scene. Toggles apply immediately (apply_menu_toggles in
   gluqlo.c); hints drawn as "ON [S]" buttons + right-aligned [key] on action rows;
   header line mentions hints. Global keys (menu closed) in gluqlo.c key switch.
   SDL3 gotcha: ONLY uppercase SDLK_A..Z exist (lowercase = poisoned rename symbols).
3. **Scene tour** (user: left/right = back/forward a scene, also in menu):
   scene_step(dir, NextEvent*) in scene_core.c — soonest_run_after/latest_run_before
   walk the pure slot schedule, jump scene_offset to run start. Blocked during
   sequence_hold. Global Left/Right on clock; menu rows "Previous scene"/"Next scene"
   (ROW_SCENE_PREV/NEXT, MENU_ACTION_SCENE_PREV/NEXT, keys b/g) close menu to play.
   In menu Left/Right KEEP value-editing role.
4. Docs: GLUQLO.md signal section, kind rows 5-8, 6a intro, accept predicates, schedule
   table, keyboard-shortcut table, 2 changelog entries. effect_info_data.inc regenerated
   (gen_effect_info.py --check OK, gen_catalogue.py --check OK).

## IN FLIGHT / NOT DONE at restart
- **RESOLVED after recovery**: keys work when targeting the real SDL child window
  (`xdotool search --class gluqlo`, NOT the openbox frame). Menu hints verified live
  (dev/captures/menu_keys_menu3.png, menu_keys_toggles.png — Date OFF [T] proves instant
  apply). Scene tour verified live: Right -> alien weather scene, Left -> back
  (menu_keys_scene_next2.png / scene_prev2.png). No segfault with correct targeting;
  the earlier crash was keys hitting the wrong window / gdb stopping at SIGUSR1.
- Live USR1 test running: app pid in dev/logs/alert_live_test.txt, t0 in
  dev/logs/alert_live_t0.txt; red captured (alert_live_red.png — full strength, cards stay);
  async capture job takes alert_live_orange.png at t0+185s and alert_live_normal.png at
  t0+365s. CHECK THESE after restart; if missing, rerun the signal recipe.
- probe3 (fixed sweep + tour tests) still running at recovery time (~9 min total);
  log dev/logs/alert_probe3.txt. probe2 log shows tour checks ok (its only FAIL was the
  old sweep bug). If probe3 log incomplete, rerun bash dev/tools/alert_probe.sh.
- Remaining: verify orange/normal captures, commit new captures/logs/memories, push.
- gdb gotcha: -batch stops at SIGUSR1 and quits the app — use `handle SIGUSR1 nostop
  nopass print` or test signals without gdb.

## Test environment facts
- xdotool + openbox + x11-utils installed via apt this session (filesystem persists
  across codespace restart, so they stay).
- xwd|xwdtopnm|pnmtopng pipeline works; captures in dev/captures/menu_keys_*.png
  (menu ones show NO menu — keys never landed; scene_next shows only minute flip).
- Probe binaries: dev/build/alert_probe/alert_probe{,2,3} (workspace-local per rule).