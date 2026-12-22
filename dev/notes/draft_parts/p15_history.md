## 15. Change history

Newest first. Entries are condensed to what shipped and what it broke; kind numbers in entries
before the fractal split (2026-12-15) use the older numbering and may not match current kinds.

### 2026-12-21 — CLI defaults; v1.2.2f-android

- **12-hour AM/PM is the default** (`twentyfourh` starts false); `-24h` opts in. `-ampm` removed
  (it would only restate the default); `-r WxH` removed (redundant with `-w`/`-h`, which stay for
  XScreenSaver). Android `getArguments()` now passes no flags — it used to pass `-ampm`, which
  would have refused launch. README merge-conflict markers resolved keeping the android side;
  stale `-sweep`/`-f` prose fixed (never existed in the parser).
- **v1.2.2f-android (versionCode 7):** menu toggles **Info descriptions** and **Info next event**
  after Info — the **d**/**q** keys were previously the only way in; keys and menu stay in sync
  both ways. Verified: fling/orientation harnesses extended and passing, clean APK,
  `check_apk.sh` PASS. Not yet on a physical device.

### 2026-12-21 — v1.2.2e/d-android: the menu-lag fixes

- **v1.2.2e (versionCode 6): the real fix.** Every visible Android frame ran
  `orientation_capture_frame()` — a full-screen `SDL_RenderReadPixels` + upload. `glReadPixels` is
  a synchronous GPU stall: a few ms at the clock's idle 10 fps, tens of ms on every 60 fps menu
  drag frame. New `orientation_transition_suspend()`/`resume()`: the menu suspends the snapshot
  (it covers the scene anyway); rotation with the menu open switches instantly.
- **v1.2.2d (versionCode 5): caches.** Menu text textures cached (CRC32-keyed — descriptions reach
  2 KB) and layout cached on everything it reads; invalidated on font load/resize/destroy. Merged
  l-space v1.2.2c: fling coast now constant deceleration (2000 px/s²), info next-event clipping
  fix, fling physics test suite. Previous APKs all carried versionCode 4, so `adb install -r`
  refused upgrades between them — hence the version bump discipline.

### 2026-12-21 — v1.2.2 "Batman Worked on the Fish"

- **retro:4 Joker Money** — the Batman '89 parade: Gotham night, Bat-Signal, the Dark Knight on
  the ledge, 110 banknotes each carrying the Joker's grin, grabbing crowd, and the purple-and-gold
  float. Its own Ocean-style UI panel (black, double cyan frame, BATMAN wordmark, climbing SCORE,
  Joker-head lives, B/G/M gadgets) — deliberately not the Faery Tale parchment bar.
- **demoscene:40 is the Copper twister**, replacing the meteor shower *in place*: scanline slices
  of a rotating square column, flat copper-shaded faces, travelling twist, swaying axis. With it,
  **kind numbers became permanent** (§5, Rule 1).
- **Info overlay Next box**: `next_scheduled_event()` walks the schedule forward — slots are pure
  functions of their number, so the prediction matches what plays; gated/blocked slots skipped.
  **q** toggles it; quit moved to **Esc**/**x**.
- **`-unreleased` is strict**: unreleased kinds only, else exit 1. Markers moved to shipped counts
  after release (`RETRO_NEW_KINDS` = 5). `-new` plays `demoscene:40,retro:4`.

### 2026-12-21 — v1.2.1 "Bancho, David and Duff"

- **Every fish scene rebuilt as a documentary**: focal animal, real behaviour, supporting life,
  looping narrative beat (§6c). New behaviour helpers: `swim_effort`/`swim_distance`/`swim_beat`,
  `hover_dart`, `turn_face`, `squid_jet`, `floor_h`/`floor_undulate`, `soft_glow`.
- **kind 20 Megapina hunts, 180 s** (`fish_kind_duration_ms()`); **kind 21 Megapina ROV view,
  180 s** — the same hunt through a rover camera with a 3×5 bitmap navigation display (depth,
  heading, temperature, compass tape, REC dot, timecode; glyphs are scaled rects, legible at any
  resolution). **kind 22 Bancho, David and Duff** — the whimsical one. `FISH_GALLERY_KIND_COUNT` = 23.
- **The sky stands down during fish scenes** (`fish_event_fade()` → `sky_visibility`): weather,
  sun, stars, leaves, petals, battles, rare sky and foreground all dim with the water's fade.
  Moving animals enter/leave off screen — the mid-screen wrap teleports are gone.
- **Menu parity on the command line** (positive/default forms too), new `-info NAME[:KIND]`,
  `-no-info-desc`, **i**/**d** keys, private `-new` flag.
- Art pass: the wreck became a real canted trawler; the whale fall gained skull, vertebrae, ribs,
  bacterial mat; the reef gained brain coral, staghorn, sea fan, patterned moray; the leatherback
  a keeled carapace. New `depth_fog()`, `surface_shimmer()`, `draw_fish.sh` harness.

### 2026-12-20 — v1.2.0 "Merry Fucking Christmas"

- **New effect family `fish`**: twenty underwater scenes, 60 s on a 300 s cycle (§6c). Nothing cute.
- **Rare sky 311–325** (326 total) and **hill 311–320** (321 total): Mezmor the Magician in both,
  meteor shower, satellite train, paper dragon, sky ferry, bell-stars, ember caravan, frost comet,
  clockwork moons, aurora loom; glassblower, apiary, star picnic, bakery, lantern carousel, orchard
  watch, regatta, sleeping giant, planted house.
- Private `-unreleased` flag introduced; test assertions derive counts from constants.
- **Release binaries published** (Linux, Windows, macOS arm64) via the new `repository_dispatch`
  path (§14.3) — the codespace token cannot `workflow_dispatch`. Archives in `downloads/v1.2.0/`.

### 2026-12-20 — v0.0.3b-android "An Menu Be You"

- versionCode 4, APK 3,917,925 bytes, SHA-256 `cecbaf5d49bc807e5d62d6253f19c0a9b68606c02271a69cc9ceb40d46f8dc63`.
  Tag `v0.0.3b` on android merge `a67ce49`, tree-identical to master `5c3b713`. `check_apk.sh`
  passed; uploaded asset re-downloaded, checksum matched. Not yet on a real device.
- **Orientation crossfade** (300 ms letterboxed smoothstep, §3.1) with `test_orientation.sh`
  (12 assertions; fails against pre-change code).
- **Menu fling + back-button fix**: smoothed release velocity, coasting scroll, edge/grab stops,
  rest-before-lift does not fling; AC_BACK now closes the menu instead of being swallowed.
  `test_menu_fling.sh` (19 assertions; back-button assertion fails against pre-change code).
  *(Fling implementation superseded by the 12-21 l-space merge: velocity from last 100 ms of
  samples, coast inside `menu_render()`.)*

### 2026-12-18 — v0.0.3-android "Make menu controls touch friendly Android"

- 41 desktop commits merged from l-space (APK from `2ac9164`, tag on same commit), 3,916,727
  bytes, SHA-256 `a6f28073…`, versionCode 3. Headlines: the **trees** effect (ten scenes, 2D+3D),
  interactive effect browser, touch-friendly menu. Fonts confirmed in APK, no captures bundled,
  orphan-bytes check clean.
- **`-effect` list syntax** arrived (`NAME[:KINDS]` pieces, ranges, `-pause`/`-time`/`-shuffle`),
  replacing `-sweep` and the single forced effect; `-noclock`/`-nodate` added; `-f`,
  `--fullscreen`, `--resolution` removed as redundant.
- New 1920×1080 previews (Menger, kaleidoscope, hollow tree, moonlit oak, faery cinematic).

### 2026-12-17 — v0.0.2-android "An Adventurer is You Android"; release process

- 83 desktop commits merged (APK from `dd3bb32`; tag `v0.0.2` on docs-only commit `0e187af` so the
  changelog exists at the tag), 3,730,717 bytes, SHA-256 `bff98aad…`, versionCode 2. Headline: the
  **retro** effect — kinds 0–1 reference scenes, kind 2 the Tambry cinematic.
  `src/retro_gallery.c` was the largest source addition (2,271 lines).
- **Trap recorded:** a new `src/` file from l-space must be added to `GLUQLO_SOURCES` by hand —
  l-space builds from the Makefile, so the merge brings the file but not the Android build entry;
  the retro symbols would have been undefined at link time.
- **Release process written down** (android README §Cutting a release): eight steps from dry-run
  merge to proving published bytes equal built bytes, with the traps that actually bit — silently
  restored desktop-only files, stale `GLUQLO_SOURCES`, the orphan-bytes APK, `[skip ci]` on an
  Android tag. Mechanical verification lives in `dev/android/check_apk.sh` (read-only, exits
  non-zero). Prose goes stale; a script that fails loudly does not.
- **`refs/heads/android`, not `android`** — the repo has an `android/` directory, so the bare name
  is ambiguous to git. All documented commands use the qualified ref.
- **retro:2 refined over many passes** (net result): straight vertical cobble road tracked in
  depth; 320×200 indexed framebuffer, 64-colour palette, 2×2 dither, nearest-neighbour stretch;
  six beats over 90 s narrated to "you"; props pop in fully formed at the horizon
  (`CINE_POP_Y = 8`), buildings a row above trees, never overlapping; three tree and three
  building styles; creek, plank bridge, bee, worm, black cat, apple tree; hero stops off-road to
  face the villager (door depth fixed so nobody stands on a roof); live compass needle; verb
  buttons as text in a two-column grid; 5×7 bitmap font with proper descenders; no black fade —
  it cuts in like a game booting; date line and birds suppressed for framed kinds only.
- **retro:3 The Crossroads Outside Elvenwood**: same framebuffer turned sideways — road across
  the screen, camera pans in world x. Rain-soaked dusk, six beats: bandit, drawn sword, three
  strides into the treeline, the cracked pocket watch showing the current local time, the walk
  to Elvenwood. New sprites (woman, bandit, horse carcass, dead birch, cart wreck, watch, finger
  post); palette grew to 128 with wet-evening roles appended so kind 2's rows never move.

### 2026-12-16 — v0.0.1-android-preview; hardware verification

- **Android line restarts at 0.0.1** (supersedes the deleted `v1.1.5-android` prerelease); tag
  matches the APK's `versionName`. Phase 1+2: whole scene fullscreen through statically linked
  SDL3/SDL3_ttf in `libmain.so`, fonts from the APK, **localized long dates** via JNI
  (`java.text.DateFormatSymbols` + `android.graphics.Paint` glyph fallback — the NDK has no Pango
  and bionic no locale switching). Latin locales keep the bundled-font path, pixel-identical to
  desktop; unsupported scripts fall back to the numeric date.
- **Verified on hardware** (phone + tablet, the released artifact itself, SHA-256 `a6013ca7…`):
  rotation both ways, non-Latin localized date, back-button cleanup, launcher icon. Remaining
  unknowns: fonts missing a script, API 21–22, Android TV, other ABIs, endurance.
- Desktop v1.1.5: macOS arm64 build passed; Intel dropped (§14.3).

### 2026-12-15 — the fractal split

- Fractals moved out of the demoscene into their own effect with their own kind numbers (0–55);
  the demoscene renumbered to 0–57 with the line-art gallery at 32–57. Kind numbers in older
  changelog entries refer to the pre-split numbering.

### 2026-12-14 and earlier (summarised)

- **Stair walker (hill 300)** built over many iterations: stick figure → solid silhouette, 20-hat
  set, blade hands, desert boots, collar and yoke, longer coat; sun from splatter field to steady
  halo; per-occurrence stair colour (never pink). A NaN in the hat dome that drew a black streak
  was fixed.
- **Demoscene** grew 32 → 72 kinds (pre-split numbering); **Life** 20 → 22 with gun seeds;
  **rare sky and hill** each reached 311 kinds.
- **Clock/date**: Chakra Petch Bold chosen; locale-aware text and multilingual fallback; a card
  shadow tried and removed.
- **Ships**: polygon designs, nine weapons, fleet/dogfight/flyby battles. **Weather**: the
  season/weather schedule, rain and snow never overlapping, alien weather always falling down.
- **Scheduling**: groups, priorities, accept predicates, `-effect` and `-seed`.