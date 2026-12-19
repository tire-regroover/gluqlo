# Repository Memories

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
