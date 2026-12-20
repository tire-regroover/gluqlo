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
