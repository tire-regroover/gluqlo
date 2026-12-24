# L-Space Cine 5x7 — the retro scenes' font

The hand-placed 5×7 pixel face used by every retro/cinematic scene in Gluqlo
L-Space (the Faery Tale parchment bar, the Batman '89 panel, the intruder-alert
console). This directory is the font's complete work area: design tables, the
TrueType generator, and proof captures.

## Layout

    dev/font/
      src/
        cine_font_5x7.inc    ASCII 32–126, the original face (95 glyphs)
        cine_font_acc.inc    26 French accent glyphs, appended after ASCII
      tools/
        gen_cine_ttf.py      bitmap tables -> assets/LSpaceCine5x7.ttf
      proofs/
        cine_ttf_proof.png   TTF rendered beside the in-scene bitmap
        cine_ttf_accents.png accent glyph sheet

The shipped font itself is `assets/LSpaceCine5x7.ttf` (installed by
`make install` to `/usr/share/gluqlo/LSpaceCine5x7.ttf`).

## How the format works

Both `.inc` files are C arrays, `#include`d directly by `src/retro_gallery.c`:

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

`src/retro_gallery.c` draws glyphs **directly from the bitmap tables** into the
320×200 scene framebuffer — one `cine_put` per lit pixel, palette colours, no
font file, no scaling, no antialiasing. The framebuffer is then stretched over
the window with nearest-neighbour, so pixels stay hard squares at any size.

Text is UTF-8: `cine_char()`/`cine_decode()` turn bytes into codepoints, so
accents type out and word-wrap as single characters in all three text bars.

**The TTF is not loaded by the game yet.** It is the same design in a
standalone, installable format. Rendering the scenes *from* the TTF is planned
(the owner wants it); the constraint is that at non-integer sizes TTF hinting
and antialiasing soften the pixels, which is unacceptable on a 1080p TV. The
safe route: rasterize the TTF at native pixel size with hinting off and feed
the result into the same glyph pipeline, keeping the bitmap tables as fallback.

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

Needs `fontTools` (`pip install fonttools`). Default output is
`assets/LSpaceCine5x7.ttf`. After regenerating, eyeball `proofs/` or render a
sample sheet; the generator is deterministic, so a tables-unchanged rebuild
should be byte-stable apart from timestamps.

## Adding glyphs (e.g. a new language)

1. Append rows to `cine_font_acc.inc` (or a new `.inc` following the same
   format) — **never insert into the ASCII block**.
2. Add the codepoints to `cine_acc_code[]` in the same order.
3. If the renderer needs a new include, add it beside the existing two in
   `src/retro_gallery.c`.
4. Regenerate the TTF; the generator picks up any glyph whose comment starts
   with a single character.
5. Capture a proof (see below) and check the accents type/wrap correctly.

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

- 2026-12-21 — the face hand-placed for the retro scenes; the `g` descender
  fixed ("we worked on it and nailed the g").
- 2026-12-24 — 26 French accent glyphs appended; UTF-8 decoding in all three
  text bars; TTF generated (`assets/LSpaceCine5x7.ttf`); work moved into
  `dev/font/` for handoff.