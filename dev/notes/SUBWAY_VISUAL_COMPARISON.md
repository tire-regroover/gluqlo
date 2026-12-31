# Pelham Visual Transformation: Pastoral → Urban Subway
## Side-by-Side Comparison (Design Brief Visual Reference)

---

## BEAT 0: Wait Scene

### CURRENT (Pastoral)
```
+--------------------------------------------------------+
|                    SKY (teal cloudscape)                |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
| Grass field with scattered trees + catenary poles      |
| Train sitting on track, desert road visible            |
| Foreground: grass texture, sparse catenary pole        |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
|                 SPLIT BAR (stop panel / dispatch)       |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
```

**Colour Palette:** Olive greens, desert tans, teal water, red loco, catenary grey/tan  
**Material Language:** Natural (grass), industrial (poles, track)  
**Mood:** Pastoral threat (Factorio mashup; incongruous beauty)

---

### REDESIGN (Urban Subway Platform)
```
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
| Steel beam/truss overhead | Ventilation grate spinning  |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
|   Shadow band under beam  | Receding pillars | Far wall |
|   Concrete pillar (lit)   | Tiled wall (cream + grout)  |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
|  Loco + cars on track  |  Ballast + rails  | Pillar    |
|  Yellow warning stripe | Platform edge     | steel     |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
|    Concrete platform foreground + dust/wear texture    |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
|                 SPLIT BAR (dispatch + countdown)        |
+-----+-----+-----+-----+-----+-----+-----+-----+-----+---+
```

**Colour Palette:** Cool greys (concrete, steel, tiles), yellow warning, warm amber lamp glow  
**Material Language:** Industrial (concrete, steel, tiles), utilitarian (grating, ballast)  
**Mood:** Confined urgency (1974 film noir; underground claustrophobia)

---

## BEAT 2/3: Run Scene

### CURRENT (Desert Run)
```
  CAMERA TRACKING TRAIN →→→
  
  Foreground left: Desert sand rushing downward
  Center: Ballast stripe receding to horizon
  Foreground right: Sand dunes, sparse trees
  Background: Horizon with distant catenary poles
  
  Mood: Speed through open landscape; desert runway feel
```

**Visual:** Wide open, natural horizon, perspective into distance, speed is exhilarating  
**Colour:** Tan sand, olive grass patches, red loco, steel track

---

### REDESIGN (Tunnel Run)
```
  CAMERA TRACKING TRAIN →→→
  
  Foreground left: Tunnel wall (tiled/concrete) rushing downward
  Center: Ballast stripe receding into darkness (vanishing point)
  Foreground right: Tunnel wall rushing downward
  Background: Overhead steel structure receding + shadow band pulses
  
  Mood: Speed through enclosed space; tunnel claustrophobia + rhythm
```

**Visual:** Walls frame the view (enclosed feeling), perspective leads into dark, motion is hypnotic + rhythmic  
**Colour:** Cool greys dominate, warm amber accent glints, black vanishing point ahead

---

## Palette Transformation (by Element)

| Pastoral Element | Current CP_RAIL_* | Urban Subway Reinterpretation | CP_SUB_* (if new) |
|---|---|---|---|
| Grass field | CP_RAIL_GRASS* | Concrete platform | Reuse (rename context) |
| Desert sand | CP_RAIL_SAND* | Tile cream / bare concrete | Reuse (rename context) |
| Water (pond) | CP_RAIL_WATER* | — DELETE or repurpose | — |
| Catenary poles | CP_RAIL_POLE* | Support pillars (concrete) | CP_SUB_PILLAR* (new) |
| Grass trees | CP_RAIL_TREE_* | — DELETE mostly | CP_SUB_BEAM (reuse steel greys) |
| Track & ballast | CP_RAIL_BALLAST, SLEEPER, STEEL | Track & ballast (unchanged geometry) | Reuse |
| Locomotive | CP_RAIL_LOCO* | Locomotive (unchanged) | Reuse |
| — | — | Tiled walls (grout, shading) | CP_SUB_GROUT, WALL_* (new) |
| — | — | Overhead beams (joints) | CP_SUB_BEAM, BEAM_JOINT (new) |
| — | — | Ventilation grating | CP_SUB_GRATE* (new) |
| — | — | Safety stripe (yellow) | CP_SUB_WARNING_YELLOW (new) |
| — | — | Tunnel vanishing point | CP_SUB_TUNNEL_FAR (new) |
| — | — | Sodium lamp warm accent | CP_SUB_LAMP_AMBER (new) |

**Footprint:** Reuse ~30 existing CP_RAIL_* indices (renaming context in code/docs); add ~15 CP_SUB_* indices.

---

## Structural Changes (Code Impact)

### UNCHANGED (Train Still Works)
- ✓ `pel_car()` — locomotive + cars rigid consist
- ✓ `pel_track()` — ballast, sleepers, rails
- ✓ `pel_point(s, &x, &y, &dx, &dy)` — arc-length sampler
- ✓ Camera tracking (camx, camy offset)
- ✓ `pel_bust_blue()`, `pel_bust_motorman()` — B&W cab cuts
- ✓ `pel_bar()` — split bar text
- ✓ `pel_grain()` — film grain
- ✓ 90 s duration, beat structure

### REPLACED (World Scenery Only)
- **Background:** Grass + sky → Concrete + pillars + tiled walls
- **Scenery Props:** Trees, catenary poles, water → Overhead beam, ventilation grate, signal box (optional)
- **Platform:** Sand/dirt → Concrete platform + warning stripes
- **Lighting:** Natural (sun/shadow) → Artificial (sodium lamp + steel glint)

### NEW FUNCTIONS (Low Complexity)
- `pel_platform_base()` — Concrete + markings
- `pel_pillars_beat0()` — 3–4 receding pillars in perspective
- `pel_walls_tiled()` — Cream tiles + grout grid
- `pel_overhead_beam()` — Steel bracing + shadow band
- `pel_ventilation_grate(x, y, angle)` — Rotating grid (4–8 frames)
- `pel_tunnel_walls()` — Moving wall texture (beat 2/3)
- `pel_tunnel_ceiling()` — Receding overhead structure

---

## Visual Beats: Before/After Mood

| Beat | Current (Pastoral) | Redesign (Subway) | Shared Mechanic |
|---|---|---|---|
| **0** | Calm pastoral wait; trees in wind; distant pole | Tense platform wait; steel oppresses; grate spins | Stationary train, wide camera |
| **1** | B&W Mr Blue (stoic, dangerous) | B&W Mr Blue (stoic, dangerous) | Same code, same pose |
| **2–3** | Desert run; speed + open horizon; freedom threatened | Tunnel run; speed + walls rush; claustrophobia | Arc-length sampler, camera tracks |
| **4** | B&W motorman (determined, resigned) | B&W motorman (determined, resigned) | Same code, same pose |
| **5** | Runner gag (film noir humour) | Runner gag (film noir humour) | Same code, same sequence |

**Key Insight:** Monochrome cab cuts (beats 1, 4) BREAK the urban subway colour palette intentionally—they're from the *film*, not the subway. This contrast reinforces the dual framing (live event vs. film reference).

---

## Implementation Phases at a Glance

| Phase | Task | Time | Deliverable |
|---|---|---|---|
| **1** | Palette + Helpers | 1 h | CP_SUB_* enum, `cine_build_palette()` update, 7 helper functions |
| **2** | Beat 0 Platform | 1 h | `draw_pel_platform()` integration, pillars, walls, grate, test |
| **3** | Beat 2/3 Tunnel | 1 h | `draw_pel_tunnel()` integration, moving walls, overhead, vanishing point |
| **4** | Polish & Test | 1 h | Verify B&W cuts still work, `make test` clean, captures, loop closure |

**Total:** ~4 hours focused work (similar scope to kind 2 cinematic build).

---

## Visual Vocabulary Checklist

- [ ] **Concrete Platform:** Medium grey, 1–2 px speckle for wear, light → darker gradient
- [ ] **Tiles:** Cream/beige 8–12 px squares, 1 px dark grout lines, 2x2 dithered shading
- [ ] **Pillars:** Cool grey, cylindrical or rectangular, lit + shadow faces, base + capital flare
- [ ] **Overhead Beam:** Dark steel, 2–3 px thick, joints/rivets darker, casts shadow band downward
- [ ] **Ventilation Grate:** Medium grey frame, black grid holes (3–4 px), rotates smoothly
- [ ] **Warning Stripe:** Bright yellow/amber, 2–3 px, platform edge, stencil style
- [ ] **Ballast Stripe:** Receding center line, perspective taper, leads to vanishing point
- [ ] **Shadow Band:** Charcoal grey, under overhead beam, sets ceiling height, pulses in beat 2/3
- [ ] **Tunnel Vanishing Point:** Near-black, draws eye forward, creates depth
- [ ] **Sodium Lamp Glow:** Warm amber, selective highlights on steel/tile, 5–10% of palette

---

## Why Subway Beats Pastoral

1. **Thematic:** Factorio (logistics/optimization) ≠ film noir (control/threat); subway embodies the film mood perfectly.
2. **Visual Complexity:** Tiles, grout, pillars, beams, grating = as much geometry as grass/trees/poles, but reads as more sophisticated (industrial > pastoral).
3. **Realism:** 1974 MTA is the ACTUAL setting the film references; pastoral is decorative mashup.
4. **Existing Code:** Train, track, B&W cuts, bar all stay; only world changes (3–4 functions to implement).
5. **60-Second Loop:** Platform wait (beat 0, 14 s) → tunnel run (beat 2/3, 48 s) mirrors narrative urgency perfectly.

---

**Design Brief:** dev/notes/SUBWAY_DESIGN_BRIEF.md  
**Memory:** dev/memories/repo/subway-visual-design.md  
**Reference:** dev/captures/pelham/ (Factorio rail, 1974 press photo)  
**Next Step:** Implement Phase 1 (Palette + Helpers)
