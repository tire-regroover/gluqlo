- Put ALL working files and images (scratch captures, font sheets, candidate fonts, logs, test output, helper scripts) under `dev/`, never leave them in /tmp. Actual folders: dev/captures/preview_candidates, previews_blue, previews_life, previews_jp_fx, font_sheets; dev/fonts, dev/tools, dev/logs, dev/notes, dev/kindtest. REINFORCED by user 2026-12-23: ALL dev patterns stay inside the workspace — including probe/harness build intermediates (objcopy outputs, linked test binaries go to dev/build/, not /tmp like the old draw_*.sh scripts do).
- Do NOT gitignore the dev scratch. The user reverted my .gitignore block and deliberately committed it (a847613 "dev", ~40MB: dev/kindtest, dev/logs, dev/fonts, dev/captures/preview_*). They said the repo size is fine. Stage deliverables explicitly rather than relying on ignores.
- RULE (user, reinforced 2026-12-22): commit ALL uncommitted dev/ scratch EVERY time — captures, raw .xwd, logs, everything. Do not leave raw intermediates behind or ask whether to include them; just `git add dev/` and commit. The only acceptable untracked leftover is the empty android/ dir skeleton from branch switches.
- RULE (user, emphatic 2026-12-22): NEVER delete/prune the dev/tools harness scripts (*.sh, *.cpp, *.py, *.inc) — on ANY branch, including android merges. The old android README "prune desktop-only dev/tools" step is OVERRIDDEN: keep the harness. Only `downloads/` release binaries and the Makefile are desktop-only prune targets. cine_font_5x7.inc is source (retro_gallery.c includes it) and must always survive.
- Previews: user wants 1080p (1920x1080), Toronto time (TZ=America/Toronto), larger date font. Blue scenes preferred for the main preview.
- CLI (2026-12-21): AM/PM 12-hour is the DEFAULT; `-24h` opts into 24-hour. `-ampm` and `-r WxH` were REMOVED (`-r` was redundant with `-w`/`-h`, which stay for XScreenSaver compat). Android getArguments() now passes no flags.
- ALWAYS `git fetch` + check `branch -vv` BEFORE editing (2026-12-21): local android was 25 commits behind origin/android (v1.2.2f); upstream had already added `-24h` and full menu-CLI parity. Had to ff and re-apply edits. README conflict markers (android vs l-space) resolved keeping the android side per its own merge rule.
- Desktop build here: `cmake -B dev/build/cmake && cmake --build dev/build/cmake` works (pkg-config sdl3/sdl3-ttf/fontconfig/pangocairo all present); the CMake Tools extension itself fails to configure (no kit). test_effect_info builds WITHOUT src/menu.c (test stubs it) but WITH src/clock_render.c.

## Menu / interaction (2026-12-31)
- Apply button FLASHES bright green ~350ms on a successful apply_menu_settings, fading
  back to resting teal (menu.c apply_col block; menu.apply_flash_ticks; ambient ticks
  repaint while menu_open). Failed apply shows error text, no flash. Verified live.
- OWED (owner asked, parked): lossless pause for retro scenes — freeze the scene clock
  while paused so Pelham/Pipe Dream resume mid-progress, not from phase 0. NOT built.
  (Owner clarified "pause" once meant pause the AI working, not a feature — but the
  scene-pause idea itself was a real earlier ask; confirm scope before building.)
