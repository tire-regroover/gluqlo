## gluqlo v1.1.5 "Audiowide"

Builds: Linux x86_64, Steam Deck x86_64, Windows x86_64, macOS arm64. The macOS job runs
last and cannot block the release; the arm64 build passed and its package is in this
release. The Intel (macos-x86_64) job was removed right after this release: Homebrew no
longer supports macOS Intel, and GitHub drops the Intel runners in 2027.

### Date

- **New date font.** Audiowide replaces Chakra Petch Bold as the primary date face.
  Chakra Petch remains bundled as the fallback. Both fonts and their OFL licences ship in
  every package.
- **Default spacing.** The date is drawn with SDL_ttf straight from the bundled font file,
  using the font's own kerning. The custom per-pair tracking and the extra letter-spacing
  are gone, so "Tuesday" no longer looks uneven.
- **Larger date.** The date is drawn at `scaled / 13.0`, up from `scaled / 16.0`.
- **Outline.** A dark, slightly transparent outline is baked around the date glyphs so the
  text stays readable over a bright sky.
- **Non-Latin locales fixed.** Script routing now tests glyph coverage instead of
  `TTF_GetGlyphScript()`, which reports Latin and CJK alike in this SDL_ttf build. Japanese,
  Tibetan and other locales fall back to PangoCairo and Fontconfig as intended.

### Conway's Game of Life

- Rule kinds use finer cells (grid up to 256 a side), 280 ms generations, a one-pixel gap
  between cells and a short fade-out for dying cells. Seeds are unchanged.
- Eleven of the 30 rule kinds start from a curated pattern chosen and checked by
  `dev/tools/life_rule_starts.py`; each is stretched to fill the grid.
- **New kinds 86–96:** tiled copies of those 11 rule kinds, appended so no existing kind
  number moves. Life now has 97 kinds (0–96).

### Other

- `-sweep SECONDS` with `-effect NAME` shows each kind of an effect in turn.
- The four background flocks of ten birds are now documented.
- Three 180p and four 1080p previews; `preview.png` and the docs show Life, Japanese,
  French and Tibetan dates.
- Documentation revised throughout; `README.md` no longer states kind counts.

### Not verified

- Nothing was run on a real screen; all captures are from the virtual display.
- The stretched and tiled Life starts were checked as still frames, and their survival was
  measured on a 96-cell torus with a single copy, not the on-screen layout.

The packaging change did run in CI for this release: every package carries Audiowide and
both font licences, and the macOS arm64 package built and shipped.
