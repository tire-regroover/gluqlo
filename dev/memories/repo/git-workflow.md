# Git workflow + release rules

## HARD RULES (user)
- Release authorization (2026-12-22, after an unauthorized v1.2.3 tag+dispatch): a release
  request is REVOKED by "wait" and must be RE-CONFIRMED explicitly after any further changes.
  Never infer approval from an earlier message. Tag/dispatch ONLY on a fresh, explicit
  "release it now". Codespace token cannot cancel runs (403) — user must cancel in UI.
- NEVER push to origin/master (an agent session mangled it once; realigned to upstream
  324e2cd). master = pristine upstream alexanderk23/gluqlo. All desktop work goes to
  l-space; the android port lives on android.
- After ANY reset/force-push, diff the old tip against the new one for user content (docs,
  assets) and carry it forward — user's manual additions were lost once (restored 750b754).
- DANGER (2026-12-20): origin/l-space was once overwritten with android-branch history
  (CMake, no Makefile); a blind `git pull --rebase` vanished the Makefile. Before rebasing
  onto origin/l-space, sanity-check the remote tip (Makefile present, desktop-looking log).
  Recovery: reset to pre-rebase reflog tip, cherry-pick the work commit, force-with-lease.
- User runs ./gluqlo DIRECTLY (2026-12-27): Wayland desktop, xscreensaver hasn't caught up.
  Do NOT offer `sudo make install` as a follow-up; the repo binary is what they run.
- NEXT RELEASE TITLE (user FINAL 2026-12-28): "Externalized: The Font Within" — the font
  design externalized from C tables into a TTF, embedded within the binary. NOT yet
  authorized to tag/dispatch. Contents since v1.2.5: moon gallery, fish overhaul + painted
  reverts, embedded TTF, Next-box fix.
- Release layout (user's established pattern, do NOT consolidate): TWO releases per version —
  vX.Y.Z = desktop 3 pkgs only; vX.Y.Z-android = APK + same 3 desktop pkgs. Never change the
  layout without asking FIRST. Check existing releases/assets BEFORE creating/building anything;
  reuse verified artifacts (the APK trick: a committed/released APK matching the tag can be
  extracted with `git show <tag>:<path>` — no rebuild, no Android SDK needed here).
- gh needs -R tire-regroover/gluqlo (two remotes, no default).

## Mechanics
- Always commit and push every change immediately to `origin l-space` (`https://github.com/tire-regroover/gluqlo/tree/l-space`) after verifying it builds (`make`).
- Add `[skip ci]` to commit messages on code pushes; never push tags or start release builds unless asked.
- Retagging: `git push :refs/tags/vX` can silently fail (push it with `git push origin --delete vX` instead). Deleting the remote tag flips the GitHub release to DRAFT — republish with `gh release edit vX --draft=false`; notes and assets survive the toggle.
- `gh release view --json` fields are `isDraft`/`isPrerelease`, not `prerelease`.
- Release builds from this codespace: `gh workflow run` is 403 (integration token), and tag/branch
  pushes by GITHUB_TOKEN never trigger workflows. BUT `repository_dispatch` IS allowed AND triggers
  workflows even from GITHUB_TOKEN: add `repository_dispatch: types:[release-build]` to release.yml,
  push, then `gh api -X POST repos/OWNER/REPO/dispatches -f event_type=release-build -f 'client_payload[tag]=vX'`.
  Workflow needs env RELEASE_NAME=client_payload.tag||ref_name for downloads dir + tag_name on
  softprops/action-gh-release (ref is the branch, not the tag). Restore dispatch-only trigger after.
- CANNOT create a codespace from inside a codespace: `GITHUB_TOKEN` here has empty
  `x-oauth-scopes` and GitHub needs user-to-server auth (`codespace:create`).
  `gh codespace create` fails with "you cannot create codespaces with that repository".
  Ask the user to run it, or use the GitHub web UI.
- Switching branches leaves empty untracked directory skeletons behind (e.g. `android/`
  with 0 files, 5 dirs). `git status` shows nothing for them; check with `find <dir> -type f`.

- Keep `GLUQLO.md` accurate: update its sections and add a dated entry to §15 Change history
  for every change. `python3 dev/tools/gen_catalogue.py --check` fails when the generated
  blocks (CATALOGUE, COUNTS, SEC5/6, BAND_*, SKY, HILL) drift from the code — run it after
  touching any event/kind count.
- Docs say the harnesses need Xvfb; only check_event.sh / run_kinds.sh / test_kinds.sh do.
  draw_sky.sh, draw_fractal.sh, draw_lineart.sh, draw_life.sh, draw_backdrop.sh render
  offscreen via SDL_CreateSoftwareRenderer. ImageMagick is NOT installed here — use Pillow.
- Offscreen harness link line: all `src/*.o` EXCEPT `gluqlo.o` and `clock_render.o`
  (clock_render references globals defined only in gluqlo.c). Needs scene_gallery.o +
  life_gallery.o for scene_core's undefined refs.
