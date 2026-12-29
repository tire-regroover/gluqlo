# AGENTS.md — read this first (any AI agent, any tool)

This is Gluqlo L-Space, a flip-clock screensaver with a demoscene heart:
~900 whole-screen scenes (sky, hill, retro game homages, trees, fish, moon)
behind an SDL3 flip-card clock. C compiled as C++, one Makefile, no framework.

## Where the knowledge lives

**`dev/memories/` is the project's persistent memory** — committed, portable,
the source of truth. Read `dev/memories/README.md` for the convention, then
the topic notes in `dev/memories/repo/` relevant to your task. They record
user decisions, gotchas, and verified facts that the code alone won't tell you.

- `dev/memories/user-preferences.md` — the owner's working style (read it;
  it applies to every task).
- `dev/memories/repo/git-workflow.md` — branch/release HARD RULES. Read before
  any git operation beyond commit+push to l-space.
- `dev/memories/repo/fish-gallery.md`, `cine-ttf-and-next.md`,
  `intruder-alert.md`, `moon-gallery.md`, `retro-effect.md`, ... — per-topic.

Editor-local memory stores are a cache; if they disagree with this directory,
this directory wins. Write what you learn back here and commit it with the work.

## The rules that bite

- **Branches**: all desktop work on `l-space`, commit+push immediately after
  `make` builds clean, `[skip ci]` on code pushes. NEVER push origin/master
  (pristine upstream) or touch android (the peer agent's branch).
- **Releases**: ONLY on a fresh, explicit "release it now". A "wait" revokes
  any earlier approval. Next title chosen: "Externalized: The Font Within".
- **No audio, ever** (user design law). Rhythm is the score.
- **Pixel-exact means verified**: build, capture, compare, test — then claim.
  `make test` is the gate (includes the font-vs-oracle glyph check).
- **Docs**: GLUQLO.md is the manual; update its sections + §15 changelog for
  every change; run `python3 dev/tools/gen_effect_info.py --check` and
  `gen_catalogue.py --check` after kind/metadata changes.
- The owner runs `./gluqlo` directly (Wayland). Don't offer `make install`.

## Quick map

- `src/scene_core.c` — schedule, effect specs, alerts, scene tour, Next box.
- `src/*_gallery.c` — the scene families; `src/fish_photo.c` — the per-pixel
  fish material renderer (15 kinds; the rest stay painted vector by request).
- `src/retro_gallery.c` — retro scenes; text draws from the EMBEDDED
  LSpaceCine5x7.ttf (`src/cine_ttf_data.inc`); tables in `dev/font/src/` are
  the test oracle only.
- `dev/tools/draw_*.sh` — offscreen capture harnesses (SDL dummy driver);
  `dev/tools/test_*` — the test suite behind `make test`.
- `dev/captures/` — proof images; `dev/notes/WORKLOG.md` — historical log.