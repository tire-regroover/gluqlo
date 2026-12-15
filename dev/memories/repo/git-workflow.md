# Repository Memories

## Git Workflow
- Push code changes to `origin l-space` after verifying the build (`make`).
- Add `[skip ci]` to the commit message on code pushes, so no release build starts.
- Do not push tags (`v*`) or trigger release builds unless the user asks for a release.
- Do not push at all if the user has said to hold off.

- Keep `CHANGES.md` accurate: record every change in it as it is made, and check it against the code.

## Workspace Conventions
- Keep `/memories/` notes and any outside-of-workspace working files mirrored/stored inside `dev/memories/` (and `dev/`) in the workspace.
