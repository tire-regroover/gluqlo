# Fish rework design (owner-approved direction 2026-12-31, NOT yet built)

PARKED until the owner says open the file. This is the agreed design when he does.
A human can pick this up cold — everything needed is here and in the code.

## Why (the owner's critique, in his words)
- His old JS (`dev/reference/fishbounce.html`, from his youth) looks BETTER than the
  AI fish pass, even though it's "just me not being great at math."
- It had TWO fish, mechanics EXACTLY the same. The dopefish is just bigger and a
  two-frame animated GIF. Character lives in the ASSET, not the code.
- Movement-wise: just moving a static image around. The body doesn't deform.
- The AI stuff "looks too generated": everything evenly considered, no hierarchy of
  attention, no hesitation. The fix is deliberate neglect — one thing done honestly,
  the rest cheap/static. Leave rough edges that are decisions.
- The soul is the IRREGULAR speeding up and slowing down (like a creature deciding),
  not fixed-frequency sines (a metronome). "Maybe you overthink it."

## The design
- Object-oriented. A BASE class `Fish` (owner typo "bass class" — embraced).
  - `position(t)` = ONE shared glide: cruise + irregular speed wander, never
    stalls/reverses/jumps. Closed-form pure function of t, O(1), harness-friendly
    (no stored state, deterministic — the offscreen harness and -effect keep working).
  - `draw(t)` = static image moved. Override only for the GIF frame flip.
- Species = thin overrides: a row of PARAMS (speed, wobble amount, lane drift,
  burstiness, scale, id) + the picture. Behavior CHANGES between fish but as DATA,
  not code: one glide function with a `burstiness` dial (0 = lazy cruise, up =
  irregular quickenings). Sardine quick/tight, dopefish slow/lazy/2-frame, rockfish
  speed~0 hover. NO per-species motion functions.
- New species = new row of numbers + new picture, never a new algorithm.

## Current state of the code (what to refactor)
- `src/fish_gallery.c` has SIX free motion helpers (~line 468-582):
  `swim_effort/effort_integral/swim_distance/swim_beat` (burst-and-coast),
  `glide_distance/glide_beat/glide_lane` (lazy cruise), `hover_dart`, `squid_jet`.
  Each scene wires its own constants at the call site — species is a call site, not a thing.
- `glide_distance` wobble = two FIXED sines (the metronome problem). Speed stays in
  [0.7,1.3]x v smoothly forever. This is the part to make irregular.
- The closed-form integral approach is GOOD (continuous across cycles, no drift) — keep it.
  The OO is about WHERE the code lives, not about adding mutable object state.

## Aesthetic laws that apply (see user-preferences.md, retro-effect.md)
- No audio ever. Rhythm is the score.
- Cold/real ocean, nothing Disney — except the one deliberate whimsy (kind 22, Dave the Diver).
- Pixel-exact means verified: build, capture, compare, test — then claim.
- The owner runs ./gluqlo directly on Wayland. Don't offer make install.