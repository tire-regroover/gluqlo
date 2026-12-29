// Probe: include retro_gallery.c to reach its statics, measure every
// narration message against the bz_bar_labelled wrap budget.
#include "../../src/retro_gallery.c"
#include <cstdio>
#include <cstring>

static int measure(const char *msg, int max_w, int max_lines, int *lines_out, int *dropped) {
  int cps[512];
  int len = cine_decode(msg, cps, 512);
  int wrap_at[8];
  int lines = 1, at = 0;
  while (at < len && lines < max_lines) {
    int end = at, w = 0;
    while (end < len && w + cine_adv_cp(cps[end]) - 1 <= max_w) w += cine_adv_cp(cps[end++]);
    if (end < len) {
      int sp = end;
      while (sp > at && cps[sp - 1] != ' ') sp--;
      if (sp > at + 1) end = sp;
    }
    wrap_at[lines - 1] = end;
    at = end;
    while (at < len && cps[at] == ' ') at++;
    lines++;
  }
  wrap_at[lines - 1] = len;
  // The DRAW loop only renders `lines` rows; when the wrap loop hit the
  // cap with text left, everything past wrap_at[lines-2] is lost.
  int drawn = (lines == max_lines && at < len) ? wrap_at[lines - 2] : wrap_at[lines - 1];
  *lines_out = lines;
  *dropped = len - drawn;
  return len;
}

int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  if (!TTF_Init()) return 1;
  cine_select_face();
  cine_build_palette();
  // tally widths as drawn
  const char *msgs[] = {
    "Discharged at last. Reg folds into the back of a yellow cab outside the hospital. The driver asks where to. Reg says north, which is not a destination, and the driver, who has heard worse, starts the meter.",
    "The cabbie says the elephant on the roof is extra. Reg says there is no elephant. The cabbie says there is now, and adds two pounds. Reg decides not to look up.",
    "They pass the same chip shop twice. Reg knows because the elephant waves at it both times. The cabbie takes the long way, which is the only way he knows.",
    "The radio plays a song about going home. Reg hums the wrong words with great feeling. The elephant, a captive audience, says nothing, which is the correct review.",
    "North turns out to be home, the way it always does when you stop arguing with the driver. The cab pulls up. The meter stops. The elephant hops down off the roof and ambles off without a word, discreet to the last.",
    "A bloke from the doorway says something about Reg's cap. Reg, who has eaten chicken and kimchi and is at peace with the world, takes off the cap and hands it to him, politely, and then puts him on the pavement.",
    "The birds arrive the way they do in the pictures, circling the bloke's head, tweeting the national anthem of being knocked out. Reg did not know he could do that. Neither, frankly, did the bloke.",
    "Reg puts the cap back on, nods at the birds like colleagues, and goes in. The birds have stopped. They sit in the air, quiet, the way they do when it is over. The light in the top window goes off. Someone who waited up has decided he is home, and is right.",
  };
  // Full-width narration: how many rows does each message need?
  printf("-- full-width (max_w=%d): rows needed per beat --\n", CINE_W - 12);
  for (int i = 0; i < 8; i++) {
    int lines, dropped;
    int len = measure(msgs[i], CINE_W - 12, 8, &lines, &dropped);
    printf("beat %d: len=%d needs=%d rows\n", i, len, lines);
  }
  // Kind 9 messages too (same bar).
  const char *msgs9[] = {
    "Reg said one pint. That was four pints ago. The fruit machine keeps winking at him. Time for home.",
    "The street is a ship's deck. Reg tacks port to starboard past Gibbo's Joint. Every pedestrian is a buoy he nearly hits.",
    "In the park a pink elephant falls into step beside him. Reg is not surprised. He has seen worse on a number 38 bus.",
    "A pedestrian steps out of nowhere. Reg cannot stop; neither can he. The stars that burst are the only ones he sees all night.",
    "Reg wakes in a clean bed with a drip and a banner. Two pints left on the meter. The nurse says he was singing. He does not remember.",
  };
  printf("\n-- kind 9, full width --\n");
  for (int i = 0; i < 5; i++) {
    int lines, dropped;
    int len = measure(msgs9[i], CINE_W - 12, 8, &lines, &dropped);
    printf("beat %d: len=%d needs=%d rows\n", i, len, lines);
  }
  // French: same pagination must cover every character.
#include "fr_msgs.inc"
  printf("\n-- French, full width, pages of 4 rows --\n");
  for (int i = 0; i < (int)(sizeof fr_msgs / sizeof fr_msgs[0]); i++) {
    int lines, dropped;
    int len = measure(fr_msgs[i], CINE_W - 12, 16, &lines, &dropped);
    int pages = (lines + 3) / 4;
    // last page must end at len (no drop) and fit the beat (<= 20 s incl holds)
    double total = len / 24.0 + 2.0 * (pages - 1);
    printf("fr %2d: len=%d rows=%d pages=%d total=%.1fs %s\n",
           i, len, lines, pages, total, dropped ? "DROPS!" : "ok");
  }
  return 0;
}
