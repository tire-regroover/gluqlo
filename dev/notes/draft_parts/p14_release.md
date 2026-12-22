## 14. Build, release and repository workflow

### 14.1 Branches

- Work happens on `l-space`, the repository's default branch on GitHub. `master` is upstream's and
  is not used for releases. The `android` branch carries the Android port and purges desktop-only
  files (`dev/build/`, `downloads/`, the Makefile).
- `release-linux-windows` was temporary: merged into `l-space` and deleted.

### 14.2 Pushing

- Push code changes to `origin l-space` after checking the build with `make`.
- Add `[skip ci]` to code-push commit messages so no build starts.
- Do not push tags (`v*`) or start release builds unless a release is requested.

### 14.3 The release workflow

`.github/workflows/release.yml` builds three packages in two stages — Linux and Windows first,
then macOS, which cannot block a release:

| Package | Runner | Status |
| --- | --- | --- |
| `linux-x86_64` | ubuntu-24.04 | Builds (also for Steam Deck) |
| `windows-x86_64` | windows-latest, MSYS2 UCRT64 | Builds |
| `macos-arm64` | macos-15 | Builds (v1.1.5); starts after Linux and Windows |

Removed jobs: `steamdeck-x86_64` (the generic Linux build runs fine on Steam Deck Stable) and
`macos-x86_64` (Homebrew dropped macOS Intel — builds from source and fails on
`gobject-introspection`; GitHub drops Intel runners in 2027; see §16).

- **Triggers:** manual only (`workflow_dispatch`). Pushes and tags do not start a build.
- **Release job:** runs when Linux and Windows succeed, even if macOS fails. Copies existing
  archives to `downloads/<ref>/` on `l-space`; creates a GitHub release when the ref is a tag.
- **Making a release:** push the tag, then start the workflow on it:

      gh workflow run release.yml -R tire-regroover/gluqlo --ref vX.Y.Z

  or use **Run workflow** on the Actions page and choose the tag.
- **From a codespace** the built-in token cannot `workflow_dispatch` (HTTP 403) and its pushes never
  trigger workflows — but `repository_dispatch` works. Point the tag at the `l-space` tip, then:

      gh api -X POST repos/tire-regroover/gluqlo/dispatches \
        -f event_type=release-build -f 'client_payload[tag]=vX.Y.Z'

  The release and `downloads/` folder are named from `client_payload.tag` (`RELEASE_NAME` in the
  workflow). This is how v1.2.0 was built.
- **Android is not in this workflow.** Android releases are built in the Android codespace by
  `dev/android/build_apk.sh`, verified by `dev/android/check_apk.sh`, and uploaded to the release by
  hand, with the tag pushed separately. Procedure: the android branch's `README.md` §**Cutting a
  release**. Do not start this workflow on an Android tag — it would rebuild and re-ship the
  desktop packages from `l-space`.

### 14.4 Local Linux package

`dev/build/build_linux.sh` builds and packages the Linux archive locally (launcher script instead
of `patchelf`); `dev/build/build_all.sh` runs it and lists packages needing CI. Notes:
`dev/build/README.md`. Neither exists on the `android` branch.