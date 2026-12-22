## 12. Typography and the clock

### 12.1 Digits

`get_digit_glyph_texture()`, `get_digit_pair_gap()`, `blit_digits()`: each glyph is measured for its
alpha-weighted centre of mass, average sidebearings and a 64-bin vertical edge profile. Single
digits are optically centred; pairs are kerned against `"00"`.

### 12.2 Date

`render_localized_date()`, `resolve_date_font_path()`. The date uses the system `LC_TIME` locale
for weekday and month names. Routing:

1. If the bundled Audiowide covers every character (`date_font_covers_text()` — glyph coverage, not
   `TTF_GetGlyphScript()`, which returns the same value for Latin and CJK in this SDL_ttf), the date
   is drawn with SDL_ttf straight from the file, with the font's own kerning.
2. Otherwise PangoCairo with Fontconfig fallback renders it — this is how non-Latin scripts appear.
   The font file is registered with Fontconfig at startup (`register_date_font_for_pango()`).
3. If neither path renders, the clock shows `YYYY · MM · DD`
   (`render_date_surface_with_spacing()`).

`GLUQLO_DATE_FONT` overrides the font. A dark, slightly transparent outline
(`date_outline_surface()`) is baked around the finished surface so it stays readable over a bright
sky; applied at one point in `render_clock()`, it does not affect font loading or routing.

### 12.3 Preview captures

Font previews are in `dev/captures/` (`date_font_choices.png`, `date_font_more_options.png`,
`date_font_more_options_chakra_bold.png`, `date_font_languages.png`, `date_style_iso_preview.png`).
The nine full-screen captures are in `assets/` and shown in §1.