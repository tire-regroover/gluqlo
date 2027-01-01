# gluqlo build facts (master codespace)
- **NEVER push to master** (user rule, 2026-12-20). Work goes to `android` (or `l-space`
  for desktop). Committing locally on master is fine; pushing is not. On 2026-12-20 master
  pushes were undone; the user's own "k" commit was cherry-picked onto android (18b94ae)
  and backed up at local branch backup/master-k. Later the user explicitly authorized ONE
  force-push: master (local + origin) now equals upstream alexanderk23/gluqlo master
  324e2cd (the fork point); local master tracks upstream/master. The rule stands for
  future work — only push master when explicitly told, like this once.
- No system SDL3 dev package here, but prebuilt desktop libs exist:
  `~/.copilot/session-state/8394c092-*/gluqlo-linux-x86_64/lib` (SDL3 3.4.22 + ttf 0.2.2).
  Compile with headers from `android/app/jni/SDL/include` + `SDL_ttf/include` (same 3.4.22),
  link `-L$SDLIB -Wl,-rpath,$SDLIB -lSDL3 -lSDL3_ttf`. Full desktop binary builds this way.
- Sources compile as C++ (`g++ -std=c++17`); FONT/DATE_FONT_* macros must be defined.
- Menu behavior test: `dev/tools/test_menu_fling.sh` (dummy video driver, exits non-zero on failure).
- Menu fling: velocity tracked in menu_handle_event from tfinger.timestamp; menu_tick() called
  from render_application_overlay(); main loop uses SDL_WaitEventTimeout(16) while animating.
- AC_BACK must be handled in menu_handle_event (returns MENU_ACTION_CLOSE); the app-level
  SDLK_AC_BACK case in gluqlo.c is only reached when the menu is closed.
- APK builds work in THIS codespace: SDK at /usr/local/android-sdk (NDK 27.2.12479018),
  gradle 8.12 cached, vendored SDL/SDL_ttf present. `dev/android/build_apk.sh && check_apk.sh`.
- Orientation transition: snapshot via SDL_RenderReadPixels BEFORE present (backbuffer is
  undefined after present); arm per visible frame on Android; test_orientation.sh verifies.
- master and android branches have UNRELATED histories (android was rolled back to v0.0.3);
  merging master into android gives add/add conflicts — resolve with --theirs (master), then
  re-purge desktop files the merge re-adds (downloads/, tandem/, Makefile, gluqlo.*).
- v0.0.3b released 2026-12-20: tag on android merge a67ce49, APK sha cecbaf5d…, versionCode 4.
  Release via API POST + uploads.github.com asset POST with $GITHUB_TOKEN (no gh here).
- v1.2.8-android released 2026-12-29: tag on a0b33ea, versionCode 10, APK 4.1MB
  sha 04fc57e6e0897136a700105dbddc803583d6ade2e998f2d7bb9a9433d09a58c8,
  release id 502192972, cmp IDENTICAL. Merged l-space v1.2.7→v1.2.8 (66 commits).
  Title: "There are only Five Months Left".

## Desktop releases (from l-space memory, merged 2027-01-01)

### v1.3.1 "The walker keeps an appointment"

- **Tag**: v1.3.1 on commit 63bb6b97 (Scheduler: stair walker on a 40-min appointment)
- **Published**: 2026-12-31 (created 2026-12-31T15:55:26Z, published auto 2026-12-31T14:47:06Z, finalized 2026-12-31T16:04:30Z)
- **Release URL**: https://github.com/tire-regroover/gluqlo/releases/tag/v1.3.1
- **Assets**: gluqlo-linux-x86_64-v1.3.1.tar.gz (19161861 bytes), gluqlo-windows-x86_64-v1.3.1.zip (15693595 bytes), gluqlo-macos-arm64-v1.3.1.tar.gz (956885 bytes)
- **Asset asset IDs**: 978943375 (linux), 978944376 (windows), 978944608 (macos)
- **Notes**: Auto-published by CI workflow on v1.3.1 tag. Release title and assets were initially blank/mislabeled (v1.3.0 names). Manually finalized: set release title to `v1.3.1 "The walker keeps an appointment"` from GLUQLO.md changelog, deleted initially-mislabeled assets, re-uploaded with correct v1.3.1 filenames.
- **Status**: PUBLISHED

## v1.3.0 "The 579-kind Life library with story lengths"

- **Tag**: v1.3.0 on commit 31d38e05
- **Published**: 2026-12-28 (auto-published by CI workflow)
- **Release URL**: https://github.com/tire-regroover/gluqlo/releases/tag/v1.3.0
- **Status**: PUBLISHED

## Android regression + fix (2027-01-01)
- v1.3.0/1.3.1/1.3.2-android shipped BROKEN: shipit.sh's conflict path did
  `git show origin/l-space:src/gluqlo.c > src/gluqlo.c`, and l-space carries NONE of the
  android wiring. Lost: fullscreen force + display bounds, ORIENTATIONS/TRAP_BACK hints,
  AC_BACK quit, DisableScreenSaver, orientation arm/begin/pause/suspend/resume, and the
  SDL_WaitEventTimeout(16) animation loop. Symptoms on phone: menu lag, not fullscreen,
  back button broken. All restored by hand 2027-01-01; tests pass.
- The v1.3.0-android TAG points at ca67f3a3 ("k") whose tree still says 1.2.25 — the real
  v1.3.0 release commit is f231cc10. Don't trust that tag's tree.
- VERSION RULE (user 2027-01-01): android versionName = latest l-space version EXACTLY;
  re-releases on the same l-space version take letter suffixes (1.3.1b, c, ...). No
  independent android patch counter (that invented 1.3.1/1.3.2 with no l-space counterpart).
  shipit.sh now derives this; GLUQLO_VERSION fallback in gluqlo.h must be bumped to the
  l-space release too (phone About showed 1.3.0 because it stayed stale).
- Guards added: shipit.sh aborts post-merge if android markers are missing from gluqlo.c;
  check_apk.sh section 5 greps the same markers (release gate).
- Test harnesses need i18n.c, fish_photo.c, moon_gallery.c in the link line and a
  date_user_toggled stub (test_orientation.cpp) after the v1.3.x merges.
- v1.3.1b-android released 2027-01-01: tag on a1cdbad7, versionCode 40, APK 4207KB
  sha df88dbbd3c57…, release id 506124942, cmp IDENTICAL (authenticated API asset
  download AND anonymous public URL both verified). Title: "The Back Button Returns".
  First release under the l-space-tracking version rule. Fixes the v1.3.0-1.3.2
  regressions (menu lag, fullscreen, back button).
- shipit.sh cmp step bug fixed 2027-01-01: curl without -L saved the 302 redirect
  body, so the byte-compare never saw the APK and aborted AFTER a successful
  publish (release+asset were fine; only the memory write-back was skipped).
  Now: -L + authenticated API asset fallback; message says 12 attempts, not 40.
- v1.3.1b-android DEVICE-VERIFIED by the user 2027-01-01 ("looks good"): menu lag,
  fullscreen launch and back button all fixed on the phone. Regression closed.
