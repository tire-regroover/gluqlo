// The embedded L-Space Cine 5x7 font must rasterize byte-identical to the
// original bitmap tables (dev/font/src, kept as the test oracle). Every
// ASCII glyph and every French accent is checked in-process through the
// same code path the scenes use. A regenerated font that drifts fails here.
#include "../../src/gluqlo.h"
#include "../../src/scene_gallery.h"
#include <stdio.h>
// The retro source for its static face machinery, then the oracle tables
// under renamed symbols so they can sit beside the runtime's own list.
#include "../../src/retro_gallery.c"
constexpr int RUNTIME_ACC_COUNT = CINE_ACC_COUNT;
#define cine_font oracle_cine_font
#define cine_font_acc oracle_cine_font_acc
#define cine_acc_code oracle_cine_acc_code
// Undef the runtime's CINE_ACC_COUNT so the oracle header can define its
// own without a redefinition warning; after the include, drop theirs and
// restore the runtime's below.
#undef CINE_ACC_COUNT
#include "../../dev/font/src/cine_font_5x7.inc"
#include "../../dev/font/src/cine_font_acc.inc"
#undef CINE_ACC_COUNT
#undef cine_font
#undef cine_font_acc
#undef cine_acc_code
constexpr int ORACLE_ACC_COUNT = sizeof(oracle_cine_acc_code) / sizeof(oracle_cine_acc_code[0]);
#define CINE_ACC_COUNT RUNTIME_ACC_COUNT

static const Uint8 *oracle_rows(int cp) {
  for (size_t i = 0; i < ORACLE_ACC_COUNT; i++)
    if (oracle_cine_acc_code[i] == cp) return oracle_cine_font_acc[i];
  if (cp < 32 || cp > 126) cp = '?';
  return oracle_cine_font[cp - 32];
}

int main(void) {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  if (!TTF_Init()) return 1;
  cine_select_face();
  if (!cine_ttf_font) {
    printf("cine ttf: embedded font failed to open\n");
    return 1;
  }
  // The runtime accent list must match the oracle's, in order.
  int bad = 0;
  if (CINE_ACC_COUNT != ORACLE_ACC_COUNT) {
    printf("cine ttf: accent count drift (%zu vs %zu)\n",
           (size_t)CINE_ACC_COUNT, (size_t)ORACLE_ACC_COUNT);
    bad++;
  } else {
    for (size_t i = 0; i < ORACLE_ACC_COUNT; i++)
      if (cine_acc_code[i] != oracle_cine_acc_code[i]) {
        printf("cine ttf: accent list drift at %zu\n", i);
        bad++;
      }
  }
  int checked = 0;
  for (int cp = 32; cp <= 126; cp++) {
    checked++;
    const Uint8 *r = cine_ttf_face_rows(cp);
    if (!r || memcmp(r, oracle_rows(cp), 7)) {
      bad++;
      printf("cine ttf MISMATCH U+%04X '%c'\n", cp, cp);
    }
  }
  for (size_t i = 0; i < ORACLE_ACC_COUNT; i++) {
    int cp = oracle_cine_acc_code[i];
    checked++;
    const Uint8 *r = cine_ttf_face_rows(cp);
    if (!r || memcmp(r, oracle_rows(cp), 7)) {
      bad++;
      printf("cine ttf MISMATCH U+%04X\n", cp);
    }
  }
  printf("cine ttf: %d glyphs checked, %d mismatches\n", checked, bad);
  TTF_CloseFont(cine_ttf_font);
  TTF_Quit(); SDL_Quit();
  return bad ? 1 : 0;
}
