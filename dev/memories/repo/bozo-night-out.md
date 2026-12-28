# retro:9 Bozo's Night Out + retro:10 The Taxi Home (first drafts 2026-12-28, l-space)

## Kind 10: The Taxi Home (sequel, added 2026-12-28)
- Reg in the back of a black cab; the night scrolls past the window. FARE meter header
  (PLAYER 1, fare fixed per beat 3/9/15/21/27, lit lamps). Five beats/90 s: pulling away,
  high street (chip shops), river bridge (towers+cable+moon), bus stop (elephant waits for
  the number 38, waves; driver sees nobody), home (top window lit, someone waited up).
- Window scenery clipped to x20..300 y44..96 via cine_clip_y0; road drawn AFTER scenery
  (tx_road) so elephant/house sit on the far pavement, road in front, nothing overlaps.
- Elephant/house slide in via smooth_step over the beat's first 4 s then hold mid-window
  (fmod wrap put them off-screen — don't wrap the hero props).
- bz_bar_labelled() takes the tally label (PINTS / FARE); bz_bar wraps it for kind 9.
- FR narration for all 5 beats in fr.po. Proof: dev/captures/bozo-taxi/all-beats.png.
- RETRO_BOZO_TAXI=10, RETRO_KIND_COUNT=11, RETRO_GALLERY_KIND_COUNT=11, 90000 duration.

## Kind 9: Bozo's Night Out

- ORIGINAL homage "in the spirit of" the 1984 Taskset C64 game — NOT a copy.
  USER DECISION: the hero is **Reg**, not Bozo. Dry, fond narration; no audio ever.
- True VIC-II palette appended AFTER kind 8's palette block (CP_C64_*), so no
  earlier kind's colour rows ever move. Shared 320x200 cine framebuffer.
- Five beats over 90 s (loops): pub interior + winking fruit machine (0-18),
  stagger home past Gibbo's Joint (18-40), park + pink elephant only Reg sees
  (40-62), collision + circling stars (62-74), hospital GET WELL SOON + drip,
  pint meter resets to 2 (74-90). Beer-mug meter header: PLAYER 1, pint count
  FIXED per beat (5/17/45/40/2), 4 rows x 40 mugs, 4 per pint. Narration typed
  in bottom bar.
- SPACING PASS (63e834f, owner rules): NOTHING overlaps — the original game
  overlapped sprites/text, ours must not. Boots move with the legs; mug grid
  inside the 34-row band clear of PLAYER 1; elephant trunk segments overlap a
  row; Reg/NPC lanes apart; stars circle ABOVE the fallen; hospital rails
  behind Reg; pub sign panel 18 rows for two lines + gap.
- Preview GIFs (user shows these off): dev/captures/bozo-beats/shot2-stagger.gif,
  shot3-elephant.gif, shot4-collision.gif. Regenerate: loop draw_retro.sh over
  phases, PIL quantize(64) + save_all duration=500.
- Normally scheduled (retro_accept only excludes the alert family 5-8).
  Explicit 90000 entry in retro_kind_duration_ms(). RETRO_NEW_KINDS=9 until
  the next release ships, then move to 10.
- Narration i18n'd; French in translations/fr.po ("Retro: Bozo's Night Out"
  section). In-scene pixel signs GIBBO'S / GET WELL SOON stay English (game UI).
- Reference screenshots + animation GIFs: dev/captures/bozo/.
  Render proof per beat: dev/captures/bozo-beats/ (draw_retro.sh 9 9 PHASE).
- First draft status: all beats render, tests green. Possible later passes:
  sprite detail vs reference, elephant gait, pub crowd, title card.