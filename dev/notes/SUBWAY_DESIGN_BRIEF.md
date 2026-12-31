# Pelham 1-2-3 (kind 11) — Urban Subway Visual Environment
## Design Brief: 1970s NYC MTA Aesthetic at 320x200

**Status:** Research & Design Phase (no code yet)  
**Date:** 2026-12-31  
**Reference:** dev/captures/pelham/ (Factorio rail, desert, 1974 press photo)  
**Constraint:** Rigid train, arc-length sampler, cab cuts, split bar STAY; world scenery REPLACES pastoral Factorio landscape

---

## Visual Language: 1974 NYC Subway

### Aesthetic Foundation
- **Setting:** Deep underground station platform + tunnel section of the MTA (Metropolitan Transportation Authority)
- **Era:** 1974, *The Taking of Pelham 1-2-3*—film framing dominates (B&W press photo, 70s industrial grit)
- **Material Language:** Brutalist concrete, industrial steel, utilitarian tiling, sodium-vapor amber light
- **Mood:** Enclosed, functional, slightly menacing; NO pastoral sky, NO natural horizon—fully urban, fully interior
- **Texture Density:** High—every screen region shows infrastructure, never empty; rivals desert detail but different subject

### Why This Works for Gluqlo
- Rigid train (locomotive + cars) already built and tested; subway train reuses same consist code
- Arc-length track sampler proven; concrete platform + tunnel walls substitute for grass/sand/water
- Two-beat rhythm (0 wait, 2/3 run) maps perfectly: platform hold → tunnel acceleration
- Monochrome cab cuts (Mr Blue, motorman) + film noir bar stay; no recolour needed
- Dense urban palette already proven in kind 2–4 (Gotham, alert scenes); subway is a sibling aesthetic

---

## Scene Structure: Two Beats

### Beat 0: Station Platform (0–14 s) — *The Wait*

**Visual Setup:**
- Full-width concrete platform, foreground to vanishing point
- Train halted on track, nose pointing screen-right along the arc-sampler loop
- Pillars receding in depth: closest pair frame the near track, pillars at mid-depth and far-depth establish space
- Overhead track structure (steel beam or truss) visible above and behind locomotive
- Walls: left and right track edges show tiled surface; cream/beige main tile, darker grout grid

**Spatial Division (screen depth, top to bottom):**
1. **Ceiling/Overhead (top 10–15%):** Steel bracing, beam lattice, ventilation grate texture, slight perspective
2. **Far Pillars & Walls (15–35%):** Two-to-three support columns at vanishing point; wall behind track shows tiled pattern (smaller due to distance)
3. **Mid-Platform & Track (35–70%):** Main action zone; locomotives, cars on track; grout grid lines recede; platform edge is a slight raised line; ballast visible under and between rails
4. **Platform & Foreground (70–100%):** Near platform concrete (slightly lighter if sun/lamp), warning markings (yellow/amber stencils), grounding line for props

**Lighting Model:**
- Key light from ceiling fixtures (sodium vapor → warm amber cast on shadows, cool grey on lit surfaces)
- Shadow band under overhead structure (charcoal grey)
- Slight floor → wall gradient (platform floor lighter, walls medium grey)
- Reflected light from track (steel glints)

**Motion During Beat:**
- Train is stationary; camera is stationary
- Possibility: ventilation grating or signal-box door rotates (the "inserter arm" replacement—a subway-specific moving element)
- Slight flicker or flicker-free sodium lamp glow (optional; keeps beat 0 dramatic)

### Beat 2/3: Tunnel Run (28–76 s) — *The Flight*

**Visual Setup:**
- Train now in MOTION; camera tracking train head (camx = hx - 160, camy = hy - 78, existing code)
- Tunnel walls whip past on left/right; concrete wall texture, occasional tile patch, sparse tiling
- Overhead track structure (truss or supports) visible and receding with train motion
- Track recedes into darkness/vanishing point; ballast stripe down the middle
- Platform edges visible as raised concrete line on left/right as train passes

**Spatial Transition (how it differs from beat 0):**
- No far pillars—tunnel is an infinite tube
- Walls are SIDE walls, not rear-wall tiling; they scroll past with speed
- Overhead bracing stays visible but moves with camera (creates speed sensation)
- Track/ballast stripe is the LEADING VISUAL LINE (like desert runway) drawing the eye to horizon
- Foreground: concrete wall rushing past at screen edges

**Lighting Model:**
- Same sodium-vapor key, but now it's IN MOTION
- Shadow bands from overhead structure strobe as train passes supports (optional rhythm element)
- Track still has steel glints; ballast slightly dusty/desaturated
- Tunnel ahead grows darker if running into shadow (optional; adds drama)

**Motion During Beat:**
- Train accelerates through the first half (28–45 s), reaching speed
- Steady run for the middle (45–60 s)
- Slight deceleration or perspective shift in the final section (60–76 s), back toward platform view
- Camera follows train head rigidly (no additional pan/tilt beyond arc-length sampler)

---

## Palette Roles: Minimal Colour Index

### Existing CP_RAIL_* Block (Reuse These)
The pastoral Pelham palette already includes roles that *reinterpret* for subway:

| Existing Enum | Pastoral | Subway Reinterpretation |
|---|---|---|
| `CP_RAIL_GRASS` | Olive grass base | Concrete platform light |
| `CP_RAIL_GRASS_LIT` | Grass + sun | Concrete lit (overhead lamp) |
| `CP_RAIL_GRASS_DARK` | Grass shadow | Concrete shadow (under beam) |
| `CP_RAIL_DIRT` | Earth brown | Dirt/dust on wall (wear) |
| `CP_RAIL_DIRT_DARK` | Dark dirt | Grout shadow / crack |
| `CP_RAIL_BALLAST` | Stone grey | Concrete ballast bed (unchanged role) |
| `CP_RAIL_BALLAST_LIT` | Ballast lit | Ballast + steel glint |
| `CP_RAIL_SLEEPER` | Sleeper grey | Concrete beam / pillar (unchanged role) |
| `CP_RAIL_STEEL` | Rail grey | Rail steel (unchanged role) |
| `CP_RAIL_STEEL_LIT` | Rail silver | Rail lit edge (unchanged role) |
| `CP_RAIL_SAND` | Desert tan | Tile cream (reinterpret) |
| `CP_RAIL_SAND_LIT` | Sand lit | Tile lit (reinterpret) |
| `CP_RAIL_SAND_DARK` | Sand shadow | Tile shadow / grout dark |
| `CP_RAIL_WATER` | Teal pond | — (DELETE or repurpose as dark shadow?) |
| `CP_RAIL_WATER_LIT` | Water lit | — (DELETE or repurpose?) |
| `CP_RAIL_TREE_GRN` | Spring green | — (DELETE or repurpose as grate/vent?) |
| `CP_RAIL_TREE_GRN_LIT` | Tree lit | — (DELETE or repurpose?) |
| `CP_RAIL_TREE_AUT` | Autumn brown | Rust on support bracket (reinterpret) |
| `CP_RAIL_TREE_AUT_LIT` | Tree lit | — (DELETE?) |
| `CP_RAIL_TREE_DARK` | Shadow | Shadow / dark wall crevice |

**Key reinterpretations:**
- `CP_RAIL_SAND*` block → **Tile cream/beige + grout** (tone stays similar; use for all tiling)
- `CP_RAIL_GRASS*` → **Concrete platform** (grey tones, unchanged)
- Ballast, sleeper, steel → **Same roles** (geometric structures stay)
- Water, tree greens → **Candidates for deletion or repurposing**

### NEW CP_SUB_* Block (Append After CP_PEL_*)

Add subway-specific roles in a NEW enum block:

```c
enum {
  /* Kind 11 subway roles: appended after CP_PEL_* block (after CP_PEL_BOARD_INK) */
  CP_SUB_GROUT,              // Tile grout line (dark line between tiles)
  CP_SUB_GROUT_SHADOW,       // Grout in shadow (darker)
  CP_SUB_WALL_BASE,          // Tiled wall base tone
  CP_SUB_WALL_SHADOW,        // Wall in shadow band (charcoal)
  CP_SUB_PILLAR,             // Concrete pillar body
  CP_SUB_PILLAR_LIT,         // Pillar lit edge (lamp highlight)
  CP_SUB_PILLAR_SHADOW,      // Pillar shadow (cast by overhead beam)
  CP_SUB_BEAM,               // Overhead steel beam/truss
  CP_SUB_BEAM_JOINT,         // Beam joint / bolt detail (darker)
  CP_SUB_GRATE,              // Steel ventilation grating (grey grid)
  CP_SUB_GRATE_SHADOW,       // Grate shadow / grid line
  CP_SUB_WARNING_YELLOW,     // Safety marking (yellow/amber line)
  CP_SUB_TUNNEL_FAR,         // Tunnel vanishing point (darkest)
  CP_SUB_LAMP_AMBER,         // Sodium lamp glow (warm accent)
  CP_SUB_SIGNAL_RED,         // Signal light (red, optional)
  /* Kind 12 (Pipe Dream) appends after CP_SUB_* block, so subway roles never move. */
};
```

**Colour Assignments (sample RGB for 320x200 canvas):**

| Enum | Sample RGB | Purpose |
|---|---|---|
| `CP_SUB_GROUT` | (88, 88, 88) | Thin lines, 1px grid between tiles |
| `CP_SUB_GROUT_SHADOW` | (56, 56, 56) | Darker grout in shadow |
| `CP_SUB_WALL_BASE` | (176, 168, 152) | Cream/beige tile or bare concrete |
| `CP_SUB_WALL_SHADOW` | (96, 88, 72) | Wall under overhead shadow |
| `CP_SUB_PILLAR` | (140, 136, 128) | Concrete pillar body |
| `CP_SUB_PILLAR_LIT` | (176, 172, 164) | Pillar side facing lamp |
| `CP_SUB_PILLAR_SHADOW` | (88, 84, 76) | Pillar shadow side |
| `CP_SUB_BEAM` | (120, 120, 120) | Steel beam (medium grey) |
| `CP_SUB_BEAM_JOINT` | (72, 72, 72) | Beam joint / rivet dark |
| `CP_SUB_GRATE` | (104, 104, 104) | Grating main (grid pattern) |
| `CP_SUB_GRATE_SHADOW` | (64, 64, 64) | Grate line/shadow |
| `CP_SUB_WARNING_YELLOW` | (232, 200, 48) | Safety line (1-2 px) |
| `CP_SUB_TUNNEL_FAR` | (32, 32, 32) | Vanishing point black |
| `CP_SUB_LAMP_AMBER` | (220, 160, 80) | Warm accent light |
| `CP_SUB_SIGNAL_RED` | (200, 32, 48) | Signal (rare, beat 0 only) |

**Palette Footprint:**
- Reuse: 25–30 existing CP_RAIL_* indices (repurposed, not changed)
- New: ~15 CP_SUB_* indices
- **Total: 40–45 new palette entries** (fits comfortably before CP_PD_* at index 820)

---

## Visual Elements: Structural Components

### 1. **Platform (Foreground)**
- **Material:** Concrete, medium grey with slight texture (wear, dust streaks)
- **Line Weight:** Thin dark line at platform edge (1 px, CP_RAIL_SLEEPER or CP_SUB_GROUT)
- **Markings:** Yellow/amber warning stripe (2–3 px) every 5–8 screen units along edge
- **Weathering:** Optional: light speckle (1 px random dots) for dust accumulation
- **Position:** Beat 0 fills lower 20–30% of screen; Beat 2/3 rushes past as left/right frame edges

### 2. **Track & Ballast**
- **Existing Code:** `pel_track()` function already renders ballast + sleepers + rails
- **Reinterpretation:** Ballast stays grey-on-grey; rails stay steel/lit
- **New Detail:** Tunnel version shows ballast stripe *receding to vanishing point* (perspective lines taper)
- **Change Needed:** Optional: Add tunnel-focused ballast-stripe rendering (central focus line) during beats 2/3

### 3. **Pillars (Support Columns)**
- **Shape:** Cylindrical or rectangular; stand vertically from platform to ceiling
- **Spacing:** 3–4 pillars across screen width in beat 0 (foreground near pair, mid-depth pair, far single)
- **Receding:** Pillars shrink and shift toward screen center as depth increases (perspective)
- **Face:** Lit (lamp-side) + shadow side; shadow under overhead beam; wear streaks (thin dark lines)
- **Detail:** Base and capital (top) show slight flare (1–2 px wider) if drawing budget allows
- **Rendering:** Use `cine_put()` and thin lines / filled rectangles; dither (lit/shadow) with CP_SUB_PILLAR* roles

### 4. **Overhead Steel Bracing**
- **Shape:** Beam(s) or truss lattice running perpendicular to track
- **Material:** Steel grey, joints/rivets darker
- **Function:** Creates rhythm (strobe-like shadow as train passes); establishes ceiling height
- **Rendering:** Horizontal beam across top 10–15% of screen; in beat 2/3, draw at receding depth (small near, larger far)
- **Shadow Band:** Dark grey shadow cast downward by beam (20–30 px band) in beat 0
- **Detail:** 2–3 px thick lines for beam; 1 px grid/lattice if drawing budget allows

### 5. **Tiled Walls**
- **Pattern:** Regular grid of cream/beige tiles (CP_RAIL_SAND reinterpreted as tile) with thin dark grout lines
- **Grid Size:** 8x8 px or 12x12 px tiles at screen distance (adjustable for performance)
- **Grout:** 1 px lines (CP_SUB_GROUT) between all tiles
- **Wear:** Optional: 1–2 px darker patches (dirt, shadow) on select tiles for realism
- **Position:** Left & right wall edges in beat 0 (rear wall behind track); left/right frame edges in beat 2/3 (tunnel walls)
- **Rendering:** Pre-draw a tile strip or use a dither-based checkerboard for speed

### 6. **Ventilation Grating** (Replaces Inserter Arm)
- **Shape:** Steel rectangular grate (grid of holes), 1–1.5 screen-widths in span
- **Material:** Steel grey with black grid lines
- **Motion:** Rotates in place (beat 0, as a visual accent element), or spins faster when train is in motion (beat 2/3)
- **Purpose:** Functional element that breaks up wall texture; indicates active air movement (thematic for underground)
- **Detail:** 2–3 mm holes (3–4 px each) in a uniform grid; black frame around perimeter
- **Rendering:** Use filled rectangles for holes + grid lines; rotation via precalculated angle -> frame lookup or on-the-fly

### 7. **Signal Box or Gate** (Secondary Moving Element)
- **Alternative to Grating:** A small control box or barrier gate that can pivot/raise
- **Shape:** Rectangular, ~40–60 px tall, mounted on wall or ceiling
- **Material:** Steel or aluminum
- **Motion:** Doors slide or gate lifts during beat 0 or 2/3 as a secondary rhythm element
- **Purpose:** Adds movement variety; references actual subway signal boxes or platform gates
- **Note:** Use only if grating rotation is insufficient; keep it subtle so train stays focal

### 8. **Lighting & Shadows**
- **Key Principle:** Sodium-vapor lamps in 1970s subway cast warm amber on shadows, cool grey on lit surfaces
- **Dome/Flatter Regions:** Lit surfaces face upward (platform, top of pillars) → lighter tones
- **Shadow Areas:** Under beams, recessed corners, bottom of walls → darker tones
- **Gradient Effect:** Dithered shading (2x2 checkerboard) transitions between lit/shadow roles
- **Reflected Light:** Minimal; subway is utilitarian, not scenic (slight floor-to-wall bounce OK)

---

## Implementation Roadmap: Code Locations

### File: `src/retro_gallery.c`

**1. Palette Expansion**
- Extend `cine_palette[256]` to `cine_palette[224]` (already 224)
- Append CP_SUB_* enum after CP_PEL_* block (~indices 220+)
- Add CP_SUB_* RGB values to `cine_build_palette()` static const rgb array

**2. Scene Structure**
- Rename `draw_retro_pelham()` or augment it with beat-conditional rendering
- Conditional rendering based on `beat` variable (derived from phase):
  - Beat 0 (0–14 s): Call `draw_pel_platform()` (new function)
  - Beat 2/3 (28–76 s): Call `draw_pel_tunnel()` (new function)
  - Beats 1, 4, 5: Reuse B&W cab cuts + split bar (existing code)

**3. New Helper Functions**
- `pel_platform_base()` — Render concrete platform, warning markings
- `pel_pillars_beat0()` — Render stationary pillars in perspective
- `pel_walls_tiled()` — Render tiled wall pattern (parametric grid size)
- `pel_overhead_beam()` — Render steel bracing + shadow band
- `pel_ventilation_grate(x, y, angle)` — Rotating grate
- `pel_tunnel_walls()` — Render whip-past tunnel walls (beat 2/3)
- `pel_tunnel_ceiling()` — Render receding overhead structure (beat 2/3)
- `pel_tunnel_vanishing_point()` — Ballast stripe into darkness

**4. Camera & Coordinate System**
- **Beat 0:** camx, camy = static (platform view, train parked on loop)
- **Beat 2/3:** camx, camy = track head following (existing arc-length sampler, `hx - 160`, `hy - 78`)
- **Transition:** Smooth fade or cut between beat 0 and 2/3 (use existing `fade` parameter)

**5. Motion Elements**
- **Ventilation Grate:** Precalculate rotation angle based on phase; store 2–3 rotation frames or compute on-the-fly
- **Train:** Rigid consist code unchanged; `pel_car()` and `pel_track()` reused as-is
- **Shadow Bands:** Animate or static (sodium lamp creates moving shadow as train passes supports in beat 2/3)

**6. Rendering Order (z-depth)**
1. Clear to black (beat 2/3) or base platform grey (beat 0)
2. Walls + tiling (rear/side, perspective)
3. Pillars (foreground to background)
4. Overhead beams + shadow band
5. Track + ballast + rails (existing `pel_track()`)
6. Train consist (existing `pel_car()`)
7. Ventilation grate or signal box (foreground element)
8. Lighting overlays (optional flicker, floor → wall gradient)
9. B&W cab cuts + film grain (beat 1, 4; existing code)
10. Split bar + text (beats 0–5; existing code)

---

## Palette Recount: Before & After

### Current (Pastoral Pelham, kind 11)
- CP_RAIL_* block: ~40 indices
- CP_PEL_* block: 3 indices (CP_PEL_BW0–5 + nose/board)
- **Total:** ~43 indices

### Proposed (Urban Subway)
- CP_RAIL_* block: ~40 indices (mostly reused; water/tree roles may be repurposed or deleted)
- CP_PEL_* block: 3 indices (unchanged)
- CP_SUB_* block: ~15 indices (NEW)
- **Total:** ~58 indices

**Footprint:** Fits safely before CP_PD_* (Pipe Dream, kind 12) with room to spare (256-colour limit is not hit).

---

## Visual Beats: Moment-by-Moment Storyboard

### Beat 0: Station Platform Wait (0–14 s)
- **0–3 s:** Fade in; train is stationary on platform; camera is wide platform view
  - Foreground: concrete platform with warning stripe
  - Mid: train locomotive + first car(s), stopped
  - Back: receding pillars, overhead beam with shadow band
  - Ceiling: grating visible, spinning slowly
- **3–10 s:** Hold; train static; ventilation grate spins; atmospheric (ambient danger)
  - Monochrome B&W scene (Mr Blue in cab?) visible via existing code
  - Dither shading creates subtle texture depth
- **10–14 s:** Tension builds; grate spins faster; lamp flicker (optional); platform feels enclosed

### Beat 1: B&W Cab Cut (14–28 s)
- Existing code: Mr Blue or motorman close-up
- Film noir framing (window frame visible?)
- Monochrome film grain
- Bar shows dispatch info + countdown

### Beat 2: Tunnel Run Begins (28–45 s)
- **28 s:** Transition; overhead beam slides out of frame top; walls rush in from sides
- **28–35 s:** Train accelerates; camera follows head (arc-length sampler active)
  - Tunnel walls whip past (left/right edges show tiling blur)
  - Overhead bracing recedes into perspective
  - Ballast stripe leads to vanishing point (dark tunnel ahead)
  - Speed builds: wall tiles move faster down the screen
- **35–45 s:** Steady high-speed run through tunnel
  - Regular rhythm: shadow band pulses (strobe as train passes supports)
  - Track leads viewer forward (racing feeling)

### Beat 3: Tunnel Run Continues (45–76 s)
- **45–60 s:** Cruising speed; steady passage; atmospheric
  - Walls still moving, but rhythm becomes hypnotic
  - Occasional detail: wall patch or rust streak (re-use CP_RAIL_TREE_AUT as oxidized bracket)
  - Ballast stripe unchanged
- **60–76 s:** Slight deceleration or perspective shift; impending destination
  - Tunnel stays dark ahead (no breakthrough, story-dependent)
  - Train may ease or platform reappears (loop returns to beat 0 starting point)

### Beat 4: B&W Cab Cut #2 (76–90 s)
- Existing code: motorman or Mr Blue (second pose, e.g., sneeze)
- Split bar updates (countdown, dispatch status)

### Beat 5: Final Run (90–130 s, if extended)
- Possible: third run variant or repeat of beat 2/3 with slight texture variation
- Existing code: runner gag or train run-over sequence (if kept)

---

## Colour Psychology & Mood

### Palette Temperature
- **Cool Greys (steel, concrete):** Dominant (60–70% of screen), creates industrial severity
- **Warm Amber (sodium lamp):** Accent (5–10%), humanizes the brutality, suggests claustrophobia
- **Yellow/Amber Warning Stripes:** Accent (2–3%), draws eye to platform edge, echoes period safety language
- **Near-Black (tunnel vanishing point):** Background (5–10%), creates depth and mystery

### Visual Impact
- **Beat 0 Platform:** Visually heavier (more geometry, pillars, beams) → creates anticipation
- **Beat 2/3 Tunnel:** Visually faster (walls streaming, perspective leading) → creates momentum
- **Monochrome Film (beats 1, 4):** Breaks the colour palette; underscores danger (the film reference)

---

## Technical Constraints & Solutions

### Canvas: 320x200, C64 Palette
- **Tile Grid:** 8–12 px tiles (avoid sub-pixel misalignment; use integer coordinates)
- **Dithering:** 2x2 Bayer for lit/shadow transitions (existing code in kind 2–4)
- **Line Drawing:** Use `thickLineRGBA()` for 1–2 px grid lines (grout)
- **Performance:** Pre-render tile strips if CPU budget is tight; store as local sprites

### Arc-Length Sampler (Existing)
- Train position derived from `pel_point(s, &x, &y, &dx, &dy)`
- Camera follows: `camx = hx - 160`, `camy = hy - 78`
- **No changes needed;** walls/pillars are drawn relative to camera (camx, camy offset applied to world coords)

### Rotation (Ventilation Grate)
- Precalculate 4–8 rotation frames (45° increments)
- Store as byte arrays (like cine_hero frames) or compute on-the-fly via angle -> sine/cosine lookup
- Apply rotation during `pel_ventilation_grate(x, y, angle)` call

### Fade & Transition
- Use existing `fade` parameter (0.0–1.0) to fade platform in/out
- Beat 0 → Beat 1: Fade platform (fade → 0), fade in B&W bust
- Beat 1 → Beat 2: Fade bust (fade → 0), fade in tunnel walls
- Beat 2 → Beat 4: Fade walls, fade in B&W bust

---

## Deliverables: What Code Must Implement

### Phase 1: Palette & Helpers
- [ ] Add CP_SUB_* enum block (15 indices)
- [ ] Update `cine_build_palette()` with CP_SUB_* RGB values
- [ ] Implement helper functions: `pel_walls_tiled()`, `pel_pillars_beat0()`, `pel_overhead_beam()`, `pel_ventilation_grate()`

### Phase 2: Beat 0 (Platform)
- [ ] `draw_pel_platform()` function
  - Render base platform (CP_RAIL_GRASS)
  - Draw tiled walls (left, right, back) with grout grid
  - Render pillars in perspective (3–4 columns)
  - Draw overhead beam + shadow band
  - Add warning stripes (platform edge)
  - Position ventilation grate (stationary or slow spin)
- [ ] Integrate into `draw_retro_pelham()` beat 0 path
- [ ] Test offscreen harness: `SDL_VIDEODRIVER=dummy /tmp/draw_retro 11 0 OUT PHASE 640x480` (phase 7000 ms, beat 0 center)

### Phase 3: Beat 2/3 (Tunnel)
- [ ] `draw_pel_tunnel()` function
  - Render tunnel walls (left/right, moving perspective)
  - Draw overhead bracing (receding depth, rhythm/shadow strobe)
  - Render ballast stripe into vanishing point
  - Animate grate (faster spin or strobe match)
  - Optional: wall texture variation (rust, dirt patches)
- [ ] Integrate phase 35000 ms (beat 2 center) into test
- [ ] Verify camera tracking (camx, camy) offsets walls correctly

### Phase 4: Polish & Testing
- [ ] Verify B&W cab cuts still render (beat 1, 4; existing code)
- [ ] Verify split bar renders (all beats; existing code)
- [ ] Run `make test` (no warnings, all tests pass)
- [ ] Capture beat 0, beat 2 stills; compare mood against reference photos
- [ ] Run `-effect retro:11` live on Wayland; verify loop closure and rhythm feel

### Phase 5: Documentation
- [ ] Update GLUQLO.md §6a (kind 11 description) with subway theme
- [ ] Run `python3 dev/tools/gen_effect_info.py --check`
- [ ] Run `python3 dev/tools/gen_catalogue.py --check`
- [ ] Commit with message: `retro kind 11: replace pastoral Factorio with 1970s urban subway [skip ci]`

---

## Appendix: Reference Visual Vocabulary

### 1970s MTA Vocabulary (Photo + Film Stills Guidance)
- **Concrete Platform:** Medium grey (RGB ~140, 140, 140), slightly worn (speckle or dust streaks)
- **Tile Grout:** Dark grey or charcoal (RGB ~60–80, 60–80, 60–80); 1 px lines between 8–12 px tiles
- **Steel Pillar:** Cool grey (RGB ~120–150, 120–150, 120–150); cylindrical or rectangular; base + capital flare
- **Overhead Beam:** Dark steel (RGB ~100–120, 100–120, 100–120); joints/rivets darker (RGB ~60–80)
- **Ventilation Grate:** Medium grey with black grid (RGB ~90–110 for holes, RGB ~20–30 for frame)
- **Warning Stripe:** Yellow/amber (RGB ~220–240, 180–200, 30–60); 2–3 px wide, high contrast
- **Sodium Lamp Glow:** Warm amber accent (RGB ~220, 160, 80); used sparingly for highlights
- **Tunnel Vanishing Point:** Black or near-black (RGB ~20–40, 20–40, 20–40) for depth cue

### Existing Kind 2–4 Palette Precedent
- Dithered shading already proven in cinematic (kind 2) and Gotham night (kind 4)
- Reuse `cine_dither()` function and 2x2 Bayer patterns for lit/shadow transitions
- Monochrome block (CP_PEL_BW0–5) already in place for B&W cab cuts

---

## Why This Design Works

1. **Thematic Fit:** 1974 NYC subway is THE urban infrastructure analogue to Factorio's industrial railway; swapping pastoral for subterranean keeps the train-and-track core intact while pivoting the entire mood.

2. **Visual Density:** Concrete, tiles, pillars, beams, and grating provide as much geometric complexity as pastoral grass + trees + poles, but reads as more sophisticated (industrial > pastoral).

3. **Existing Code Leverage:** Train consist, arc-length sampler, B&W film cuts, split bar, palette system—all stay. Only the *world* around the track changes.

4. **C64-Era Realism:** 320x200 with greyscale + selective warm accent (sodium lamp) achieves period-authentic subway aesthetic without full-colour burden.

5. **Narrative Continuity:** "Taking of Pelham" demands urgency and confinement; subway (not pastoral) is the right setting for a hostage thriller.

6. **Animation Potential:** Rotating grate, moving shadows, tunnel perspective, platform rhythm → visual variety without changing scene duration or beat count.

---

## Next Step: Code Implementation

This design brief provides enough specificity to begin C implementation in `src/retro_gallery.c`. The roadmap above lists all functions, palette changes, and test milestones. Begin with **Phase 1 (Palette & Helpers)**, then integrate **Phase 2 (Platform, beat 0)** before attempting tunnel run (Phase 3).

**Estimated effort:** 3–4 hours of focused coding + testing (similar to kind 2 initial build, or kind 4 alert-state variations).

**Success metrics:**
- Build clean, no warnings
- Test pass rate 100%
- Beats 0 and 2/3 visually distinct and thematically coherent
- Train rhythm feels right (platform wait → tunnel acceleration)
- B&W cab cuts + bar unmolested, still playable

---

**Brief prepared by:** Copilot  
**For workspace:** /workspaces/gluqlo  
**Reference:** AGENTS.md, dev/memories/repo/pelham-retro.md, dev/captures/pelham/  
**Timeline:** Ready for C implementation 2026-12-31
