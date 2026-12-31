# Retro kind 12: Pipe Dream (2026-12-31, l-space)

## Current state (SETTLED)
- Assembly Line / Lucasfilm Games 1989 puzzle, played to a win. 10x7 board
  (PD_CELL=16, BX=8 BY=24), side panel x176 (NEXT queue 5 slots, score, level, flow
  meter), amber tap west of (0,3), red drain east of (9,3).
- 16-piece SCRIPTED route `pd_path[]`, verified connected (entry = opposite of previous
  exit; exits match next cell direction). No-glitch rule honoured.
- Timing: place i at 12+i*3.4s; ooze enters cell i at 26+i*3.4 (4 cells behind cursor);
  drain full ~80.4s; LEVEL COMPLETE requester at 81s, bonus tallies 4s. Tension beat
  44-47s: wrong piece flashes in queue slot 0, cursor pulls back (pure theatre).
- NO narration, NO bottom bar — the game fills the screen to the bottom edge, side panel
  full height. (Owner removed both; the game speaks for itself.)
- Palette CP_PD_* appended after CP_PEL_* (21 roles). Pieces = 4-bit masks N1 E2 S4 W8.
- Counts: RETRO_KIND_COUNT 13, RETRO_GALLERY_KIND_COUNT 13, durations[] +90000.

## OWED REWORK (owner asked, NOT done — parked behind release/Life work)
- "Make it actual Pipe Dream": RANDOMIZED levels (from the seed), a player who makes
  MISTAKES but gets there in the end. Currently it's a fixed scripted route with one
  scripted hesitation — not a real game. The original is NOT open source (commercial);
  reimplement the mechanics faithfully (random piece queue, ooze pressure, min length),
  as the other homages do. Credit: The Assembly Line, published by Lucasfilm Games.

## Gotchas hit (so a human doesn't re-hit them)
- Local `double time` shadows time() — sample the wall clock BEFORE the shadow.
- Splicing tables: keep the typedef WITH the table (a splice once cut PdStep).
- Em dash U+2014 is NOT in the 5x7 font -> renders '?'. Use ASCII '-' in narration.

## Narrator wrap (applies to ALL retro bars)
- GOLD STANDARD = jm_batman_bar wrap_at[] pattern: pixel-width, back up to the last
  space, cine_decode/cine_adv_cp/cine_glyph_cp. Used by tambry, jm, bozo (16-line paged),
  intruder, pelham cab caption, pd. pel_text is now cine_text_utf8 (was a byte loop
  that mangled the French date to "d??c").