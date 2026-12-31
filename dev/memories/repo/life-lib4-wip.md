# Life library expansion WIP (paused 2026-12-31, owner: "stop after the next lifes")

## DONE + committed this session
- Scheduler: life anti-clump (never back-to-back; second life roll yields to demoscene;
  compares previous ACCEPTED slot, walks back ≤64). Slot-aware kind picking end to end:
  `scheduled_visual_kind_slot(slot,seed)`, `scheduled_kind_for(spec,slot,seed)`,
  `effect_base_duration(spec,slot,seed,forced)`; tour walkers carry the slot.
- Stair walker: `stair_walk` cycle 2400000 (40 min), kind 300 REMOVED from random hill pool
  (`render_hill_event` + `scheduled_kind_for` both updated; the other 320 deal uniformly).
- GLUQLO.md §4 table + family-weights prose + §7 + §15 changelog updated. `make test` green.

## READY TO EMBED (verified fragments in dev/build/)
- `life400_fragment.c` + `life400_manifest.txt`: 400 B3/S23 patterns (`curate_life400.py`,
  seed 400, 537 checked), 180 tile-safe. TILED_INDICES line at manifest bottom.
- Embed plan: LIFE_LIB4_FIRST=579 count 400; LIFE_TILED4_FIRST=979 count 180 → 1159 kinds.
  Append after tiled3 in scene_gallery.h; tables after LIFE_TILED3_SOURCES in life_gallery.c;
  dispatch: extend tiled/base resolution + LIFE_LIB4_RULES lookup + life_kind_duration_ms;
  LIFE_PEAK_GENS entries from manifest periods (2*p+20); gen_catalogue.py BAND_LIB4/TILED4 +
  KIND_CONSTANTS; gen_effect_info.py tiled range 979-1158 → source; GLUQLO.md band tables.
  Recheck kind-index-rules.md before touching LIFE_NEW_KINDS.
- b2s_rest: `curate_b2s_rest.py` header regex STILL BROKEN: .lif lines join without a
  separator so `rule = B2/S` glues to the body (`B2/So7bo...`). Fix: parse the first line
  as the header, join only the rest. HAVE set = the 6 embedded stems. ~38 candidates.
- agars: `curate_agars.py` works. Units verified: houndstooth 4x4 p2, venetianblinds 4x1 p2,
  squaredance 8x8 p2, onionrings 12x12 p1 (still), lonedotagar 8x8 p2. chickenwire +
  zebrastripes need a period-search fix (no interior period found — try offset scan /
  larger margin). Agar band idea: tile the unit edge-to-edge with NO gap on the fine grid
  (continuous fabric = the plaid shirt). Owner wants hi-res plaid versions "here and there".

## Owner decisions (settled)
- Life ~5% weight stays; anti-clump min 1 other scene; randomness = dice (no rotation).
- Walker ≈ once/40 min, timed only. Stop after lib4+tiled4 embed; Seeds+agars next session.
- Census given: 20 effects, 1389 kinds now; ~2010 projected after all bands.