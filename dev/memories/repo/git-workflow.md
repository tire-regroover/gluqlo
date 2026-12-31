# Git workflow + release rules

## HARD RULES (user)
- Release authorization (2026-12-22, after an unauthorized v1.2.3 tag+dispatch): a release
  request is REVOKED by "wait" and must be RE-CONFIRMED explicitly after any further changes.
  Never infer approval from an earlier message. Tag/dispatch ONLY on a fresh, explicit
  "shipit" (the magic word). Codespace token cannot cancel runs (403) — user must cancel in UI.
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
- v1.2.6 "Externalized: The Font Within" PUBLISHED 2026-12-28 (desktop; tag 19debb0).
  Assets are VERSIONED (gluqlo-linux-x86_64-v1.2.6.tar.gz etc.), inner folder unversioned.
  Workflow: release publishes linux+windows immediately; macOS builds alongside (25-min
  timeout) and macos-publish appends its archive to the published release if it succeeds.
  The workflow names the release only by tag — set the title with `gh release edit vX
  --title 'vX "Name"'` after publishing. Cancelled runs can leak duplicate unversioned
  assets into the release/downloads — clean with gh release delete-asset + git rm.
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

## Git Workflow
- Push code changes to `origin l-space` after verifying the build (`make`).
- Android work goes to `origin android`, not `l-space`. Check `git branch --show-current`
  before pushing; a commit meant for the port landing on `l-space` splits the history.
- Add `[skip ci]` to the commit message on code pushes, so no release build starts.
- Do not push tags (`v*`) or trigger release builds unless the user asks for a release.
- If a tag must be moved: delete the remote tag with `git push origin --delete vX` (the `:refs/tags/vX` form can
  fail silently), then push the new tag. Deleting the remote tag flips the GitHub release to DRAFT — republish
  with `gh release edit vX --draft=false`; the notes and assets survive the toggle.
- Do not push at all if the user has said to hold off.
- A codespace cannot be created from inside a codespace: the built-in `GITHUB_TOKEN` has no OAuth scopes, and
  `codespace:create` needs user-to-server auth. `gh codespace create` fails with "you cannot create codespaces
  with that repository". Ask the user, or use the GitHub web UI.
- Switching branches leaves empty untracked directory skeletons behind (a directory that git does not report).
  Check with `find <dir> -type f` before assuming a path is clean.

- Keep `GLUQLO.md` accurate: update its sections and add a dated entry to its change history for every change, and check it against the code.

- After adding or changing any sky or hill event, run `python3 dev/tools/gen_catalogue.py` so the tables in `GLUQLO.md` stay current.

## Workspace Conventions
- Keep `/memories/` notes and any outside-of-workspace working files mirrored/stored inside `dev/memories/` (and `dev/`) in the workspace.
- Harnesses: `GLUQLO.md` §13 says they all need Xvfb; only check_event.sh / run_kinds.sh /
  test_kinds.sh really do (they grab the root window). The draw_*.sh harnesses only need
  `SDL_Init(VIDEO)` to succeed, so `SDL_VIDEODRIVER=dummy` is enough. ImageMagick is not
  installed on this machine — use Pillow for contact sheets.
- Offscreen harness link line: every `src/*.o` EXCEPT `gluqlo.o` and `clock_render.o`
  (clock_render references globals defined only in gluqlo.c); scene_core needs
  scene_gallery.o and life_gallery.o.
