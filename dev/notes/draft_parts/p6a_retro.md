## 6a. Retro game scenes

_Retro: 5 kinds (0–4)._

Whole-screen homages to classic games, one scene per kind, in `src/retro_gallery.c`. Each kind
carries its own scripted length (`retro_kind_duration_ms()`); kinds without an entry get 90 s. New
scenes append at the end so existing numbers never move.

**Kinds 0–1** are reference scenes in the older Amiga EHB-palette style, kept as a base and likely
to be removed eventually.

**Kind 2 onward** is the going-forward style, drawn the way an Amiga game actually drew its screen:

- A CPU-side 320×200 framebuffer of indexed palette colours (64 entries matched to the real game's
  screenshots), uploaded each frame and stretched with nearest-neighbour scaling.
- Shading is 2×2 dithering between two palette entries — no gradients, no anti-aliasing.
- Sprites are small front-view pixel maps with thick dark outlines.
- Props appear fully formed on the horizon, no fade; buildings reach a row or two higher than trees.
- The bottom bar is laid out like the reference screens: parchment text panel (stat line
  Brv/Lck/Knd/Vit/Wlth), a two-column grid of blue and green verb buttons, and the current date on
  the dark stone at the right, without the year, on two centred lines.
- All bar text is set in the original hand-placed 5×7 bitmap font, kept verbatim in
  `dev/tools/cine_font_5x7.inc` — quirks included, down to the descender tail drawn below the `g`.
  Letters are spaced by inked width + 1 px (spaces 4 px); messages wrap by pixel width. No typeface
  is loaded, so the app and the offscreen harnesses render identically.
- The narration speaks to the player as "you".

While a framed cinematic (kind 2 or 3) shows, the clock cards stay but the date line hides and bird
flocks stay off screen; the open-world reference kinds keep both. Kind 4 keeps the same framebuffer
but brings its own UI (see its table entry).