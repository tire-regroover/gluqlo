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