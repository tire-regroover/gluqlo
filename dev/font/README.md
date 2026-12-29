# L-Space Cine 5x7 — the retro scenes' font

The hand-placed 5×7 pixel face used by every retro/cinematic scene in Gluqlo
L-Space (the Faery Tale parchment bar, the Batman '89 panel, the intruder-alert
console). This directory is the font's complete work area: design tables, the
TrueType generator, and proof captures.

## Layout

    dev/font/
      src/
        cine_font_5x7.inc    ASCII 32–126, the original face (95 glyphs) — TEST ORACLE
        cine_font_acc.inc    26 French accent glyphs, appended after ASCII — TEST ORACLE
      tools/
        gen_cine_ttf.py      bitmap tables -> assets/LSpaceCine5x7.ttf
        embed_cine_ttf.py    assets/LSpaceCine5x7.ttf -> src/cine_ttf_data.inc
        verify_ttf_pixels.py independent FreeType proof vs the tables
      proofs/
        cine_ttf_proof.png   TTF rendered beside the in-scene bitmap
        cine_ttf_accents.png accent glyph sheet

The shipped font is `assets/LSpaceCine5x7.ttf`, and its bytes are EMBEDDED in
the binary as `src/cine_ttf_data.inc` — the scenes open it from memory, so
there is no runtime file dependency. `make install` still installs the TTF to
`/usr/share/gluqlo/LSpaceCine5x7.ttf` as a usable system font.

## How the format works

Both `.inc` files are C arrays. Since 2026-12-27 they are the **test oracle**:
only `dev/tools/test_cine_ttf.cpp` includes them, comparing every glyph of the
embedded font against them (`make test`). The runtime draws from the font.

- **7 bytes per glyph**, one per row, top to bottom.
- Low 5 bits are the columns; `0x10` = leftmost pixel, `0x01` = rightmost.
- ASCII block: index = codepoint − 32, in codepoint order. The comment after
  each glyph names the character (`// A`, `// space`, `// backslash`).
- Accent block: indexed via `cine_acc_code[]` (Unicode codepoints, same order
  as `cine_font_acc[]`). The comment starts with the character itself (`// é`).
  `cine_acc_index(cp)` resolves a codepoint to a glyph; ASCII passes through.

Design rules learned the hard way:

- **Never move an existing glyph.** Accents were *appended* after the ASCII
  block so every old index stays valid.
- Lowercase accents compress the base letter into rows 2–6 and put the accent
  on rows 0–1. Uppercase accents use the classic Amiga squashed-letter trick.
- The lowercase **`g` needs a descender tail** drawn below the 7-row cell
  (row 7, pattern `0x0E`). The renderer adds it explicitly — search for
  `cine_glyph_span('g'` in `src/retro_gallery.c`. This was a deliberate design
  fix ("we nailed the g"); keep it in any future renderer.
- `ç` shares its bottom row with the cedilla stub; `Œ`/`œ` are ligatures drawn
  in the same 5-wide cell; `«`/`»` are 3-wide chevrons.

## How the scenes render it (today)

**The embedded TTF is the only font** (since 2026-12-27). `render_retro_gallery()`
calls `cine_select_face()`, which opens the embedded bytes (`cine_ttf_data.inc`)
via `TTF_OpenFontIO` once at **7 pt / an explicit 72 dpi with
`TTF_HINTING_NONE`** — the pixel-exact recipe: 100 font units per bitmap pixel,
so one font pixel rasterizes to exactly one screen pixel. The explicit DPI
matters: `TTF_OpenFont` alone can inherit a display-scale-dependent DPI on a
real desktop and rasterize off-grid (this mangled text on Wayland once).

Each glyph is rendered once with `TTF_RenderGlyph_Blended`, which returns a
**full-cell surface** — the glyph already at its cell position, blank padding
around it. Surface row y IS cell row y; the bytes are thresholded at half alpha
and cached (`cine_ttf_face_rows`). An off-grid guard rejects ink outside the
5×7 cell (draws '?' instead of shifted rows). The `g`'s baked-in tail row is
not copied — the cell stays 7 rows and the two text bars draw the tail
themselves, exactly as before. The whole text/wrap/typing pipeline runs
unchanged on the cached rows.

There is no runtime fallback and no path search: the font cannot be missing.
SDL_ttf must be initialized (the app does it at startup; `cine_select_face`
checks `TTF_WasInit`, and the offscreen harnesses call `TTF_Init`).

Glyphs still land in the 320×200 scene framebuffer — one `cine_put` per lit
pixel, palette colours, no scaling, no antialiasing — stretched over the window
with nearest-neighbour, so pixels stay hard squares at any size.

Text is UTF-8: `cine_char()`/`cine_decode()` turn bytes into codepoints, so
accents type out and word-wrap as single characters in all three text bars.

**Proof:** `make test` runs `dev/tools/test_cine_ttf.cpp` — all 121 glyphs
byte-identical to the tables in-process. All seven text-bearing retro kinds
capture pixel-identical TTF-vs-tables (English and French), and a live alert
under Xvfb matches. `dev/font/tools/verify_ttf_pixels.py` remains the
independent FreeType-side proof.

## The TrueType font

- **Family:** `L-Space Cine 5x7` · **Style:** Regular ·
  **PostScript name:** `LSpaceCine5x7-Regular`
- 121 characters: ASCII 32–126 + the 26 accents.
- Every lit bitmap pixel becomes one square contour (100 font units per
  pixel), so at sizes that are multiples of the pixel grid the TTF renders
  *exactly* like the in-game bitmap. At other sizes it scales as a normal font.
- Metrics: ascent 700 (7 px), descent 0, advance 600 (5 px cell + 1 px gap,
  matching `cine_adv`'s nominal grid).
- Credit and MIT license live in the font's name table.

### Regenerating

    python3 dev/font/tools/gen_cine_ttf.py [output.ttf]
    make            # regenerates src/cine_ttf_data.inc when the TTF is newer
    make test       # test_cine_ttf: every glyph vs the oracle tables

Needs `fontTools` (`pip install fonttools`). Default output is
`assets/LSpaceCine5x7.ttf`. The generator is deterministic, so a
tables-unchanged rebuild should be byte-stable apart from timestamps. The
embed step (`embed_cine_ttf.py`) runs automatically from the Makefile; run it
by hand only to inspect the header.

## Adding glyphs (e.g. a new language)

1. Append rows to `cine_font_acc.inc` (or a new `.inc` following the same
   format) — **never insert into the ASCII block**.
2. Add the codepoints to `cine_acc_code[]` in `src/retro_gallery.c` in the
   same order (the runtime cache slots) — `test_cine_ttf` checks the list
   against the oracle and fails on drift.
3. Regenerate the TTF; the generator picks up any glyph whose comment starts
   with a single character. Then `make && make test`.
4. Capture a proof (see below) and check the accents type/wrap correctly.

CJK and other large scripts will not fit this 5×7 single-byte design; that is
a different font project, not an extension of this one.

## Proof captures

The proofs in `proofs/` were rendered offscreen under Xvfb:

    Xvfb :90 -screen 0 1280x800x24 &
    DISPLAY=:90 ./gluqlo -effect retro:4 -w 1280 -h 800 -seed 7 &
    sleep 4; DISPLAY=:90 xwd -root -silent > shot.xwd
    xwdtopnm shot.xwd | pnmtopng > shot.png

French scene text: `LC_ALL=fr_FR.UTF-8` or `-lang fr`. See also
`dev/captures/batman_fr.png` and `dev/captures/alert_fr.png`.

## History

- 2026-12-27 — the TTF becomes the live font, then is EMBEDDED in the binary;
  the tables retire to test oracle. The Wayland DPI mangling is fixed by
  pinning 72 dpi; the full-cell surface placement is documented above.
- 2026-12-21 — the face hand-placed for the retro scenes; the `g` descender
  fixed ("we worked on it and nailed the g").
- 2026-12-24 — 26 French accent glyphs appended; UTF-8 decoding in all three
  text bars; TTF generated (`assets/LSpaceCine5x7.ttf`); work moved into
  `dev/font/` for handoff.