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

- Keep `GLUQLO.md` accurate: update its sections and add a dated entry to its change history for every change, and check it against the code.

- After adding or changing any sky or hill event, run `python3 dev/tools/gen_catalogue.py` so the tables in `GLUQLO.md` stay current.

## Workspace Conventions
- Keep `/memories/` notes and any outside-of-workspace working files mirrored/stored inside `dev/memories/` (and `dev/`) in the workspace.
