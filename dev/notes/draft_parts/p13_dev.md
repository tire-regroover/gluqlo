## 13. Development

### 13.1 Adding an event

| What | Procedure |
| --- | --- |
| Rare sky / hill event | Write the function above the `NEW_SKY_EVENTS_ABOVE` / `NEW_HILL_EVENTS_ABOVE` marker; add it to the table above `NEW_SKY_KINDS_ABOVE` / `NEW_HILL_KINDS_ABOVE`; bump `RARE_SKY_KINDS` / `HILL_EVENT_KINDS`. A `static_assert` fails the build if they disagree. The comment directly above the function becomes its catalogue description. |
| Scheduled effect | Write `render_xxx()` starting with `effect_window()`; add an `EffectSpec` in `scene_core.c`; add it to `effect_table[]`; call the renderer from `backdrop.c`. |
| Gallery kind | Append at the end of its band (§5, Rule 1); update the count constant and `static_assert`. Retro scenes: add the drawing function in `src/retro_gallery.c`, extend `RETRO_KIND_COUNT`, dispatch in `render_retro_gallery()`. |

**Kind counts** are named constants, never repeated literals: demoscene =
`CLASSIC_DEMOSCENE_KINDS` (32) + `DEMOSCENE_GALLERY_KIND_COUNT` (26, in `scene_gallery.h`), total
derived as `DEMOSCENE_KINDS`; fractal uses `FRACTAL_KIND_COUNT`; Life uses
`LIFE_GALLERY_KIND_COUNT` built from its band constants. Change a count in one place and dispatch
and guards follow. `./gluqlo -effect list` shows the totals the build actually uses.

### 13.2 Offscreen harnesses

All draw offscreen so kinds can be judged without the clock cards in the way. Unless noted, they
need the Xvfb virtual display (`DISPLAY=:90`).

| Harness | Purpose |
| --- | --- |
| `check_event.sh sky\|hill KIND [seconds]` | one kind on the virtual display, with screenshot |
| `draw_sky.sh FIRST LAST` | rare-sky kinds mid-screen at full size |
| `draw_backdrop.sh` | default backdrop at six schedule points, tiled into `sheet_backdrop.png`; no display needed (`SDL_VIDEODRIVER=dummy`; links without `gluqlo.o`/`clock_render.o`) |
| `batch_sheet.sh` | contact sheet for a range of hill kinds |
| `draw_life.sh FIRST LAST` | Life kinds + contact sheet |
| `draw_fractal.sh FIRST LAST` | fractal kinds + contact sheet |
| `draw_lineart.sh FIRST LAST` | line-art kinds + contact sheet |
| `draw_retro.sh FIRST LAST [PHASE_MS]` | retro kinds + contact sheet; no display needed (dummy driver) |
| `draw_trees.sh FIRST LAST [PHASES_MS] [WxH]` | trees kinds at comma-listed phases + sheet + per-frame render time; no display, never runs `make` (compiles `src/trees_*.c` to a temp dir, links existing objects) — parallel runs OK, set `OUT` to keep them apart |
| `test_kinds.sh EFFECT [FIRST] [LAST] [SECONDS]` | every kind of any effect through the real binary, one frame each, labelled contact sheet; reports rejections, crashes, sanitizer errors (`BIN=` for a sanitizer build); exit 1 on any failure |
| `test_menu_fling.sh` | offscreen menu test: back closes, fast swipe flings and coasts, rested finger does not fling, taps activate, new touch/key/wheel stops a fling |
| `test_orientation.sh` | offscreen orientation test: crossfade activates, progresses, finishes, survives mid-fade rotation, falls back when capture paused |
| `life_check.py` | simulate a Life pattern; report period and population |
| `gen_catalogue.py` | regenerate this document's generated blocks from `-effect list` and the sources; `--check` fails when any is stale (l-space branch only) |

All harness paths are under `dev/tools/`. Screenshots: `xwd -root` on `DISPLAY=:90`, cropped to the
1024×768 window at (128, 16), converted with Pillow (ImageMagick is not installed here).

> **Note.** Check that the binary is fresh before judging a change. A stale binary once made a
> change look as if it had no effect. The binary, unlike the reviewer, cannot be blamed for this.