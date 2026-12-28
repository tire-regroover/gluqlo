# Cine TTF face + Next-box fix (2026-12-27/28, l-space) — SETTLED

Commits: 2afa9af (TTF live) → fc1850b (Next fix) → 28edf65 (DPI pin + guard) →
573a26b (font embedded, tables retired). USER CONFIRMED on real Wayland
desktop: English AND French look good (2026-12-28).

## The font pipeline (final state)
- The retro scenes' 5x7 face is LSpaceCine5x7.ttf, EMBEDDED in the binary as
  src/cine_ttf_data.inc (dev/font/tools/embed_cine_ttf.py; Makefile regenerates
  the header when assets/LSpaceCine5x7.ttf is newer). Opened via TTF_OpenFontIO
  at 7 pt / EXPLICIT 72 dpi / TTF_HINTING_NONE; ascent==7 check before drawing.
- KEY TRUTH: TTF_RenderGlyph_Blended returns a FULL-CELL surface — the glyph is
  already at its cell position with blank padding. Surface row y IS cell row y.
  Metric-offset math (ascent-maxy etc.) DOUBLE-SHIFTS low glyphs (c, m, .) —
  that was the embed bug. Copy rows directly; threshold alpha>=128.
- The g's baked tail row (row 7) is NOT copied; the two text bars draw the tail
  themselves (cine_glyph_span('g') sites). Keep that in any future renderer.
- Off-grid ink guard stays: ink outside the 5x7 cell draws '?' not shifted rows.
- The original bitmap tables (dev/font/src/*.inc) are the TEST ORACLE only:
  dev/tools/test_cine_ttf.cpp includes them under renamed symbols and compares
  all 121 glyphs in-process. A drifted font fails `make test`. The runtime
  accent list in retro_gallery.c is checked against the oracle too.
- No runtime fallback, no path search, no env switches (GLUQLO_CINE_FONT /
  GLUQLO_CINE_BITMAP / CINE_FONT_PATH are GONE). SDL_ttf must be initialized:
  the app does it at startup; cine_select_face checks TTF_WasInit; offscreen
  harnesses call TTF_Init (draw_retro.cpp fixed).
- USER LAW: TTF output must be EXACTLY the C-table pixels ("no high up b").
  Never ship a font path without the oracle gate. Do not revert to tables-only.

## The Wayland mangling (history, fixed)
- TTF_OpenFont alone can inherit a display-scale-dependent DPI on a real
  desktop → off-grid raster → shifted rows. Offscreen harnesses (dummy driver)
  never showed it. Fix: TTF_SetFontSizeDPI(7,72,72) + ascent check + the guard.

## Next box (fc1850b)
- next_scheduled_event() uses soonest_run_after() (GROUP_TAKEOVER only) — the
  SAME walker as scene_step(Right). Before, sky/battle layers won ~44% of
  samples and hid the next main scene. USER RULE: "Next" must show what the
  Right arrow would play. Regression in test_scene_step.cpp sweeps 1 h: every
  answer is a takeover scene and agrees with scene_step(+1).

## French date on the owner's Arch (not a code bug)
- Narration uses the built-in .mo reader (env only); the date uses libc
  strftime, which needs the locale GENERATED on the host: uncomment
  fr_FR.UTF-8 in /etc/locale.gen + sudo locale-gen. Confirmed working.

## Verification recipes
- Live: Xvfb :90 + nohup ./gluqlo in an ASYNC terminal (plain & jobs die in
  detached sync shells); xdotool key --window $(xdotool search --class gluqlo
  | head -1) i/Right; -noclock -nodate -hide-info for clean scene frames.
- Two live captures at different wall times DIFFER (animation) — compare via
  harness at fixed phase, or in-process glyph probes, never live-vs-live.
- Probe trick: include src/retro_gallery.c in a test cpp to reach its statics;
  link gluqlo.o with objcopy --redefine-sym main=gluqlo_main plus all other .o
  (globals like DATE_COLOR live in gluqlo.o).