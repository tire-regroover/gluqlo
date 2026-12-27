// The retro scenes' TTF face must rasterize byte-identical to the compiled
// bitmap tables: every ASCII glyph and every French accent. The probe
// includes the retro source to reach its static face machinery, and links
// the rest of the objects (gluqlo.o with main renamed) for the globals.
#include "../../src/gluqlo.h"
#include "../../src/scene_gallery.h"
#include <stdio.h>
#include "../../src/retro_gallery.c"

int main(void) {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  if (!TTF_Init()) return 1;
  cine_select_face();
  if (cine_face != &CINE_FACE_TTF) {
    // No font file / no SDL_ttf in this environment: the tables are the
    // face, which is the supported fallback, not a failure.
    printf("cine ttf: font unavailable, bitmap fallback active (ok)\n");
    TTF_Quit(); SDL_Quit();
    return 0;
  }
  int bad = 0, checked = 0;
  for (int cp = 32; cp <= 126; cp++) {
    checked++;
    if (memcmp(cine_ttf_face_rows(cp), cine_default_rows(cp), 7)) {
      bad++;
      printf("cine ttf MISMATCH U+%04X '%c'\n", cp, cp);
    }
  }
  for (size_t i = 0; i < CINE_ACC_COUNT; i++) {
    int cp = cine_acc_code[i];
    checked++;
    if (memcmp(cine_ttf_face_rows(cp), cine_default_rows(cp), 7)) {
      bad++;
      printf("cine ttf MISMATCH U+%04X\n", cp);
    }
  }
  printf("cine ttf: %d glyphs checked, %d mismatches\n", checked, bad);
  TTF_CloseFont(cine_ttf_font);
  cine_ttf_font = NULL;

  // The desktop-failure guard: an off-grid DPI (display scaling) must demote
  // the face to the tables, never draw shifted rows. Force 90 dpi, reset the
  // cache, and confirm every glyph still comes out exactly the table bytes.
  const char *path = cine_font_path();
  if (path) {
    cine_ttf_font = TTF_OpenFont(path, 7.0f);
    if (cine_ttf_font) {
      TTF_SetFontHinting(cine_ttf_font, TTF_HINTING_NONE);
      TTF_SetFontSizeDPI(cine_ttf_font, 7.0f, 90, 90);  // off-grid on purpose
      cine_ttf_failed = false;
      memset(cine_ttf_done, 0, sizeof(cine_ttf_done));
      cine_face = &CINE_FACE_TTF;
      int guard_bad = 0;
      for (int cp = 32; cp <= 126; cp++)
        if (memcmp(cine_ttf_face_rows(cp), cine_default_rows(cp), 7)) guard_bad++;
      printf("cine ttf guard: off-grid demoted=%d, mismatches after demotion=%d\n",
             (int)cine_ttf_failed, guard_bad);
      if (!cine_ttf_failed || guard_bad) bad++;
      TTF_CloseFont(cine_ttf_font);
    }
  }
  TTF_Quit(); SDL_Quit();
  return bad ? 1 : 0;
}
