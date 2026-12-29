---
name: shipit
description: "Release a new gluqlo Android version: memories first, merge l-space, bump version, clean-build APK, verify, tag, push android, publish GitHub release, byte-compare. Use when: shipit, release android, ship APK."
disable-model-invocation: true
argument-hint: "<version> \"<Release Title>\" [reuse-apk]"
---
Release gluqlo **v$INPUT_VERSION-android** titled "$INPUT_TITLE".
Arguments: version number (e.g. `1.2.7`), quoted release title, optional `reuse-apk`.
If arguments are missing, ask for version + title before doing anything else.

## 0. Memories FIRST (before any git/build action)
Read, in this order:
1. `/memories/repo/gluqlo-build.md` (memory tool)
2. `dev/memories/repo/gluqlo-build.md`, `android-port.md`, `git-rules.md`, `git-workflow.md`
3. Latest release facts: `git tag --sort=-creatordate | head`, last release notes in `dev/notes/`.
Obey every rule found there. Non-negotiables already known:
- **NEVER push master.** Push only `android` (this workflow) — desktop is `l-space`.
- **ALWAYS clean-build release artifacts** (`rm -rf android/app/build` first): incremental
  packaging has the orphan-bytes bug (7.5 MB vs 3.9 MB).
- `release.yml` has NO Android job — never `gh workflow run` on an android tag.

## 1. Sync and merge
- Confirm checkout is `android`, working tree clean (untracked build dirs OK).
- `git fetch origin`; merge `origin/l-space` into `android`.
- Conflict policy (from memories): README `--ours`; add/add conflicts `--theirs` (l-space),
  then re-purge desktop-only files the merge re-adds: `Makefile`, `downloads/`, `tandem/`,
  desktop `gluqlo.*`, `dev/captures/` bulk. `git rm -f` for freshly added files, `-r` for dirs.
- Use `refs/heads/<branch>` in diffs when a directory shares the branch name (`android/`).

## 2. Version bump
- `android/app/build.gradle`: `versionName '<version>-android'`, `versionCode` = previous + 1
  (must upgrade over ALL prior android releases — check the last tag's APK, not just gradle).
- Grep for stale version strings the bump invalidates (README, notes, changelog) and fix in
  the same commit.

## 3. Build + verify
- Unless `reuse-apk` was passed AND a verified APK for this exact tree exists:
  `rm -rf android/app/build && dev/android/build_apk.sh && dev/android/check_apk.sh`
- Run behavior tests: `dev/tools/test_menu_fling.sh`, `dev/tools/test_orientation.sh`;
  rebuild `dev/tools/test_fling_physics` from its `.cpp` (l-space commits a prebuilt binary).
  New menu rows may sit below the fold — PageDown while scanning.
- check_apk.sh must PASS; a check that cannot fail is worse than no check — if you add
  checks, test the failure path too.

## 4. Commit, tag, push
- Commit release markers/changelog on `android` (`[skip ci]`), tag `v<version>-android`
  on the release commit, push branch + tag to `origin android` ONLY.
- Re-verify factual claims in notes (tag points at which commit, versionCode, sizes).

## 5. Publish (no gh in this codespace)
- POST `/repos/tire-regroover/gluqlo/releases` with `$GITHUB_TOKEN`:
  tag `v<version>-android`, name `v<version>-android "<title>"`, body = changelog since the
  previous android tag (summarize merged l-space work + android-specific changes).
- Upload APK: POST bytes to the release's `upload_url` (**uploads.github.com**, NOT
  api.github.com) `?name=gluqlo-<version>-android.apk`,
  `Content-Type: application/vnd.android.package-archive`.
- Download the published asset and `cmp` against the local APK — must be IDENTICAL.
  Record sha256 + size.

## 6. Write back to memory
Append release facts (tag, commit, versionCode, APK size/sha, release id, cmp result,
anything that cost debugging time) to BOTH `/memories/repo/gluqlo-build.md` and
`dev/memories/repo/gluqlo-build.md`; commit the repo copy. Update session notes if present.

Report at the end: tag, release URL, versionCode, APK size + sha256, cmp verdict.
