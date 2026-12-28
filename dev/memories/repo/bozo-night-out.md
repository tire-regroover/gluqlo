# retro:9 Bozo's Night Out (first draft 2026-12-28, l-space)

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