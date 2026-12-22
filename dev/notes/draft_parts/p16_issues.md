## 16. Known issues and open items

### Performance

- Every 100 ms frame redraws all dynamic layers with SDL_gfx. `GLUQLO_PROFILE=1` logs slow frames.
  Life rule kinds use finer cells (up to 256 a side): the Xvfb run of kinds 0–36 logged 50–61 ms
  frames, backdrop 9–12 ms. No before/after comparison; not measured on real hardware.

### Scheduling

- `long_scene` can run alongside rare sky events and battles — different groups.
- The stair walker's real run rate is unmeasured; no estimate accounts for priority blocking.

### Catalogue accuracy

- Rare-sky kinds 23–42 descriptions live in `gen_catalogue.py` (`OVERRIDES`), written from drawing
  code, not source comments. New events should carry a comment above the function instead.
- Fleet battle, world jump and alien weather entries were written from code, not watched in motion.

### Builds and platforms

- macOS Intel dropped after v1.1.5: Homebrew has no bottles for it, builds glib from source and
  fails on `gobject-introspection`; GitHub drops Intel runners in 2027. An Intel package would
  need MacPorts. macOS arm64 passed on v1.1.5 and runs only on manual workflow starts.
- Desktop checked on Xvfb/offscreen only, never a real screen. Android is the exception: the
  phase-2 APK ran on two real devices (2026-12-16).

### Life

- Only 11 of 30 rule kinds have a curated start (0, 1, 3, 6, 10, 13, 14, 15, 17, 30, 31 — tiled
  as 86–96); the other 19 start from random soup. Curated starts are stretched to fill the grid,
  which changes the pattern's scale — long-run behaviour on the stretched cells is unverified.
- All 97 Life kinds and 56 fractal kinds ran through the real binary on the virtual display, one
  frame each: no crash, rejection or sanitizer error. That checks they run and draw, not how they
  look. Kinds 49 and 53 are known sparse.

### Code hygiene

- Moved `sky_event_NN()`, `render_world_jump()` and `render_long_scene()` bodies keep the extra
  indentation from when they were branches of one large function.

### Captures and locales

- The `assets/preview*.png` captures are 1920×1080 virtual-display frames. Japanese and Tibetan
  dates checked under generated locales on this machine only. Android system-font fallback
  confirmed on phone and tablet in a non-Latin locale (2026-12-16), not for every script.