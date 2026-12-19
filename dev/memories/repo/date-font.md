- Date font must be drawn from the bundled FILE with SDL_ttf, never via a fontconfig/Pango family lookup: a family
  lookup silently substitutes a system sans (DejaVu/Noto) and the user sees the wrong face. Verify with
  `strace -e trace=openat` that `assets/Audiowide-Regular.ttf` is the file opened.
- `TTF_GetGlyphScript()` returns 0 for BOTH Latin and CJK in this SDL_ttf (3.2.2), so it cannot route scripts.
  Use `TTF_FontHasGlyph()` coverage instead (`date_font_covers_text()`).
- Non-Latin locales fall back to PangoCairo; the font file is registered with `register_date_font_for_pango()`.
  Numeric `YYYY · MM · DD` is only the last resort.
- To test locales here: `sudo -n locale-gen ja_JP.UTF-8 bo_CN.utf8` (plain locale-gen fails, no root).
  Obscure ones that generated OK: am_ET, ka_GE, hy_AM, si_LK, my_MM, km_KH, lo_LA, bo_CN.
- Date size: `date_font_size = (is_horizontal ? scaled_h : scaled_w) / 13.0` (was /16.0).
- The bundled date font broke twice after the user asked that it not break. Do not touch the date render path unless
  asked, and always confirm which file the binary opens before pushing.
