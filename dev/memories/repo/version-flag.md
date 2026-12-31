# Version display + release markers (2026-12-31)

## Version string (SETTLED)
- `GLUQLO_VERSION` in `src/gluqlo.h` = FALLBACK, #ifndef-guarded. BUMP AT EACH RELEASE.
- Makefile overrides it with `git describe --tags --match 'v[0-9]*' --exclude '*android*'
  --dirty | sed s/^v//` -> between releases shows e.g. 1.2.9-15-gHASH[-dirty]; exactly on
  a tag = plain X.Y.Z; no-git tarball = the fallback.
- GOTCHA: make doesn't know the git version changed; after a commit `touch src/gluqlo.h
  && make` to refresh the embedded string (all .o depend on gluqlo.h).
- `-version` prints "gluqlo X.Y.Z" + exit; `-help` opens with the same line + a two-form
  synopsis; menu header shows "vX.Y.Z" muted beside the GLUQLO title (menu.c ~1232).
- Single-dash ONLY: no --help/--version forms (owner preference). CLI docs test expects
  35 public flags; man page + both completions + fr.po updated together.

## Release markers (the -new / -unreleased mechanism)
- `*_NEW_KINDS` in gluqlo.h = first kind added since the last release. Move ALL of them
  up to their counts when a release ships, or -unreleased still plays (GOTCHA: fish
  23<26 and moon 0<12 kept it alive after retro was moved). `*_PREV_NEW_KINDS` = what the
  last release shipped (the -new fallback right after a release).
- `add_ranges` in gluqlo.c takes (sky, hill, life, fish, retro, moon) — life was added.
- v1.2.9 markers: RETRO_NEW=13, FISH_NEW=26, MOON_NEW=12, LIFE_NEW=97 (the 30+300+tiled
  are post-1.2.9). PREV: retro 9, fish 20,23 changed.

## Release process (see git-workflow.md for the HARD rules)
- Codespace token can't workflow_dispatch; use repository_dispatch:
  `gh api -X POST repos/tire-regroover/gluqlo/dispatches -f event_type=release-build
  -f 'client_payload[tag]=vX'`. Tag must point at the tip.
- TWO releases per version: vX.Y.Z (desktop 3 pkgs) + vX.Y.Z-android (APK + same 3).
- Workflow names the release by tag only; title with `gh release edit` IF the owner wants
  one (he's leaning away from titling every release — don't unless asked).
- macos-arm64 job times out at 25 min (cancelled) -> run conclusion "failure" but the
  linux+windows release is fine. v1.2.8 and v1.2.9 both shipped without a Mac archive.
- Unpublish: `gh release edit vX --draft=true` (keeps tag+notes+assets). Republish:
  --draft=false. Retag: `git push origin --delete vX` then re-tag at new tip + push.

## Incidents
- 2026-12-29: peer agent (Dizzy, qwen3) looped v1.2.9..v1.2.25-android tags + versionCode
  bumps on origin/android. Owner deleted the releases; the 17 orphan tags deleted
  (approved). Android branch commits LEFT in place (versionCode 32; next continues from it).
- 2026-12-31: v1.3.0 tagged+dispatched prematurely ("do 30 then release 1.3.0" while more
  work was in flight). Flipped to draft. LESSON: confirm before tagging when work is
  clearly still in flight. The draft tag predates the big Life library — retag before publish.