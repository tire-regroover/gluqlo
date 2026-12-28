# retro:2 prop/continuity rules — apply to EVERY scrolling scene (user, 2026-12-28)

User: "we already did all this in retro 2 and should have saved the memories but i
guess we didn't" and "things don't just flash out of existence i don't know if you
know that". These rules were learned in retro:2/3 and MUST carry to retro:10 and
any future scrolling/cinematic scene. Do not relearn them the hard way.

1. PROPS SLIDE OFF THE BOTTOM. A scrolling prop (lamp post, building, tree) is
   culled only when its WHOLE silhouette has passed the play-area bottom — never
   popped out mid-screen at a kerb/horizon line. (retro:10 poles were popping out
   at CINE_PLAY_H; fixed e9a6ae6 to cull at feet >= bottom + height.)
2. PROPS POP IN FULLY FORMED. A prop appears only when its whole silhouette fits
   below the sky/header line — a half-hidden head reads as "teeth" on the top
   border (the old retro:3 glitch). retro:2 clips at CINE_POP_Y / CINE_POP_Y_T.
3. NOTHING FLASHES OUT OF EXISTENCE. Characters/objects that leave play do so by
   moving (walk off, slide off, fall down) — never by vanishing between beats.
   retro:10: the knocked-out bloke LIES on the pavement (tx_bloke_down) and STAYS
   down through the final beat; the fall plays across ~2 s (smooth_step), not a cut.
4. CONTINUITY BETWEEN KINDS. retro:10 follows retro:9 (hospital) — so the cab
   leaves a CITY (buildings, lit windows, pavements, a hospital with a red cross),
   not open grass. Match the world to where the story just was.
5. Depth-order props back-to-front by ground row so near occludes far; the two
   road sides never share the road; gaps keep same-side props from overlapping.

## Continuity pass DONE 2026-12-28 (retro:9 + retro:10, all beats audited)
- retro:10 elephant: tx_roof_elephant() helper (tx_cab's elephant param is now
  `rack` = empty rack bars). Hops off BESIDE the cab 74-76s, walks off right
  76-84s, gone before the t=90 camera cut. Beat-4 narration + fr.po updated.
- retro:10 bloke: walks in from x=330 (off right edge) to 202 over 14s; fall =
  smooth_step(16,18,st): standing tips down while fall<0.5, then tx_bloke_down
  (196,118,dy) settles the last px — ONE sprite at a time, no ghost. y=118 puts
  him flat on the pavement (old 112 floated against the night). Stays down.
- retro:10 birds: ONE tx_birds(time) helper for beats 6+7 — fly in from right
  edge staggered (smooth_step over 3s, b*0.6 delay), circle a=time*2.5+b*1.257
  r=13x4, freeze at t=128 with spin=min(time,128) SAME formula (old freeze used
  2.0/2.09/r11 -> 2 birds vanished + 3 teleported). All 5 stay, wings still.
- retro:10 ending: Reg's walk ends INSIDE the lit doorway (x=72, door 66-84),
  pauses 2s, reg_in at st>=52 kills the door light, top_off at st>=54 kills the
  top window — matches the narration. tx_street_home(time, reg_in, top_off).
- retro:10 hospital: first LEFT building (side<0,k==0) is ALWAYS the hospital
  so the red cross shows at departure regardless of seed.
- retro:9: park elephant walks off right 58-62s (smooth_step*220) before the
  cut; collision fall animates 1s (down=smooth_step(4,5,hit), standing while
  down<0.5 interpolating to the down poses, then down+stars).
- Proof: dev/captures/bozo-taxi/continuity/ + dev/captures/bozo/continuity/
  sheets at every transition. make test green, 0 warnings.
- STILL hard cuts (deliberate camera switches, masked by narration): retro:9
  pub->street->park->hospital world swaps; retro:10 t=90 road->street. The
  CHARACTERS now leave by moving before each cut; the worlds themselves cut.