#include "scene_gallery.h"
#include "gfx_primitives.h"

/*
 * Fish gallery: whole-screen underwater scenes, kinds 0-20. Each scene is a pure
 * function of (kind, phase, scale, fade, seed) and repaints the whole surface,
 * fading in and out with `fade` over the landscape. The water is cold and real:
 * kelp forests, hunting packs, the abyssal dark. Nothing cute.
 *
 * Shared helpers: a banded vertical water gradient, slanted god rays, drifting
 * particulate, swaying kelp ribbons, depth fog, a wavering surface line, and a
 * shaded fish that rotates as one body with a forked beating tail. All sizes
 * are in u = scale/768 units. Moving animals always enter and leave off the
 * screen edges — nothing ever teleports or vanishes in view.
 */

typedef struct {
  RenderTarget *s;
  double u, fade, t;
  Uint32 seed;
} FishCtx;

static FishCtx F;

static inline Uint8 fa(double a) { return weapon_alpha(a * 255.0 * F.fade); }

static double frnd(int i, int salt) {
  return (fx_hash(F.seed + (Uint32)salt * 7919u, (Uint32)i) % 1000) / 1000.0;
}

// Water column: top colour to bottom colour as ONE vertex-colour gradient
// quad — the renderer interpolates per pixel, so there is no banding at any
// window size (the old 48-band version showed steps on tall frames).
static void water(double tr, double tg, double tb, double br, double bg, double bb, double a) {
  double af = fa(a) / 255.0;
  SDL_Vertex v[4];
  v[0].position = {0.0f, 0.0f};
  v[1].position = {(float)F.s->w, 0.0f};
  v[2].position = {(float)F.s->w, (float)F.s->h};
  v[3].position = {0.0f, (float)F.s->h};
  for (int i = 0; i < 4; i++) {
    double f = i >= 2 ? 1.0 : 0.0;
    v[i].color = {(float)((tr + (br - tr) * f) / 255.0),
                  (float)((tg + (bg - tg) * f) / 255.0),
                  (float)((tb + (bb - tb) * f) / 255.0), (float)af};
    v[i].tex_coord = {0, 0};
  }
  static const int idx[6] = {0, 1, 2, 0, 2, 3};
  SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(F.s->renderer, NULL, v, 4, idx, 6);
}

// Slanted light shafts from the surface, slowly breathing. `salt` is a
// per-scene offset so each scene's fan differs (same run seed, different
// geometry per scene); within a run it is stable. Every ray gets its own
// width, lean, brightness, depth and sway — real shafts are irregular, not
// an even comb of identical stripes.
static void god_rays(int count, double base_x, double spread, double r, double g, double b,
                     double strength, int salt) {
  // One shared slant direction for the whole fan (light comes from one side),
  // magnitude varies per scene/run; each ray leans a lot differently.
  double dir = frnd(0, salt + 16) > 0.5 ? 1.0 : -1.0;
  double lean_base = (20.0 + frnd(1, salt + 17) * 60.0) * F.u;
  for (int ray = 0; ray < count; ray++) {
    double f = count > 1 ? (double)ray / (count - 1) : 0.5;
    // Strong spacing jitter: gaps vary from tight pairs to wide holes.
    double jitter = (frnd(ray, salt + 14) - 0.5) * 0.42;
    double sway = sin(F.t * (0.07 + frnd(ray, salt + 18) * 0.09) +
                      ray * 1.7 + frnd(ray, salt + 15) * 6.0) *
                  (8.0 + frnd(ray, salt + 19) * 14.0) * F.u;
    double x0 = base_x + (f + jitter) * spread + sway;
    // Widths span a wide range: thin needles beside broad floods.
    double w0 = (3.0 + frnd(ray, salt + 11) * frnd(ray, salt + 20) * 22.0) * F.u;
    double w1 = w0 * (2.2 + frnd(ray, salt + 12) * 3.5);
    // Per-ray lean varies widely around the fan's direction.
    double lean = dir * (lean_base * (0.4 + frnd(ray, salt + 13) * 1.3));
    // Per-ray brightness: some shafts are faint wisps, some strong.
    double bright = 0.35 + frnd(ray, salt + 21) * 0.9;
    double breathe = 0.6 + 0.4 * sin(F.t * (0.15 + frnd(ray, salt + 22) * 0.18) +
                                     ray * 2.3 + frnd(ray, salt + 23) * 5.0);
    // Per-ray depth: shafts dissolve at different heights, not one line.
    double depth = 0.55 + frnd(ray, salt + 24) * 0.42;
    double af = fa(strength * bright * breathe) / 255.0;
    // Eight vertices, three strips: transparent left edge, bright core pair,
    // transparent right edge — soft sides AND a soft bottom, so the shaft
    // reads as scattered light, not a painted slanted stripe.
    SDL_Vertex v[8];
    double top_x[4] = {x0 - w0 * 2.2, x0 - w0 * 0.4, x0 + w0 * 0.4, x0 + w0 * 2.2};
    double bot_x[4] = {x0 + lean - w1 * 2.2, x0 + lean - w1 * 0.4,
                       x0 + lean + w1 * 0.4, x0 + lean + w1 * 2.2};
    double al[4] = {0.0, 1.0, 1.0, 0.0};
    for (int i = 0; i < 4; i++) {
      v[i].position = {(float)top_x[i], 0.0f};
      v[i].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                    (float)(af * al[i])};
      v[i].tex_coord = {0, 0};
      v[4 + i].position = {(float)bot_x[i], (float)(F.s->h * depth)};
      v[4 + i].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                        (float)(af * al[i] * 0.15)};
      v[4 + i].tex_coord = {0, 0};
    }
    static const int idx[18] = {0, 1, 5, 0, 5, 4, 1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6};
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 8, idx, 18);
  }
}

// Marine snow: slow-falling particulate through the whole column.
static void particulate(int count, double r, double g, double b, double a) {
  for (int i = 0; i < count; i++) {
    double px = frnd(i, 21) * F.s->w;
    double speed = 4.0 + frnd(i, 22) * 9.0;
    double py = fmod(frnd(i, 23) * F.s->h + F.t * speed * F.u, (double)F.s->h);
    double drift = sin(F.t * 0.3 + i) * 3.0 * F.u;
    pixelRGBA(F.s, (int)(px + drift), (int)py, (Uint8)r, (Uint8)g, (Uint8)b,
              fa(a * (0.4 + frnd(i, 24) * 0.6)));
  }
}

// A kelp ribbon as a PAINTED STIPE: one smooth quad-strip swaying with a
// travelling wave, lit edge / mid / shaded edge across its width (vertex
// gradient — no thick-line strokes), blades as two-tone filled leaves with
// a lit midrib. Same signature as the old line version.
static void kelp(double x, double base_y, double height, double width, double phase_off,
                 double r, double g, double b, double a) {
  int segs = 14;
  double cx[15], cy[15], hw[15];
  for (int i = 0; i <= segs; i++) {
    double f = (double)i / segs;
    double sway = sin(F.t * 0.5 + phase_off + f * 2.6) * f * f * 26.0 * F.u;
    cx[i] = x + sway;
    cy[i] = base_y - f * height;
    hw[i] = width * (1.0 - f * 0.6) * 0.5 + 0.5;
  }
  // Stipe: three colour columns — lit left edge, base colour, shaded right
  // edge — so the ribbon reads as a rounded strap catching the down-light.
  {
    SDL_Vertex v[45];
    float lr = (float)((r + (255 - r) * 0.30) / 255.0),
          lg = (float)((g + (255 - g) * 0.30) / 255.0),
          lb = (float)((b + (255 - b) * 0.30) / 255.0);
    float mr = r / 255.0f, mg = g / 255.0f, mb = b / 255.0f;
    float dr = (float)(r * 0.6 / 255.0), dg = (float)(g * 0.6 / 255.0),
          db = (float)(b * 0.6 / 255.0);
    for (int i = 0; i <= segs; i++) {
      // Width direction is horizontal (the stipe is near-vertical); good
      // enough for the sway angles involved and far cheaper than normals.
      v[i].position = {(float)(cx[i] - hw[i]), (float)cy[i]};
      v[i].color = {lr, lg, lb, fa(a) / 255.0f};
      v[i].tex_coord = {0, 0};
      v[segs + 1 + i].position = {(float)cx[i], (float)cy[i]};
      v[segs + 1 + i].color = {mr, mg, mb, fa(a) / 255.0f};
      v[segs + 1 + i].tex_coord = {0, 0};
      v[2 * (segs + 1) + i].position = {(float)(cx[i] + hw[i]), (float)cy[i]};
      v[2 * (segs + 1) + i].color = {dr, dg, db, fa(a) / 255.0f};
      v[2 * (segs + 1) + i].tex_coord = {0, 0};
    }
    int idx[168];
    int o = 0;
    for (int row = 0; row < 2; row++) {
      for (int i = 0; i < segs; i++) {
        int b0 = row * (segs + 1) + i, b1 = (row + 1) * (segs + 1) + i;
        idx[o++] = b0; idx[o++] = b0 + 1; idx[o++] = b1 + 1;
        idx[o++] = b0; idx[o++] = b1 + 1; idx[o++] = b1;
      }
    }
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 3 * (segs + 1), idx, o);
  }
  // Blades: two-tone leaves (shaded base half, lit outer half) with a lit
  // midrib — filled shapes, not outlines.
  for (int i = 2; i < segs; i += 2) {
    double f = (double)i / segs;
    double side = (i % 4 == 0) ? 1.0 : -1.0;
    double bl = (10.0 + frnd(i, (int)(x)) * 8.0) * F.u * (1.0 - f * 0.4);
    double droop = sin(F.t * 0.7 + i) * 2.0 * F.u;
    double nx = cx[i], ny = cy[i];
    double tipx = nx + side * bl, tipy = ny - bl * 0.35 + droop;
    double lowx = nx + side * bl * 0.3, lowy = ny + 3.0 * F.u;
    filledTrigonRGBA(F.s, (int)nx, (int)ny, (int)tipx, (int)tipy, (int)lowx, (int)lowy,
                     (Uint8)(r * 0.75), (Uint8)(g * 0.85), (Uint8)(b * 0.7), fa(a * 0.9));
    filledTrigonRGBA(F.s, (int)nx, (int)ny, (int)tipx, (int)tipy,
                     (int)((nx + tipx) * 0.5), (int)((ny + tipy) * 0.5 - 1.0 * F.u),
                     (Uint8)(r + (255 - r) * 0.22), (Uint8)(g + (255 - g) * 0.22),
                     (Uint8)(b + (255 - b) * 0.22), fa(a * 0.7));
    lineRGBA(F.s, (int)nx, (int)ny, (int)tipx, (int)tipy,
             (Uint8)(r + (255 - r) * 0.35), (Uint8)(g + (255 - g) * 0.35),
             (Uint8)(b + (255 - b) * 0.35), fa(a * 0.4));
  }
}

// A fish, subcarangiform: a travelling wave runs head-to-tail down the spine
// (amplitude ~f², about half a wavelength on the body — the head barely
// yaws, the rear third does the work). The caudal fin is a separate joint
// rooted inside the rear slice: it pitches about the root with a phase LAG
// behind the body wave, so it sweeps like a foil instead of flapping like a
// flag. dir = +1 swims right; pitch tilts the whole animal. Countershaded:
// dark back, silver flank, pale belly, lateral line, gill cover, dark eye.
static void fish(double x, double y, double len, double dir, double pitch, double tail_beat,
                 double r, double g, double b, double a, bool eye) {
  double hgt = len * 0.32;
  double cp = cos(pitch), sp = sin(pitch);
  // Body-local (along, across) -> screen. `along` grows toward the head.
  #define FP(ox, oy) (x + dir * (ox) * cp - (oy) * sp), (y + dir * (ox) * sp + (oy) * cp)
  // Travelling wave: phase lags toward the tail, envelope grows as f².
  #define SPINE(f) (sin(tail_beat - (f) * 3.6) * hgt * 0.22 * (f) * (f))
  double beat2 = sin(tail_beat - 2.6) * hgt * 0.10;
  Uint8 fr = (Uint8)r, fg = (Uint8)g, fb = (Uint8)b;
  Uint8 dr = (Uint8)(r * 0.62), dg = (Uint8)(g * 0.64), db = (Uint8)(b * 0.68);
  Uint8 lr = (Uint8)(r + (255 - r) * 0.42), lg = (Uint8)(g + (255 - g) * 0.42),
        lb = (Uint8)(b + (255 - b) * 0.42);
  // Caudal fin: root inside the rear slice, fin angle = local spine slope
  // plus a lagged extra pitch (the fin trails the peduncle by ~0.9 rad).
  double root_x = -len * 0.36, root_y = SPINE(0.86);
  double slope = (SPINE(1.0) - SPINE(0.72)) / (len * 0.22);
  double fa2 = slope + sin(tail_beat - 4.4) * 0.55;
  double fc = cos(fa2), fs = sin(fa2);
  // Caudal fin points go straight to screen: the fin frame (root + pitch)
  // then the body frame (pitch + position) in one macro expansion — nesting
  // two comma-expanding macros would split the outer one's arguments.
  #define FFIN(ox, oy) \
    (x + dir * (root_x - (ox) * fc - (oy) * fs) * cp - (root_y - (ox) * fs + (oy) * fc) * sp), \
    (y + dir * (root_x - (ox) * fc - (oy) * fs) * sp + (root_y - (ox) * fs + (oy) * fc) * cp)
  // Forked tail: two lobes with a notch, swept in the fin's own frame.
  filledTrigonRGBA(F.s, (int)FP(root_x, root_y),
                   (int)FFIN(len * 0.34, -hgt * 0.62),
                   (int)FFIN(len * 0.20, -hgt * 0.04), dr, dg, db, fa(a * 0.85));
  filledTrigonRGBA(F.s, (int)FP(root_x, root_y),
                   (int)FFIN(len * 0.34, hgt * 0.62),
                   (int)FFIN(len * 0.20, hgt * 0.04), dr, dg, db, fa(a * 0.85));
  // Fin membrane between the lobes, translucent — rays, not a solid flag.
  filledTrigonRGBA(F.s, (int)FP(root_x, root_y),
                   (int)FFIN(len * 0.30, -hgt * 0.5),
                   (int)FFIN(len * 0.30, hgt * 0.5), dr, dg, db, fa(a * 0.35));
  // Caudal rays: the fin is a fan of bony rays under a membrane. Five
  // per lobe, fanning from the root, brighter than the membrane.
  if (len > 14.0 * F.u) {
    for (int ray = 0; ray < 5; ray++) {
      double rf = ray / 4.0;
      // Upper lobe rays.
      lineRGBA(F.s, (int)FP(root_x, root_y),
               (int)FFIN(len * (0.20 + rf * 0.13), -hgt * (0.06 + rf * 0.54)),
               (Uint8)(r * 0.5), (Uint8)(g * 0.52), (Uint8)(b * 0.56), fa(a * 0.5));
      // Lower lobe rays.
      lineRGBA(F.s, (int)FP(root_x, root_y),
               (int)FFIN(len * (0.20 + rf * 0.13), hgt * (0.06 + rf * 0.54)),
               (Uint8)(r * 0.5), (Uint8)(g * 0.52), (Uint8)(b * 0.56), fa(a * 0.5));
    }
    // Lit leading edges of the lobes — the rays catch the down-light.
    lineRGBA(F.s, (int)FP(root_x, root_y), (int)FFIN(len * 0.34, -hgt * 0.62),
             (Uint8)(r + (255 - r) * 0.3), (Uint8)(g + (255 - g) * 0.3),
             (Uint8)(b + (255 - b) * 0.3), fa(a * 0.35));
    lineRGBA(F.s, (int)FP(root_x, root_y), (int)FFIN(len * 0.34, hgt * 0.62),
             (Uint8)(r + (255 - r) * 0.3), (Uint8)(g + (255 - g) * 0.3),
             (Uint8)(b + (255 - b) * 0.3), fa(a * 0.35));
  }
  // Dorsal fin: membrane first (translucent), then the spiny rays, then a
  // lit leading edge — a real fin, not a solid triangle.
  {
    double d0x = len * 0.12, d0y = -hgt * 0.34 + SPINE(0.3);
    double d1x = -len * 0.16, d1y = -hgt * 0.38 + SPINE(0.55);
    double d2x = -len * 0.24, d2y = -hgt * 0.95 + SPINE(0.6) + beat2;
    filledTrigonRGBA(F.s, (int)FP(d0x, d0y), (int)FP(d1x, d1y), (int)FP(d2x, d2y),
                     dr, dg, db, fa(a * 0.55));
    if (len > 14.0 * F.u) {
      for (int ray = 0; ray < 4; ray++) {
        double rf = ray / 3.0;
        double bx = d0x + (d1x - d0x) * rf, by = d0y + (d1y - d0y) * rf;
        double tx = bx + (d2x - d1x) * (0.4 + rf * 0.6);
        double ty = by + (d2y - d1y) * (0.4 + rf * 0.6);
        lineRGBA(F.s, (int)FP(bx, by), (int)FP(tx, ty),
                 (Uint8)(r * 0.5), (Uint8)(g * 0.52), (Uint8)(b * 0.56), fa(a * 0.55));
      }
      lineRGBA(F.s, (int)FP(d0x, d0y), (int)FP(d2x, d2y),
               (Uint8)(r + (255 - r) * 0.3), (Uint8)(g + (255 - g) * 0.3),
               (Uint8)(b + (255 - b) * 0.3), fa(a * 0.4));
    }
  }
  // Anal fin, small, mirrored below — membrane + two rays.
  {
    double a0x = -len * 0.14, a0y = hgt * 0.32 + SPINE(0.55);
    double a1x = -len * 0.3, a1y = hgt * 0.34 + SPINE(0.7);
    double a2x = -len * 0.32, a2y = hgt * 0.7 + SPINE(0.72) + beat2;
    filledTrigonRGBA(F.s, (int)FP(a0x, a0y), (int)FP(a1x, a1y), (int)FP(a2x, a2y),
                     dr, dg, db, fa(a * 0.5));
    if (len > 14.0 * F.u) {
      for (int ray = 0; ray < 2; ray++) {
        double rf = 0.3 + ray * 0.4;
        double bx = a0x + (a1x - a0x) * rf, by = a0y + (a1y - a0y) * rf;
        lineRGBA(F.s, (int)FP(bx, by),
                 (int)FP(bx + (a2x - a1x) * 0.7, by + (a2y - a1y) * 0.7),
                 (Uint8)(r * 0.5), (Uint8)(g * 0.52), (Uint8)(b * 0.56), fa(a * 0.5));
      }
    }
  }
  // Pelvic fins: a small pair under the belly, just behind the pectorals.
  if (len > 18.0 * F.u) {
    double pv = sin(tail_beat * 0.5 + 1.0) * hgt * 0.06;
    filledTrigonRGBA(F.s, (int)FP(len * 0.08, hgt * 0.34),
                     (int)FP(len * 0.0, hgt * 0.62 + pv),
                     (int)FP(len * 0.02, hgt * 0.36), dr, dg, db, fa(a * 0.6));
  }
  // Body: ONE smooth quad-strip along the waving spine (the shark/cucumber
  // technique) — 19 stations, four colour rows per station (dark back,
  // flank, pale belly, back again at the ventral edge). Vertex colours ramp
  // between rows: true gradient countershading, no ellipse coins.
  static const double slice_f[] = {0.0, 0.11, 0.22, 0.34, 0.46, 0.58, 0.70, 0.82, 0.92};
  static const double slice_h[] = {0.52, 0.74, 0.90, 1.00, 0.98, 0.88, 0.70, 0.48, 0.28};
  {
    const int FN = 18;
    SDL_Vertex v[76];
    float row_c[4][3] = {
        {dr / 255.0f, dg / 255.0f, db / 255.0f},
        {fr / 255.0f, fg / 255.0f, fb / 255.0f},
        {lr / 255.0f, lg / 255.0f, lb / 255.0f},
        {dr / 255.0f, dg / 255.0f, db / 255.0f}};
    double row_f[4] = {-1.0, -0.1, 0.55, 1.0};
    for (int i = 0; i <= FN; i++) {
      double f = (double)i / FN;               // 0 nose .. 1 tail root
      double fc = f * 0.92;                    // profile domain
      double ff = fc / 0.92 * 8.0;
      int i0 = (int)ff;
      if (i0 > 7) i0 = 7;
      double t = ff - i0;
      double rh = hgt * 0.5 * (slice_h[i0] + (slice_h[i0 + 1] - slice_h[i0]) * t);
      double ox = len * (0.34 - f * 0.78);
      double oy = SPINE(f);
      for (int row = 0; row < 4; row++) {
        SDL_Vertex *vv = &v[row * (FN + 1) + i];
        double py = oy + rh * row_f[row];
        vv->position = {(float)(x + dir * ox * cp - py * sp),
                        (float)(y + dir * ox * sp + py * cp)};
        vv->color = {row_c[row][0], row_c[row][1], row_c[row][2], fa(a) / 255.0f};
        vv->tex_coord = {0, 0};
      }
    }
    int idx[324];
    for (int row = 0; row < 3; row++) {
      for (int i = 0; i < FN; i++) {
        int b0 = row * (FN + 1) + i, b1 = (row + 1) * (FN + 1) + i;
        int o = (row * FN + i) * 6;
        idx[o] = b0; idx[o + 1] = b0 + 1; idx[o + 2] = b1 + 1;
        idx[o + 3] = b0; idx[o + 4] = b1 + 1; idx[o + 5] = b1;
      }
    }
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4 * (FN + 1), idx, 18 * FN);
  }
  // Lateral line: a fine bright seam following the wave, nose to peduncle.
  for (int sl = 0; sl < 8; sl++) {
    double f0 = slice_f[sl], f1 = slice_f[sl + 1];
    lineRGBA(F.s, (int)FP(len * (0.34 - f0 * 0.78), SPINE(f0) - hgt * 0.02),
             (int)FP(len * (0.34 - f1 * 0.78), SPINE(f1) - hgt * 0.02),
             (Uint8)(r + (255 - r) * 0.55), (Uint8)(g + (255 - g) * 0.55),
             (Uint8)(b + (255 - b) * 0.55), fa(a * 0.35));
  }
  // Dorsal rim light: the surface lights the top edge of the back. A cool
  // white polyline hugging the upper silhouette, brightest mid-body.
  if (len > 10.0 * F.u) {
    for (int sl = 0; sl < 8; sl++) {
      double f0 = slice_f[sl], f1 = slice_f[sl + 1];
      double h0 = hgt * 0.5 * slice_h[sl], h1 = hgt * 0.5 * slice_h[sl + 1];
      double rim = 0.22 * (1.0 - fabs(f0 - 0.4) * 1.4);
      if (rim <= 0.02) continue;
      lineRGBA(F.s, (int)FP(len * (0.34 - f0 * 0.78), SPINE(f0) - h0 * 0.92),
               (int)FP(len * (0.34 - f1 * 0.78), SPINE(f1) - h1 * 0.92),
               200, 220, 235, fa(a * rim));
    }
    // Specular hot spot: one small bright patch on the shoulder where the
    // down-light catches the curve of the flank.
    filledEllipseRGBA(F.s, (int)FP(len * 0.14, SPINE(0.26) - hgt * 0.16),
                      (int)(len * 0.07), (int)(hgt * 0.08), 225, 235, 245, fa(a * 0.28));
  }
  // Scale texture: staggered rows of tiny arcs on the flank, following the
  // wave. Only on big fish — at distance scales dissolve into sheen.
  if (len > 30.0 * F.u) {
    for (int row = 0; row < 3; row++) {
      double ry = -hgt * 0.12 + row * hgt * 0.16;
      for (int col = 0; col < 7; col++) {
        double f = 0.16 + col * 0.10 + (row % 2) * 0.05;
        double sx2 = len * (0.34 - f * 0.78);
        double sy2 = SPINE(f) + ry;
        double sr = len * 0.035;
        // A scale = a faint dark lower arc + a lit upper edge pixel.
        lineRGBA(F.s, (int)FP(sx2 - sr, sy2), (int)FP(sx2, sy2 + sr * 0.7),
                 (Uint8)(r * 0.55), (Uint8)(g * 0.57), (Uint8)(b * 0.6), fa(a * 0.22));
        lineRGBA(F.s, (int)FP(sx2, sy2 + sr * 0.7), (int)FP(sx2 + sr, sy2),
                 (Uint8)(r * 0.55), (Uint8)(g * 0.57), (Uint8)(b * 0.6), fa(a * 0.22));
        pixelRGBA(F.s, (int)FP(sx2, sy2 - sr * 0.3),
                  (Uint8)(r + (255 - r) * 0.5), (Uint8)(g + (255 - g) * 0.5),
                  (Uint8)(b + (255 - b) * 0.5), fa(a * 0.3));
      }
    }
  }
  // Pectoral fin: translucent membrane with three rays, sculling gently
  // behind the gill (slower than the tail).
  {
    double paddle = sin(tail_beat * 0.5) * hgt * 0.14;
    double p0x = len * 0.14, p0y = hgt * 0.1;
    double p1x = -len * 0.02, p1y = hgt * 0.5 + paddle;
    double p2x = len * 0.02, p2y = hgt * 0.16;
    filledTrigonRGBA(F.s, (int)FP(p0x, p0y), (int)FP(p1x, p1y), (int)FP(p2x, p2y),
                     dr, dg, db, fa(a * 0.55));
    if (len > 14.0 * F.u) {
      for (int ray = 0; ray < 3; ray++) {
        double rf = 0.25 + ray * 0.25;
        lineRGBA(F.s, (int)FP(p0x, p0y),
                 (int)FP(p0x + (p1x - p0x) * rf + (p2x - p0x) * 0.2,
                         p0y + (p1y - p0y) * rf),
                 (Uint8)(r * 0.5), (Uint8)(g * 0.52), (Uint8)(b * 0.56), fa(a * 0.5));
      }
    }
  }
  // Gill plate: a curved operculum — shaded arc, lit rim, and the dark gill
  // slit behind it. Three short segments approximate the curve.
  {
    double gx0 = len * 0.22, gx1 = len * 0.185, gx2 = len * 0.17;
    lineRGBA(F.s, (int)FP(gx0, -hgt * 0.26), (int)FP(gx1, 0), dr, dg, db, fa(a * 0.55));
    lineRGBA(F.s, (int)FP(gx1, 0), (int)FP(gx2, hgt * 0.24), dr, dg, db, fa(a * 0.55));
    lineRGBA(F.s, (int)FP(gx0 + len * 0.015, -hgt * 0.22), (int)FP(gx1 + len * 0.015, 0),
             lr, lg, lb, fa(a * 0.3));
    lineRGBA(F.s, (int)FP(gx1 + len * 0.015, 0), (int)FP(gx2 + len * 0.015, hgt * 0.2),
             lr, lg, lb, fa(a * 0.3));
    if (len > 20.0 * F.u)
      lineRGBA(F.s, (int)FP(gx2 - len * 0.01, -hgt * 0.14),
               (int)FP(gx2 - len * 0.02, hgt * 0.14),
               (Uint8)(r * 0.35), (Uint8)(g * 0.35), (Uint8)(b * 0.38), fa(a * 0.5));
  }
  // Mouth: a short slightly-downturned line at the snout, with a lip hint.
  if (len > 16.0 * F.u) {
    lineRGBA(F.s, (int)FP(len * 0.335, hgt * 0.02), (int)FP(len * 0.27, hgt * 0.06),
             (Uint8)(r * 0.4), (Uint8)(g * 0.4), (Uint8)(b * 0.44), fa(a * 0.6));
    pixelRGBA(F.s, (int)FP(len * 0.335, hgt * 0.0),
              (Uint8)(r + (255 - r) * 0.4), (Uint8)(g + (255 - g) * 0.4),
              (Uint8)(b + (255 - b) * 0.4), fa(a * 0.4));
  }
  // Nostril: one dark pixel between eye and snout on big fish.
  if (len > 30.0 * F.u)
    pixelRGBA(F.s, (int)FP(len * 0.31, -hgt * 0.06),
              (Uint8)(r * 0.3), (Uint8)(g * 0.3), (Uint8)(b * 0.33), fa(a * 0.6));
  // Eye: layered — silver iris ring, black pupil, twin speculars (the big
  // one upper-left, a faint counter-glint lower-right). Real eyes are wet.
  if (eye) {
    int er = len > 24.0 * F.u ? (int)(1.8 * F.u) : 1;
    if (er < 1) er = 1;
    if (er > 1) {
      filledCircleRGBA(F.s, (int)FP(len * 0.28, -hgt * 0.10), er + 1,
                       (Uint8)(r * 0.45), (Uint8)(g * 0.47), (Uint8)(b * 0.5), fa(a * 0.8));
      filledCircleRGBA(F.s, (int)FP(len * 0.28, -hgt * 0.10), er,
                       170, 180, 190, fa(a * 0.9));
    }
    filledCircleRGBA(F.s, (int)FP(len * 0.28, -hgt * 0.10), er > 1 ? er - 1 : 1,
                     10, 12, 16, fa(a * 0.95));
    pixelRGBA(F.s, (int)FP(len * 0.285, -hgt * 0.15), 235, 242, 250, fa(a * 0.95));
    if (er > 1)
      pixelRGBA(F.s, (int)FP(len * 0.275, -hgt * 0.06), 180, 195, 210, fa(a * 0.4));
  }
  #undef FFIN
  #undef FP
  #undef SPINE
}

// Burst-and-coast swimming: real fish do not glide at constant speed. They
// flick a few tail beats, surge, then coast and sink a little, hesitating
// before the next burst. Returns 0..1 effort for the current moment; each
// fish gets its own rhythm from `id`. Feed the integral into position (see
// swim_distance) and the effort into tail-beat speed.
static double swim_effort(double t, int id) {
  double period = 2.6 + frnd(id, 231) * 2.4;          // 2.6..5 s per cycle
  double phase = fmod(t / period + frnd(id, 232), 1.0);
  double burst_len = 0.22 + frnd(id, 233) * 0.18;     // burst is 22..40% of cycle
  // Smooth ramp up, hold, ramp down — never a step.
  double up = smooth_step(0.0, 0.08, phase);
  double down = 1.0 - smooth_step(burst_len, burst_len + 0.14, phase);
  return up * down;
}

// Time-integral of swim_effort, closed form (pure function of t). The pulse
// is smooth_step up over [0, 0.08], flat to burst_len, smooth_step down over
// [burst_len, burst_len + 0.14]; smooth_step integrates to half its ramp, so
// the per-cycle area is burst_len - 0.08 + 0.04 + 0.07 = burst_len + 0.03.
static double effort_integral(double t, int id) {
  double period = 2.6 + frnd(id, 231) * 2.4;
  double burst_len = 0.22 + frnd(id, 233) * 0.18;
  const double up = 0.08, down = 0.14;
  double mean = burst_len - up + up * 0.5 + down * 0.5;
  double cycles = floor(t / period);
  double ph = t / period - cycles;                     // 0..1 within cycle
  // smooth_step(0,1,x) = 3x²-2x³ integrates to x³ - x⁴/2 (area 0.5 full ramp).
  double e = 0.0;
  if (ph > 0.0) {
    double q = ph < up ? ph / up : 1.0;
    e += up * (q * q * q - q * q * q * q * 0.5);
  }
  if (ph > up) e += (ph < burst_len ? ph : burst_len) - up;
  if (ph > burst_len) {
    double q = (ph < burst_len + down ? ph - burst_len : down) / down;
    e += down * (q - (q * q * q - q * q * q * q * 0.5));
  }
  return period * (cycles * mean + e);
}

// Distance travelled by a burst-and-coast swimmer: coast drift + effort
// integral. Continuous across cycle boundaries (no per-cycle hop).
static double swim_distance(double t, int id, double speed) {
  return speed * (effort_integral(t, id) + 0.25 * t);
}

// Tail-beat phase for a burst-and-coast swimmer: base rate + effort integral.
// Using the integral (not t*effort(t)) keeps the phase continuous — the tail
// accelerates into a burst and slows on the coast instead of strobing.
static double swim_beat(double t, int id, double base, double gain) {
  return base * t + gain * effort_integral(t, id);
}

// Lazy glide — the fishbounce.js feel done in closed form. A constant cruise
// plus two slow, bounded sine wobbles in POSITION:
//   x(t) = v·t + A1·sin(w1·t + p1) + A2·sin(w2·t + p2)
// Velocity is v + A1·w1·cos(...) + A2·w2·cos(...); the amplitudes are chosen
// so A·w stays well under v, meaning the fish NEVER stalls, reverses or jumps
// — it cruises forever with a gently wandering speed. Two incommensurate
// frequencies keep it from visibly repeating. Pure function of t, O(1).
// `speed` = base screen-widths per second; returns distance in those units.
static double glide_distance(double t, int id, double speed) {
  double w1 = 0.31 + frnd(id, 701) * 0.10;     // ~20 s period
  double w2 = 0.83 + frnd(id, 702) * 0.14;     // ~7 s period
  double p1 = frnd(id, 703) * SCENE_TAU;
  double p2 = frnd(id, 704) * SCENE_TAU;
  // Wobble velocity amplitude ≤ 0.30·speed total → speed stays in [0.7,1.3]·v.
  double a1 = 0.18 * speed / w1;
  double a2 = 0.12 * speed / w2;
  return speed * t + a1 * sin(w1 * t + p1) + a2 * sin(w2 * t + p2);
}

// Tail beat for a glider: steady rhythm with a faint slow wander, never a
// strobe. The tail keeps time with the cruise.
static double glide_beat(double t, int id, double base) {
  return base * t + 0.5 * sin(t * (0.6 + frnd(id, 705) * 0.2) + id);
}

// Vertical drift for a glider: a slow independent sine lane (the JS stepY
// wandered on its own), amplitude in u units. Never coupled to x.
static double glide_lane(double t, int id, double amp) {
  double w = 0.22 + frnd(id, 706) * 0.12;
  return amp * F.u * sin(w * t + frnd(id, 707) * SCENE_TAU);
}

// A hovering fish's small hesitations: dart a few pixels, hold, drift back.
// Returns an offset in u units; smooth, never a jump.
static double hover_dart(double t, int id, double amp) {
  double period = 3.2 + frnd(id, 234) * 2.8;
  double phase = fmod(t / period + frnd(id, 235), 1.0);
  double dart = smooth_step(0.0, 0.1, phase) * (1.0 - smooth_step(0.35, 0.75, phase));
  return (dart - 0.25) * amp * F.u;
}

// Squid/jelly jet cycle: mantle fills slowly, contracts in one sharp pulse,
// then a long glide. Returns 0..1 contraction; `dist` is the distance
// integral (glide + pulse) — jet-and-coast surges, not a slide.
static double squid_jet(double t, int id, double *dist, double speed) {
  double period = 2.2 + frnd(id, 241) * 1.6;
  double ph = fmod(t / period + frnd(id, 242), 1.0);
  // Contraction: quick squeeze over 0.10..0.22, refill over 0.22..0.34.
  double squeeze = smooth_step(0.10, 0.22, ph) * (1.0 - smooth_step(0.22, 0.34, ph));
  double cycles = floor(t / period + frnd(id, 242));
  // Per-cycle distance: glide 0.55 + pulse area (up ramp 0.06 + down ramp 0.06).
  double mean = 0.55 + 0.12;
  double e = 0.0;
  if (ph > 0.10) {
    double q = ph < 0.22 ? (ph - 0.10) / 0.12 : 1.0;
    e += 0.12 * (q * q * q - q * q * q * q * 0.5);
  }
  if (ph > 0.22) {
    double q = ph < 0.34 ? (ph - 0.22) / 0.12 : 1.0;
    e += 0.12 * (q - (q * q * q - q * q * q * q * 0.5));
  }
  *dist = speed * period * (cycles * mean + ph * 0.55 + e);
  return squeeze;
}

// Undulating sea floor: height at x from three static sines (terrain must
// not crawl). base = mean floor y, amp in px (pass N*F.u).
static double floor_h(double x, double base, double amp) {
  return base + amp * (0.55 * sin(x / (97.0 * F.u) + 1.7) +
                       0.30 * sin(x / (41.0 * F.u) + 4.2) +
                       0.15 * sin(x / (17.0 * F.u) + 0.6));
}

// The sea floor as PAINTED SEDIMENT, not line art: one smooth quad-strip
// silhouette (fine stations, no jagged steps), vertex-gradient shading from
// the lit crest colour down through the base colour into darkness, a soft
// crest highlight band, then deterministic grain and low dune shadows so
// the surface has material. Same signature — every scene upgrades at once.
static void floor_undulate(double base, double amp, int r, int g, int b,
                           int rr, int rg, int rb, double a) {
  // Fine silhouette: 3px stations (min 2) — the profile reads as a curve.
  int step = (int)(3.0 * F.u);
  if (step < 2) step = 2;
  int n = F.s->w / step + 2;
  if (n > 512) { n = 512; step = F.s->w / 510 + 1; }
  double fx[512], fy[512];
  for (int i = 0; i < n; i++) {
    fx[i] = i * step;
    fy[i] = floor_h(fx[i], base, amp);
  }
  // Body: three colour rows — lit crest at the profile, base sediment a
  // little down, near-black at the frame bottom. True vertical gradient.
  {
    SDL_Vertex v[1536];
    double dark = 0.30;
    float cr = rr / 255.0f, cg = rg / 255.0f, cb = rb / 255.0f;
    float mr = r / 255.0f, mg = g / 255.0f, mb = b / 255.0f;
    float dr = (float)(r * dark / 255.0), dg = (float)(g * dark / 255.0),
          db = (float)(b * dark / 255.0);
    for (int i = 0; i < n; i++) {
      double ymid = fy[i] + (F.s->h - fy[i]) * 0.30;
      v[i].position = {(float)fx[i], (float)fy[i]};
      v[i].color = {cr, cg, cb, fa(a) / 255.0f};
      v[i].tex_coord = {0, 0};
      v[n + i].position = {(float)fx[i], (float)ymid};
      v[n + i].color = {mr, mg, mb, fa(a) / 255.0f};
      v[n + i].tex_coord = {0, 0};
      v[2 * n + i].position = {(float)fx[i], (float)F.s->h};
      v[2 * n + i].color = {dr, dg, db, fa(a) / 255.0f};
      v[2 * n + i].tex_coord = {0, 0};
    }
    int idx[6132];
    int o = 0;
    for (int row = 0; row < 2; row++) {
      for (int i = 0; i < n - 1; i++) {
        int b0 = row * n + i, b1 = (row + 1) * n + i;
        idx[o++] = b0; idx[o++] = b0 + 1; idx[o++] = b1 + 1;
        idx[o++] = b0; idx[o++] = b1 + 1; idx[o++] = b1;
      }
    }
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 3 * n, idx, o);
  }
  // Crest highlight: a soft band just under the profile, fading down — the
  // down-light catches the top of the sediment.
  {
    SDL_Vertex v[1024];
    for (int i = 0; i < n; i++) {
      v[i].position = {(float)fx[i], (float)fy[i]};
      v[i].color = {rr / 255.0f, rg / 255.0f, rb / 255.0f, fa(a * 0.5) / 255.0f};
      v[i].tex_coord = {0, 0};
      v[n + i].position = {(float)fx[i], (float)(fy[i] + 7.0 * F.u)};
      v[n + i].color = {rr / 255.0f, rg / 255.0f, rb / 255.0f, 0.0f};
      v[n + i].tex_coord = {0, 0};
    }
    int idx[3066];
    int o = 0;
    for (int i = 0; i < n - 1; i++) {
      idx[o++] = i; idx[o++] = i + 1; idx[o++] = n + i + 1;
      idx[o++] = i; idx[o++] = n + i + 1; idx[o++] = n + i;
    }
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 2 * n, idx, o);
  }
  // Material: deterministic grain (two tones), sparse pebbles with lit tops,
  // and long low dune shadows following the profile. Static — terrain must
  // not crawl; seeded off the colours so scenes differ.
  int salt = 900 + r * 3 + g * 5 + b * 7;
  int grains = F.s->w / 3;
  for (int i = 0; i < grains; i++) {
    double gx = frnd(i, salt) * F.s->w;
    double gy = floor_h(gx, base, amp) + 3.0 * F.u +
                frnd(i, salt + 1) * (F.s->h - base) * 0.9;
    if (gy > F.s->h - 2) continue;
    double depth = (gy - base) / (F.s->h - base + 1.0);
    int lit = frnd(i, salt + 2) > 0.5;
    Uint8 gr = (Uint8)(lit ? rr : r * 0.55), gg = (Uint8)(lit ? rg : g * 0.55),
          gb = (Uint8)(lit ? rb : b * 0.55);
    pixelRGBA(F.s, (int)gx, (int)gy, gr, gg, gb, fa(a * (0.5 - depth * 0.3)));
  }
  for (int i = 0; i < 14; i++) {
    double px = frnd(i, salt + 3) * F.s->w;
    double py = floor_h(px, base, amp) + (2.0 + frnd(i, salt + 4) * 10.0) * F.u;
    double pr = (1.5 + frnd(i, salt + 5) * 2.5) * F.u;
    filledEllipseRGBA(F.s, (int)px, (int)py, (int)pr, (int)(pr * 0.6),
                      (Uint8)(r * 0.7), (Uint8)(g * 0.7), (Uint8)(b * 0.7), fa(a * 0.8));
    filledEllipseRGBA(F.s, (int)(px - pr * 0.2), (int)(py - pr * 0.25),
                      (int)(pr * 0.5), (int)(pr * 0.25),
                      (Uint8)rr, (Uint8)rg, (Uint8)rb, fa(a * 0.5));
  }
  // Dune shadows: wide soft ellipses hugging the profile's troughs.
  for (int i = 0; i < 5; i++) {
    double dx = (i + 0.3 + frnd(i, salt + 6) * 0.4) * F.s->w / 5.0;
    double dy = floor_h(dx, base, amp) + 12.0 * F.u;
    filledEllipseRGBA(F.s, (int)dx, (int)dy, (int)(60.0 * F.u), (int)(6.0 * F.u),
                      (Uint8)(r * 0.4), (Uint8)(g * 0.4), (Uint8)(b * 0.4), fa(a * 0.35));
  }
}

// A soft elliptical gradient patch: centre colour/alpha -> transparent rim.
// The workhorse for photographic shading — occlusion, soft shadows, sheen.
static void soft_ellipse(double x, double y, double rx, double ry,
                         double r, double g, double b, double a) {
  if (a <= 0.003 || rx < 1.0 || ry < 1.0) return;
  SDL_Vertex v[14];
  v[0].position = {(float)x, (float)y};
  v[0].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                (float)(fa(a) / 255.0)};
  v[0].tex_coord = {0, 0};
  for (int i = 0; i < 13; i++) {
    double ang = i / 12.0 * SCENE_TAU;
    v[i + 1].position = {(float)(x + cos(ang) * rx), (float)(y + sin(ang) * ry)};
    v[i + 1].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0), 0.0f};
    v[i + 1].tex_coord = {0, 0};
  }
  int idx[36];
  for (int i = 0; i < 12; i++) {
    idx[i * 3] = 0;
    idx[i * 3 + 1] = i + 1;
    idx[i * 3 + 2] = i + 2;
  }
  SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(F.s->renderer, NULL, v, 14, idx, 36);
}

// A boulder as a LIT ROCK: contact shadow on the sediment, lobed silhouette,
// then photographic shading — soft occlusion at the base, a broad gradient
// sheen from the down-light on the crown, dark gradient underside, mineral
// speckle. No seam lines, no hard crown ellipse.
static void boulder(double x, double y, double rw, int r, int g, int b, double a) {
  // Contact shadow: the rock sits IN the sediment.
  soft_ellipse(x, y + rw * 0.5, rw * 1.15, rw * 0.22, 0, 0, 0, a * 0.4);
  // Silhouette lobes (same shape as before — callers place by this).
  filledEllipseRGBA(F.s, (int)x, (int)y, (int)rw, (int)(rw * 0.62),
                    (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
  filledEllipseRGBA(F.s, (int)(x - rw * 0.35), (int)(y + rw * 0.1),
                    (int)(rw * 0.55), (int)(rw * 0.4), (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
  filledEllipseRGBA(F.s, (int)(x + rw * 0.3), (int)(y + rw * 0.12),
                    (int)(rw * 0.5), (int)(rw * 0.38), (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
  // Down-light: broad soft sheen across the crown, offset toward the light.
  soft_ellipse(x - rw * 0.15, y - rw * 0.32, rw * 0.75, rw * 0.34,
               r + (255 - r) * 0.5, g + (255 - g) * 0.5, b + (255 - b) * 0.5, a * 0.5);
  // Occlusion: soft dark pooling at the base and in the lobe creases.
  soft_ellipse(x, y + rw * 0.42, rw * 0.95, rw * 0.3, r * 0.25, g * 0.25, b * 0.25, a * 0.55);
  soft_ellipse(x - rw * 0.05, y + rw * 0.05, rw * 0.2, rw * 0.3, r * 0.3, g * 0.3, b * 0.3,
               a * 0.3);
  // Mineral speckle: deterministic grains, lit on top faces only.
  int salt = 1200 + (int)x + r;
  for (int i = 0; i < 18; i++) {
    double gx = x + (frnd(i, salt) - 0.5) * rw * 1.6;
    double gy = y + (frnd(i, salt + 1) - 0.5) * rw * 0.9;
    double dx = (gx - x) / rw, dy = (gy - y) / (rw * 0.62);
    if (dx * dx + dy * dy > 0.85) continue;
    int lit = gy < y;
    pixelRGBA(F.s, (int)gx, (int)gy,
              (Uint8)(lit ? r + (255 - r) * 0.4 : r * 0.5),
              (Uint8)(lit ? g + (255 - g) * 0.4 : g * 0.5),
              (Uint8)(lit ? b + (255 - b) * 0.4 : b * 0.5), fa(a * 0.5));
  }
}

// A soft round light pool: centre bright, rim transparent, one geometry fan.
// Replaces weapon_glow for anything bigger than ~12u (which reads as discs).
static void soft_glow(double x, double y, double rad, double r, double g, double b,
                      double a) {
  if (a <= 0.003 || rad < 1.0) return;
  SDL_Vertex v[10];
  v[0].position = {(float)x, (float)y};
  v[0].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                (float)(fa(a) / 255.0)};
  v[0].tex_coord = {0, 0};
  for (int i = 0; i < 9; i++) {
    double ang = i / 8.0 * SCENE_TAU;
    v[i + 1].position = {(float)(x + cos(ang) * rad), (float)(y + sin(ang) * rad)};
    v[i + 1].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0), 0.0f};
    v[i + 1].tex_coord = {0, 0};
  }
  int idx[24];
  for (int i = 0; i < 8; i++) {
    idx[i * 3] = 0;
    idx[i * 3 + 1] = i + 1;
    idx[i * 3 + 2] = i + 2;
  }
  SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(F.s->renderer, NULL, v, 10, idx, 24);
}

// Edge-on turn helper: a patrolling fish reversing direction foreshortens
// through a head-on view instead of mirroring in one frame. `vx,vy` are the
// path velocity (px/s); returns the apparent-length factor and writes pitch.
static double turn_face(double vx, double vy, double *pitch) {
  double face = fabs(vx) / (fabs(vx) + 18.0 * F.u);
  double p = atan2(vy, fabs(vx) + 12.0 * F.u);
  if (p > 0.5) p = 0.5;
  if (p < -0.5) p = -0.5;
  *pitch = (vx >= 0 ? 1 : -1) * p;
  return 0.30 + 0.70 * smooth_step(0.0, 0.55, face);
}

// A slow shark: long torso, high dorsal, crescent tail. Countershaded — dark
// steel back over a pale belly with a soft waterline between — gill slits,
// a second dorsal and anal fin, a black eye. Menace, but a real animal.
static void shark(double x, double y, double len, double dir, double beat, double shade,
                  double a) {
  double hgt = len * 0.22;
  Uint8 br = (Uint8)shade, bg = (Uint8)(shade + 4), bb = (Uint8)(shade + 8);
  Uint8 vr = (Uint8)(shade + 46), vg = (Uint8)(shade + 50), vb = (Uint8)(shade + 52);
  // Thunniform: front two-thirds rigid, wave only in the rear third.
  // f: 0 at mid-body, 1 at tail root; envelope f² keeps the head dead steady.
  #define SW(f) (sin(beat - (f) * 2.8) * hgt * 0.16 * (f) * (f))
  double root_y = SW(1.0);
  double tx = x - dir * len * 0.46;
  // Crescent tail on its own joint: pitches about the root, lagging the wave.
  double ta = (SW(1.0) - SW(0.6)) / (len * 0.18) + sin(beat - 3.6) * 0.45;
  double tc = cos(ta), ts = sin(ta);
  #define TF(ox, oy) (tx - dir * ((ox) * tc - (oy) * ts)), (y + root_y + (ox) * ts + (oy) * tc)
  filledTrigonRGBA(F.s, (int)tx, (int)(y + root_y),
                   (int)TF(len * 0.22, -hgt * 1.3),
                   (int)TF(len * 0.08, -hgt * 0.1), br, bg, bb, fa(a));
  filledTrigonRGBA(F.s, (int)tx, (int)(y + root_y),
                   (int)TF(len * 0.14, hgt * 0.7),
                   (int)TF(len * 0.04, hgt * 0.05), br, bg, bb, fa(a));
  // Second dorsal + anal fin, small, far back — the real shark silhouette.
  // Both ride the rear-third wave (f ~ 0.6..0.7 of the tail half).
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.3), (int)(y - hgt * 0.32 + SW(0.62)),
                   (int)(x - dir * len * 0.2), (int)(y - hgt * 0.32 + SW(0.5)),
                   (int)(x - dir * len * 0.31), (int)(y - hgt * 0.75 + SW(0.64)), br, bg, bb, fa(a));
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.3), (int)(y + hgt * 0.3 + SW(0.62)),
                   (int)(x - dir * len * 0.22), (int)(y + hgt * 0.3 + SW(0.52)),
                   (int)(x - dir * len * 0.3), (int)(y + hgt * 0.65 + SW(0.62)), br, bg, bb, fa(a));
  // Torso: ONE smooth quad-strip silhouette (the sea_cucumber technique) —
  // 15 stations sampled along the spine, top/bottom profiles filled as a
  // single polygon. No ellipse slices, so no scalloped coins. Front
  // two-thirds dead rigid (SW ~ f² is tiny there), rear third flexes.
  static const double sh_f[] = {0.0, 0.18, 0.36, 0.54, 0.72, 0.88, 1.0};
  static const double sh_h[] = {0.92, 1.00, 0.96, 0.84, 0.64, 0.44, 0.28};
  // Smooth profile interpolation across the 7 control stations (C++-safe:
  // no statement expressions, the harness compiles this file as C++).
  // The strip runs PAST the last station to a near-point tail root, so the
  // peduncle tapers to a close instead of ending in a vertical cut.
  const int SH_N = 20;
  double stx[22], sty[22], srh[22];
  for (int i = 0; i <= SH_N; i++) {
    // f: -0.30 (snout tip) .. 1.06 (past the tail root). The head is part
    // of the strip — no separate wedge, no seam.
    double f = -0.30 + (double)i / SH_N * 1.36;
    double fc = f < 0.0 ? 0.0 : (f > 1.0 ? 1.0 : f);
    double ff = fc * 6.0;
    int i0 = (int)ff;
    if (i0 > 5) i0 = 5;
    double t = ff - i0;
    double rh = hgt * 0.5 * (sh_h[i0] + (sh_h[i0 + 1] - sh_h[i0]) * t) * 1.06;
    if (f < 0.0) {
      // Snout taper: from full girth at f=0 to a rounded point at f=-0.30.
      double q = 1.0 + f / 0.30;                 // 0 at tip .. 1 at gill
      rh *= 0.12 + 0.88 * sin(q * SCENE_PI * 0.5);
    }
    if (f > 1.0) rh *= 1.0 - (f - 1.0) / 0.06 * 0.8;  // taper to 20% at the root
    stx[i] = x + dir * len * (0.24 - f * 0.70);
    sty[i] = y + SW(fc) + (f < 0.0 ? -f * hgt * 0.18 : 0.0);  // snout rides slightly high
    srh[i] = rh;
  }
  // Countershade: a FOUR-ROW strip — dark back at the top profile, mid
  // flank, pale belly, then back-coloured at the bottom profile so the
  // ventral edge closes smoothly into the silhouette. Vertex colours ramp
  // between rows: a true vertical gradient, no bands, no hard cut.
  {
    SDL_Vertex v[84];
    double row_f[4] = {-1.0, -0.15, 0.55, 1.0};
    float row_c[4][3] = {
        {br / 255.0f, bg / 255.0f, bb / 255.0f},
        {(float)((shade + 23) / 255.0), (float)((shade + 27) / 255.0),
         (float)((shade + 30) / 255.0)},
        {vr / 255.0f, vg / 255.0f, vb / 255.0f},
        {br / 255.0f, bg / 255.0f, bb / 255.0f}};
    for (int row = 0; row < 4; row++) {
      for (int i = 0; i <= SH_N; i++) {
        SDL_Vertex *vv = &v[row * (SH_N + 1) + i];
        vv->position = {(float)stx[i], (float)(sty[i] + srh[i] * row_f[row])};
        vv->color = {row_c[row][0], row_c[row][1], row_c[row][2], fa(a) / 255.0f};
        vv->tex_coord = {0, 0};
      }
    }
    int idx[360];
    for (int row = 0; row < 3; row++) {
      for (int i = 0; i < SH_N; i++) {
        int b0 = row * (SH_N + 1) + i, b1 = (row + 1) * (SH_N + 1) + i;
        int o = (row * SH_N + i) * 6;
        idx[o] = b0; idx[o + 1] = b0 + 1; idx[o + 2] = b1 + 1;
        idx[o + 3] = b0; idx[o + 4] = b1 + 1; idx[o + 5] = b1;
      }
    }
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4 * (SH_N + 1), idx, 18 * SH_N);
  }
  for (int sl = 0; sl < 6; sl++) {
    double f0 = sh_f[sl], f1 = sh_f[sl + 1];
    lineRGBA(F.s, (int)(x + dir * len * (0.24 - f0 * 0.70)), (int)(y + SW(f0) + hgt * 0.04),
             (int)(x + dir * len * (0.24 - f1 * 0.70)), (int)(y + SW(f1) + hgt * 0.04),
             (Uint8)(shade + 26), (Uint8)(shade + 30), (Uint8)(shade + 34), fa(a * 0.5));
  }
  // Dorsal rim light along the back, brightest mid-body — the surface glow
  // catches the top curve. Skipped for far silhouettes (shade < 20).
  if (shade >= 20 && len > 30.0 * F.u) {
    for (int sl = 0; sl < 6; sl++) {
      double f0 = sh_f[sl], f1 = sh_f[sl + 1];
      double h0 = hgt * 0.5 * sh_h[sl], h1 = hgt * 0.5 * sh_h[sl + 1];
      double rim = 0.20 * (1.0 - fabs(f0 - 0.35) * 1.6);
      if (rim <= 0.02) continue;
      lineRGBA(F.s, (int)(x + dir * len * (0.24 - f0 * 0.70)), (int)(y + SW(f0) - h0 * 0.9),
               (int)(x + dir * len * (0.24 - f1 * 0.70)), (int)(y + SW(f1) - h1 * 0.9),
               (Uint8)(shade + 90), (Uint8)(shade + 100), (Uint8)(shade + 110), fa(a * rim));
    }
  }
  // (The snout is part of the torso strip now — no separate wedge.)
  // Mouth: a slightly curved line under the snout, following its taper.
  lineRGBA(F.s, (int)(x + dir * len * 0.40), (int)(y + hgt * 0.16),
           (int)(x + dir * len * 0.50), (int)(y + hgt * 0.10),
           (Uint8)(shade > 10 ? shade - 10 : 0), (Uint8)(shade > 6 ? shade - 6 : 0),
           (Uint8)shade, fa(a * 0.8));
  lineRGBA(F.s, (int)(x + dir * len * 0.50), (int)(y + hgt * 0.10),
           (int)(x + dir * len * 0.545), (int)(y + hgt * 0.04),
           (Uint8)(shade > 10 ? shade - 10 : 0), (Uint8)(shade > 6 ? shade - 6 : 0),
           (Uint8)shade, fa(a * 0.7));
  // Gill slits: five short arcs behind the head.
  for (int gill = 0; gill < 5; gill++) {
    double gx = x + dir * len * (0.24 - gill * 0.035);
    lineRGBA(F.s, (int)gx, (int)(y - hgt * 0.22), (int)(gx - dir * len * 0.012),
             (int)(y + hgt * 0.2), (Uint8)(shade > 12 ? shade - 12 : 0),
             (Uint8)(shade > 8 ? shade - 8 : 0), (Uint8)(shade > 4 ? shade - 4 : 0),
             fa(a * 0.6));
  }
  // Dorsal: the signature, with a lit leading edge and internal rays.
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.05), (int)(y - hgt * 0.4),
                   (int)(x + dir * len * 0.16), (int)(y - hgt * 0.4),
                   (int)(x - dir * len * 0.14), (int)(y - hgt * 1.5), br, bg, bb, fa(a));
  lineRGBA(F.s, (int)(x + dir * len * 0.16), (int)(y - hgt * 0.4),
           (int)(x - dir * len * 0.14), (int)(y - hgt * 1.5),
           (Uint8)(shade + 22), (Uint8)(shade + 26), (Uint8)(shade + 30), fa(a * 0.5));
  if (len > 40.0 * F.u) {
    for (int ray = 0; ray < 3; ray++) {
      double rf = 0.25 + ray * 0.25;
      double bx = x + dir * len * (0.16 - 0.21 * rf);
      lineRGBA(F.s, (int)bx, (int)(y - hgt * 0.4),
               (int)(bx - dir * len * 0.10), (int)(y - hgt * (0.4 + 1.0 * rf)),
               (Uint8)(shade > 8 ? shade - 8 : 0), (Uint8)(shade > 4 ? shade - 4 : 0),
               (Uint8)shade, fa(a * 0.45));
    }
    // Caudal rays on the crescent lobes.
    for (int ray = 0; ray < 3; ray++) {
      double rf = 0.3 + ray * 0.3;
      lineRGBA(F.s, (int)tx, (int)(y + root_y),
               (int)TF(len * (0.08 + 0.13 * rf), -hgt * (0.1 + 1.15 * rf)),
               (Uint8)(shade > 8 ? shade - 8 : 0), (Uint8)(shade > 4 ? shade - 4 : 0),
               (Uint8)shade, fa(a * 0.45));
      lineRGBA(F.s, (int)tx, (int)(y + root_y),
               (int)TF(len * (0.05 + 0.09 * rf), hgt * (0.05 + 0.62 * rf)),
               (Uint8)(shade > 8 ? shade - 8 : 0), (Uint8)(shade > 4 ? shade - 4 : 0),
               (Uint8)shade, fa(a * 0.45));
    }
    // Lateral line: a faint sensory seam along the flank.
    lineRGBA(F.s, (int)(x + dir * len * 0.2), (int)(y - hgt * 0.05),
             (int)(x - dir * len * 0.4), (int)(y + SW(0.9) - hgt * 0.02),
             (Uint8)(shade + 30), (Uint8)(shade + 34), (Uint8)(shade + 38), fa(a * 0.3));
    // Nostril + wet eye glint.
    pixelRGBA(F.s, (int)(x + dir * len * 0.52), (int)(y - hgt * 0.02),
              (Uint8)(shade > 10 ? shade - 10 : 0), (Uint8)(shade > 6 ? shade - 6 : 0),
              (Uint8)shade, fa(a * 0.7));
  }
  // Pectoral, long and swept, with two rays.
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.1), (int)(y + hgt * 0.3),
                   (int)(x - dir * len * 0.12), (int)(y + hgt * 1.1),
                   (int)(x - dir * len * 0.05), (int)(y + hgt * 0.3),
                   (Uint8)(shade > 2 ? shade - 2 : 0), (Uint8)(shade + 2), (Uint8)(shade + 6),
                   fa(a));
  if (len > 40.0 * F.u) {
    for (int ray = 0; ray < 2; ray++) {
      double rf = 0.35 + ray * 0.3;
      lineRGBA(F.s, (int)(x + dir * len * (0.1 - 0.15 * rf)), (int)(y + hgt * 0.3),
               (int)(x + dir * len * (0.1 - 0.22 * rf)), (int)(y + hgt * (0.3 + 0.8 * rf)),
               (Uint8)(shade > 6 ? shade - 6 : 0), (Uint8)(shade > 2 ? shade - 2 : 0),
               (Uint8)(shade + 2), fa(a * 0.45));
    }
  }
  // The eye: small, black, dead calm — but wet: a silver ring and a glint.
  {
    int er = len > 100.0 * F.u ? 2 : 1;
    if (er > 1)
      filledCircleRGBA(F.s, (int)(x + dir * len * 0.44), (int)(y - hgt * 0.06), er + 1,
                       (Uint8)(shade + 40), (Uint8)(shade + 44), (Uint8)(shade + 48),
                       fa(a * 0.6));
    filledCircleRGBA(F.s, (int)(x + dir * len * 0.44), (int)(y - hgt * 0.06), er,
                     6, 8, 10, fa(a * 0.95));
    pixelRGBA(F.s, (int)(x + dir * len * 0.445), (int)(y - hgt * 0.1),
              225, 232, 240, fa(a * 0.85));
  }
  #undef TF
  #undef SW
}

// Rising bubble column.
static void bubbles(double x, double base_y, int count, double spread, double a) {
  for (int i = 0; i < count; i++) {
    double f = fmod(F.t * (0.05 + frnd(i, 31) * 0.05) + frnd(i, 32), 1.0);
    double bx = x + (frnd(i, 33) - 0.5) * spread + sin(f * 12.0 + i) * 3.0 * F.u;
    double by = base_y - f * base_y * 0.9;
    int r = 1 + (int)(frnd(i, 34) * 2.0 * F.u);
    circleRGBA(F.s, (int)bx, (int)by, r, 190, 215, 230, fa(a * (1.0 - f * 0.5)));
    pixelRGBA(F.s, (int)bx - r / 2, (int)by - r / 2, 225, 240, 250, fa(a * (1.0 - f * 0.5)));
  }
}

// Caustics (defined further down, after the sprites): forward-declared so
// any shallow scene can lay the dancing light net on its sand.
static void caustic_net(double y0, double y1, double cell, double strength,
                        double r, double g, double b);

// Depth fog: the bottom of the column sinks into darkness, so scenes read as
// deep water instead of a flat painted tank. One vertex-alpha quad: clear at
// 0.55h, full strength at the floor — no step edges (the old two-box version
// showed hard lines at 0.62h and 0.82h).
static void depth_fog(double r, double g, double b, double a) {
  double y0 = F.s->h * 0.55, y1 = F.s->h;
  SDL_Vertex v[4];
  v[0].position = {0.0f, (float)y0};
  v[1].position = {(float)F.s->w, (float)y0};
  v[2].position = {(float)F.s->w, (float)y1};
  v[3].position = {0.0f, (float)y1};
  for (int i = 0; i < 4; i++) {
    v[i].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                  (float)(fa(i >= 2 ? a : 0.0) / 255.0)};
    v[i].tex_coord = {0, 0};
  }
  static const int idx[6] = {0, 1, 2, 0, 2, 3};
  SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(F.s->renderer, NULL, v, 4, idx, 6);
}

// The surface far above: a wavering bright line with light pooling under it.
// Gives every open-water scene a "somewhere up there is the sun" ceiling.
static void surface_shimmer(double r, double g, double b, double strength) {
  double y0 = F.s->h * 0.035;
  // Light pooling under the surface: one vertex-alpha band, bright at the
  // line and dissolving downward — the surface actually lights the water.
  {
    double y1 = y0 + 26.0 * F.u;
    SDL_Vertex v[4];
    v[0].position = {0.0f, (float)y0};
    v[1].position = {(float)F.s->w, (float)y0};
    v[2].position = {(float)F.s->w, (float)y1};
    v[3].position = {0.0f, (float)y1};
    for (int i = 0; i < 4; i++) {
      v[i].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                    (float)(fa(i < 2 ? strength * 0.35 : 0.0) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4, idx, 6);
  }
  for (int seg = 0; seg < 12; seg++) {
    double x0 = seg * F.s->w / 12.0, x1 = (seg + 1) * F.s->w / 12.0;
    double w0 = sin(F.t * 0.9 + seg * 1.1) * 3.0 * F.u;
    double w1 = sin(F.t * 0.9 + (seg + 1) * 1.1) * 3.0 * F.u;
    lineRGBA(F.s, (int)x0, (int)(y0 + w0), (int)x1, (int)(y0 + w1),
             (Uint8)r, (Uint8)g, (Uint8)b, fa(strength));
    lineRGBA(F.s, (int)x0, (int)(y0 + w0 + 3.0 * F.u), (int)x1,
             (int)(y0 + w1 + 3.0 * F.u), (Uint8)r, (Uint8)g, (Uint8)b, fa(strength * 0.4));
  }
}

// Kind 0: the kelp forest. Green-gold light through tall swaying ribbons
// rooted in a rocky floor. A kelp bass patrols its territory in bursts;
// two depth layers of silver fish thread the stalks; rockfish hold station
// near the holdfasts. Every ~32 s a shadow passes overhead and the whole
// forest freezes for a beat.
static void fish_kelp_forest(void) {
  water(14, 42, 38, 4, 14, 12, 0.96);
  surface_shimmer(180, 210, 150, 0.25);
  god_rays(5, F.s->w * 0.15, F.s->w * 0.6, 150, 190, 120, 0.10, 100);
  double t32 = fmod(F.t, 32.0);
  double threat = smooth_step(14, 16, t32) * (1.0 - smooth_step(19, 22, t32));
  double floor_y = F.s->h * 0.88;
  floor_undulate(floor_y, 14.0 * F.u, 26, 38, 30, 58, 84, 52, 0.95);
  // Green-gold sunlight dancing on the forest floor.
  caustic_net(floor_y - 10.0 * F.u, F.s->h, 60.0 * F.u, 0.16, 190, 220, 150);
  // The passing shadow: a dim shark silhouette high in the water.
  if (threat > 0.01) {
    double shx = F.s->w * (-0.2 + smooth_step(13, 23, t32) * 1.4);
    shark(shx, F.s->h * 0.12, 70.0 * F.u, 1, swim_beat(F.t, 120, 1.0, 1.5), 8,
          0.25 * threat);
  }
  // Back kelp, dim, rooted in holdfast mounds.
  for (int i = 0; i < 7; i++) {
    double x = (i + 0.3 + frnd(i, 51) * 0.5) * F.s->w / 7.0;
    double by = floor_h(x, floor_y, 14.0 * F.u) + 4.0 * F.u;
    filledEllipseRGBA(F.s, (int)x, (int)by, (int)(10.0 * F.u), (int)(4.0 * F.u),
                      34, 48, 28, fa(0.6));
    kelp(x, by, F.s->h * (0.75 + frnd(i, 52) * 0.25), 3.0 * F.u, i * 1.3,
         22, 52, 34, 0.55);
  }
  // Far school: small, dim, high in the water — lazy cruise, never surging.
  for (int i = 0; i < 5; i++) {
    double dist = glide_distance(F.t, i, 0.045) + i * 0.27;
    double f = fmod(dist, 1.3) - 0.15;
    double fx = f * F.s->w;
    double fy = F.s->h * 0.30 + glide_lane(F.t, i, 16.0) * (1.0 - 0.5 * threat);
    fish(fx, fy, (10.0 + frnd(i, 53) * 4.0) * F.u, 1, 0.0,
         glide_beat(F.t, i, 5.0), 90, 110, 108, 0.35, false);
  }
  // The kelp bass: a lazy continuous cruise across the territory. At each end
  // it rounds the turn with a brief eased pitch dip — constant size, never
  // shrinks — then swims back the other way.
  {
    double s = glide_distance(F.t, 100, 0.045);
    double c = fmod(s, 2.0);
    double p = c < 1.0 ? c : 2.0 - c;
    int dir = c < 1.0 ? 1 : -1;
    double bx = F.s->w * (0.12 + 0.76 * p);
    double by = F.s->h * 0.55 + glide_lane(F.t, 100, 12.0);
    double pitch = 0.0;
    // Smooth turn: a sine pitch dip over the last/first 6% of each leg.
    double edge = c < 1.0 ? c : 2.0 - c;          // 0 at either end, 1 mid-leg
    double turn = 1.0 - smooth_step(0.0, 0.06, edge);
    pitch = -0.35 * turn * (c < 1.0 ? 1 : -1);
    fish(bx, by, 44.0 * F.u, dir, pitch, glide_beat(F.t, 100, 4.5),
         128, 110, 70, 0.9, true);
  }
  // Near school: bigger, brighter, lower — same lazy cruise.
  for (int i = 5; i < 9; i++) {
    double dist = glide_distance(F.t, i, 0.05) + i * 0.27;
    double f = fmod(dist, 1.3) - 0.15;
    double fx = f * F.s->w;
    double fy = F.s->h * 0.50 + glide_lane(F.t, i, 16.0) * (1.0 - 0.5 * threat);
    fish(fx, fy, (18.0 + frnd(i, 53) * 6.0) * F.u, 1, 0.0,
         glide_beat(F.t, i, 5.5), 176, 196, 196, 0.85, true);
  }
  // Two resident rockfish by the holdfasts, breathing, occasional small dart.
  for (int i = 0; i < 2; i++) {
    double rx = F.s->w * (i == 0 ? 0.18 : 0.80);
    double ry = floor_h(rx, floor_y, 14.0 * F.u) - 30.0 * F.u + hover_dart(F.t, 110 + i, 5.0);
    fish(rx + hover_dart(F.t, 112 + i, 4.0), ry, 20.0 * F.u, i == 0 ? 1 : -1, 0.0,
         F.t * 0.8 + i, 110, 70, 50, 0.85, true);
  }
  // Front kelp, bright, with holdfasts and pneumatocyst bladders at blade roots.
  for (int i = 0; i < 5; i++) {
    double x = (i + 0.6 + frnd(i, 54) * 0.4) * F.s->w / 5.0;
    double by = floor_h(x, floor_y, 14.0 * F.u) + 4.0 * F.u;
    filledEllipseRGBA(F.s, (int)x, (int)by, (int)(13.0 * F.u), (int)(5.0 * F.u),
                      34, 48, 28, fa(0.85));
    for (int root = 0; root < 4; root++) {
      double ra = (root / 3.0 - 0.5) * 1.6;
      thickLineRGBA(F.s, (int)x, (int)by, (int)(x + sin(ra) * 9.0 * F.u),
                    (int)(by + 3.0 * F.u), (int)(2.0 * F.u), 30, 44, 26, fa(0.8));
    }
    kelp(x, by, F.s->h * (0.9 + frnd(i, 55) * 0.15), 4.5 * F.u, i * 2.1 + 3.0,
         38, 84, 46, 0.85);
  }
  particulate(50, 180, 200, 160, 0.35);
}

// A tuna: fusiform, slim, lunate tail, yellow finlets — not a shark.
static void tuna(double x, double y, double len, double dir, double beat, double a) {
  double hgt = len * 0.24;
  Uint8 br = 36, bg = 52, bb = 78;
  // Thunniform like shark(): front rigid, wave only in the rear third.
  // f: 0 at mid-body, 1 at tail root; f² keeps the head dead steady.
  #define TW(f) (sin(beat - (f) * 2.8) * hgt * 0.14 * (f) * (f))
  double root_y = TW(1.0);
  double tx = x - dir * len * 0.34;
  // Lunate tail on its own joint: pitches about the root, lagging the wave.
  double ta = (TW(1.0) - TW(0.6)) / (len * 0.16) + sin(beat - 3.6) * 0.4;
  double tc = cos(ta), ts = sin(ta);
  #define TTF(ox, oy) (tx - dir * ((ox) * tc - (oy) * ts)), (y + root_y + (ox) * ts + (oy) * tc)
  filledTrigonRGBA(F.s, (int)tx, (int)(y + root_y),
                   (int)TTF(len * 0.18, -hgt * 0.7),
                   (int)TTF(len * 0.10, hgt * 0.02), br, bg, bb, fa(a));
  filledTrigonRGBA(F.s, (int)tx, (int)(y + root_y),
                   (int)TTF(len * 0.18, hgt * 0.7),
                   (int)TTF(len * 0.10, -hgt * 0.02), br, bg, bb, fa(a));
  // Body: ONE smooth quad-strip (same technique as fish()/shark()) — 13
  // stations nose to tail root, four colour rows: dark steel back, mid
  // blue, silver flank, pale belly closing back to dark at the ventral
  // edge. Rear stations ride the wave; no ellipse coins.
  static const double sf[] = {0.34, 0.17, 0.0, -0.17, -0.34};
  static const double sh[] = {0.5, 0.9, 1.0, 0.8, 0.4};
  static const double sfw[] = {0.0, 0.0, 0.0, 0.5, 1.0};
  {
    const int TN = 12;
    SDL_Vertex v[52];
    float row_c[4][3] = {
        {br / 255.0f, bg / 255.0f, bb / 255.0f},
        {90 / 255.0f, 110 / 255.0f, 136 / 255.0f},
        {150 / 255.0f, 170 / 255.0f, 190 / 255.0f},
        {205 / 255.0f, 215 / 255.0f, 225 / 255.0f}};
    double row_f[4] = {-1.0, -0.25, 0.3, 0.85};
    for (int i = 0; i <= TN; i++) {
      double f = (double)i / TN;               // 0 nose .. 1 tail root
      double ff = f * 4.0;
      int i0 = (int)ff;
      if (i0 > 3) i0 = 3;
      double t = ff - i0;
      double rh = hgt * 0.5 * (sh[i0] + (sh[i0 + 1] - sh[i0]) * t);
      double wave = sfw[i0] + (sfw[i0 + 1] - sfw[i0]) * t;
      double ox = x + dir * len * (0.34 - f * 0.68);
      double oy = y + TW(wave);
      for (int row = 0; row < 4; row++) {
        SDL_Vertex *vv = &v[row * (TN + 1) + i];
        vv->position = {(float)ox, (float)(oy + rh * row_f[row])};
        vv->color = {row_c[row][0], row_c[row][1], row_c[row][2], fa(a) / 255.0f};
        vv->tex_coord = {0, 0};
      }
    }
    int idx[216];
    for (int row = 0; row < 3; row++) {
      for (int i = 0; i < TN; i++) {
        int b0 = row * (TN + 1) + i, b1 = (row + 1) * (TN + 1) + i;
        int o = (row * TN + i) * 6;
        idx[o] = b0; idx[o + 1] = b0 + 1; idx[o + 2] = b1 + 1;
        idx[o + 3] = b0; idx[o + 4] = b1 + 1; idx[o + 5] = b1;
      }
    }
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4 * (TN + 1), idx, 18 * TN);
  }
  // Dorsal rim light along the rigid front two-thirds.
  if (len > 30.0 * F.u) {
    for (int i = 0; i < 4; i++) {
      double rim = 0.22 * (1.0 - fabs(sf[i] - 0.1) * 2.0);
      if (rim <= 0.02) continue;
      lineRGBA(F.s, (int)(x + dir * len * sf[i]),
               (int)(y + TW(sfw[i]) - hgt * sh[i] * 0.46),
               (int)(x + dir * len * sf[i + 1]),
               (int)(y + TW(sfw[i + 1]) - hgt * sh[i + 1] * 0.46),
               170, 195, 220, fa(a * rim));
    }
  }
  // Finlets: five small yellow triangles top and bottom along the rear third,
  // riding the same wave as the slices beneath them.
  for (int f = 0; f < 5; f++) {
    double fx = x - dir * len * (0.12 + f * 0.055);
    double fy = y + TW((0.12 + f * 0.055) / 0.34);
    filledTrigonRGBA(F.s, (int)fx, (int)(fy - hgt * 0.36),
                     (int)(fx - dir * len * 0.03), (int)(fy - hgt * 0.36),
                     (int)(fx - dir * len * 0.015), (int)(fy - hgt * 0.55),
                     200, 180, 60, fa(a * 0.9));
    filledTrigonRGBA(F.s, (int)fx, (int)(fy + hgt * 0.36),
                     (int)(fx - dir * len * 0.03), (int)(fy + hgt * 0.36),
                     (int)(fx - dir * len * 0.015), (int)(fy + hgt * 0.55),
                     200, 180, 60, fa(a * 0.9));
  }
  #undef TTF
  #undef TW
  // Dorsal: membrane + rays + lit leading edge.
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.05), (int)(y - hgt * 0.45),
                   (int)(x - dir * len * 0.1), (int)(y - hgt * 0.45),
                   (int)(x - dir * len * 0.12), (int)(y - hgt * 0.95), br, bg, bb, fa(a * 0.7));
  if (len > 30.0 * F.u) {
    for (int ray = 0; ray < 3; ray++) {
      double rf = 0.25 + ray * 0.25;
      double bx = x + dir * len * (0.05 - 0.15 * rf);
      lineRGBA(F.s, (int)bx, (int)(y - hgt * 0.45),
               (int)(bx - dir * len * 0.06), (int)(y - hgt * (0.45 + 0.45 * rf)),
               24, 36, 56, fa(a * 0.5));
    }
    lineRGBA(F.s, (int)(x + dir * len * 0.05), (int)(y - hgt * 0.45),
             (int)(x - dir * len * 0.12), (int)(y - hgt * 0.95),
             120, 145, 175, fa(a * 0.4));
    // Mouth + nostril.
    lineRGBA(F.s, (int)(x + dir * len * 0.335), (int)(y + hgt * 0.02),
             (int)(x + dir * len * 0.27), (int)(y + hgt * 0.06), 20, 30, 48, fa(a * 0.6));
    pixelRGBA(F.s, (int)(x + dir * len * 0.31), (int)(y - hgt * 0.05), 18, 26, 42, fa(a * 0.6));
  }
  // Eye: silver ring, black pupil, wet glint.
  {
    int er = len > 60.0 * F.u ? 2 : 1;
    if (er > 1)
      filledCircleRGBA(F.s, (int)(x + dir * len * 0.36), (int)(y - hgt * 0.08), er + 1,
                       160, 175, 190, fa(a * 0.7));
    filledCircleRGBA(F.s, (int)(x + dir * len * 0.36), (int)(y - hgt * 0.08), er,
                     10, 12, 16, fa(a));
    pixelRGBA(F.s, (int)(x + dir * len * 0.37), (int)(y - hgt * 0.12), 225, 235, 245,
              fa(a * 0.9));
  }
}

// Kind 1: the sardine run. A vast bait ball wheeling as one body in the blue.
// Every ~30 s a tuna cuts the lower edge: the ball flash-expands, a vacuole
// opens around the predator, then the shoal re-forms. A second, far ball
// wheels the other way; a shark silhouette circles below.
static void fish_sardine_run(void) {
  water(10, 34, 62, 3, 10, 26, 0.96);
  surface_shimmer(150, 195, 230, 0.28);
  god_rays(4, F.s->w * 0.3, F.s->w * 0.5, 120, 170, 210, 0.08, 200);
  double t30 = fmod(F.t, 30.0);
  double cx = F.s->w * (0.5 + 0.06 * sin(SCENE_TAU * F.t / 30.0));
  double cy = F.s->h * (0.42 + 0.04 * sin(SCENE_TAU * F.t / 15.0 + 1.0));
  // The tuna's attack window and position (cuts the ball's lower edge).
  double threat = smooth_step(9, 11, t30) * (1.0 - smooth_step(14, 17, t30));
  double tx = F.s->w * (-0.2 + 1.4 * smooth_step(9, 16, t30));
  double ty = cy + F.s->h * 0.10;
  // Far ball: small, dim, counter-rotating, for depth. Same shear as the
  // main ball so it reads as a shoal, not a spinning disc.
  double spin_far = -glide_distance(F.t, 902, 0.5);
  for (int i = 0; i < 25; i++) {
    double rr = 0.3 + frnd(i, 64) * 0.7;
    double ang = frnd(i, 65) * SCENE_TAU + spin_far * (1.3 - 0.6 * rr);
    double fx = F.s->w * 0.72 + cos(ang) * rr * F.s->w * 0.07;
    double fy = F.s->h * 0.30 + sin(ang) * rr * F.s->h * 0.05;
    fish(fx, fy, 5.0 * F.u, cos(ang + SCENE_PI / 2.0) > 0 ? 1 : -1, 0.0,
         glide_beat(F.t, 902 + i, 3.0), 70, 95, 120, 0.25, false);
  }
  // The main ball: lazy glide rotation with radial shear — inner lanes
  // wheel faster than the rim, so the shoal churns instead of spinning
  // as one rigid disc. Radii breathe; each fish wobbles on its own clock.
  double spin = glide_distance(F.t, 900, 0.62);
  double breathe = (1.0 + 0.06 * sin(F.t * 0.7)) * (1.0 + 0.55 * threat);
  for (int i = 0; i < 120; i++) {
    double lane = 0.25 + frnd(i, 61) * 0.75;
    double rr = lane * breathe *
                (1.0 + 0.08 * sin(F.t * 0.9 + i * 2.3));
    double ang = frnd(i, 62) * SCENE_TAU + spin * (1.3 - 0.6 * lane) +
                 sin(F.t * (0.9 + frnd(i, 66) * 0.6) + i * 0.4) * 0.06;
    double rx = rr * F.s->w * 0.22, ry = rr * F.s->h * 0.18;
    double fx = cx + cos(ang) * rx, fy = cy + sin(ang) * ry;
    // Vacuole: each fish repelled from the tuna while it passes.
    double dx = fx - tx, dy = fy - ty;
    double d = sqrt(dx * dx + dy * dy) + 1.0;
    double push = threat * (1.0 - smooth_step(40.0 * F.u, 140.0 * F.u, d)) * 60.0 * F.u;
    fx += dx / d * push;
    fy += dy / d * push;
    // Face along the tangent; foreshorten through the head-on point.
    double tangent = ang + SCENE_PI / 2.0;
    double ct = cos(tangent), st = sin(tangent);
    int dir = ct > 0 ? 1 : -1;
    double len = (7.0 + frnd(i, 63) * 4.0) * F.u;
    double face = fabs(ct);
    if (face < 0.25) len *= fmax(0.35, face / 0.25);
    double pitch = st * 0.35 * dir;
    // One sharp specular flash per orbit when broadside to the light.
    double glint = pow(fmax(0.0, sin(ang - 0.6)), 6.0);
    fish(fx, fy, len, dir, pitch, glide_beat(F.t, 900 + i, 3.0),
         140 + glint * 70, 160 + glint * 60, 180 + glint * 50, 0.55 + glint * 0.3, false);
  }
  // The tuna itself, only during the attack (enters/exits off-screen).
  if (t30 > 8.5 && t30 < 17.0)
    tuna(tx, ty, 90.0 * F.u, 1, swim_beat(F.t, 901, 1.6, 2.4), 0.9);
  // A far shark silhouette circling below on the same 30 s clock.
  {
    double sa = SCENE_TAU * t30 / 30.0;
    double shx = F.s->w * (0.5 + 0.4 * cos(sa));
    shark(shx, F.s->h * 0.75 + 8.0 * F.u * sin(sa * 2.0), 60.0 * F.u,
          -sin(sa) > 0 ? 1 : -1, swim_beat(F.t, 903, 1.0, 1.5), 8, 0.3);
  }
  // Faint thermocline band.
  boxRGBA(F.s, 0, (int)(F.s->h * 0.65), F.s->w - 1, (int)(F.s->h * 0.65 + 2.0 * F.u),
          20, 50, 80, fa(0.15));
  depth_fog(2, 6, 16, 0.35);
  particulate(40, 150, 180, 210, 0.3);
}

// Kind 2: the hunting pack. Barracuda holding station over a rocky reef
// edge, watching a nervous scatter of fry. Every ~28 s one drops below the
// fry, hangs motionless, then lunges through them — the fry flash outward
// and re-gather. Two far cuda drift the other way for depth.
static void fish_barracuda_pack(void) {
  water(12, 32, 48, 3, 9, 18, 0.97);
  god_rays(3, F.s->w * 0.5, F.s->w * 0.4, 120, 160, 190, 0.08, 300);
  double t28 = fmod(F.t, 28.0);
  double floor_y = F.s->h * 0.86;
  floor_undulate(floor_y, 10.0 * F.u, 44, 52, 58, 70, 82, 90, 0.95);
  // Rock outcrops with gorgonian whips.
  for (int i = 0; i < 3; i++) {
    double rx = F.s->w * (0.12 + i * 0.39);
    double ry = floor_h(rx, floor_y, 10.0 * F.u) + 2.0 * F.u;
    boulder(rx, ry, (24.0 + frnd(i, 74) * 12.0) * F.u, 36, 42, 48, 0.95);
    double sway = sin(F.t * 0.5 + i * 2.0) * 4.0 * F.u;
    thickLineRGBA(F.s, (int)rx, (int)(ry - 10.0 * F.u),
                  (int)(rx + sway), (int)(ry - 40.0 * F.u), (int)(1.6 * F.u),
                  70, 50, 60, fa(0.7));
    thickLineRGBA(F.s, (int)(rx + sway * 0.5), (int)(ry - 26.0 * F.u),
                  (int)(rx + sway + 8.0 * F.u), (int)(ry - 36.0 * F.u),
                  (int)(1.2 * F.u), 70, 50, 60, fa(0.6));
  }
  // Far cuda, dim, drifting opposite.
  for (int i = 0; i < 2; i++) {
    double f = fmod(swim_distance(F.t, 410 + i, 0.04) + i * 0.5, 1.4) - 0.2;
    fish((1.0 - f) * F.s->w, F.s->h * (0.14 + i * 0.05), 40.0 * F.u, -1, 0.0,
         swim_beat(F.t, 410 + i, 1.0, 2.0), 60, 75, 90, 0.25, false);
  }
  // The striker's position first — the fry react to it. It NEVER leaves the
  // screen: stalk down, lunge through the fry, brake, turn edge-on, glide
  // back to its station. (The old version exited right and re-entered left;
  // the user wants the pack to hold station, not fly off.)
  double stalk = smooth_step(0, 12, t28);
  double lunge = smooth_step(16, 17.2, t28);
  double brake = smooth_step(17.2, 19.5, t28);
  double back = smooth_step(20.5, 26.5, t28);
  double station_x = F.s->w * (0.25 + 0.13 * 2);
  double station_y = F.s->h * (0.30 + 2 * 0.05);
  double strike_x = F.s->w * 0.55, strike_y = F.s->h * 0.62;
  double end_x = F.s->w * 0.86, end_y = F.s->h * 0.48;   // brake point, on screen
  double sx, sy, spitch, sgain;
  int sdir = 1;
  if (t28 < 16) {
    // Sink from the station toward the ambush point below the fry.
    sx = station_x + (strike_x - station_x) * stalk;
    sy = station_y + (strike_y - station_y) * stalk;
    spitch = 0.08 * stalk;
    sgain = t28 < 12 ? 2.0 : 0.4;
    sdir = -1;                                 // still facing the fry, drifting
  } else if (t28 < 20.5) {
    // The lunge: a short burst through the fry, then a visible brake.
    double run = fmax(lunge, brake);
    sx = strike_x + (end_x - strike_x) * run;
    sy = strike_y + (end_y - strike_y) * run;
    spitch = -0.35 * lunge * (1.0 - brake);
    sgain = 2.0 + lunge * 14.0 * (1.0 - brake);
  } else {
    // Turn edge-on at the brake point, then glide home to the station.
    sx = end_x + (station_x - end_x) * back;
    sy = end_y + (station_y - end_y) * back;
    spitch = 0.0;
    sgain = 2.0;
    sdir = t28 < 21.1 ? 1 : -1;                // flips mid-turn, never mirrors in place
  }
  // Foreshortening through the turn (1 = broadside, 0.3 = edge-on).
  double sface = 1.0;
  if (t28 >= 20.5 && t28 < 21.7) {
    double turn = smooth_step(20.5, 21.7, t28);
    sface = 0.30 + 0.70 * fabs(cos(turn * SCENE_PI));
  }
  double threat = smooth_step(15.5, 16.5, t28) * (1.0 - smooth_step(19, 23, t28));
  // Fry scatter: nervous darts, flashing away from the striker.
  for (int i = 0; i < 16; i++) {
    double fx = F.s->w * (0.72 + frnd(i, 71) * 0.2) + hover_dart(F.t, 300 + i, 9.0);
    double fy = F.s->h * (0.25 + frnd(i, 72) * 0.2) + hover_dart(F.t, 320 + i, 5.0);
    double dx = fx - sx, dy = fy - sy;
    double d = sqrt(dx * dx + dy * dy) + 1.0;
    double flee = threat * (30.0 + frnd(i, 75) * 40.0) * F.u;
    fx += dx / d * flee;
    fy += dy / d * flee;
    double effort = swim_effort(F.t * (1.6 + threat * 3.0), 300 + i);
    fish(fx, fy, 6.0 * F.u, -1, 0.0, swim_beat(F.t, 300 + i, 4.0, 10.0 + effort * 4.0) + i,
         170, 185, 195, 0.6, false);
  }
  // The pack holds station, watching the fry (dir -1), idle tails.
  for (int i = 0; i < 5; i++) {
    if (i == 2) continue;                     // #2 is the striker
    double fx = F.s->w * (0.25 + 0.13 * i) + hover_dart(F.t, 400 + i, 14.0) +
                8.0 * F.u * sin(F.t * 0.1 + i);
    double fy = F.s->h * (0.30 + i * 0.05) + hover_dart(F.t, 420 + i, 6.0);
    double len = (56.0 + frnd(i, 73) * 16.0) * F.u;
    fish(fx, fy, len, -1, 0.0, swim_beat(F.t, 400 + i, 1.2, 1.5) + i * 1.1,
         168, 186, 200, 0.95, true);
  }
  // The striker itself — always on screen, foreshortened through its turn.
  fish(sx, sy, 52.0 * F.u * sface, sdir, spitch, swim_beat(F.t, 402, 1.2, sgain),
       150, 168, 180, 0.9, true);
  depth_fog(2, 6, 12, 0.35);
  particulate(30, 140, 160, 180, 0.25);
}

// Kind 3: the reef at night. Moonlight on the coral: branching staghorn,
// brain-coral domes with maze grooves, sea fans, anemone tendrils, a moray
// ribbon threading out of a crevice, cleaner-shrimp lights blinking.
static void fish_reef_night(void) {
  water(8, 18, 32, 2, 5, 12, 0.97);
  // A faint moon shaft down onto the reef — the night diver's torch beam.
  god_rays(2, F.s->w * 0.3, F.s->w * 0.3, 120, 160, 200, 0.07, 400);
  double floor_y = F.s->h * 0.8;
  // Coral heads: domes with a lit crown and maze grooves, plus staghorn branches.
  for (int i = 0; i < 6; i++) {
    double cx = (i + 0.5) * F.s->w / 6.0 + (frnd(i, 81) - 0.5) * 40.0 * F.u;
    double cy = floor_y + frnd(i, 82) * 20.0 * F.u;
    double cr = (26.0 + frnd(i, 83) * 22.0) * F.u;
    for (int lobe = 0; lobe < 4; lobe++) {
      double lx = cx + (frnd(i * 4 + lobe, 84) - 0.5) * cr * 1.4;
      double ly = cy - frnd(i * 4 + lobe, 85) * cr * 0.8;
      filledCircleRGBA(F.s, (int)lx, (int)ly, (int)(cr * 0.5), 34, 40, 58, fa(0.9));
      // Moonlit crown: a soft gradient sheen, not a hard ellipse.
      soft_ellipse(lx - cr * 0.08, ly - cr * 0.22, cr * 0.42, cr * 0.24,
                   70, 82, 112, 0.5);
      // Occlusion pooling at the lobe's base.
      soft_ellipse(lx, ly + cr * 0.3, cr * 0.45, cr * 0.2, 10, 12, 20, 0.5);
      // Brain-coral grooves: wandering dark valleys, each with a lit upper
      // lip so the maze reads as relief, not ink lines.
      for (int groove = 0; groove < 3; groove++) {
        double gx = lx + (frnd(i * 12 + lobe * 3 + groove, 89) - 0.5) * cr * 0.6;
        double gy = ly + (frnd(i * 12 + lobe * 3 + groove, 90) - 0.5) * cr * 0.4;
        double bend = (frnd(i * 12 + lobe * 3 + groove, 91) - 0.5) * cr * 0.1;
        lineRGBA(F.s, (int)(gx - cr * 0.14), (int)gy,
                 (int)gx, (int)(gy + bend), 20, 24, 38, fa(0.6));
        lineRGBA(F.s, (int)gx, (int)(gy + bend),
                 (int)(gx + cr * 0.14), (int)(gy + cr * 0.06), 20, 24, 38, fa(0.6));
        lineRGBA(F.s, (int)(gx - cr * 0.14), (int)(gy - 1.5 * F.u),
                 (int)gx, (int)(gy + bend - 1.5 * F.u), 58, 68, 94, fa(0.35));
        lineRGBA(F.s, (int)gx, (int)(gy + bend - 1.5 * F.u),
                 (int)(gx + cr * 0.14), (int)(gy + cr * 0.06 - 1.5 * F.u),
                 58, 68, 94, fa(0.35));
      }
    }
    // Staghorn branches: tapered lit cylinders (thick base stroke + thinner
    // lit core + shaded side), pale growing tips with a soft glow.
    if (i % 2 == 0) {
      for (int branch = 0; branch < 4; branch++) {
        double bx = cx + (branch - 1.5) * cr * 0.3;
        double bh = (18.0 + frnd(i * 4 + branch, 92) * 16.0) * F.u;
        double sway = sin(F.t * 0.4 + branch + i) * 1.5 * F.u;
        double by = cy - cr * 0.4;
        double tx = bx + sway, ty = by - bh;
        thickLineRGBA(F.s, (int)bx, (int)by, (int)tx, (int)ty,
                      (int)(3.0 * F.u + 1), 48, 54, 78, fa(0.85));
        thickLineRGBA(F.s, (int)(bx - 0.5 * F.u), (int)by, (int)(tx - 0.5 * F.u), (int)ty,
                      (int)(1.4 * F.u + 1), 74, 84, 112, fa(0.7));
        double mx2 = bx + sway * 0.5, my2 = by - bh * 0.55;
        double fx2 = tx + cr * 0.16, fy2 = by - bh * 0.8;
        thickLineRGBA(F.s, (int)mx2, (int)my2, (int)fx2, (int)fy2,
                      (int)(2.0 * F.u + 1), 48, 54, 78, fa(0.8));
        thickLineRGBA(F.s, (int)(mx2 - 0.5 * F.u), (int)my2, (int)(fx2 - 0.5 * F.u),
                      (int)fy2, (int)(1.0 * F.u + 1), 74, 84, 112, fa(0.6));
        soft_ellipse(tx, ty, 3.0 * F.u, 3.0 * F.u, 150, 170, 210, 0.5);
        pixelRGBA(F.s, (int)tx, (int)ty, 190, 205, 235, fa(0.8));
        soft_ellipse(fx2, fy2, 2.5 * F.u, 2.5 * F.u, 150, 170, 210, 0.4);
        pixelRGBA(F.s, (int)fx2, (int)fy2, 190, 205, 235, fa(0.7));
      }
    }
    for (int polyp = 0; polyp < 7; polyp++) {
      double px = cx + (frnd(i * 7 + polyp, 86) - 0.5) * cr * 1.6;
      double py = cy - frnd(i * 7 + polyp, 87) * cr;
      double blink = 0.5 + 0.5 * sin(F.t * 1.3 + i * 2.0 + polyp);
      pixelRGBA(F.s, (int)px, (int)py, 120, 210, 200, fa(0.65 * blink));
      if (polyp % 3 == 0)
        pixelRGBA(F.s, (int)px + 1, (int)py, 120, 210, 200, fa(0.3 * blink));
    }
  }
  // A sea fan on the right: a lattice of fine branches in one plane.
  {
    double fx = F.s->w * 0.9, fy = floor_y + 10.0 * F.u;
    for (int rib = 0; rib < 7; rib++) {
      double ang = -SCENE_PI / 2.0 + (rib / 6.0 - 0.5) * 1.5;
      double fl = (30.0 + frnd(rib, 93) * 12.0) * F.u;
      double sway = sin(F.t * 0.5 + rib * 0.4) * 2.0 * F.u;
      double tx = fx + cos(ang) * fl + sway, ty = fy + sin(ang) * fl;
      lineRGBA(F.s, (int)fx, (int)fy, (int)tx, (int)ty, 96, 52, 84, fa(0.75));
      for (int twig = 1; twig < 4; twig++) {
        double tf = twig / 4.0;
        double mx2 = fx + (tx - fx) * tf, my2 = fy + (ty - fy) * tf;
        lineRGBA(F.s, (int)mx2, (int)my2, (int)(mx2 + cos(ang + 0.7) * fl * 0.18),
                 (int)(my2 + sin(ang + 0.7) * fl * 0.18), 96, 52, 84, fa(0.55));
      }
    }
  }
  floor_undulate(floor_y + 14.0 * F.u, 8.0 * F.u, 10, 12, 20, 40, 50, 72, 0.95);
  // The moray hunts on a 36 s clock: hidden, emerges, strikes a cardinalfish,
  // swallows, retreats. ext = how far out of the crevice she is.
  double t36 = fmod(F.t, 36.0);
  double ext = 0.15 + 0.85 * smooth_step(8, 14, t36) * (1.0 - smooth_step(30, 36, t36));
  double strike = smooth_step(22.0, 22.15, t36) * (1.0 - smooth_step(22.3, 23.0, t36));
  double mx = F.s->w * 0.30, my = floor_h(mx, floor_y, 16.0 * F.u) + 6.0 * F.u;
  // Crevice: dark notch with rock lips.
  filledTrigonRGBA(F.s, (int)(mx - 14.0 * F.u), (int)(my + 6.0 * F.u),
                   (int)(mx + 14.0 * F.u), (int)(my + 6.0 * F.u),
                   (int)mx, (int)(my - 8.0 * F.u), 8, 10, 14, fa(0.95));
  double px = mx, py = my;
  double hx = mx, hy = my, hpx = mx, hpy = my;
  double swallow = smooth_step(24, 29, t36);
  for (int seg = 1; seg <= 12; seg++) {
    double f = seg / 12.0;
    double nx = mx + f * 90.0 * F.u * ext + sin(F.t * 0.9 + f * 3.0) * 8.0 * F.u * f;
    double ny = my - f * 46.0 * F.u * ext + sin(F.t * 0.7 + f * 4.0) * 5.0 * F.u * f;
    // The swallowed meal travels down the body as a bulge.
    double bulge = 1.0 + 0.5 * (1.0 - smooth_step(0.0, 0.15, fabs(f - swallow))) *
                   smooth_step(24, 24.5, t36) * (1.0 - smooth_step(29, 30, t36));
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                  (int)(7.0 * F.u * (1.0 - f * 0.5) * bulge + 1), 66, 74, 56, fa(0.9));
    if (seg % 2 == 0)
      filledCircleRGBA(F.s, (int)((px + nx) * 0.5), (int)((py + ny) * 0.5),
                       (int)(2.0 * F.u), 44, 50, 38, fa(0.7));
    lineRGBA(F.s, (int)(px - 1.0), (int)(py - 3.0 * F.u * (1.0 - f * 0.5)),
             (int)(nx - 1.0), (int)(ny - 3.0 * F.u * (1.0 - f * 0.5)), 96, 106, 82, fa(0.4));
    hpx = px; hpy = py; hx = nx; hy = ny;
    px = nx; py = ny;
  }
  // Head: wedge along the last segment, lunge offset on the strike.
  double snout_x = 0, snout_y = 0;
  {
    double dx = hx - hpx, dy = hy - hpy;
    double dl = sqrt(dx * dx + dy * dy);
    if (dl < 1.0) dl = 1.0;
    dx /= dl; dy /= dl;
    hx += dx * 18.0 * F.u * strike;
    hy += dy * 18.0 * F.u * strike;
    snout_x = hx + dx * 10.0 * F.u;
    snout_y = hy + dy * 10.0 * F.u;
    filledTrigonRGBA(F.s, (int)(hx - dy * 4.0 * F.u), (int)(hy + dx * 4.0 * F.u),
                     (int)(hx + dy * 4.0 * F.u), (int)(hy - dx * 4.0 * F.u),
                     (int)snout_x, (int)snout_y, 74, 82, 62, fa(0.95));
    // Jaw opens only for the strike.
    double gape = strike;
    lineRGBA(F.s, (int)(hx + dx * 4.0 * F.u + dy * 1.0 * F.u),
             (int)(hy + dy * 4.0 * F.u - dx * 1.0 * F.u),
             (int)(snout_x + dy * (1.0 + gape * 3.0) * F.u),
             (int)(snout_y - dx * (1.0 + gape * 3.0) * F.u), 20, 24, 16, fa(0.9));
    filledCircleRGBA(F.s, (int)(hx + dx * 3.0 * F.u - dy * 2.0 * F.u),
                     (int)(hy + dy * 3.0 * F.u + dx * 2.0 * F.u), (int)(1.4 * F.u),
                     16, 18, 12, fa(0.95));
    pixelRGBA(F.s, (int)(hx + dx * 3.5 * F.u - dy * 2.5 * F.u),
              (int)(hy + dy * 3.5 * F.u + dx * 2.5 * F.u), 220, 230, 190, fa(0.9));
  }
  // Cardinalfish school hovering mid-water; one drifts toward the moray and
  // is taken at the strike (lerps to the snout, fades into the mouth).
  double school_threat = smooth_step(21.5, 22.2, t36) * (1.0 - smooth_step(24, 27, t36));
  for (int i = 0; i < 7; i++) {
    double fx = F.s->w * 0.55 + (frnd(i, 96) - 0.5) * 60.0 * F.u + hover_dart(F.t, 96 + i, 8.0);
    double fy = F.s->h * 0.62 + (frnd(i, 97) - 0.5) * 30.0 * F.u + hover_dart(F.t, 103 + i, 5.0);
    double alpha = 0.8;
    if (i == 0) {
      // The victim: approaches in stages, then to the snout.
      double approach = smooth_step(16, 20, t36);
      double to_mouth = smooth_step(20, 22.05, t36);
      fx = fx + (snout_x - fx) * fmax(approach * 0.5, to_mouth);
      fy = fy + (snout_y - fy) * fmax(approach * 0.5, to_mouth);
      alpha *= 1.0 - smooth_step(22.05, 22.15, t36);
      if (t36 > 22.15) alpha = 0.0;
    } else {
      double dx = fx - snout_x, dy = fy - snout_y;
      double d = sqrt(dx * dx + dy * dy) + 1.0;
      fx += dx / d * school_threat * 30.0 * F.u;
      fy += dy / d * school_threat * 20.0 * F.u;
    }
    if (alpha > 0.02)
      fish(fx, fy, 7.0 * F.u, -1, 0.0, swim_beat(F.t, 96 + i, 3.0, 6.0),
           150, 90, 80, alpha, true);
  }
  // Cleaner shrimp on a coral head: pink body, waving white antennae.
  for (int i = 0; i < 2; i++) {
    double sx2 = F.s->w * 0.62 + i * 14.0 * F.u;
    double sy2 = floor_h(sx2, floor_y, 16.0 * F.u) - 20.0 * F.u + hover_dart(F.t, 110 + i, 3.0);
    filledEllipseRGBA(F.s, (int)sx2, (int)sy2, (int)(3.0 * F.u), (int)(1.8 * F.u),
                      200, 120, 140, fa(0.85));
    for (int ant = 0; ant < 2; ant++) {
      double aw = sin(F.t * 3.0 + i + ant * 2.0) * 2.0 * F.u;
      lineRGBA(F.s, (int)(sx2 + 2.0 * F.u), (int)(sy2 - 1.0 * F.u),
               (int)(sx2 + 7.0 * F.u + aw), (int)(sy2 - 4.0 * F.u - ant * 2.0 * F.u),
               230, 230, 235, fa(0.6));
    }
  }
  // Anemone on the right: a lit column base and a crown of tapered
  // tentacles — shaded stem, lit core, glowing tip — not ink lines.
  {
    double axc = F.s->w * 0.78;
    double ayc = floor_h(axc, floor_y, 16.0 * F.u) + 8.0 * F.u;
    soft_ellipse(axc, ayc + 2.0 * F.u, 16.0 * F.u, 4.0 * F.u, 0, 0, 0, 0.35);
    filledEllipseRGBA(F.s, (int)axc, (int)(ayc - 4.0 * F.u), (int)(9.0 * F.u),
                      (int)(7.0 * F.u), 70, 44, 76, fa(0.9));
    soft_ellipse(axc - 2.0 * F.u, ayc - 7.0 * F.u, 6.0 * F.u, 3.5 * F.u,
                 120, 80, 126, 0.45);
    for (int i = 0; i < 12; i++) {
      double ax = axc + (frnd(i, 88) - 0.5) * 22.0 * F.u;
      double ay = ayc - 6.0 * F.u;
      double sway = sin(F.t * 0.8 + i * 0.9) * 6.0 * F.u;
      double th = (16.0 + frnd(i, 89) * 12.0) * F.u;
      double tx = ax + sway, ty = ay - th;
      thickLineRGBA(F.s, (int)ax, (int)ay, (int)tx, (int)ty,
                    (int)(1.8 * F.u + 1), 70, 46, 76, fa(0.75));
      lineRGBA(F.s, (int)(ax - 0.5 * F.u), (int)ay, (int)(tx - 0.5 * F.u), (int)ty,
               120, 82, 126, fa(0.55));
      soft_ellipse(tx, ty, 2.5 * F.u, 2.5 * F.u, 190, 140, 200, 0.5);
      pixelRGBA(F.s, (int)tx, (int)ty, 225, 180, 230, fa(0.7));
    }
  }
  particulate(35, 120, 150, 170, 0.25);
}

// One moon jelly: dome bell that squeezes on the jet and refills slowly,
// four gonad horseshoes, radial canals, frilly oral arms with a travelling
// wave, thin marginal tentacles. `squeeze` 0..1 from squid_jet.
static void jelly(double jx, double jy, double size, double squeeze, double hue,
                  double alpha, int id) {
  Uint8 r = (Uint8)(150 + hue * 60), g = (Uint8)(110 + hue * 40), b = (Uint8)(200 + hue * 40);
  double rx = size * (1.0 - 0.25 * squeeze), ry = size * 0.7 * (1.0 + 0.3 * squeeze);
  // Bell dome (upper half pie) + skirt.
  filledPieRGBA(F.s, (int)jx, (int)jy, (int)fmax(rx, ry), 180, 360, r, g, b, fa(alpha * 0.4));
  filledEllipseRGBA(F.s, (int)jx, (int)jy, (int)rx, (int)(ry * 0.45), r, g, b, fa(alpha * 0.35));
  ellipseRGBA(F.s, (int)jx, (int)jy, (int)rx, (int)(ry * 0.5),
              (Uint8)(r + 40), (Uint8)(g + 40), (Uint8)(b + 30), fa(alpha * 0.7));
  // Scalloped margin.
  for (int sc = 0; sc < 8; sc++) {
    double sf = sc / 7.0 - 0.5;
    filledCircleRGBA(F.s, (int)(jx + sf * rx * 1.8), (int)(jy + ry * 0.35),
                     (int)(size * 0.08), r, g, b, fa(alpha * 0.4));
  }
  // Four gonad horseshoes — the moon-jelly signature.
  for (int gon = 0; gon < 4; gon++) {
    double ga = gon / 4.0 * SCENE_TAU + 0.4;
    ellipseRGBA(F.s, (int)(jx + cos(ga) * rx * 0.3), (int)(jy - ry * 0.25 + sin(ga) * ry * 0.18),
                (int)(size * 0.14), (int)(size * 0.09), 200, 160, 220, fa(alpha * 0.5));
  }
  // Radial canals.
  for (int can = 0; can < 4; can++) {
    double cf = can / 3.0 - 0.5;
    lineRGBA(F.s, (int)jx, (int)(jy - ry * 0.4), (int)(jx + cf * rx * 1.6),
             (int)(jy + ry * 0.3), (Uint8)(r + 50), (Uint8)(g + 50), (Uint8)(b + 40),
             fa(alpha * 0.3));
  }
  soft_glow(jx, jy, size * 1.4, r, g, b, alpha * 0.12);
  // Four frilly oral arms, wave travelling downward.
  for (int arm = 0; arm < 4; arm++) {
    double af = arm / 3.0 - 0.5;
    double px2 = jx + af * rx * 0.7, py2 = jy + ry * 0.35;
    for (int seg = 1; seg <= 6; seg++) {
      double nx = jx + af * rx * 0.7 +
                  sin(F.t * 0.9 - seg * 0.5 + id + arm) * size * 0.10 * seg / 2.0;
      double ny = py2 + size * 0.22;
      thickLineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny,
                    (int)(2.6 * F.u * (1.0 - seg / 8.0) + 1),
                    (Uint8)(r + 20), (Uint8)(g + 20), (Uint8)(b + 15),
                    fa(alpha * (0.5 - seg * 0.05)));
      px2 = nx; py2 = ny;
    }
  }
  // Thin marginal tentacles.
  for (int tent = 0; tent < 8; tent++) {
    double tf = tent / 7.0 - 0.5;
    double bx = jx + tf * rx * 1.8;
    lineRGBA(F.s, (int)bx, (int)(jy + ry * 0.35),
             (int)(bx + sin(F.t * 1.1 + tent + id) * size * 0.15),
             (int)(jy + ry * 0.35 + size * (0.8 + frnd(tent, 98) * 0.5)),
             r, g, b, fa(alpha * 0.3));
  }
}

// Kind 4: the jellyfish drift. A bloom of moon jellies pulse-jetting up
// through violet dusk water — squeeze, surge, sink, refill. One big focal
// jelly carries three juvenile jacks sheltering under its bell; a comb
// jelly glimmers far off, its rows cycling colour.
static void fish_jelly_drift(void) {
  water(12, 10, 30, 3, 2, 10, 0.97);
  depth_fog(2, 1, 8, 0.35);
  // Far jellies, small and dim.
  for (int j = 0; j < 3; j++) {
    double dist;
    double sq = squid_jet(F.t, 910 + j, &dist, 0.05);
    double jx = F.s->w * (0.15 + frnd(j, 91) * 0.7);
    double jy = F.s->h * (1.15 - fmod(dist + frnd(j, 93), 1.35)) + (1.0 - sq) * 5.0 * F.u;
    jelly(jx, jy, 10.0 * F.u, sq, frnd(j, 95), 0.15, j);
  }
  // Mid jellies.
  for (int j = 3; j < 5; j++) {
    double dist;
    double sq = squid_jet(F.t, 910 + j, &dist, 0.06);
    double jx = F.s->w * (0.12 + frnd(j, 91) * 0.76);
    double jy = F.s->h * (1.15 - fmod(dist + frnd(j, 93), 1.35)) + (1.0 - sq) * 6.0 * F.u;
    jelly(jx, jy, 24.0 * F.u, sq, frnd(j, 95), 0.45, j);
  }
  // The focal moon jelly, big, with sheltering juveniles.
  {
    double dist;
    double sq = squid_jet(F.t, 915, &dist, 0.055);
    double jx = F.s->w * 0.48 + sin(F.t * 0.1) * 20.0 * F.u;
    double jy = F.s->h * (1.18 - fmod(dist + 0.35, 1.4)) + (1.0 - sq) * 7.0 * F.u;
    double size = 40.0 * F.u;
    jelly(jx, jy, size, sq, 0.5, 0.6, 5);
    for (int i = 0; i < 3; i++) {
      double fx = jx + (i - 1) * size * 0.4 + hover_dart(F.t, 916 + i, 4.0);
      double fy = jy + size * 0.55 + hover_dart(F.t, 919 + i, 3.0) + sq * 4.0 * F.u;
      fish(fx, fy, 8.0 * F.u, i % 2 ? 1 : -1, 0.0, swim_beat(F.t, 916 + i, 2.0, 5.0),
           180, 190, 200, 0.7, false);
    }
  }
  // A comb jelly far right: 8 comb rows cycling iridescent colour.
  {
    double cx2 = F.s->w * 0.88, cy2 = F.s->h * (0.35 + 0.05 * sin(F.t * 0.2));
    filledEllipseRGBA(F.s, (int)cx2, (int)cy2, (int)(7.0 * F.u), (int)(10.0 * F.u),
                      120, 130, 160, fa(0.15));
    for (int row = 0; row < 8; row++) {
      double rf = row / 7.0 - 0.5;
      double hue = F.t * 3.0 + row * 0.8;
      Uint8 cr = (Uint8)(128 + 100 * sin(hue)), cg = (Uint8)(128 + 100 * sin(hue + 2.1)),
            cb = (Uint8)(128 + 100 * sin(hue + 4.2));
      lineRGBA(F.s, (int)(cx2 + rf * 10.0 * F.u), (int)(cy2 - 8.0 * F.u),
               (int)(cx2 + rf * 12.0 * F.u), (int)(cy2 + 8.0 * F.u), cr, cg, cb, fa(0.4));
    }
  }
  // Deep scattering layer: a faint band of life far below.
  for (int i = 0; i < 30; i++) {
    pixelRGBA(F.s, (int)(frnd(i, 99) * F.s->w),
              (int)(F.s->h * 0.75 + frnd(i, 100) * F.s->h * 0.06),
              140, 130, 180, fa(0.15));
  }
  particulate(45, 150, 140, 200, 0.3);
}

// Kind 5: the anglerfish. A whole documentary scene in the abyssal dark:
// a female Melanocetus hovering over the plain, her illicium arcing forward
// with a glowing esca that lights her own face. A curious lanternfish
// approaches in stages over ~32 s; she snaps, swallows, settles. Her body
// is ALWAYS visible (rim-lit from above) — only the lure breathes.
static void fish_abyss_lure(void) {
  water(3, 4, 8, 0, 0, 2, 0.99);
  double t32 = fmod(F.t, 32.0);
  double floor_y = F.s->h * 0.86;
  floor_undulate(floor_y, 8.0 * F.u, 10, 10, 14, 22, 24, 30, 0.95);
  // Manganese nodules on the plain.
  for (int i = 0; i < 14; i++) {
    double nx = frnd(i, 500) * F.s->w;
    filledCircleRGBA(F.s, (int)nx, (int)(floor_h(nx, floor_y, 8.0 * F.u) + 2.0 * F.u),
                     (int)((1.0 + frnd(i, 501) * 1.5) * F.u), 30, 30, 34, fa(0.7));
  }
  // A rock ledge with a crinoid on the left.
  {
    double lx = F.s->w * 0.12, ly = floor_h(lx, floor_y, 8.0 * F.u);
    boulder(lx, ly, 26.0 * F.u, 16, 16, 20, 0.95);
    for (int arm = 0; arm < 5; arm++) {
      double ang = -SCENE_PI / 2.0 + (arm / 4.0 - 0.5) * 1.8;
      double px2 = lx, py2 = ly - 20.0 * F.u;
      for (int seg = 1; seg <= 6; seg++) {
        double f = seg / 6.0;
        double sway = sin(F.t * 0.3 + arm + f * 2.0) * f * 4.0 * F.u;
        double nx = lx + cos(ang) * f * 22.0 * F.u + sway;
        double ny = ly - 20.0 * F.u + sin(ang) * f * 22.0 * F.u;
        lineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny, 56, 48, 58, fa(0.6));
        px2 = nx; py2 = ny;
      }
      pixelRGBA(F.s, (int)px2, (int)py2, 90, 80, 92, fa(0.6));
    }
  }
  // A far rattail silhouette crossing high, very slow.
  {
    double rx = F.s->w * (-0.2 + fmod(F.t * 0.012, 1.4));
    fish(rx, F.s->h * 0.22, 44.0 * F.u, 1, 0.0, swim_beat(F.t, 505, 0.8, 1.5),
         20, 24, 30, 0.16, false);
  }
  // A second, far anglerfish: just a body smudge and an esca dot.
  {
    double b2 = 0.5 + 0.5 * sin(F.t * 0.4 + 3.0);
    filledEllipseRGBA(F.s, (int)(F.s->w * 0.85), (int)(F.s->h * 0.72),
                      (int)(15.0 * F.u), (int)(11.0 * F.u), 16, 14, 18, fa(0.15));
    pixelRGBA(F.s, (int)(F.s->w * 0.87), (int)(F.s->h * 0.68), 150, 190, 210, fa(0.35 * b2));
  }
  // ---- The female anglerfish ----
  double L = 150.0 * F.u;
  double effort = swim_effort(F.t * 0.5, 500);
  double snap = smooth_step(18.95, 19.08, t32) * (1.0 - smooth_step(19.15, 19.45, t32));
  double lunge = smooth_step(19.0, 19.10, t32) * (1.0 - smooth_step(19.3, 19.9, t32));
  double bx = F.s->w * (0.42 + 0.03 * sin(F.t * 0.05)) + hover_dart(F.t, 500, 6.0) +
              0.10 * L * lunge;
  double by = F.s->h * 0.52 + 4.0 * F.u * sin(F.t * 0.13) + hover_dart(F.t, 501, 5.0) +
              (1.0 - effort) * 3.0 * F.u + snap * 2.0 * F.u;
  double pitch = 0.04 * sin(F.t * 0.1) - effort * 0.03;
  double cp = cos(pitch), sp = sin(pitch);
  #define AP(ox, oy) (bx + (ox) * cp - (oy) * sp), (by + (ox) * sp + (oy) * cp)
  double breathe = 1.0 + 0.02 * sin(F.t * 1.4);
  // Glow schedule: the esca breathes but never fully dies.
  double blink = smooth_step(0.2, 0.45, fmod(F.t * 0.25, 1.0)) *
                 (1.0 - smooth_step(0.75, 0.95, fmod(F.t * 0.25, 1.0)));
  double glow = 0.30 + 0.70 * blink;
  glow *= 1.0 - 0.35 * smooth_step(19.5, 20.5, t32) * (1.0 - smooth_step(22, 24, t32));
  // Tail fan + peduncle.
  double tailw = sin(swim_beat(F.t, 500, 0.8, 2.0)) * 0.06 * L;
  thickLineRGBA(F.s, (int)AP(-0.26 * L, 0), (int)AP(-0.40 * L, 0.02 * L + tailw * 0.4),
                (int)(0.07 * L), 26, 22, 24, fa(0.92));
  filledTrigonRGBA(F.s, (int)AP(-0.38 * L, tailw * 0.4),
                   (int)AP(-0.50 * L, -0.08 * L + tailw),
                   (int)AP(-0.50 * L, 0.08 * L + tailw), 26, 22, 24, fa(0.9));
  filledCircleRGBA(F.s, (int)AP(-0.48 * L, tailw), (int)(0.06 * L), 26, 22, 24, fa(0.9));
  // Dorsal fin, far back.
  filledTrigonRGBA(F.s, (int)AP(-0.10 * L, -0.22 * L), (int)AP(-0.22 * L, -0.20 * L),
                   (int)AP(-0.16 * L, -0.30 * L), 26, 22, 24, fa(0.9));
  // Main body + forehead + belly.
  filledEllipseRGBA(F.s, (int)AP(0, 0), (int)(0.30 * L), (int)(0.24 * L * breathe),
                    26, 22, 24, fa(0.92));
  filledEllipseRGBA(F.s, (int)AP(0.18 * L, -0.04 * L), (int)(0.20 * L), (int)(0.16 * L),
                    26, 22, 24, fa(0.92));
  filledEllipseRGBA(F.s, (int)AP(0, 0.10 * L), (int)(0.24 * L), (int)(0.14 * L * breathe),
                    36, 30, 32, fa(0.9));
  // Snout wedge (upper jaw).
  filledTrigonRGBA(F.s, (int)AP(0.30 * L, -0.14 * L), (int)AP(0.44 * L, -0.02 * L),
                   (int)AP(0.30 * L, 0.06 * L), 26, 22, 24, fa(0.92));
  // Skin texture: dashes and blotches.
  for (int i = 0; i < 14; i++) {
    double ox = (frnd(i, 502) - 0.5) * 0.5 * L, oy = (frnd(i, 503) - 0.5) * 0.34 * L;
    lineRGBA(F.s, (int)AP(ox, oy), (int)AP(ox + 2.0 * F.u, oy + 1.0 * F.u),
             44, 38, 40, fa(0.5));
  }
  // Pectoral fin, limb-like, sculling.
  {
    double scull = 0.3 * sin(F.t * 1.1);
    thickLineRGBA(F.s, (int)AP(0.02 * L, 0.14 * L),
                  (int)AP(-0.06 * L, 0.24 * L + scull * 0.05 * L), (int)(0.035 * L),
                  32, 26, 28, fa(0.9));
    for (int ray = 0; ray < 3; ray++) {
      lineRGBA(F.s, (int)AP(-0.06 * L, 0.24 * L + scull * 0.05 * L),
               (int)AP(-0.12 * L + ray * 0.03 * L, 0.30 * L + scull * 0.08 * L),
               32, 26, 28, fa(0.7));
    }
  }
  // ---- Jaw + needle teeth ----
  double theta = 0.6 * snap;
  double Hx = 0.06 * L, Hy = 0.16 * L;
  double jc = cos(theta), js = sin(theta);
  #define JP(ox, oy) AP(Hx + ((ox) - Hx) * jc - ((oy) - Hy) * js, \
                      Hy + ((ox) - Hx) * js + ((oy) - Hy) * jc)
  // Mouth interior when open.
  if (theta > 0.05) {
    filledTrigonRGBA(F.s, (int)AP(Hx, Hy), (int)AP(0.42 * L, 0.0),
                     (int)JP(0.42 * L, 0.10 * L), 8, 6, 8, fa(0.9));
  }
  // Lower jaw piece.
  filledTrigonRGBA(F.s, (int)AP(Hx, Hy), (int)JP(0.42 * L, 0.10 * L),
                   (int)JP(0.10 * L, 0.20 * L), 30, 25, 27, fa(0.92));
  // Upper teeth: needles along the mouth edge, pointing down-inward.
  for (int tooth = 0; tooth < 7; tooth++) {
    double tf = tooth / 6.0;
    double tx = 0.42 * L - tf * 0.30 * L, ty = tf * 0.12 * L;
    double tl = (tooth % 2 == 0 ? 0.05 : 0.035) * L;
    filledTrigonRGBA(F.s, (int)AP(tx - 1.0 * F.u, ty), (int)AP(tx + 1.0 * F.u, ty),
                     (int)AP(tx - 0.01 * L, ty + tl),
                     140, 155, 165, fa(0.5 + 0.3 * glow));
  }
  // Lower teeth rotate with the jaw, offset half a step to interleave.
  for (int tooth = 0; tooth < 6; tooth++) {
    double tf = (tooth + 0.5) / 6.0;
    double tx = 0.42 * L - tf * 0.32 * L, ty = 0.10 * L + tf * 0.06 * L;
    double tl = (tooth % 2 == 0 ? 0.045 : 0.03) * L;
    filledTrigonRGBA(F.s, (int)JP(tx - 1.0 * F.u, ty), (int)JP(tx + 1.0 * F.u, ty),
                     (int)JP(tx - 0.01 * L, ty - tl),
                     140, 155, 165, fa(0.5 + 0.3 * glow));
  }
  #undef JP
  // Eye: small, high, glint tied to the glow.
  filledCircleRGBA(F.s, (int)AP(0.22 * L, -0.10 * L), (int)(0.025 * L), 10, 10, 12, fa(0.95));
  pixelRGBA(F.s, (int)AP(0.23 * L, -0.11 * L), 180, 200, 210, fa(0.7 * glow));
  // Constant faint rim from above so she reads even at glow minimum.
  lineRGBA(F.s, (int)AP(-0.20 * L, -0.20 * L), (int)AP(0.10 * L, -0.22 * L),
           40, 48, 60, fa(0.22));
  // ---- Illicium + esca ----
  double Rx = 0.24 * L, Ry = -0.18 * L;
  double ex = Rx, ey = Ry, ang = -1.2;
  for (int seg = 0; seg < 8; seg++) {
    ang += 0.22 + 0.05 * sin(F.t * 0.7 + seg * 0.5);
    double nx = ex + cos(ang) * 0.045 * L, ny = ey + sin(ang) * 0.045 * L;
    lineRGBA(F.s, (int)AP(ex, ey), (int)AP(nx, ny), 40, 36, 40, fa(0.85));
    ex = nx; ey = ny;
  }
  double Esx = bx + ex * cp - ey * sp, Esy = by + ex * sp + ey * cp;
  soft_glow(Esx, Esy, 0.10 * L, 170, 210, 230, 0.5 * glow);
  filledEllipseRGBA(F.s, (int)AP(ex, ey), (int)(0.02 * L), (int)(0.014 * L),
                    200, 225, 240, fa(0.9 * glow));
  filledCircleRGBA(F.s, (int)AP(ex, ey), (int)(0.012 * L), 220, 240, 250, fa(0.95 * glow));
  // Face rim light from her own lure.
  lineRGBA(F.s, (int)AP(0.10 * L, -0.20 * L), (int)AP(0.30 * L, -0.14 * L),
           90, 110, 125, fa(0.5 * glow));
  lineRGBA(F.s, (int)AP(0.30 * L, -0.14 * L), (int)AP(0.44 * L, -0.02 * L),
           90, 110, 125, fa(0.5 * glow));
  soft_glow(bx + 0.18 * L * cp, by + 0.18 * L * sp, 0.22 * L, 60, 80, 95, 0.10 * glow);
  // Ground pool under the esca.
  soft_glow(Esx + 0.05 * L, floor_h(Esx, floor_y, 8.0 * F.u), 0.18 * L, 40, 50, 60,
            0.12 * glow);
  #undef AP
  // ---- The curious lanternfish: staged approach, taken at the snap ----
  if (t32 > 2.0 && t32 < 19.15) {
    double px2, py2 = F.s->h * 0.45;
    if (t32 < 8.0) px2 = F.s->w * (1.15 - 0.37 * smooth_step(2, 8, t32));
    else if (t32 < 12.0) px2 = F.s->w * 0.78 - 4.0 * F.u * smooth_step(8, 12, t32);
    else if (t32 < 17.0) px2 = F.s->w * (0.78 - 0.16 * (smooth_step(12, 14, t32) * 0.5 +
                                                        smooth_step(15.5, 17, t32) * 0.5));
    else px2 = F.s->w * 0.62;
    px2 += hover_dart(F.t, 506, 5.0);
    py2 += hover_dart(F.t, 507, 4.0);
    // Final drift into the maw: lerp to the mouth point.
    double Mx = bx + 0.40 * L * cp - 0.06 * L * sp;
    double My = by + 0.40 * L * sp + 0.06 * L * cp;
    double to_mouth = smooth_step(17.5, 19.05, t32);
    px2 += (Mx - px2) * to_mouth;
    py2 += (My - py2) * to_mouth;
    double alpha = 0.85 * (1.0 - smooth_step(19.05, 19.12, t32));
    fish(px2, py2, 14.0 * F.u, -1, 0.0, swim_beat(F.t, 506, 2.0, 6.0),
         60, 70, 84, alpha, false);
    pixelRGBA(F.s, (int)px2, (int)(py2 + 2.0 * F.u), 140, 220, 230, fa(alpha));
    pixelRGBA(F.s, (int)(px2 - 4.0 * F.u), (int)(py2 + 2.0 * F.u), 140, 220, 230,
              fa(alpha * 0.7));
  }
  // Marine snow; flakes near the esca catch its light.
  for (int i = 0; i < 70; i++) {
    double px2 = frnd(i, 21) * F.s->w;
    double py2 = fmod(frnd(i, 23) * F.s->h + F.t * (4.0 + frnd(i, 22) * 9.0) * F.u,
                      (double)F.s->h);
    double dx = px2 - Esx, dy = py2 - Esy;
    double near = 1.0 - smooth_step(0.0, 0.15 * L, sqrt(dx * dx + dy * dy));
    pixelRGBA(F.s, (int)px2, (int)py2, 140, 150, 165,
              fa(0.3 * (0.4 + frnd(i, 24) * 0.6) + near * 0.4 * glow));
  }
}

// Kind 6: the shark pass. A blue shark cruising the open blue in ease-glide
// rhythm, pilot fish escorting the snout, remoras riding the belly — one
// detaches mid-loop, swims a small circle, and reattaches. A second shark
// crosses far below; the deep plain waits under the fog.
static void fish_shark_pass(void) {
  water(16, 26, 38, 4, 8, 14, 0.96);
  surface_shimmer(160, 190, 210, 0.22);
  god_rays(4, F.s->w * 0.2, F.s->w * 0.6, 130, 160, 180, 0.06, 500);
  double t36 = fmod(F.t, 36.0);
  // Far shark, crossing opposite, dim.
  {
    double f2 = fmod(swim_distance(F.t, 601, 0.02) + 0.7, 1.5) - 0.25;
    shark((1.0 - f2) * F.s->w, F.s->h * 0.7, 90.0 * F.u, -1,
          swim_beat(F.t, 601, 1.0, 1.5), 8, 0.3);
  }
  // The deep plain far below, with two rock pinnacles.
  floor_undulate(F.s->h * 0.93, 6.0 * F.u, 8, 12, 18, 16, 22, 30, 0.9);
  for (int i = 0; i < 2; i++) {
    double px2 = F.s->w * (i == 0 ? 0.2 : 0.75);
    filledTrigonRGBA(F.s, (int)(px2 - 14.0 * F.u), (int)(F.s->h * 0.95),
                     (int)(px2 + 14.0 * F.u), (int)(F.s->h * 0.95),
                     (int)px2, (int)(F.s->h * 0.85), 12, 18, 26, fa(0.7));
  }
  // The blue shark: burst-and-coast cruise, bank beat at 20-24 s.
  double effort = swim_effort(F.t, 600);
  double f = fmod(swim_distance(F.t, 600, 0.028), 1.5) - 0.25;
  double sx = f * F.s->w;
  double bank = smooth_step(20, 22, t36) * (1.0 - smooth_step(23, 24.5, t36));
  double sy = F.s->h * 0.42 + 8.0 * F.u * sin(F.t * 0.23) + (1.0 - effort) * 4.0 * F.u -
              bank * 10.0 * F.u;
  double len = 200.0 * F.u * (1.0 + 0.15 * bank);
  shark(sx, sy, len, 1, swim_beat(F.t, 600, 1.2, 1.8), 22, 0.92);
  // Blue tint over the back + long falcate pectoral.
  filledEllipseRGBA(F.s, (int)sx, (int)(sy - len * 0.03), (int)(len * 0.44),
                    (int)(len * 0.08), 30, 50, 80, fa(0.2));
  filledTrigonRGBA(F.s, (int)(sx + len * 0.12), (int)(sy + len * 0.05),
                   (int)(sx - len * 0.18), (int)(sy + len * 0.16),
                   (int)(sx + len * 0.02), (int)(sy + len * 0.06), 24, 34, 52, fa(0.85));
  // Pilot fish ahead of the snout, scattering forward on surges.
  for (int i = 0; i < 4; i++) {
    double px2 = sx + len * 0.55 + frnd(i, 602) * 30.0 * F.u + effort * 6.0 * F.u +
                 hover_dart(F.t, 602 + i, 4.0);
    double py2 = sy + (frnd(i, 603) - 0.5) * 24.0 * F.u + hover_dart(F.t, 606 + i, 3.0);
    fish(px2, py2, 8.0 * F.u, 1, 0.0, swim_beat(F.t, 602 + i, 3.0, 5.0),
         120, 140, 160, 0.7, false);
  }
  // Remoras under the belly; #1 detaches 12-18 s and swims a small loop.
  for (int i = 0; i < 3; i++) {
    double ox = sx - len * (0.1 + i * 0.15) + hover_dart(F.t, 610 + i, 3.0);
    double oy = sy + len * 0.14 + i * 3.0 * F.u + hover_dart(F.t, 613 + i, 2.0);
    double beat = swim_beat(F.t, 610 + i, 2.0, 2.0);
    if (i == 1) {
      double away = smooth_step(12, 13.5, t36) * (1.0 - smooth_step(18.5, 20, t36));
      double la = SCENE_TAU * smooth_step(13, 19, t36);
      ox += away * (-20.0 * F.u + cos(la) * 25.0 * F.u);
      oy += away * (30.0 * F.u + sin(la) * 25.0 * F.u);
      beat = swim_beat(F.t, 611, 2.0, 2.0 + away * 6.0);
    }
    fish(ox, oy, 16.0 * F.u, 1, 0.0, beat, 40, 46, 54, 0.8, false);
  }
  depth_fog(3, 6, 10, 0.35);
  particulate(40, 150, 170, 190, 0.25);
}

// Caustics: the dancing light sunlight focuses onto a shallow bottom. Two
// drifting wave fields interfere; the BRIGHT RIDGES of each field (where the
// waves crest together) are drawn as short connected strokes, so the result
// is a broken web of curved light filaments that continually forms, merges
// and dissolves — like real pool caustics, not a grid, not stripes, not dots.
static void caustic_net(double y0, double y1, double cell, double strength,
                        double r, double g, double b) {
  // A connected light web, not dots or scribbles: two families of wavy
  // bright ridges (phase-modulated sine crests) crossing each other. The
  // crest of sin(u*a + phase(v)) is a continuous wavy line, so the bright
  // set is a NET of filaments — the familiar sun-through-ripples pattern.
  // Rendered as a continuous field of small soft boxes, no hard strokes.
  double t = F.t * 0.5;
  double k = 1.0 / cell;
  int step = (int)(cell * 0.12);
  if (step < 4) step = 4;
  for (int y = (int)y0; y < (int)y1; y += step) {
    double v = y * k;
    for (int x = 0; x < F.s->w; x += step) {
      double u = x * k;
      double w1 = sin(u * 2.2 + sin(v * 1.7 + t * 0.6) * 1.3 + t * 0.4);
      double w2 = sin(v * 2.0 + sin(u * 1.5 - t * 0.5) * 1.3 - t * 0.3);
      double r1 = fmax(0.0, w1), r2 = fmax(0.0, w2);
      double bright = r1 * r1 * r1 * 0.6 + r2 * r2 * r2 * 0.6;
      if (bright < 0.05) continue;
      Uint8 aa = fa(strength * bright);
      boxRGBA(F.s, x, y, x + step - 1, y + step - 1, (Uint8)r, (Uint8)g, (Uint8)b, aa);
      if (bright > 0.75)
        boxRGBA(F.s, x + 1, y + 1, x + step - 2, y + step - 2, 255, 255, 245,
                fa(strength * (bright - 0.75) * 1.4));
    }
  }
}

// Kind 7: the tide pool. A whole shallow world: sunlit water, a living
// caustic net on the sand, rock walls with mussel beds and barnacles, weed
// and surf grass, anemones, a hermit crab on the move, shrimp flicking
// backwards, a sculpin resting and breathing, a blenny watching from a hole.
static void fish_tide_pool(void) {
  water(36, 78, 82, 16, 40, 44, 0.92);
  double floor_y = F.s->h * 0.7;
  // The surge: every 24 s a wave washes through the pool LEFT TO RIGHT.
  // `surge` is the overall strength envelope; `front` is the wash position
  // (0..1 across the width) so the wash is a visible event, not a mood.
  double sp = fmod(F.t / 24.0, 1.0);
  double surge = smooth_step(0.0, 0.06, sp) * (1.0 - smooth_step(0.30, 0.46, sp));
  double front = smooth_step(0.0, 0.34, sp);   // crosses the pool in ~8 s
  // Sun pooling through the surface.
  surface_shimmer(210, 240, 230, 0.4);
  god_rays(4, F.s->w * 0.25, F.s->w * 0.5, 220, 240, 210, 0.09, 600);
  // The pool is a bowl: undulating sand, deeper in the centre.
  floor_undulate(floor_y, 5.0 * F.u, 104, 92, 66, 130, 116, 84, 0.92);
  for (int x = 0; x < F.s->w; x += (int)(6.0 * F.u)) {
    double bowl = 8.0 * F.u * sin((x / (double)F.s->w) * SCENE_PI);
    boxRGBA(F.s, x, (int)(floor_h(x, floor_y, 5.0 * F.u)), x + (int)(6.0 * F.u) - 1,
            (int)(floor_h(x, floor_y, 5.0 * F.u) + bowl), 96, 84, 60, fa(0.5));
  }
  // The caustic net plays over the sand AND faintly up the water column.
  caustic_net(floor_y + 4.0 * F.u, F.s->h - 4.0 * F.u, 46.0 * F.u, 0.30, 235, 245, 220);
  caustic_net(F.s->h * 0.1, floor_y * 0.9, 95.0 * F.u, 0.07, 200, 235, 225);
  // THE WASH ITSELF: a soft band of stirred water sweeping left to right
  // with the surge — feathered on BOTH sides (no hard glass edge), a
  // brighter crest line, foam dashes riding it. This is what makes the
  // tide legible: you SEE the wave cross the pool.
  if (surge > 0.02) {
    double fx = front * (F.s->w + 200.0 * F.u) - 100.0 * F.u;
    double band_w = 110.0 * F.u;
    // Three strips: fading tail, bright core, fading lead — all soft.
    struct { double x0, x1, a0, a1; } strips[3] = {
      {fx - band_w, fx - band_w * 0.3, 0.0, 0.10},
      {fx - band_w * 0.3, fx + band_w * 0.2, 0.10, 0.14},
      {fx + band_w * 0.2, fx + band_w * 0.7, 0.14, 0.0},
    };
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    for (int s = 0; s < 3; s++) {
      SDL_Vertex v[4];
      double xs[4] = {strips[s].x0, strips[s].x1, strips[s].x1, strips[s].x0};
      double ys[4] = {F.s->h * 0.06, F.s->h * 0.06, (double)F.s->h, (double)F.s->h};
      double as[4] = {strips[s].a0, strips[s].a1, strips[s].a1, strips[s].a0};
      for (int i = 0; i < 4; i++) {
        v[i].position = {(float)xs[i], (float)ys[i]};
        v[i].color = {225 / 255.0f, 240 / 255.0f, 235 / 255.0f,
                      (float)(fa(surge * as[i]) / 255.0)};
        v[i].tex_coord = {0, 0};
      }
      static const int widx[6] = {0, 1, 2, 0, 2, 3};
      SDL_RenderGeometry(F.s->renderer, NULL, v, 4, widx, 6);
    }
    // Foam streaks riding the crest: short bright dashes at the front.
    for (int st = 0; st < 7; st++) {
      double sy2 = F.s->h * (0.12 + st * 0.12) + sin(F.t * 2.0 + st * 1.9) * 6.0 * F.u;
      double sl = (14.0 + frnd(st, 130) * 20.0) * F.u;
      lineRGBA(F.s, (int)(fx - sl), (int)sy2, (int)fx, (int)(sy2 - 2.0 * F.u),
               235, 245, 240, fa(surge * 0.35));
    }
  }
  // Rock walls left and right: stacked lumpy boulders, lit tops, dark seams,
  // a mussel bed and barnacle crust on the near faces.
  for (int side = 0; side < 2; side++) {
    double bx = side == 0 ? F.s->w * 0.06 : F.s->w * 0.94;
    for (int rock = 0; rock < 4; rock++) {
      double rx = bx + (frnd(side * 4 + rock, 104) - 0.5) * 40.0 * F.u;
      double ry = floor_y - rock * 26.0 * F.u + frnd(side * 4 + rock, 105) * 12.0 * F.u;
      double rw = (34.0 + frnd(side * 4 + rock, 106) * 22.0) * F.u;
      filledEllipseRGBA(F.s, (int)rx, (int)ry, (int)rw, (int)(rw * 0.62), 52, 56, 54, fa(0.95));
      filledEllipseRGBA(F.s, (int)(rx - rw * 0.15), (int)(ry - rw * 0.28),
                        (int)(rw * 0.6), (int)(rw * 0.26), 78, 84, 78, fa(0.6));
      // Barnacle crust: tiny pale rings.
      for (int barn = 0; barn < 6; barn++) {
        double cx2 = rx + (frnd(side * 24 + rock * 6 + barn, 107) - 0.5) * rw * 1.4;
        double cy2 = ry + (frnd(side * 24 + rock * 6 + barn, 108) - 0.5) * rw * 0.7;
        circleRGBA(F.s, (int)cx2, (int)cy2, (int)(1.6 * F.u), 168, 168, 156, fa(0.6));
        pixelRGBA(F.s, (int)cx2, (int)cy2, 60, 62, 58, fa(0.7));
      }
    }
    // Mussel bed: dark blue shells with pale growth lines, clustered low.
    for (int mus = 0; mus < 7; mus++) {
      double mx2 = bx + (frnd(side * 7 + mus, 109) - 0.5) * 50.0 * F.u;
      double my2 = floor_y - 6.0 * F.u - frnd(side * 7 + mus, 110) * 20.0 * F.u;
      double ma = frnd(side * 7 + mus, 118) * 0.8 - 0.4;
      filledEllipseRGBA(F.s, (int)mx2, (int)my2, (int)(6.0 * F.u), (int)(3.4 * F.u),
                        30, 36, 58, fa(0.95));
      lineRGBA(F.s, (int)(mx2 - 4.0 * F.u), (int)(my2 - 1.0 * F.u + ma * 4.0 * F.u),
               (int)(mx2 + 4.0 * F.u), (int)(my2 - 1.0 * F.u - ma * 4.0 * F.u),
               90, 100, 130, fa(0.5));
    }
  }
  // Surf grass and weed: ribbons of blades from the sand, each swaying on
  // its own phase, lighter at the tips.
  for (int clump = 0; clump < 6; clump++) {
    double gx = F.s->w * (0.14 + clump * 0.145) + (frnd(clump, 111) - 0.5) * 24.0 * F.u;
    double gy = floor_h(gx, floor_y, 5.0 * F.u) + 6.0 * F.u + frnd(clump, 112) * 10.0 * F.u;
    int blades = 4 + (int)(frnd(clump, 113) * 3);
    for (int blade = 0; blade < blades; blade++) {
      double bh = (30.0 + frnd(clump * 7 + blade, 114) * 34.0) * F.u;
      double lean = (frnd(clump * 7 + blade, 115) - 0.5) * 14.0 * F.u;
      double px2 = gx + (blade - blades * 0.5) * 3.0 * F.u, py2 = gy;
      // The wash bends each clump as the front passes it, then it springs back.
      double fx = front * (F.s->w + 200.0 * F.u) - 100.0 * F.u;
      double bend = surge * (1.0 - smooth_step(0.0, 140.0 * F.u, fabs(gx - fx)));
      for (int seg = 1; seg <= 5; seg++) {
        double f = seg / 5.0;
        double sway = sin(F.t * 0.9 + clump * 1.4 + blade * 0.8 + f * 2.0) * f * f *
                      10.0 * F.u * (1.0 + 1.8 * surge) + bend * 26.0 * F.u * f;
        double nx = gx + (blade - blades * 0.5) * 3.0 * F.u + lean * f + sway;
        double ny = gy - f * bh;
        Uint8 gr = (Uint8)(40 + f * 40), gg = (Uint8)(96 + f * 60), gb = (Uint8)(48 + f * 30);
        thickLineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny,
                      (int)(2.4 * F.u * (1.0 - f * 0.5) + 1), gr, gg, gb, fa(0.8));
        px2 = nx; py2 = ny;
      }
    }
  }
  // Anemones: a column base, a crown of thick tentacles with bright tips,
  // each tentacle curving on its own sway.
  for (int a = 0; a < 3; a++) {
    double ax = F.s->w * (0.24 + a * 0.27);
    double ay = floor_h(ax, floor_y, 5.0 * F.u) + 10.0 * F.u;
    double col_r = (7.0 + frnd(a, 116) * 4.0) * F.u;
    filledEllipseRGBA(F.s, (int)ax, (int)(ay - col_r * 0.4), (int)col_r, (int)(col_r * 0.9),
                      120, 70, 88, fa(0.9));
    for (int i = 0; i < 16; i++) {
      double ang = -SCENE_PI / 2.0 + (i / 15.0 - 0.5) * 2.4;
      double sway = sin(F.t * 0.9 + i * 0.7 + a * 2.0) * 0.16 * (1.0 + surge);
      double len = (15.0 + frnd(a * 16 + i, 101) * 11.0) * F.u;
      double mx2 = ax + cos(ang + sway * 0.5) * len * 0.55;
      double my2 = ay - col_r * 0.6 + sin(ang + sway * 0.5) * len * 0.55;
      double tx = ax + cos(ang + sway) * len;
      double ty = ay - col_r * 0.6 + sin(ang + sway) * len;
      thickLineRGBA(F.s, (int)ax, (int)(ay - col_r * 0.6), (int)mx2, (int)my2,
                    (int)(1.8 * F.u), 160, 96, 116, fa(0.8));
      lineRGBA(F.s, (int)mx2, (int)my2, (int)tx, (int)ty, 180, 116, 136, fa(0.75));
      filledCircleRGBA(F.s, (int)tx, (int)ty, (int)(1.4 * F.u), 235, 190, 205, fa(0.8));
    }
  }
  // A hermit crab crossing the sand in scuttle-pause bursts, entering and
  // leaving off the edges so the wrap is never in view.
  {
    double pace = fmod(swim_distance(F.t, 650, 0.022), 1.24);
    double hx = F.s->w * (-0.12 + pace);
    double hy = floor_h(hx, floor_y, 5.0 * F.u) + 14.0 * F.u;
    double walk = swim_effort(F.t, 650);
    double step = sin(F.t * 6.0) * walk;
    filledEllipseRGBA(F.s, (int)hx, (int)(hy + 4.0 * F.u), (int)(8.0 * F.u),
                      (int)(2.0 * F.u), 40, 36, 26, fa(0.35));
    // Shell: a spiral whorl.
    filledCircleRGBA(F.s, (int)hx, (int)(hy - 5.0 * F.u), (int)(7.0 * F.u), 150, 130, 100, fa(0.95));
    circleRGBA(F.s, (int)(hx + 1.0 * F.u), (int)(hy - 6.0 * F.u), (int)(4.4 * F.u),
               110, 94, 70, fa(0.8));
    circleRGBA(F.s, (int)(hx + 2.0 * F.u), (int)(hy - 7.0 * F.u), (int)(2.2 * F.u),
               110, 94, 70, fa(0.8));
    // Body and legs poking out.
    filledEllipseRGBA(F.s, (int)(hx + 6.0 * F.u), (int)(hy - 2.0 * F.u), (int)(4.0 * F.u),
                      (int)(2.6 * F.u), 170, 90, 60, fa(0.95));
    for (int leg = 0; leg < 3; leg++) {
      double lx2 = hx + (4.0 + leg * 2.4) * F.u;
      lineRGBA(F.s, (int)lx2, (int)(hy - 1.0 * F.u),
               (int)(lx2 + 2.0 * F.u), (int)(hy + 3.0 * F.u + step * (leg % 2 ? 1 : -1) * F.u),
               150, 76, 50, fa(0.9));
    }
    // Eye stalks, antennae twitching.
    double tw = sin(F.t * 5.0) * 0.6 * F.u;
    lineRGBA(F.s, (int)(hx + 8.0 * F.u), (int)(hy - 3.0 * F.u),
             (int)(hx + 9.5 * F.u + tw), (int)(hy - 6.0 * F.u), 150, 76, 50, fa(0.9));
    pixelRGBA(F.s, (int)(hx + 9.5 * F.u + tw), (int)(hy - 6.0 * F.u), 20, 18, 16, fa(0.95));
  }
  // Silt puffs lifted by the surge.
  for (int i = 0; i < 4; i++) {
    double px2 = F.s->w * (0.2 + i * 0.2);
    filledEllipseRGBA(F.s, (int)px2,
                      (int)(floor_h(px2, floor_y, 5.0 * F.u) + 6.0 * F.u - surge * 8.0 * F.u),
                      (int)((6.0 + surge * 10.0) * F.u), (int)(3.0 * F.u),
                      120, 108, 80, fa(0.18 * surge));
  }
  // Shrimp: translucent, hovering over the weed, flicking backwards tail-first.
  // When the wash front passes them they get CARRIED with it — pushed right
  // and lifted — then settle back as it passes.
  for (int sh = 0; sh < 3; sh++) {
    double dart = swim_effort(F.t * 1.4, 600 + sh);
    double shx = F.s->w * (0.18 + sh * 0.29) - hover_dart(F.t * 1.4, 600 + sh, 16.0 * (1.0 + surge));
    double shy = floor_h(shx, floor_y, 5.0 * F.u) - (24.0 + sh * 10.0) * F.u +
                 hover_dart(F.t, 620 + sh, 6.0);
    // The wash catches each shrimp as the front reaches its x.
    double fx = front * (F.s->w + 200.0 * F.u) - 100.0 * F.u;
    double caught = surge * (1.0 - smooth_step(0.0, 120.0 * F.u, fabs(shx - fx)));
    shx += caught * 34.0 * F.u;
    shy -= caught * 14.0 * F.u;
    double curl = 0.3 + dart * 0.5 + caught * 0.4;   // tail tucks harder in the wash
    // Curved translucent body: a few segments along an arc.
    for (int seg = 0; seg < 5; seg++) {
      double f = seg / 4.0;
      double sx2 = shx - f * 10.0 * F.u;
      double sy2 = shy + f * f * curl * 6.0 * F.u;
      filledEllipseRGBA(F.s, (int)sx2, (int)sy2, (int)((2.6 - f * 1.2) * F.u),
                        (int)((1.6 - f * 0.6) * F.u), 200, 210, 205, fa(0.4 + dart * 0.2));
    }
    // Antennae forward, twitching; tail fan at the back.
    double atw = sin(F.t * 7.0 + sh) * 1.5 * F.u;
    lineRGBA(F.s, (int)(shx + 2.0 * F.u), (int)shy,
             (int)(shx + 8.0 * F.u + atw), (int)(shy - 3.0 * F.u), 210, 220, 215, fa(0.4));
    lineRGBA(F.s, (int)(shx + 2.0 * F.u), (int)shy,
             (int)(shx + 7.0 * F.u + atw), (int)(shy + 1.0 * F.u), 210, 220, 215, fa(0.4));
    filledTrigonRGBA(F.s, (int)(shx - 10.0 * F.u), (int)(shy + curl * 6.0 * F.u),
                     (int)(shx - 13.0 * F.u), (int)(shy + curl * 6.0 * F.u - 2.0 * F.u),
                     (int)(shx - 13.0 * F.u), (int)(shy + curl * 6.0 * F.u + 2.0 * F.u),
                     200, 210, 205, fa(0.45));
    pixelRGBA(F.s, (int)(shx + 2.0 * F.u), (int)(shy - 1.0 * F.u), 20, 20, 20, fa(0.8));
  }
  // The sculpin: mottled, resting on the sand, big head, spread pectorals,
  // gill breathing, an eye that tracks — and now and then it darts a body
  // length and settles again. When the wash hits it BRACES: pressed low,
  // pectorals spread wide, nudged a little with the flow, then recovers.
  {
    double settle = hover_dart(F.t * 1.3, 640, 26.0);
    double sx = F.s->w * 0.55 + settle;
    double sy = floor_h(sx, floor_y, 5.0 * F.u) + 16.0 * F.u;
    double fx = front * (F.s->w + 200.0 * F.u) - 100.0 * F.u;
    double brace = surge * (1.0 - smooth_step(0.0, 150.0 * F.u, fabs(sx - fx)));
    sx += brace * 16.0 * F.u;                    // nudged with the flow
    sy += brace * 4.0 * F.u;                     // pressed down onto the sand
    double breathe = 1.0 + 0.05 * sin(F.t * 1.8) - brace * 0.10;  // flattened
    double moving = swim_effort(F.t * 1.3, 640);
    // Shadow on the sand.
    filledEllipseRGBA(F.s, (int)sx, (int)(sy + 8.0 * F.u), (int)(28.0 * F.u),
                      (int)(4.0 * F.u), 40, 36, 26, fa(0.4));
    // Tail and body.
    filledTrigonRGBA(F.s, (int)(sx - 20.0 * F.u), (int)sy,
                     (int)(sx - 32.0 * F.u), (int)(sy - 6.0 * F.u + sin(F.t * 3.0) * moving * 3.0 * F.u),
                     (int)(sx - 32.0 * F.u), (int)(sy + 6.0 * F.u), 76, 66, 50, fa(0.9));
    filledEllipseRGBA(F.s, (int)sx, (int)sy, (int)(24.0 * F.u), (int)(9.0 * F.u * breathe),
                      88, 78, 58, fa(0.95));
    // Big head.
    filledEllipseRGBA(F.s, (int)(sx + 20.0 * F.u), (int)(sy - 2.0 * F.u), (int)(11.0 * F.u),
                      (int)(8.0 * F.u), 96, 86, 64, fa(0.95));
    // Mottling: dark saddles over the back.
    for (int spot = 0; spot < 7; spot++) {
      filledEllipseRGBA(F.s, (int)(sx + (frnd(spot, 102) - 0.5) * 42.0 * F.u),
                        (int)(sy - 3.0 * F.u + (frnd(spot, 103) - 0.5) * 5.0 * F.u),
                        (int)(3.0 * F.u), (int)(2.0 * F.u), 56, 48, 36, fa(0.7));
    }
    // Spread pectoral fin, ridged — spreads WIDER when bracing against the wash.
    double pec = 1.0 + brace * 0.5;
    filledTrigonRGBA(F.s, (int)(sx + 6.0 * F.u), (int)(sy + 4.0 * F.u),
                     (int)(sx - 10.0 * F.u * pec), (int)(sy + 13.0 * F.u * pec),
                     (int)(sx + 2.0 * F.u), (int)(sy + 7.0 * F.u), 80, 70, 52, fa(0.85));
    for (int ray = 0; ray < 4; ray++) {
      lineRGBA(F.s, (int)(sx + 4.0 * F.u), (int)(sy + 5.0 * F.u),
               (int)(sx - 8.0 * F.u * pec + ray * 3.0 * F.u), (int)(sy + 12.0 * F.u * pec),
               60, 52, 38, fa(0.5));
    }
    // Dorsal spines.
    for (int spine = 0; spine < 5; spine++) {
      lineRGBA(F.s, (int)(sx - 12.0 * F.u + spine * 5.0 * F.u), (int)(sy - 7.0 * F.u),
               (int)(sx - 13.0 * F.u + spine * 5.0 * F.u), (int)(sy - 12.0 * F.u),
               70, 62, 46, fa(0.8));
    }
    // The eye: raised, gold iris, dark pupil, a glint.
    filledCircleRGBA(F.s, (int)(sx + 24.0 * F.u), (int)(sy - 6.0 * F.u), (int)(2.6 * F.u),
                     190, 170, 90, fa(0.95));
    filledCircleRGBA(F.s, (int)(sx + 24.5 * F.u), (int)(sy - 6.0 * F.u), (int)(1.3 * F.u),
                     16, 14, 10, fa(0.95));
    pixelRGBA(F.s, (int)(sx + 25.0 * F.u), (int)(sy - 6.8 * F.u), 240, 240, 230, fa(0.9));
  }
  // A blenny watching from a hole in the left rock: head out, eyes up,
  // ducking back in now and then — and FULLY ducking when the wash arrives.
  {
    double peek = smooth_step(0.0, 0.15, fmod(F.t * 0.11, 1.0)) *
                  (1.0 - smooth_step(0.6, 0.8, fmod(F.t * 0.11, 1.0)));
    double bx = F.s->w * 0.09, by = floor_y - 30.0 * F.u;
    double fx = front * (F.s->w + 200.0 * F.u) - 100.0 * F.u;
    double wash_here = surge * (1.0 - smooth_step(0.0, 160.0 * F.u, fabs(bx - fx)));
    peek *= 1.0 - wash_here;                     // the wash sends it down
    filledCircleRGBA(F.s, (int)bx, (int)by, (int)(5.0 * F.u), 20, 22, 20, fa(0.9));
    if (peek > 0.02) {
      double bh = 10.0 * F.u * peek;
      thickLineRGBA(F.s, (int)bx, (int)by, (int)(bx + 2.0 * F.u), (int)(by - bh),
                    (int)(3.4 * F.u), 110, 100, 70, fa(0.95));
      filledCircleRGBA(F.s, (int)(bx + 2.0 * F.u), (int)(by - bh), (int)(2.4 * F.u),
                       120, 110, 78, fa(0.95));
      pixelRGBA(F.s, (int)(bx + 3.0 * F.u), (int)(by - bh - 1.0 * F.u), 20, 18, 14, fa(0.95));
      pixelRGBA(F.s, (int)(bx + 3.4 * F.u), (int)(by - bh - 1.4 * F.u), 230, 230, 220, fa(0.8));
    }
  }
  bubbles(F.s->w * 0.15, floor_y, 6, 10.0 * F.u, 0.5);
  bubbles(F.s->w * 0.85, floor_y - 20.0 * F.u, 4, 8.0 * F.u, 0.4);
  particulate(25, 220, 235, 215, 0.3);
}

// Kind 8: the salmon run. Cold river-green water over an undulating gravel
// bed. A female holds on her redd, nose down, tail fanning silt downstream;
// a male quivers beside her. The run holds station behind them in net-zero
// bursts, and every ~22 s one leaps UPSTREAM across the whole frame.
static void fish_salmon_run(void) {
  water(18, 44, 40, 6, 18, 18, 0.95);
  surface_shimmer(170, 215, 195, 0.30);
  god_rays(4, F.s->w * 0.2, F.s->w * 0.55, 150, 200, 170, 0.07, 700);
  double floor_y = F.s->h * 0.86;
  floor_undulate(floor_y, 7.0 * F.u, 30, 40, 34, 52, 64, 52, 0.92);
  // Boulders on the profile, plus three half-buried giants.
  for (int i = 0; i < 8; i++) {
    double bx = (i + 0.2 + frnd(i, 110) * 0.6) * F.s->w / 8.0;
    double br = (14.0 + frnd(i, 119) * 20.0) * F.u;
    double by = floor_h(bx, floor_y, 7.0 * F.u) + 2.0 * F.u;
    filledEllipseRGBA(F.s, (int)bx, (int)by, (int)br, (int)(br * 0.6), 26, 38, 34, fa(0.9));
    ellipseRGBA(F.s, (int)bx, (int)(by - br * 0.12), (int)(br * 0.8), (int)(br * 0.4),
                48, 66, 58, fa(0.5));
  }
  for (int i = 0; i < 3; i++) {
    double bx = F.s->w * (0.14 + i * 0.36);
    boulder(bx, floor_h(bx, floor_y, 7.0 * F.u) + 6.0 * F.u, 40.0 * F.u, 26, 38, 34, 0.9);
  }
  // Gravel.
  for (int i = 0; i < 40; i++) {
    double gx = frnd(i, 115) * F.s->w;
    double gy = floor_h(gx, floor_y, 7.0 * F.u) + 2.0 * F.u + frnd(i, 116) * 8.0 * F.u;
    filledCircleRGBA(F.s, (int)gx, (int)gy, (int)((1.0 + frnd(i, 118) * 1.8) * F.u),
                     i % 2 ? 70 : 46, i % 2 ? 78 : 54, i % 2 ? 66 : 46, fa(0.6));
  }
  // The redd: an excavated oval of clean gravel at 0.62w.
  double rx = F.s->w * 0.62, ry = floor_h(rx, floor_y, 7.0 * F.u) + 3.0 * F.u;
  filledEllipseRGBA(F.s, (int)rx, (int)ry, (int)(34.0 * F.u), (int)(7.0 * F.u),
                    58, 66, 56, fa(0.9));
  ellipseRGBA(F.s, (int)rx, (int)(ry + 1.0 * F.u), (int)(36.0 * F.u), (int)(8.0 * F.u),
              20, 28, 24, fa(0.6));
  for (int i = 0; i < 24; i++) {
    double px2 = rx + (frnd(i, 121) - 0.5) * 60.0 * F.u;
    double py2 = ry + (frnd(i, 122) - 0.5) * 10.0 * F.u;
    filledCircleRGBA(F.s, (int)px2, (int)py2, (int)((1.5 + frnd(i, 123) * 1.0) * F.u),
                     i % 2 ? 84 : 60, i % 2 ? 92 : 68, i % 2 ? 78 : 58, fa(0.8));
  }
  // Current streaks, fading at the edges so the wrap never pops.
  for (int i = 0; i < 14; i++) {
    double y = frnd(i, 111) * F.s->h;
    double x = fmod(frnd(i, 112) * F.s->w - F.t * 60.0 * F.u, (double)F.s->w);
    if (x < 0) x += F.s->w;
    double edge = smooth_step(0, 60.0 * F.u, x) * smooth_step(0, 60.0 * F.u, F.s->w - x);
    lineRGBA(F.s, (int)x, (int)y, (int)(x + (30.0 + frnd(i, 113) * 40.0) * F.u), (int)y,
             120, 170, 160, fa(0.2 * edge));
  }
  // The female on the redd: nose down into the gravel, tail up, fanning.
  double fb = swim_effort(F.t, 520);
  fish(rx + 6.0 * F.u, ry - 12.0 * F.u, 40.0 * F.u, -1,
       -0.30 + 0.04 * sin(F.t * 2.2) - fb * 0.04,
       swim_beat(F.t, 520, 2.0, 6.0 + fb * 3.0), 118, 110, 96, 0.95, true);
  lineRGBA(F.s, (int)(rx + 18.0 * F.u), (int)(ry - 8.0 * F.u),
           (int)(rx - 8.0 * F.u), (int)(ry - 16.0 * F.u), 165, 74, 60, fa(0.6));
  // Fan puffs: silt and gravel kicked downstream (+x).
  for (int p = 0; p < 6; p++) {
    double pf = fmod(F.t * 0.22 + p / 6.0, 1.0);
    double px2 = rx + 18.0 * F.u + pf * 55.0 * F.u;
    double py2 = ry - pf * 16.0 * F.u;
    filledEllipseRGBA(F.s, (int)px2, (int)py2, (int)((3.0 + pf * 8.0) * F.u),
                      (int)((2.0 + pf * 4.0) * F.u), 62, 68, 54, fa(0.24 * (1.0 - pf)));
    pixelRGBA(F.s, (int)(px2 + frnd(p, 120) * 6.0 * F.u), (int)(py2 + pf * pf * 10.0 * F.u),
              90, 98, 82, fa(0.5 * (1.0 - pf)));
  }
  // The male: quivering beside her.
  double q = swim_effort(F.t * 2.0, 521);
  fish(rx - 46.0 * F.u, ry - 26.0 * F.u + hover_dart(F.t, 521, 4.0), 36.0 * F.u, -1,
       -0.05 + q * 0.03, swim_beat(F.t * 2.0, 521, 2.0, 9.0 + q * 4.0), 104, 86, 74, 0.9, true);
  lineRGBA(F.s, (int)(rx - 34.0 * F.u), (int)(ry - 24.0 * F.u),
           (int)(rx - 58.0 * F.u), (int)(ry - 26.0 * F.u), 165, 60, 50, fa(0.55));
  // The run: net-zero station holding (per-id mean matches the integral).
  for (int i = 0; i < 10; i++) {
    double depth = frnd(i, 117);
    double effort = swim_effort(F.t, 500 + i);
    double bl = 0.22 + frnd(500 + i, 233) * 0.18;
    double hold = swim_distance(F.t, 500 + i, 26.0) - F.t * 26.0 * (0.28 + bl);
    double fx = F.s->w * (0.15 + frnd(i, 114) * 0.7) - hold * F.u +
                sin(F.t * 0.6 + i * 2.0) * 6.0 * F.u;
    double fy = F.s->h * (0.25 + frnd(i, 115) * 0.55) + (1.0 - effort) * 7.0 * F.u;
    double flex = -(1.0 - effort) * 0.08 + sin(F.t * 3.5 + i * 1.4) * 0.05 * effort;
    double len = (30.0 + frnd(i, 116) * 12.0) * F.u;
    double dim = 0.55 + depth * 0.45;
    fish(fx, fy, len, -1, flex, swim_beat(F.t, 500 + i, 1.6, 6.5) + i, 118 * dim,
         116 * dim, 104 * dim, 0.55 + depth * 0.4, true);
    double cp = cos(flex), sp = sin(flex);
    lineRGBA(F.s, (int)(fx + len * 0.3 * cp), (int)(fy - len * 0.3 * sp + len * 0.04),
             (int)(fx - len * 0.32 * cp), (int)(fy + len * 0.32 * sp + len * 0.04),
             165, 74, 60, fa(0.45 * dim));
  }
  // The leaper: gathers off the RIGHT edge, hesitates, then arcs UPSTREAM
  // (right to left, with the holders) and off the left. ~22 s cycle.
  double lf = fmod(F.t * 0.045, 1.0);
  double pace;
  if (lf < 0.2) pace = lf * 0.4;
  else if (lf < 0.3) pace = 0.08 + (lf - 0.2) * 0.05;
  else pace = 0.085 + smooth_step(0.3, 0.78, lf) * 1.05;
  double leap_f = (lf - 0.3) / 0.48;
  if (leap_f < 0.0) leap_f = 0.0;
  if (leap_f > 1.0) leap_f = 1.0;
  double arc = sin(leap_f * SCENE_PI);
  double lx = F.s->w * (1.15 - pace * 1.25);
  double ly = F.s->h * 0.34 - arc * F.s->h * 0.2 + (1.0 - arc) * 4.0 * F.u;
  double pitch = cos(leap_f * SCENE_PI) * 0.55;
  double leap_effort = smooth_step(0.26, 0.34, lf) * (1.0 - smooth_step(0.74, 0.82, lf));
  fish(lx, ly, 36.0 * F.u, -1, pitch, swim_beat(F.t, 522, 2.0, 11.0 * leap_effort),
       150, 120, 108, 0.95, true);
  for (int d = 0; d < 5; d++) {
    double wf = leap_f - d * 0.03;
    if (wf < 0.0 || wf > 1.0 || leap_effort < 0.05) continue;
    double wpace = 0.085 + smooth_step(0.3, 0.78, 0.3 + wf * 0.48) * 1.05;
    double wx = F.s->w * (1.15 - wpace * 1.25);
    double wy = F.s->h * 0.34 - sin(wf * SCENE_PI) * F.s->h * 0.2 + 6.0 * F.u;
    circleRGBA(F.s, (int)wx, (int)wy, 1 + (int)(F.u), 190, 220, 210,
               fa(0.35 * (1.0 - d / 5.0) * leap_effort));
  }
  double spray = (1.0 - smooth_step(0.0, 0.18, arc)) * leap_effort;
  if (spray > 0.02 && lx > -20.0 * F.u && lx < F.s->w + 20.0 * F.u) {
    for (int d = 0; d < 8; d++) {
      double sxx = lx + (frnd(d, 117) - 0.5) * 30.0 * F.u;
      double syy = ly + frnd(d, 118) * 14.0 * F.u - arc * 20.0 * F.u;
      pixelRGBA(F.s, (int)sxx, (int)syy, 200, 225, 220, fa(0.6 * spray));
    }
  }
  bubbles(F.s->w * 0.72, floor_y, 5, 12.0 * F.u, 0.35);
  depth_fog(4, 12, 10, 0.3);
  particulate(30, 150, 190, 180, 0.25);
}

// Kind 9: the whale fall. The deep floor under a faint submersible light: a
// vast skeleton half-buried in the silt — long rostrum skull, vertebrae with
// neural spines, curved ribs, a bacterial mat glowing faintly over the
// bones — hagfish knotting at the ribs, a slow snow of bone-white motes.
// The skeleton is RE-ROLLED from the run seed every showing: spine length
// and arc, vertebra count, which ribs survive, rib lengths, skull size and
// tilt, fluke spread — a different fall each time, stable within one run.
static void fish_whale_fall(void) {
  water(4, 6, 10, 1, 1, 3, 0.99);
  double floor_y = F.s->h * 0.78;
  floor_undulate(floor_y, 4.0 * F.u, 12, 13, 16, 26, 27, 30, 0.95);
  double cx = F.s->w * 0.5, cy = floor_h(cx, floor_y, 4.0 * F.u) + 6.0 * F.u;
  // This fall's bones (salts 140-152, all folded through F.seed).
  int nseg = 14 + (int)(frnd(0, 140) * 7.0);          // 14..20 vertebrae
  double span = 0.46 + frnd(1, 141) * 0.18;           // spine reach, fraction of w
  double arc_h = (7.0 + frnd(2, 142) * 11.0) * F.u;   // spine arc height
  double skew = (frnd(3, 143) - 0.5) * 0.10;          // arc leans left or right
  double rib_scale = 0.75 + frnd(4, 144) * 0.55;      // overall rib length
  double skull_s = 0.82 + frnd(5, 145) * 0.40;        // skull size
  double skull_tilt = (frnd(6, 146) - 0.5) * 8.0 * F.u;  // snout up or down
  double fluke_spread = 0.22 + frnd(7, 147) * 0.22;   // tail fan angles
  int rib_start = 2 + (int)(frnd(8, 148) * 2.0);      // first ribbed vertebra
  int rib_end = nseg - 3 - (int)(frnd(9, 149) * 3.0); // last ribbed vertebra
  double spine0 = cx - F.s->w * span * 0.46;          // spine start x
  // The submersible's light: a cold shaft from above, pooling on the floor.
  // (Vertex-gradient quad like god_rays — a big weapon_glow reads as hard discs.)
  {
    double x0 = cx - F.s->w * 0.1, x1 = cx + F.s->w * 0.1;
    double x2 = cx + F.s->w * 0.3, x3 = cx - F.s->w * 0.3;
    SDL_Vertex v[4];
    double xs[4] = {x0, x1, x2, x3};
    double ys[4] = {0, 0, floor_y + 10.0 * F.u, floor_y + 10.0 * F.u};
    double beam = 0.88 + 0.12 * sin(F.t * 0.9) + 0.04 * sin(F.t * 3.7);
    for (int i = 0; i < 4; i++) {
      v[i].position = {(float)xs[i], (float)ys[i]};
      v[i].color = {70.0f / 255.0f, 85.0f / 255.0f, 100.0f / 255.0f,
                    (float)(fa((i < 2 ? 0.05 : 0.12) * beam) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4, idx, 6);
  }
  // Silt mound around the fall, and scattered bone fragments.
  filledEllipseRGBA(F.s, (int)cx, (int)(cy + 6.0 * F.u), (int)(F.s->w * 0.38),
                    (int)(12.0 * F.u), 18, 19, 22, fa(0.9));
  for (int frag = 0; frag < 8; frag++) {
    double fx2 = cx + (frnd(frag, 125) - 0.5) * F.s->w * 0.7;
    double fy2 = cy + 4.0 * F.u + frnd(frag, 126) * 12.0 * F.u;
    lineRGBA(F.s, (int)fx2, (int)fy2, (int)(fx2 + (4.0 + frnd(frag, 127) * 8.0) * F.u),
             (int)(fy2 + (frnd(frag, 128) - 0.5) * 3.0 * F.u), 110, 108, 100, fa(0.5));
  }
  // Spine: individual vertebrae along a shallow arc, each with a neural spine.
  // Count, reach, arc and lean come from this run's seed; some ribs are lost
  // to the scavengers (per-vertebra survival roll), the rest vary in length.
  double px = spine0, py = cy;
  for (int seg = 1; seg <= nseg; seg++) {
    double f = seg / (double)nseg;
    double nx = spine0 + f * F.s->w * span;
    double ny = cy - sin(f * SCENE_PI) * arc_h + skew * F.s->w * f;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny, (int)(2.4 * F.u),
                  150, 148, 138, fa(0.8));
    // The vertebra centrum: a small pale knob, size jittered per bone.
    double knob = (2.2 + frnd(seg, 150) * 1.0) * F.u;
    filledCircleRGBA(F.s, (int)nx, (int)ny, (int)knob, 168, 166, 154, fa(0.85));
    // Neural spine sticking up, shorter toward the tail; some snapped off.
    if (frnd(seg, 151) > 0.22) {
      double spine_h = (6.0 + sin(f * SCENE_PI) * (6.0 + frnd(seg, 152) * 4.0)) * F.u;
      double lean_x = (frnd(seg, 153) - 0.3) * 3.0 * F.u;
      lineRGBA(F.s, (int)nx, (int)ny, (int)(nx + lean_x), (int)(ny - spine_h),
               140, 138, 128, fa(0.7));
    }
    // Ribs: curved arcs of three segments, sweeping down and inward. Every
    // other vertebra in the rib cage carries a pair — unless this run's
    // roll says that rib is gone, or only one side survives.
    if (seg % 2 == 0 && seg > rib_start && seg < rib_end) {
      double rib_len = (24.0 + sin(f * SCENE_PI) * 30.0) * rib_scale * F.u;
      for (int side = -1; side <= 1; side += 2) {
        double survive = frnd(seg * 2 + (side > 0 ? 1 : 0), 154);
        if (survive < 0.20) continue;                 // this rib is lost
        double rl = rib_len * (0.8 + survive * 0.35); // surviving length varies
        double r1x = nx + side * rl * 0.3, r1y = ny + rl * 0.35;
        double r2x = nx + side * rl * 0.42, r2y = ny + rl * 0.7;
        double r3x = nx + side * rl * 0.3, r3y = ny + rl * 0.95;
        lineRGBA(F.s, (int)nx, (int)ny, (int)r1x, (int)r1y, 136, 134, 126, fa(0.7));
        lineRGBA(F.s, (int)r1x, (int)r1y, (int)r2x, (int)r2y, 136, 134, 126, fa(0.65));
        lineRGBA(F.s, (int)r2x, (int)r2y, (int)r3x, (int)r3y, 126, 124, 116, fa(0.55));
      }
    }
    px = nx; py = ny;
  }
  // Tail fluke bones: two small fans at the far end, spread from the seed.
  for (int side = -1; side <= 1; side += 2) {
    for (int finger = 0; finger < 3; finger++) {
      double ang = side * (fluke_spread + finger * 0.25);
      lineRGBA(F.s, (int)px, (int)py,
               (int)(px + cos(ang) * 14.0 * F.u), (int)(py + sin(ang) * 14.0 * F.u * side),
               120, 118, 110, fa(0.5));
    }
  }
  // Skull: the long whale rostrum — a tapered flat snout, jaw line, eye
  // socket. Size and tilt from the seed; it sits at the spine's head end.
  double skx = spine0 - 2.0 * F.u;
  double skt = skull_tilt;
  filledTrigonRGBA(F.s, (int)(skx - 46.0 * skull_s * F.u), (int)(cy + 2.0 * F.u + skt),
                   (int)(skx + 16.0 * F.u), (int)(cy - 10.0 * F.u),
                   (int)(skx + 16.0 * F.u), (int)(cy + 8.0 * F.u), 150, 148, 138, fa(0.85));
  filledEllipseRGBA(F.s, (int)(skx + 12.0 * F.u), (int)(cy - 2.0 * F.u),
                    (int)(16.0 * skull_s * F.u), (int)(11.0 * skull_s * F.u),
                    158, 156, 146, fa(0.85));
  // Jaw line and the dark eye socket.
  lineRGBA(F.s, (int)(skx - 44.0 * skull_s * F.u), (int)(cy + 3.0 * F.u + skt),
           (int)(skx + 20.0 * F.u), (int)(cy + 6.0 * F.u), 100, 98, 90, fa(0.7));
  filledCircleRGBA(F.s, (int)(skx + 10.0 * F.u), (int)(cy - 4.0 * F.u),
                   (int)(3.4 * F.u), 20, 20, 22, fa(0.9));
  // Bacterial mat: faint sulphur-yellow patches veiling the bones, breathing.
  double mat = 0.5 + 0.5 * sin(F.t * 0.3);
  for (int patch = 0; patch < 6; patch++) {
    double mx2 = cx + (frnd(patch, 129) - 0.5) * F.s->w * 0.45;
    double my2 = cy - frnd(patch, 130) * 14.0 * F.u;
    filledEllipseRGBA(F.s, (int)mx2, (int)my2, (int)((10.0 + frnd(patch, 133) * 14.0) * F.u),
                      (int)(4.0 * F.u), 120, 116, 70, fa(0.12 + 0.08 * mat));
  }
  // Hagfish: horizontal ribbons with a knot that slides head-to-tail (they
  // tie an overhand knot and scrape it along the body to feed).
  for (int h = 0; h < 4; h++) {
    double dir = h % 2 ? 1 : -1;
    double hx0 = cx + (frnd(h, 121) - 0.5) * F.s->w * 0.35;
    double hy0 = cy - 6.0 * F.u;
    double knot = fmod(F.t * 0.12 + h * 0.31, 1.0);
    double ppx = hx0, ppy = hy0;
    for (int seg = 1; seg <= 10; seg++) {
      double f = seg / 10.0;
      double bump = 1.0 - fabs(f - knot) * 5.0;
      if (bump < 0) bump = 0;
      bump *= bump;
      double nx = hx0 + dir * (seg * 4.2 * F.u - bump * 5.0 * F.u);
      double ny = hy0 + sin(F.t * 0.6 + h * 2.0 + seg * 0.8) * 2.5 * F.u - bump * 9.0 * F.u;
      thickLineRGBA(F.s, (int)ppx, (int)ppy, (int)nx, (int)ny, (int)(2.2 * F.u),
                    72, 64, 74, fa(0.8));
      if (bump > 0.6) pixelRGBA(F.s, (int)nx, (int)ny, 150, 140, 150, fa(0.5));
      ppx = nx; ppy = ny;
    }
    pixelRGBA(F.s, (int)ppx, (int)ppy, 40, 36, 44, fa(0.8));
  }
  // Osedax: bone-eating worms, red dots with palps on the ribs and skull.
  // They sit on THIS fall's spine arc, not a fixed one.
  for (int i = 0; i < 12; i++) {
    double f = frnd(i, 131);
    double ox2 = spine0 + f * F.s->w * span;
    double oy2 = cy - sin(f * SCENE_PI) * arc_h + skew * F.s->w * f + 2.0 * F.u;
    double sway = sin(F.t * 1.1 + i) * 0.5 * F.u;
    pixelRGBA(F.s, (int)ox2, (int)oy2, 180, 60, 60, fa(0.5));
    lineRGBA(F.s, (int)ox2, (int)oy2, (int)(ox2 + sway), (int)(oy2 - 2.0 * F.u),
             200, 90, 90, fa(0.4));
  }
  // Far bone piles: last season's fall, dim, left and right.
  for (int side = 0; side < 2; side++) {
    double bx2 = F.s->w * (side == 0 ? 0.10 : 0.90);
    double by2 = floor_h(bx2, floor_y, 4.0 * F.u) + 4.0 * F.u;
    for (int rib = 0; rib < 3; rib++) {
      double rx2 = bx2 + (rib - 1) * 8.0 * F.u;
      lineRGBA(F.s, (int)rx2, (int)by2, (int)(rx2 + 4.0 * F.u), (int)(by2 - 10.0 * F.u),
               44, 44, 48, fa(0.5));
      lineRGBA(F.s, (int)(rx2 + 4.0 * F.u), (int)(by2 - 10.0 * F.u),
               (int)(rx2 + 8.0 * F.u), (int)(by2 - 2.0 * F.u), 44, 44, 48, fa(0.45));
    }
    filledCircleRGBA(F.s, (int)bx2, (int)by2, (int)(2.5 * F.u), 52, 52, 56, fa(0.5));
  }
  // Mid-water rattail silhouettes, veiled by the beam (drawn before it would
  // be ideal, but the beam is additive and faint — they read through it).
  for (int i = 0; i < 2; i++) {
    double rx2 = F.s->w * (i == 0 ? 0.78 : 0.2) + hover_dart(F.t, 127 + i, 10.0);
    double ry2 = F.s->h * (i == 0 ? 0.34 : 0.26) + hover_dart(F.t, 129 + i, 6.0);
    filledEllipseRGBA(F.s, (int)rx2, (int)ry2, (int)(12.0 * F.u), (int)(4.0 * F.u),
                      16, 18, 22, fa(0.55));
    filledTrigonRGBA(F.s, (int)(rx2 - 10.0 * F.u), (int)ry2,
                     (int)(rx2 - 28.0 * F.u), (int)(ry2 - 2.0 * F.u + sin(F.t * 1.2 + i) * 2.0 * F.u),
                     (int)(rx2 - 28.0 * F.u), (int)(ry2 + 2.0 * F.u), 16, 18, 22, fa(0.5));
    pixelRGBA(F.s, (int)(rx2 + 8.0 * F.u), (int)(ry2 - 1.0 * F.u), 90, 100, 110, fa(0.4));
  }
  // Bone-white snow, slower than usual, with a gust every 26 s.
  double gust = smooth_step(0, 0.1, fmod(F.t / 26.0, 1.0)) *
                (1.0 - smooth_step(0.2, 0.5, fmod(F.t / 26.0, 1.0)));
  for (int i = 0; i < 50; i++) {
    double pxx = frnd(i, 122) * F.s->w;
    double pyy = fmod(frnd(i, 123) * F.s->h + F.t * 2.5 * F.u, (double)F.s->h);
    pixelRGBA(F.s, (int)pxx, (int)pyy, 170, 168, 158,
              fa(0.3 * (0.4 + frnd(i, 124) * 0.6) * (1.0 + 0.5 * gust)));
  }
  // One scavenger shark passing far above, barely visible.
  double sf = fmod(swim_distance(F.t, 132, 0.02), 1.4) - 0.2;
  shark(sf * F.s->w, F.s->h * 0.15, 70.0 * F.u, 1, swim_beat(F.t, 132, 1.0, 1.2), 10, 0.5);
}

// Kind 10: the octopus. A 32 s documentary loop in her den: breathing with
// arms idle, one arm reaches out to touch a boulder and recoils, a dark
// flush wave travels down her skin, she jets a short move right, then
// crawls back to the den. Skin colour is continuous (no wrap snap).
static void fish_octopus_den(void) {
  water(8, 18, 30, 2, 5, 10, 0.97);
  // Dusk light from above: faint shafts and a shimmer so the den sits in
  // lit water, not a flat tank.
  surface_shimmer(90, 130, 160, 0.14);
  god_rays(3, F.s->w * 0.25, F.s->w * 0.4, 70, 110, 140, 0.05, 800);
  double floor_y = F.s->h * 0.78;
  floor_undulate(floor_y, 6.0 * F.u, 14, 16, 22, 30, 34, 44, 0.95);
  // The den: two boulders and a lintel, dark cavity behind the animal.
  double den_x = F.s->w * 0.45;
  double den_y = floor_h(den_x, floor_y, 6.0 * F.u);
  filledEllipseRGBA(F.s, (int)den_x, (int)(den_y - 12.0 * F.u), (int)(42.0 * F.u),
                    (int)(24.0 * F.u), 6, 7, 10, fa(0.95));
  boulder(F.s->w * 0.30, floor_h(F.s->w * 0.30, floor_y, 6.0 * F.u) + 2.0 * F.u,
          34.0 * F.u, 26, 30, 40, 0.95);
  boulder(F.s->w * 0.62, floor_h(F.s->w * 0.62, floor_y, 6.0 * F.u) + 2.0 * F.u,
          30.0 * F.u, 26, 30, 40, 0.95);
  filledEllipseRGBA(F.s, (int)den_x, (int)(den_y - 52.0 * F.u), (int)(60.0 * F.u),
                    (int)(16.0 * F.u), 28, 32, 42, fa(0.95));
  filledEllipseRGBA(F.s, (int)(den_x - 10.0 * F.u), (int)(den_y - 58.0 * F.u),
                    (int)(36.0 * F.u), (int)(6.0 * F.u), 44, 50, 64, fa(0.5));
  // Shell debris along the floor.
  for (int i = 0; i < 6; i++) {
    double sx2 = frnd(i, 137) * F.s->w;
    ellipseRGBA(F.s, (int)sx2, (int)(floor_h(sx2, floor_y, 6.0 * F.u) + 3.0 * F.u),
                (int)(3.0 * F.u), (int)(1.6 * F.u), 120, 116, 104, fa(0.5));
  }
  // Behaviour phases (all continuous at the wrap).
  double ph = fmod(F.t / 32.0, 1.0);
  double reach = smooth_step(0.35, 0.45, ph) * (1.0 - smooth_step(0.50, 0.55, ph));
  double flush = smooth_step(0.48, 0.52, ph) * (1.0 - smooth_step(0.62, 0.75, ph));
  double jetp = smooth_step(0.70, 0.74, ph) * (1.0 - smooth_step(0.74, 0.80, ph));
  double move = smooth_step(0.70, 0.82, ph) - smooth_step(0.90, 1.00, ph);
  double crawl = smooth_step(0.90, 0.94, ph) * (1.0 - smooth_step(0.98, 1.0, ph));
  double ox = den_x + 46.0 * F.u * move;
  double oy = floor_h(ox, floor_y, 6.0 * F.u) - 6.0 * F.u - jetp * 8.0 * F.u;
  double breathe = sin(F.t * 1.1);
  // Continuous skin colour.
  Uint8 sr = (Uint8)(110 + 30 * sin(F.t * 0.16)), sg = (Uint8)(48 + 12 * sin(F.t * 0.13 + 1)),
        sb = (Uint8)(44 + 10 * sin(F.t * 0.11 + 2));
  // Mantle, breathing and squeezing on the jet.
  filledEllipseRGBA(F.s, (int)ox, (int)(oy - 22.0 * F.u),
                    (int)(16.0 * F.u * (1.0 - 0.03 * breathe - 0.20 * jetp)),
                    (int)(20.0 * F.u * (1.0 + 0.06 * breathe - 0.25 * jetp)),
                    sr, sg, sb, fa(0.92));
  // Papillae bumps on the mantle rim, rising with the flush.
  for (int k = 0; k < 5; k++) {
    double ba = frnd(k, 134) * SCENE_TAU;
    double bx2 = ox + cos(ba) * 15.0 * F.u, by2 = oy - 22.0 * F.u + sin(ba) * 19.0 * F.u;
    filledCircleRGBA(F.s, (int)bx2, (int)by2,
                     (int)((1.2 + 1.5 * flush + 0.4 * sin(F.t * 0.4 + k)) * F.u),
                     (Uint8)(sr * 0.8), (Uint8)(sg * 0.8), (Uint8)(sb * 0.8), fa(0.8));
  }
  // Mottle patches inside the mantle.
  for (int k = 0; k < 3; k++) {
    filledEllipseRGBA(F.s, (int)(ox + (frnd(k, 138) - 0.5) * 18.0 * F.u),
                      (int)(oy - 22.0 * F.u + (frnd(k, 139) - 0.5) * 22.0 * F.u),
                      (int)(4.0 * F.u), (int)(2.5 * F.u),
                      (Uint8)(sr * 0.65), (Uint8)(sg * 0.65), (Uint8)(sb * 0.65), fa(0.5));
  }
  // Siphon + jet puff.
  thickLineRGBA(F.s, (int)(ox - 14.0 * F.u), (int)(oy - 18.0 * F.u),
                (int)(ox - 19.0 * F.u), (int)(oy - 15.0 * F.u), (int)(3.0 * F.u),
                (Uint8)(sr * 0.85), (Uint8)(sg * 0.85), (Uint8)(sb * 0.85), fa(0.9));
  if (jetp > 0.02) {
    for (int w = 0; w < 3; w++) {
      circleRGBA(F.s, (int)(ox - 22.0 * F.u - jetp * 18.0 * F.u - w * 6.0 * F.u),
                 (int)(oy - 16.0 * F.u + w * 2.0 * F.u), (int)((2.0 + w) * F.u),
                 140, 160, 180, fa(0.25 * jetp));
    }
  }
  // The eye: gold iris, horizontal pupil tracking the reaching arm.
  filledCircleRGBA(F.s, (int)(ox + 10.0 * F.u), (int)(oy - 24.0 * F.u), (int)(3.5 * F.u),
                   200, 190, 150, fa(0.95));
  lineRGBA(F.s, (int)(ox + 7.0 * F.u + 2.0 * F.u * reach), (int)(oy - 24.0 * F.u),
           (int)(ox + 13.0 * F.u + 2.0 * F.u * reach), (int)(oy - 24.0 * F.u),
           16, 14, 12, fa(0.95));
  lineRGBA(F.s, (int)(ox + 6.0 * F.u), (int)(oy - 28.0 * F.u),
           (int)(ox + 14.0 * F.u), (int)(oy - 27.0 * F.u),
           (Uint8)(sr * 0.7), (Uint8)(sg * 0.7), (Uint8)(sb * 0.7), fa(0.8));
  // Eight arms: travelling waves outward, per-arm length, arm 2 reaches.
  double target_x = F.s->w * 0.62, target_y = floor_h(target_x, floor_y, 6.0 * F.u) - 14.0 * F.u;
  // Arm-centreline point at fraction f — shared by the web skirt and the
  // arm chains so the membrane always meets the arms exactly.
  #define ARMP(arm, f)                                                          \
    (ox + ((arm) / 7.0 - 0.5) * 2.4 * (f) * (34.0 + frnd(arm, 135) * 14.0) *    \
         F.u * 1.2 +                                                            \
     sin(F.t * (0.7 + crawl * 2.1) + (arm) * 1.4 - (f) * 4.5) * (f) * 12.0 *    \
         F.u +                                                                  \
     smooth_step(0.7, 1.0, f) * sin(F.t * 0.9 + (arm)) * 6.0 * F.u)
  #define ARMPY(arm, f)                                                         \
    (oy + (f) * 26.0 * F.u - sin((f) * SCENE_PI) * 10.0 * F.u +                 \
     cos(F.t * 0.5 + (arm)) * (f) * 4.0 * F.u)
  // Inter-arm web: a translucent skirt between neighbouring arms near the
  // body, sagging slightly — drawn first so the arms sit on top of it.
  for (int arm = 0; arm < 7; arm++) {
    double wf = 0.32;
    double ax0 = ARMP(arm, wf), ay0 = ARMPY(arm, wf);
    double ax1 = ARMP(arm + 1, wf), ay1 = ARMPY(arm + 1, wf);
    double sag = 4.0 * F.u * (1.0 + 0.3 * sin(F.t * 0.6 + arm));
    filledTrigonRGBA(F.s, (int)ox, (int)oy, (int)ax0, (int)ay0,
                     (int)((ax0 + ax1) * 0.5), (int)((ay0 + ay1) * 0.5 + sag),
                     (Uint8)(sr * 0.8), (Uint8)(sg * 0.8), (Uint8)(sb * 0.8), fa(0.45));
    filledTrigonRGBA(F.s, (int)ox, (int)oy,
                     (int)((ax0 + ax1) * 0.5), (int)((ay0 + ay1) * 0.5 + sag),
                     (int)ax1, (int)ay1,
                     (Uint8)(sr * 0.8), (Uint8)(sg * 0.8), (Uint8)(sb * 0.8), fa(0.45));
  }
  #undef ARMP
  #undef ARMPY
  for (int arm = 0; arm < 8; arm++) {
    double alen = (34.0 + frnd(arm, 135) * 14.0) * F.u;
    double spread = (arm / 7.0 - 0.5) * 2.4 + (arm == 5 ? 0.5 * sin(F.t * 0.23) : 0.0);
    double px = ox, py = oy;
    double wv = F.t * (0.7 + crawl * 2.1);
    for (int seg = 1; seg <= 10; seg++) {
      double f = seg / 10.0;
      double curl = sin(wv + arm * 1.4 - f * 4.5) * f * 12.0 * F.u;
      double tipc = smooth_step(0.7, 1.0, f) * sin(F.t * 0.9 + arm) * 6.0 * F.u;
      double nx = ox + spread * f * alen * 1.2 + curl + tipc;
      double ny = oy + f * 26.0 * F.u - sin(f * SCENE_PI) * 10.0 * F.u +
                  cos(F.t * 0.5 + arm) * f * 4.0 * F.u;
      if (arm == 2) {
        // Reach: bend progressively toward the boulder crown, grip, recoil.
        double idle_x = nx, idle_y = ny;
        nx = idle_x + (target_x - idle_x) * reach * f * f;
        ny = idle_y + (target_y - idle_y) * reach * f * f;
        ny += reach * smooth_step(0.8, 1.0, f) * 5.0 * F.u;
      }
      // Flush: a dark band sweeping down each arm.
      double fl = flush * (1.0 - smooth_step(0.0, 1.0, fabs(f - flush * 1.4)));
      Uint8 ar = (Uint8)(sr * (1.0 - 0.45 * fl)), ag = (Uint8)(sg * (1.0 - 0.4 * fl)),
            ab = (Uint8)(sb * (1.0 - 0.35 * fl));
      thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                    (int)(5.0 * F.u * (1.0 - f * 0.75) + 1), ar, ag, ab, fa(0.9));
      if (seg % 2 == 0) {
        double w2 = 5.0 * F.u * (1.0 - f * 0.75);
        pixelRGBA(F.s, (int)(nx - w2 * 0.3), (int)(ny + w2 * 0.45), 210, 180, 170, fa(0.5));
        pixelRGBA(F.s, (int)(nx + w2 * 0.3), (int)(ny + w2 * 0.45), 210, 180, 170, fa(0.5));
      }
      px = nx; py = ny;
    }
  }
  // Supporting life: two hovering shrimp and a small fish crossing high.
  for (int i = 0; i < 2; i++) {
    double sx2 = F.s->w * (i == 0 ? 0.2 : 0.76) + hover_dart(F.t, 140 + i, 6.0);
    double sy2 = F.s->h * (i == 0 ? 0.6 : 0.55) + hover_dart(F.t, 142 + i, 4.0);
    filledEllipseRGBA(F.s, (int)sx2, (int)sy2, (int)(3.0 * F.u), (int)(1.8 * F.u),
                      200, 210, 205, fa(0.5));
    lineRGBA(F.s, (int)(sx2 + 2.0 * F.u), (int)sy2,
             (int)(sx2 + 7.0 * F.u + sin(F.t * 6.0 + i) * 1.5 * F.u),
             (int)(sy2 - 3.0 * F.u), 210, 220, 215, fa(0.4));
  }
  {
    double fx = F.s->w * (-0.1 + fmod(swim_distance(F.t, 136, 0.04), 1.2));
    fish(fx, F.s->h * 0.24, 14.0 * F.u, 1, 0.0, swim_beat(F.t, 136, 2.0, 7.0),
         90, 100, 110, 0.6, false);
  }
  particulate(30, 130, 150, 170, 0.25);
}

// Kind 11: the squid hunt. Black water. A shoal of lanternfish holding in
// the dark; two squid working the edge of the shoal — hovering, fins
// rippling, then a mantle-squeeze jet that carries them forward in a surge,
// arms streamed, gliding to a stop. One startles and leaves a bloom of ink.
static void fish_squid_hunt(void) {
  water(4, 8, 16, 1, 2, 5, 0.98);
  // Night hunt: the faintest moon shafts reach down — just enough to give
  // the water a direction without lifting the black.
  god_rays(2, F.s->w * 0.35, F.s->w * 0.3, 60, 80, 110, 0.035, 900);
  // Squid positions first — the lanternfish react to them.
  double sqx[2], sqy[2], sqj[2];
  for (int sq = 0; sq < 2; sq++) {
    double dist;
    sqj[sq] = squid_jet(F.t, 800 + sq, &dist, 0.16);
    sqx[sq] = F.s->w * (-0.18 + fmod(dist + sq * 0.5, 1.36));
    sqy[sq] = F.s->h * (0.45 + sq * 0.18) + (1.0 - sqj[sq]) * 5.0 * F.u +
              sin(F.t * 0.13 + sq * 2.0) * 20.0 * F.u;
  }
  // The startle: squid 0 flashes pale and spreads its arms at the ink moment.
  double ink_t = fmod(F.t * 0.05, 1.0);
  double startle = smooth_step(0.28, 0.31, ink_t) * (1.0 - smooth_step(0.34, 0.42, ink_t));
  // Far lanternfish, dim, low.
  for (int i = 0; i < 6; i++) {
    double fx = F.s->w * (0.2 + frnd(i, 145) * 0.6) + hover_dart(F.t, 740 + i, 5.0);
    double fy = F.s->h * (0.68 + frnd(i, 146) * 0.1);
    fish(fx, fy, 5.0 * F.u, -1, 0.0, swim_beat(F.t, 740 + i, 2.0, 4.0), 40, 48, 60, 0.3, false);
  }
  // Lanternfish: photophore dots in nervous formation; they scatter from the
  // nearest squid and dim their lights when scared.
  for (int i = 0; i < 14; i++) {
    double fx = F.s->w * (0.55 + frnd(i, 141) * 0.35) + hover_dart(F.t, 700 + i, 7.0);
    double fy = F.s->h * (0.2 + frnd(i, 142) * 0.35) + hover_dart(F.t, 720 + i, 4.0);
    double fear = 0.0;
    for (int sq = 0; sq < 2; sq++) {
      double dx = fx - sqx[sq], dy = fy - sqy[sq];
      double d = sqrt(dx * dx + dy * dy);
      double f2 = 1.0 - smooth_step(30.0 * F.u, 90.0 * F.u, d);
      if (f2 > fear) {
        fear = f2;
        fx += dx / (d + 1.0) * f2 * 26.0 * F.u;
        fy += dy / (d + 1.0) * f2 * 18.0 * F.u;
      }
    }
    double effort = swim_effort(F.t * 1.5, 700 + i);
    fish(fx, fy, 8.0 * F.u, -1, 0.0, swim_beat(F.t, 700 + i, 3.0, 8.0 + fear * 8.0) + i,
         60, 70, 84, 0.7, false);
    pixelRGBA(F.s, (int)fx, (int)(fy + 2.0 * F.u), 140, 220, 230,
              fa((0.6 + effort * 0.3) * (1.0 - 0.6 * fear)));
  }
  // Two squid jetting the full width in surges. They enter off the left edge
  // and exit off the right, so the cycle wrap is never in view. Between jets
  // they hang, fins undulating, arms gathered — not shooting across.
  for (int sq = 0; sq < 2; sq++) {
    double jet = sqj[sq];
    double sx = sqx[sq], sy = sqy[sq];
    double flash = sq == 0 ? startle : 0.0;
    // Mantle: a torpedo that visibly squeezes on the jet and refills after;
    // flashes pale on the startle.
    double mw = 20.0 * (1.0 - jet * 0.22), mh = 6.0 * (1.0 + jet * 0.3);
    Uint8 mr = (Uint8)(150 + 50 * flash), mg = (Uint8)(90 + 90 * flash),
          mb = (Uint8)(96 + 84 * flash);
    filledEllipseRGBA(F.s, (int)sx, (int)sy, (int)(mw * F.u), (int)(mh * F.u),
                      mr, mg, mb, fa(0.9));
    // Mantle-first travel (+x): the pointed mantle tip and lateral fins
    // LEAD at the right; head/eye behind them; arms trail left, streamed
    // tight on the jet. Fins undulate while hovering, fold on the pulse.
    double fin_wave = sin(F.t * 3.0 + sq) * 3.0 * F.u * (1.0 - jet * 0.6);
    filledTrigonRGBA(F.s, (int)(sx + 4.0 * F.u), (int)sy,
                     (int)(sx + (mw + 2.0) * F.u), (int)sy,
                     (int)(sx - 8.0 * F.u), (int)(sy - 8.0 * F.u + fin_wave),
                     130, 76, 84, fa(0.85));
    filledTrigonRGBA(F.s, (int)(sx + 4.0 * F.u), (int)sy,
                     (int)(sx + (mw + 2.0) * F.u), (int)sy,
                     (int)(sx - 8.0 * F.u), (int)(sy + 8.0 * F.u - fin_wave),
                     130, 76, 84, fa(0.85));
    // Arms: gathered at the head while hovering, streamed tight behind on
    // the jet, flung wide on the startle.
    double stream = 26.0 + jet * 16.0;
    for (int arm = 0; arm < 6; arm++) {
      double spread = (arm / 5.0 - 0.5) * (8.0 - jet * 4.0) * (1.0 + flash * 1.5) * F.u;
      double wob = sin(F.t * 4.0 + arm * 1.3) * 2.0 * F.u * (1.0 - jet * 0.7);
      double ax = sx - 16.0 * F.u, ay = sy + spread * 0.4;
      double bx2 = sx - stream * F.u * 0.6, by2 = sy + spread * 0.7 + wob;
      double cx2 = sx - stream * F.u, cy2 = sy + spread + wob * 1.5;
      lineRGBA(F.s, (int)ax, (int)ay, (int)bx2, (int)by2, 140, 84, 90, fa(0.8));
      lineRGBA(F.s, (int)bx2, (int)by2, (int)cx2, (int)cy2, 130, 78, 84, fa(0.7));
    }
    // Two longer feeding tentacles, trailing furthest behind.
    for (int tent = 0; tent < 2; tent++) {
      double spread = (tent - 0.5) * 5.0 * F.u;
      lineRGBA(F.s, (int)(sx - 16.0 * F.u), (int)(sy + spread),
               (int)(sx - (stream + 10.0) * F.u),
               (int)(sy + spread * 2.0 + sin(F.t * 3.0 + tent * 2.0) * 3.0 * F.u),
               120, 72, 80, fa(0.6));
    }
    // The eye: big, gold, watchful — at the head, just behind the mantle.
    filledCircleRGBA(F.s, (int)(sx - 12.0 * F.u), (int)sy, (int)(2.5 * F.u),
                     210, 200, 170, fa(0.95));
    filledCircleRGBA(F.s, (int)(sx - 11.5 * F.u), (int)sy, (int)(1.2 * F.u),
                     16, 14, 12, fa(0.95));
    // A jet wake: faint disturbed water behind the trailing arms on the pulse.
    if (jet > 0.2) {
      for (int w = 1; w <= 3; w++) {
        circleRGBA(F.s, (int)(sx - (stream + 12.0 + w * 8.0) * F.u), (int)sy,
                   (int)((3.0 + w * 2.0) * F.u), 90, 110, 130, fa(0.2 * jet / w));
      }
    }
  }
  // The ink: a dark bloom left where squid 0 actually was at the startle
  // instant (pure function: re-evaluate its position at that time).
  if (ink_t > 0.3) {
    double t0 = (floor(F.t * 0.05) + 0.30) / 0.05;
    double d0;
    squid_jet(t0, 800, &d0, 0.16);
    double ix0 = F.s->w * (-0.18 + fmod(d0, 1.36));
    double iy0 = F.s->h * 0.45 + sin(t0 * 0.13) * 20.0 * F.u;
    double spread = (ink_t - 0.3) / 0.7;
    for (int puff = 0; puff < 6; puff++) {
      double ix = ix0 + (frnd(puff, 143) - 0.5) * spread * 60.0 * F.u + spread * 10.0 * F.u;
      double iy = iy0 + (frnd(puff, 144) - 0.5) * spread * 40.0 * F.u;
      filledCircleRGBA(F.s, (int)ix, (int)iy, (int)((6.0 + spread * 14.0) * F.u),
                       6, 6, 10, fa(0.7 * (1.0 - spread)));
    }
  }
  depth_fog(1, 2, 5, 0.3);
  particulate(25, 120, 140, 160, 0.2);
}

// Kind 12: hydrothermal vents. Black smokers on an undulating abyssal floor,
// bacterial mats, tube-worm gardens that retract now and then, heat shimmer
// rising off the mouths. Every ~18 s a vent gusts and the pale crab hunkers;
// between gusts it scuttles, pauses, and picks at the mat.
static void fish_vent_field(void) {
  water(3, 4, 7, 1, 1, 2, 0.99);
  double floor_y = F.s->h * 0.8;
  floor_undulate(floor_y, 8.0 * F.u, 16, 14, 14, 36, 30, 26, 0.95);
  // Rubble along the profile.
  for (int i = 0; i < 10; i++) {
    double rx = frnd(i, 156) * F.s->w;
    double ry = floor_h(rx, floor_y, 8.0 * F.u) + 2.0 * F.u;
    double rs = (3.0 + frnd(i, 157) * 3.0) * F.u;
    filledTrigonRGBA(F.s, (int)(rx - rs), (int)ry, (int)(rx + rs), (int)ry,
                     (int)(rx + rs * 0.3), (int)(ry - rs), 30, 26, 24, fa(0.8));
  }
  // The gust beat.
  double gp = fmod(F.t / 18.0, 1.0);
  double gust = smooth_step(0.0, 0.10, gp) * (1.0 - smooth_step(0.22, 0.5, gp));
  // Bacterial mats: the grazing substrate.
  for (int i = 0; i < 5; i++) {
    double mx = F.s->w * (0.14 + i * 0.18);
    double my = floor_h(mx, floor_y, 8.0 * F.u) + 2.0 * F.u;
    filledEllipseRGBA(F.s, (int)mx, (int)my, (int)((14.0 + frnd(i, 154) * 16.0) * F.u),
                      (int)(3.0 * F.u), 150, 145, 120, fa(0.16 + 0.06 * sin(F.t * 0.4 + i)));
  }
  for (int vent = 0; vent < 3; vent++) {
    double vx = F.s->w * (0.22 + vent * 0.28), vh = (60.0 + frnd(vent, 151) * 40.0) * F.u;
    double vbase = floor_h(vx, floor_y, 8.0 * F.u);
    // Chimney: stacked tapering mineral lumps with seams and sulphur streaks.
    for (int lump = 0; lump < 6; lump++) {
      double f = lump / 5.0;
      double lw = (16.0 - f * 9.0) * F.u;
      filledEllipseRGBA(F.s, (int)(vx + sin(lump * 2.7) * 3.0 * F.u),
                        (int)(vbase - f * vh), (int)lw, (int)(8.0 * F.u),
                        40, 34, 30, fa(0.95));
      lineRGBA(F.s, (int)(vx - lw * 0.7), (int)(vbase - f * vh + 2.0 * F.u),
               (int)(vx + lw * 0.7), (int)(vbase - f * vh + 3.0 * F.u), 26, 22, 20, fa(0.6));
    }
    lineRGBA(F.s, (int)(vx + 4.0 * F.u), (int)(vbase - vh),
             (int)(vx + 6.0 * F.u), (int)(vbase - vh * 0.4), 110, 90, 40, fa(0.4));
    // The black plume: rising, widening, wavering; the gust lifts it higher.
    for (int puff = 0; puff < 10; puff++) {
      double f = fmod(F.t * 0.07 + puff / 10.0, 1.0);
      double px = vx + sin(f * 7.0 + vent * 2.0) * f * 16.0 * F.u;
      double py = vbase - vh - f * F.s->h * 0.5 - gust * 30.0 * F.u * f;
      double pr = (3.0 + f * 12.0) * F.u * (1.0 + 0.3 * gust);
      filledEllipseRGBA(F.s, (int)px, (int)py,
                        (int)(pr * (1.0 + 0.15 * sin(F.t * 2.0 + puff))),
                        (int)(pr * (1.0 - 0.1 * sin(F.t * 2.0 + puff))),
                        18, 16, 16, fa(0.65 * (1.0 - f * 0.6)));
    }
    // Heat shimmer: wavy refraction strokes rising off the mouth.
    for (int s = 0; s < 3; s++) {
      double px2 = vx + (s - 1) * 5.0 * F.u, py2 = vbase - vh - 8.0 * F.u;
      for (int k = 0; k < 8; k++) {
        double nx = vx + (s - 1) * 5.0 * F.u +
                    sin(F.t * 3.0 + (py2 - k * 8.0 * F.u) * 0.15 / F.u + s) * 2.2 * F.u *
                    (1.0 + 2.0 * gust);
        double ny = py2 - (k + 1) * 8.0 * F.u;
        lineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny, 120, 110, 90, fa(0.07));
        px2 = nx; py2 = ny;
      }
    }
    // Mouth glow.
    double breathe = 0.6 + 0.4 * sin(F.t * 1.7 + vent);
    weapon_glow(F.s, vx, vbase - vh, 4.0 * F.u, (const Uint8[]){200, 110, 50},
                25.0 * breathe * (1.0 + gust) * F.fade);
    // Tube worms: white stalks, fanned red plumes, occasional retraction.
    for (int worm = 0; worm < 9; worm++) {
      double wx = vx + (frnd(vent * 9 + worm, 152) - 0.5) * 50.0 * F.u;
      double wbase = floor_h(wx, floor_y, 8.0 * F.u);
      double wl = (10.0 + frnd(vent * 9 + worm, 153) * 10.0) * F.u;
      double rp = fmod(F.t * 0.09 + frnd(worm, 155), 1.0);
      double retract = smooth_step(0.5, 0.6, rp) * (1.0 - smooth_step(0.7, 0.85, rp));
      wl *= 1.0 - 0.6 * retract;
      double sway = sin(F.t * 0.8 + worm) * 2.0 * F.u;
      lineRGBA(F.s, (int)wx, (int)wbase, (int)(wx + sway), (int)(wbase - wl),
               190, 185, 175, fa(0.8));
      if (retract < 0.5) {
        for (int pl = 0; pl < 3; pl++) {
          double pa = -SCENE_PI / 2.0 + (pl - 1) * 0.4;
          lineRGBA(F.s, (int)(wx + sway), (int)(wbase - wl),
                   (int)(wx + sway + cos(pa) * 3.0 * F.u),
                   (int)(wbase - wl + sin(pa) * 3.0 * F.u), 210, 60, 50, fa(0.9));
        }
      }
    }
  }
  // The crab: scuttle-pause-scuttle across the mats, hunkering during gusts.
  {
    double pace = fmod(swim_distance(F.t, 850, 0.022), 1.24);
    double cx = F.s->w * (-0.12 + pace);
    double cy = floor_h(cx, floor_y, 8.0 * F.u) + 8.0 * F.u;
    double walk = swim_effort(F.t, 850) * (1.0 - gust);
    double pick = 1.0 - walk;
    double step = sin(F.t * 7.0) * walk * 2.0 * F.u;
    filledEllipseRGBA(F.s, (int)cx, (int)(cy + 3.0 * F.u), (int)(6.0 * F.u),
                      (int)(1.5 * F.u), 0, 0, 0, fa(0.3));
    filledEllipseRGBA(F.s, (int)cx, (int)(cy - walk * 1.0 * F.u), (int)(5.0 * F.u),
                      (int)(3.0 * F.u), 180, 175, 165, fa(0.85));
    for (int leg = 0; leg < 4; leg++) {
      double side = leg < 2 ? -1 : 1;
      lineRGBA(F.s, (int)cx, (int)cy, (int)(cx + side * (6.0 + leg % 2 * 3.0) * F.u),
               (int)(cy + 3.0 * F.u + step * (leg % 2 ? 1 : -1)), 170, 165, 155, fa(0.8));
    }
    // Claws picking at the mat while paused.
    for (int claw = 0; claw < 2; claw++) {
      double cw = sin(F.t * 5.0 + claw * 3.0) * 1.5 * F.u * pick;
      lineRGBA(F.s, (int)(cx + 5.0 * F.u), (int)(cy - 1.0 * F.u + pick * 1.5 * F.u),
               (int)(cx + 8.0 * F.u), (int)(cy + 1.0 * F.u + cw), 190, 185, 175, fa(0.85));
      pixelRGBA(F.s, (int)(cx + 8.0 * F.u), (int)(cy + 1.0 * F.u + cw), 200, 195, 185, fa(0.9));
    }
  }
  // An eelpout hovering near the first chimney.
  fish(F.s->w * 0.35 + hover_dart(F.t, 851, 8.0), F.s->h * 0.55 + hover_dart(F.t, 852, 5.0),
       18.0 * F.u, -1, 0.0, swim_beat(F.t, 851, 1.5, 5.0), 120, 110, 105, 0.6, true);
  depth_fog(0, 0, 1, 0.35);
  particulate(40, 150, 140, 130, 0.25);
}

// Kind 13: the sargasso. A floating meadow of golden weed: chained leaf
// rafts with stems and berry clusters, deep weed shadows below with a dim
// shark threading through them. A sargassum frogfish grips raft 4, lure
// waving, and every ~22 s snaps at a shrimp — and misses. A camouflaged
// crab rides raft 2; a leaf cluster calves off and sinks into the deep.
static void fish_sargasso(void) {
  water(24, 52, 48, 8, 22, 22, 0.93);
  surface_shimmer(200, 220, 150, 0.3);
  god_rays(5, F.s->w * 0.1, F.s->w * 0.7, 190, 200, 130, 0.10, 1000);
  // The passing silhouette, behind the deep weed.
  {
    double shx = F.s->w * (-0.2 + fmod(swim_distance(F.t, 167, 0.018), 1.4));
    shark(shx, F.s->h * 0.68, 60.0 * F.u, 1, swim_beat(F.t, 167, 1.0, 1.4), 18, 0.45);
  }
  // Deep weed shadows: big dim leaves sinking into the green.
  for (int raft = 0; raft < 3; raft++) {
    double ry = F.s->h * (0.62 + raft * 0.11);
    double drift = sin(F.t * 0.075 + raft * 1.8) * 6.0 * F.u;
    for (int leaf = 0; leaf < 10; leaf++) {
      double lx = (leaf + frnd(raft * 10 + leaf, 168) * 0.8) * F.s->w / 10.0 + drift;
      double ly = ry + sin(F.t * 0.2 + leaf + raft) * 5.0 * F.u;
      filledEllipseRGBA(F.s, (int)lx, (int)ly, (int)(9.0 * F.u), (int)(4.0 * F.u),
                        30, 44, 30, fa(0.35));
    }
  }
  // Surface rafts: de-gridded leaves on stems, berry clusters.
  double raft4_drift = sin(F.t * 0.15 + 4 * 1.8) * 12.0 * F.u;
  double raft4_y = F.s->h * (0.08 + 4 * 0.09);
  for (int raft = 0; raft < 6; raft++) {
    double ry = F.s->h * (0.08 + raft * 0.09);
    double drift = sin(F.t * 0.15 + raft * 1.8) * 12.0 * F.u;
    double prev_x = 0, prev_y = 0;
    for (int leaf = 0; leaf < 14; leaf++) {
      double lx = (leaf + frnd(raft * 14 + leaf, 161) * 0.7) * F.s->w / 14.0 + drift +
                  (frnd(raft * 14 + leaf, 166) - 0.5) * 0.8 * F.s->w / 14.0;
      double ly = ry + sin(F.t * 0.4 + leaf * 0.8 + raft) * 4.0 * F.u +
                  (frnd(raft * 14 + leaf, 167) - 0.5) * 10.0 * F.u;
      double lrx = (4.0 + frnd(raft * 14 + leaf, 168) * 4.0) * F.u;
      if (leaf > 0)
        lineRGBA(F.s, (int)prev_x, (int)prev_y, (int)lx, (int)ly, 110, 96, 40, fa(0.5));
      filledEllipseRGBA(F.s, (int)lx, (int)ly, (int)lrx, (int)(3.0 * F.u),
                        150, 130, 50, fa(0.75));
      filledTrigonRGBA(F.s, (int)(lx + lrx * 0.8), (int)(ly - 1.0 * F.u),
                       (int)(lx + lrx * 1.4), (int)(ly + 1.0 * F.u),
                       (int)(lx + lrx * 0.7), (int)(ly + 2.0 * F.u), 140, 122, 46, fa(0.7));
      if (leaf % 4 == 0) {
        for (int berry = 0; berry < 3; berry++)
          filledCircleRGBA(F.s, (int)(lx + (berry - 1) * 2.5 * F.u),
                           (int)(ly - 3.0 * F.u), (int)(1.2 * F.u), 180, 160, 70, fa(0.8));
      } else {
        filledCircleRGBA(F.s, (int)(lx + 4.0 * F.u), (int)(ly - 2.0 * F.u),
                         (int)(1.5 * F.u), 180, 160, 70, fa(0.8));
      }
      prev_x = lx; prev_y = ly;
    }
  }
  // The camouflaged crab on raft 2 — part of the weed until you look twice.
  {
    double drift2 = sin(F.t * 0.15 + 2 * 1.8) * 12.0 * F.u;
    double cx2 = F.s->w * 0.3 + drift2, cy2 = F.s->h * (0.08 + 2 * 0.09) + 4.0 * F.u;
    filledEllipseRGBA(F.s, (int)cx2, (int)cy2, (int)(4.0 * F.u), (int)(3.0 * F.u),
                      150, 132, 54, fa(0.85));
    for (int leg = 0; leg < 4; leg++) {
      double side = leg < 2 ? -1 : 1;
      double lw = sin(F.t * 0.5 + leg) * 0.5 * F.u;
      lineRGBA(F.s, (int)cx2, (int)cy2, (int)(cx2 + side * 5.0 * F.u),
               (int)(cy2 + 2.0 * F.u + lw), 130, 115, 45, fa(0.8));
    }
    pixelRGBA(F.s, (int)(cx2 - 2.0 * F.u), (int)(cy2 - 2.0 * F.u), 40, 36, 20, fa(0.9));
    pixelRGBA(F.s, (int)(cx2 + 2.0 * F.u), (int)(cy2 - 2.0 * F.u), 40, 36, 20, fa(0.9));
  }
  // The frogfish, gripping raft 4, riding its drift.
  double st = fmod(F.t / 22.0, 1.0);
  double strike = smooth_step(0.50, 0.53, st) * (1.0 - smooth_step(0.56, 0.63, st));
  double fx = F.s->w * 0.6 + raft4_drift + strike * 4.0 * F.u;
  double fy = raft4_y + 6.0 * F.u + sin(F.t * 0.4 + 4) * 4.0 * F.u;
  for (int rag = 0; rag < 8; rag++) {
    double ang = frnd(rag, 163) * SCENE_TAU;
    double rl = (6.0 + frnd(rag, 164) * 8.0) * F.u * (1.0 + 0.3 * strike);
    lineRGBA(F.s, (int)fx, (int)fy, (int)(fx + cos(ang) * rl), (int)(fy + sin(ang) * rl),
             140, 122, 48, fa(0.8));
  }
  filledEllipseRGBA(F.s, (int)fx, (int)fy, (int)(10.0 * F.u),
                    (int)(7.0 * F.u * (1.0 + 0.04 * sin(F.t * 1.3))), 146, 128, 52, fa(0.9));
  // Gripping "hands" down to the stem.
  lineRGBA(F.s, (int)(fx - 6.0 * F.u), (int)(fy + 5.0 * F.u),
           (int)(fx - 9.0 * F.u), (int)(fy + 10.0 * F.u), 130, 115, 45, fa(0.8));
  lineRGBA(F.s, (int)(fx + 6.0 * F.u), (int)(fy + 5.0 * F.u),
           (int)(fx + 8.0 * F.u), (int)(fy + 10.0 * F.u), 130, 115, 45, fa(0.8));
  // The illicium: a fishing rod waving over the snout.
  double lure_w = sin(F.t * 2.2) * 1.2 * F.u;
  lineRGBA(F.s, (int)(fx + 6.0 * F.u), (int)(fy - 6.0 * F.u),
           (int)(fx + 10.0 * F.u + lure_w), (int)(fy - 12.0 * F.u), 130, 115, 45, fa(0.8));
  pixelRGBA(F.s, (int)(fx + 10.0 * F.u + lure_w), (int)(fy - 12.0 * F.u), 220, 210, 160, fa(0.9));
  // The jaw opens on the strike.
  if (strike > 0.02) {
    filledTrigonRGBA(F.s, (int)(fx + 9.0 * F.u), (int)fy,
                     (int)(fx + 14.0 * F.u), (int)(fy + strike * 5.0 * F.u),
                     (int)(fx + 8.0 * F.u), (int)(fy + 3.0 * F.u), 30, 26, 14, fa(0.9));
  }
  // The eye: saccades, not a sine sweep.
  double look = hover_dart(F.t * 0.4, 166, 2.0);
  filledCircleRGBA(F.s, (int)(fx + 4.0 * F.u), (int)(fy - 2.0 * F.u), (int)(2.0 * F.u),
                   40, 36, 20, fa(0.95));
  pixelRGBA(F.s, (int)(fx + 4.0 * F.u + look), (int)(fy - 2.0 * F.u), 220, 210, 160, fa(0.9));
  // The prey shrimp rides the raft; it flicks back at the strike — a miss.
  {
    double escape = smooth_step(0.50, 0.55, st) * (1.0 - smooth_step(0.7, 0.9, st));
    double px2 = fx + 16.0 * F.u + escape * 14.0 * F.u;
    double py2 = fy + 3.0 * F.u + sin(F.t * 1.7) * 1.5 * F.u;
    for (int seg = 0; seg < 3; seg++)
      filledEllipseRGBA(F.s, (int)(px2 - seg * 2.5 * F.u), (int)(py2 + seg * 0.5 * F.u),
                        (int)((2.0 - seg * 0.5) * F.u), (int)(1.2 * F.u),
                        200, 210, 205, fa(0.5));
    lineRGBA(F.s, (int)(px2 + 1.0 * F.u), (int)py2,
             (int)(px2 + 5.0 * F.u + sin(F.t * 6.0) * F.u), (int)(py2 - 2.0 * F.u),
             210, 220, 215, fa(0.4));
  }
  // A leaf cluster calving off, sinking and fading into the deep.
  {
    double cf = fmod(F.t * 0.02, 1.0);
    double cx2 = F.s->w * 0.45 + sin(cf * 9.0) * 8.0 * F.u;
    double cy2 = F.s->h * (0.1 + cf * 0.8);
    for (int leaf = 0; leaf < 3; leaf++)
      filledEllipseRGBA(F.s, (int)(cx2 + leaf * 5.0 * F.u), (int)(cy2 + leaf * 2.0 * F.u),
                        (int)(5.0 * F.u), (int)(2.5 * F.u), 140, 122, 48, fa(0.6 * (1.0 - cf)));
  }
  particulate(35, 180, 190, 130, 0.3);
}

// Kind 14: the wreck. A trawler lying canted on the sand: raked bow, planked
// hull with a rust waterline, deckhouse and wheelhouse with dark windows, a
// funnel, a broken mast with slack rigging and a hanging net, torn plates at
// the stern showing her ribs, an anchor on its chain, kelp on the rail, one
// porthole still holding a faint green light, fish sheltering in the hold.
static void fish_wreck(void) {
  water(10, 26, 38, 3, 8, 14, 0.97);
  // Moonlight raking across her from the left.
  god_rays(3, F.s->w * 0.30, F.s->w * 0.22, 140, 170, 200, 0.12, 1100);
  double floor_y = F.s->h * 0.84;
  floor_undulate(floor_y, 10.0 * F.u, 18, 20, 22, 34, 38, 42, 0.95);
  double wx = F.s->w * 0.5, wy = floor_h(wx, floor_y, 10.0 * F.u) - 6.0 * F.u;
  double hl = F.s->w * 0.34;          // half length
  double hh = 78.0 * F.u;             // hull depth: ~5:1, a trawler not a plank
  double cant = -0.07, cc = cos(cant), cs = sin(cant);
  #define WP(ox, oy) (wx + (ox) * cc - (oy) * cs), (wy + (ox) * cs + (oy) * cc)
  // Curved sheer (deck line) and keel, sampled at 12 stations.
  #define SHEER(f) (-hh * (0.42 - 0.10 * sin((f) * SCENE_PI) + 0.38 * (f) * (f)))
  #define KEEL(f) (-hh * 0.10 * (pow(1.0 - (f), 3.0) + pow((f), 4.0)))
  // Contact shadow on the sand, then the hull.
  filledEllipseRGBA(F.s, (int)wx, (int)(floor_h(wx, floor_y, 10.0 * F.u) + 4.0 * F.u),
                    (int)(hl * 1.05), (int)(10.0 * F.u), 5, 7, 9, fa(0.55));
  // Five strake bands top-to-bottom: the vertical gradient IS the curvature.
  static const int band_r[] = {92, 80, 68, 55, 42};
  static const int band_g[] = {102, 90, 77, 63, 49};
  static const int band_b[] = {112, 100, 86, 72, 57};
  for (int band = 0; band < 5; band++) {
    double f0 = band / 5.0, f1 = (band + 1) / 5.0;
    for (int st = 0; st < 11; st++) {
      double fa0 = st / 11.0, fa1 = (st + 1) / 11.0;
      double x0 = -hl + 2.0 * hl * fa0, x1 = -hl + 2.0 * hl * fa1;
      double t00 = SHEER(fa0) * (1.0 - f0) + KEEL(fa0) * f0;
      double t01 = SHEER(fa0) * (1.0 - f1) + KEEL(fa0) * f1;
      double t10 = SHEER(fa1) * (1.0 - f0) + KEEL(fa1) * f0;
      double t11 = SHEER(fa1) * (1.0 - f1) + KEEL(fa1) * f1;
      filledTrigonRGBA(F.s, (int)WP(x0, t00), (int)WP(x1, t10), (int)WP(x1, t11),
                       (Uint8)band_r[band], (Uint8)band_g[band], (Uint8)band_b[band],
                       fa(0.97));
      filledTrigonRGBA(F.s, (int)WP(x0, t00), (int)WP(x1, t11), (int)WP(x0, t01),
                       (Uint8)band_r[band], (Uint8)band_g[band], (Uint8)band_b[band],
                       fa(0.97));
    }
    // Strake seam between bands.
    for (int st = 0; st < 11; st++) {
      double fa0 = st / 11.0, fa1 = (st + 1) / 11.0;
      double x0 = -hl + 2.0 * hl * fa0, x1 = -hl + 2.0 * hl * fa1;
      double y0 = SHEER(fa0) * (1.0 - f1) + KEEL(fa0) * f1;
      double y1 = SHEER(fa1) * (1.0 - f1) + KEEL(fa1) * f1;
      lineRGBA(F.s, (int)WP(x0, y0), (int)WP(x1, y1), 30, 36, 42, fa(0.6));
    }
  }
  // Raked stem: curved bow overhang, lit face.
  filledTrigonRGBA(F.s, (int)WP(hl, SHEER(1.0)), (int)WP(hl * 1.12, SHEER(1.0) * 0.55),
                   (int)WP(hl * 0.9, KEEL(1.0)), 96, 106, 116, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(hl, SHEER(1.0)), (int)WP(hl * 0.9, KEEL(1.0)),
                   (int)WP(hl * 0.8, SHEER(0.9)), 84, 94, 104, fa(0.97));
  // Hawsehole.
  filledCircleRGBA(F.s, (int)WP(hl * 0.9, SHEER(0.95) * 0.5), (int)(2.5 * F.u),
                   16, 20, 24, fa(0.9));
  // Lit sheer rail: a curved polyline along the deck edge.
  for (int st = 0; st < 11; st++) {
    double fa0 = st / 11.0, fa1 = (st + 1) / 11.0;
    thickLineRGBA(F.s, (int)WP(-hl + 2.0 * hl * fa0, SHEER(fa0)),
                  (int)WP(-hl + 2.0 * hl * fa1, SHEER(fa1)), (int)(1.6 * F.u),
                  150, 164, 176, fa(0.8));
  }
  // Rubbing strake: one dark band along mid-hull.
  for (int st = 0; st < 11; st++) {
    double fa0 = st / 11.0, fa1 = (st + 1) / 11.0;
    thickLineRGBA(F.s, (int)WP(-hl + 2.0 * hl * fa0, SHEER(fa0) * 0.55),
                  (int)WP(-hl + 2.0 * hl * fa1, SHEER(fa1) * 0.55), (int)(2.5 * F.u),
                  30, 36, 42, fa(0.85));
  }
  // Rust STREAKS under the fittings, not polka dots.
  for (int streak = 0; streak < 9; streak++) {
    double ox = -hl + frnd(streak, 174) * 2.0 * hl;
    double f = (ox + hl) / (2.0 * hl);
    double oy = SHEER(f) * (0.2 + frnd(streak, 175) * 0.4);
    double sl = (8.0 + frnd(streak, 176) * 18.0) * F.u;
    double sw = (1.5 + frnd(streak, 178) * 1.5) * F.u;
    lineRGBA(F.s, (int)WP(ox, oy), (int)WP(ox + 1.0 * F.u, oy + sl * 0.5),
             122, 74, 44, fa(0.35));
    lineRGBA(F.s, (int)WP(ox + 1.0 * F.u, oy + sl * 0.5), (int)WP(ox + 1.5 * F.u, oy + sl),
             110, 68, 40, fa(0.15));
    (void)sw;
  }
  for (int patch = 0; patch < 4; patch++) {
    double ox = -hl + frnd(patch, 179) * 2.0 * hl;
    double f = (ox + hl) / (2.0 * hl);
    filledEllipseRGBA(F.s, (int)WP(ox, SHEER(f) * 0.5),
                      (int)((4.0 + frnd(patch, 180) * 6.0) * F.u), (int)(3.0 * F.u),
                      110, 72, 46, fa(0.35));
  }
  // Barnacle crust along the waterline band + hydroid fuzz on the rail.
  for (int barn = 0; barn < 20; barn++) {
    double f = frnd(barn, 181);
    double ox = -hl + f * 2.0 * hl;
    filledCircleRGBA(F.s, (int)WP(ox, SHEER(f) * 0.45 + frnd(barn, 182) * 4.0 * F.u),
                     (int)(1.2 * F.u), 150, 148, 138, fa(0.5));
  }
  for (int fuzz = 0; fuzz < 8; fuzz++) {
    double f = frnd(fuzz, 183);
    double ox = -hl + f * 2.0 * hl;
    lineRGBA(F.s, (int)WP(ox, SHEER(f)), (int)WP(ox + 1.0 * F.u, SHEER(f) - 3.0 * F.u),
             70, 88, 74, fa(0.6));
  }
  // Torn stern: a jagged void with curved ribs; two fish shelter INSIDE it.
  filledTrigonRGBA(F.s, (int)WP(-hl, SHEER(0.0)), (int)WP(-hl + hl * 0.24, -hh * 0.12),
                   (int)WP(-hl, KEEL(0.0)), 6, 10, 16, fa(0.95));
  for (int rib = 0; rib < 4; rib++) {
    double rx = -hl + hl * (0.03 + rib * 0.055);
    double f = (rx + hl) / (2.0 * hl);
    lineRGBA(F.s, (int)WP(rx, SHEER(f) * 0.9), (int)WP(rx + hl * 0.015, -hh * 0.2),
             84, 92, 100, fa(0.85));
    lineRGBA(F.s, (int)WP(rx + hl * 0.015, -hh * 0.2), (int)WP(rx + hl * 0.03, -hh * 0.05),
             74, 82, 90, fa(0.75));
  }
  for (int i = 0; i < 2; i++) {
    double fx = wx + (-hl + hl * 0.10 + i * hl * 0.06) * cc;
    double fy = wy + (-hh * 0.18 + i * 6.0 * F.u) * cc;
    fish(fx + hover_dart(F.t, 184 + i, 3.0), fy, 9.0 * F.u, i ? 1 : -1, 0.0,
         swim_beat(F.t, 184 + i, 1.5, 3.0), 60, 74, 84, 0.6, true);
  }
  // Deckhouse: two-tone faces, door, windows (one broken), roof line.
  double dh_x = -hl * 0.34, dh_w = hl * 0.44, dh_h = 30.0 * F.u;
  double dh_deck = SHEER(0.33);
  filledTrigonRGBA(F.s, (int)WP(dh_x, dh_deck), (int)WP(dh_x + dh_w, dh_deck),
                   (int)WP(dh_x + dh_w, dh_deck - dh_h), 86, 94, 102, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(dh_x, dh_deck), (int)WP(dh_x + dh_w, dh_deck - dh_h),
                   (int)WP(dh_x, dh_deck - dh_h), 86, 94, 102, fa(0.97));
  // Shaded end face on the stern side.
  filledTrigonRGBA(F.s, (int)WP(dh_x, dh_deck), (int)WP(dh_x, dh_deck - dh_h),
                   (int)WP(dh_x + 6.0 * F.u, dh_deck - dh_h + 2.0 * F.u), 58, 66, 74, fa(0.9));
  lineRGBA(F.s, (int)WP(dh_x, dh_deck - dh_h), (int)WP(dh_x + dh_w, dh_deck - dh_h),
           140, 152, 164, fa(0.8));
  // Door.
  filledTrigonRGBA(F.s, (int)WP(dh_x + dh_w * 0.06, dh_deck),
                   (int)WP(dh_x + dh_w * 0.06 + 6.0 * F.u, dh_deck),
                   (int)WP(dh_x + dh_w * 0.06 + 6.0 * F.u, dh_deck - 12.0 * F.u),
                   20, 24, 28, fa(0.95));
  filledTrigonRGBA(F.s, (int)WP(dh_x + dh_w * 0.06, dh_deck),
                   (int)WP(dh_x + dh_w * 0.06 + 6.0 * F.u, dh_deck - 12.0 * F.u),
                   (int)WP(dh_x + dh_w * 0.06, dh_deck - 12.0 * F.u), 20, 24, 28, fa(0.95));
  for (int win = 0; win < 2; win++) {
    double ox = dh_x + dh_w * (0.3 + win * 0.35);
    filledTrigonRGBA(F.s, (int)WP(ox, dh_deck - dh_h * 0.7),
                     (int)WP(ox + dh_w * 0.16, dh_deck - dh_h * 0.7),
                     (int)WP(ox + dh_w * 0.16, dh_deck - dh_h * 0.35), 10, 14, 18, fa(0.95));
    filledTrigonRGBA(F.s, (int)WP(ox, dh_deck - dh_h * 0.7),
                     (int)WP(ox + dh_w * 0.16, dh_deck - dh_h * 0.35),
                     (int)WP(ox, dh_deck - dh_h * 0.35), 10, 14, 18, fa(0.95));
    lineRGBA(F.s, (int)WP(ox, dh_deck - dh_h * 0.7),
             (int)WP(ox + dh_w * 0.16, dh_deck - dh_h * 0.7), 120, 130, 140, fa(0.6));
    if (win == 1)
      lineRGBA(F.s, (int)WP(ox, dh_deck - dh_h * 0.65),
               (int)WP(ox + dh_w * 0.14, dh_deck - dh_h * 0.4), 150, 160, 170, fa(0.5));
  }
  // Wheelhouse with a mullioned bridge window, radar stub, whip antenna.
  double wh_x = dh_x + dh_w * 0.15, wh_w = dh_w * 0.6, wh_h = 18.0 * F.u;
  filledTrigonRGBA(F.s, (int)WP(wh_x, dh_deck - dh_h), (int)WP(wh_x + wh_w, dh_deck - dh_h),
                   (int)WP(wh_x + wh_w, dh_deck - dh_h - wh_h), 98, 106, 114, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(wh_x, dh_deck - dh_h),
                   (int)WP(wh_x + wh_w, dh_deck - dh_h - wh_h),
                   (int)WP(wh_x, dh_deck - dh_h - wh_h), 98, 106, 114, fa(0.97));
  thickLineRGBA(F.s, (int)WP(wh_x + wh_w * 0.1, dh_deck - dh_h - wh_h * 0.65),
                (int)WP(wh_x + wh_w * 0.9, dh_deck - dh_h - wh_h * 0.65),
                (int)(2.4 * F.u), 10, 14, 18, fa(0.95));
  for (int mull = 1; mull < 4; mull++) {
    double mx2 = wh_x + wh_w * (0.1 + 0.8 * mull / 4.0);
    lineRGBA(F.s, (int)WP(mx2, dh_deck - dh_h - wh_h * 0.75),
             (int)WP(mx2, dh_deck - dh_h - wh_h * 0.55), 98, 106, 114, fa(0.9));
  }
  thickLineRGBA(F.s, (int)WP(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h),
                (int)WP(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h - 5.0 * F.u),
                (int)(1.6 * F.u), 70, 78, 86, fa(0.9));
  filledCircleRGBA(F.s, (int)WP(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h - 6.0 * F.u),
                   (int)(2.0 * F.u), 80, 88, 96, fa(0.9));
  lineRGBA(F.s, (int)WP(wh_x + wh_w * 0.2, dh_deck - dh_h - wh_h),
           (int)WP(wh_x + wh_w * 0.1, dh_deck - dh_h - wh_h - 12.0 * F.u), 60, 68, 76, fa(0.8));
  // Funnel: canted, dark band, ellipse top, rust streak down the aft side.
  double fu_x = dh_x + dh_w * 0.85;
  thickLineRGBA(F.s, (int)WP(fu_x, dh_deck - dh_h),
                (int)WP(fu_x + 6.0 * F.u, dh_deck - dh_h - 22.0 * F.u),
                (int)(7.0 * F.u), 72, 78, 84, fa(0.97));
  thickLineRGBA(F.s, (int)WP(fu_x + 4.0 * F.u, dh_deck - dh_h - 15.0 * F.u),
                (int)WP(fu_x + 5.5 * F.u, dh_deck - dh_h - 20.0 * F.u),
                (int)(7.0 * F.u), 26, 28, 30, fa(0.9));
  filledEllipseRGBA(F.s, (int)WP(fu_x + 6.0 * F.u, dh_deck - dh_h - 22.0 * F.u),
                    (int)(3.5 * F.u), (int)(1.5 * F.u), 20, 22, 24, fa(0.95));
  lineRGBA(F.s, (int)WP(fu_x + 2.0 * F.u, dh_deck - dh_h - 4.0 * F.u),
           (int)WP(fu_x + 3.0 * F.u, dh_deck - dh_h + 8.0 * F.u), 122, 74, 44, fa(0.3));
  // Broken mast forward with crosstree and derrick boom.
  double mast_x = hl * 0.35, mast_deck = SHEER(0.68);
  double mast_top = mast_deck - 70.0 * F.u;
  thickLineRGBA(F.s, (int)WP(mast_x, mast_deck), (int)WP(mast_x - 4.0 * F.u, mast_top),
                (int)(2.6 * F.u), 68, 74, 80, fa(0.95));
  thickLineRGBA(F.s, (int)WP(mast_x - 9.0 * F.u, mast_top + 14.0 * F.u),
                (int)WP(mast_x + 5.0 * F.u, mast_top + 14.0 * F.u),
                (int)(1.6 * F.u), 62, 68, 74, fa(0.9));
  thickLineRGBA(F.s, (int)WP(mast_x - 2.0 * F.u, mast_top + 20.0 * F.u),
                (int)WP(mast_x - 34.0 * F.u, mast_top + 44.0 * F.u),
                (int)(2.0 * F.u), 58, 64, 70, fa(0.9));
  double hang_sway = sin(F.t * 0.4) * 3.0 * F.u;
  thickLineRGBA(F.s, (int)WP(mast_x - 4.0 * F.u, mast_top),
                (int)WP(mast_x + 26.0 * F.u + hang_sway, mast_top + 34.0 * F.u),
                (int)(2.2 * F.u), 62, 68, 74, fa(0.9));
  // Slack rigging to bow and deckhouse, plus a cargo wire off the derrick.
  for (int wire = 0; wire < 3; wire++) {
    double tx = wire == 0 ? hl * 0.95 : wire == 1 ? dh_x + dh_w * 0.5 : mast_x - 34.0 * F.u;
    double ty = wire == 0 ? SHEER(0.97) : wire == 1 ? dh_deck - dh_h - wh_h : mast_top + 60.0 * F.u;
    double sag = 10.0 * F.u + sin(F.t * 0.3 + wire * 2.0) * 2.0 * F.u;
    double mx2 = (mast_x - 4.0 * F.u + tx) * 0.5, my2 = (mast_top + ty) * 0.5 + sag;
    lineRGBA(F.s, (int)WP(mast_x - 4.0 * F.u, mast_top), (int)WP(mx2, my2), 60, 66, 72, fa(0.6));
    lineRGBA(F.s, (int)WP(mx2, my2), (int)WP(tx, ty), 60, 66, 72, fa(0.6));
  }
  // The torn net hanging from the broken section.
  for (int strand = 0; strand < 4; strand++) {
    double nx = mast_x + 10.0 * F.u + strand * 6.0 * F.u + hang_sway * 0.6;
    double ny = mast_top + 20.0 * F.u;
    double nl = (26.0 + frnd(strand, 177) * 14.0) * F.u;
    double nsway = sin(F.t * 0.5 + strand) * 3.0 * F.u;
    lineRGBA(F.s, (int)WP(nx, ny), (int)WP(nx + nsway, ny + nl), 74, 84, 78, fa(0.5));
    for (int knot = 1; knot < 4; knot++) {
      double kf = knot / 4.0;
      lineRGBA(F.s, (int)WP(nx + nsway * kf - 3.0 * F.u, ny + nl * kf),
               (int)WP(nx + nsway * kf + 3.0 * F.u, ny + nl * kf + 2.0 * F.u),
               74, 84, 78, fa(0.4));
    }
  }
  // Anchor chain leading off the bow toward the sand.
  for (int link = 0; link < 6; link++) {
    double lf = link / 5.0;
    circleRGBA(F.s, (int)WP(hl * 0.9 + lf * 20.0 * F.u, SHEER(0.95) * 0.5 + lf * hh * 0.6),
               (int)(1.6 * F.u), 66, 72, 78, fa(0.7));
  }
  // Kelp anchored ON the rail (through WP, so it sits on the canted deck).
  {
    double k1x = wx + (-hl * 0.7) * cc - SHEER(0.15) * cs;
    double k1y = wy + (-hl * 0.7) * cs + SHEER(0.15) * cc;
    kelp(k1x, k1y + 2.0 * F.u, 40.0 * F.u, 2.0 * F.u, 1.7, 30, 62, 40, 0.6);
    double k2x = wx + (hl * 0.55) * cc - SHEER(0.78) * cs;
    double k2y = wy + (hl * 0.55) * cs + SHEER(0.78) * cc;
    kelp(k2x, k2y + 2.0 * F.u, 30.0 * F.u, 2.0 * F.u, 4.1, 30, 62, 40, 0.55);
  }
  // Three portholes along the hull; the middle one still holds a green light.
  double glow = 0.5 + 0.5 * sin(F.t * 0.4);
  for (int port = 0; port < 3; port++) {
    double f = 0.3 + port * 0.2;
    double ox = -hl + f * 2.0 * hl, oy = SHEER(f) * 0.4;
    double px = wx + ox * cc - oy * cs, py = wy + ox * cs + oy * cc;
    circleRGBA(F.s, (int)px, (int)py, (int)(5.0 * F.u), 110, 100, 66, fa(0.9));
    circleRGBA(F.s, (int)px, (int)py, (int)(3.6 * F.u), 70, 76, 80, fa(0.9));
    if (port == 1) {
      filledCircleRGBA(F.s, (int)px, (int)py, (int)(3.0 * F.u), 60, 140, 100, fa(0.4 * glow));
      weapon_glow(F.s, px, py, 6.0 * F.u, (const Uint8[]){80, 180, 120}, 30.0 * glow * F.fade);
    }
    // Rust streak under each porthole.
    lineRGBA(F.s, (int)WP(ox, oy + 5.0 * F.u), (int)WP(ox + 1.0 * F.u, oy + 16.0 * F.u),
             122, 74, 44, fa(0.3));
  }
  // Silt berm burying the keel (drawn after the hull).
  filledEllipseRGBA(F.s, (int)wx, (int)(wy + 6.0 * F.u), (int)(hl * 0.9),
                    (int)(12.0 * F.u), 24, 26, 28, fa(0.9));
  // Debris: fallen plates and a barrel on the sand.
  for (int i = 0; i < 3; i++) {
    double dx = frnd(i, 185) * F.s->w;
    double dy = floor_h(dx, floor_y, 10.0 * F.u) + 3.0 * F.u;
    filledTrigonRGBA(F.s, (int)(dx - 7.0 * F.u), (int)dy, (int)(dx + 7.0 * F.u),
                     (int)(dy - 2.0 * F.u), (int)(dx + 5.0 * F.u), (int)(dy + 4.0 * F.u),
                     52, 58, 64, fa(0.85));
  }
  {
    double bx2 = F.s->w * 0.18, by2 = floor_h(bx2, floor_y, 10.0 * F.u) + 2.0 * F.u;
    filledEllipseRGBA(F.s, (int)bx2, (int)by2, (int)(8.0 * F.u), (int)(5.0 * F.u),
                      58, 52, 46, fa(0.9));
    lineRGBA(F.s, (int)(bx2 - 7.0 * F.u), (int)by2, (int)(bx2 + 7.0 * F.u), (int)by2,
             36, 32, 28, fa(0.8));
  }
  // Foreground rock silhouette lower-left with kelp; far mast stump right.
  filledEllipseRGBA(F.s, (int)(F.s->w * 0.06), (int)(F.s->h * 0.98), (int)(90.0 * F.u),
                    (int)(40.0 * F.u), 6, 9, 12, fa(0.95));
  kelp(F.s->w * 0.08, F.s->h * 0.96, 60.0 * F.u, 3.0 * F.u, 2.6, 20, 44, 30, 0.8);
  {
    double mx2 = F.s->w * 0.9, my2 = floor_h(mx2, floor_y, 10.0 * F.u);
    thickLineRGBA(F.s, (int)mx2, (int)my2, (int)(mx2 + 6.0 * F.u), (int)(my2 - 50.0 * F.u),
                  (int)(2.4 * F.u), 20, 26, 32, fa(0.5));
  }
  #undef WP
  #undef SHEER
  #undef KEEL
  // The school above the deck: residents, burst-and-coast, never in the steel.
  for (int i = 0; i < 8; i++) {
    double fx = wx - hl * 0.6 + frnd(i, 171) * hl * 1.2 + hover_dart(F.t, 171 + i, 8.0);
    double fy = wy - hh * 0.55 - (14.0 + frnd(i, 172) * 22.0) * F.u + hover_dart(F.t, 172 + i, 5.0);
    fish(fx, fy, (10.0 + frnd(i, 173) * 6.0) * F.u, i % 2 ? 1 : -1, 0.0,
         swim_beat(F.t, 171 + i, 2.0, 7.0), 70, 84, 92, 0.75, true);
  }
  // The wanderer: enters off the left, inspects the bow, leaves off the right.
  {
    double dist = swim_distance(F.t, 179, 0.055);
    double f = fmod(dist, 1.45) - 0.22;
    double fx = f * F.s->w;
    double fy = wy - hh * 1.1 + sin(f * 6.0) * 10.0 * F.u;
    double vx = 0.055 * F.s->w * (0.25 + swim_effort(F.t, 179));
    double vy = cos(f * 6.0) * 6.0 * 10.0 * F.u * 0.055;
    double pitch;
    double face = turn_face(vx, vy, &pitch);
    fish(fx, fy, 22.0 * F.u * face, vx >= 0 ? 1 : -1, pitch,
         swim_beat(F.t, 179, 2.0, 7.0), 96, 110, 120, 0.85, true);
  }
  bubbles(wx - hl * 0.85, wy - hh * 0.3, 4, 8.0 * F.u, 0.3);
  // Murk: the wreck sits in dirty water. A green-grey veil over everything,
  // drifting silt banks low around the hull, and a soft edge vignette so
  // visibility falls off before the frame — you see the wreck, not the sea.
  boxRGBA(F.s, 0, 0, F.s->w - 1, F.s->h - 1, 14, 22, 24, fa(0.16));
  for (int bank = 0; bank < 4; bank++) {
    double drift = sin(F.t * (0.05 + frnd(bank, 176) * 0.04) + bank * 2.1);
    double bx2 = F.s->w * (0.15 + bank * 0.24) + drift * 30.0 * F.u;
    double by2 = floor_y - (6.0 + frnd(bank, 177) * 26.0) * F.u;
    filledEllipseRGBA(F.s, (int)bx2, (int)by2,
                      (int)((70.0 + frnd(bank, 178) * 60.0) * F.u),
                      (int)((14.0 + frnd(bank, 179) * 10.0) * F.u),
                      18, 26, 26, fa(0.22));
  }
  for (int v = 0; v < 3; v++) {
    Uint8 va = fa(0.10 - v * 0.03);
    int inset = (int)((3 - v) * 26.0 * F.u);
    boxRGBA(F.s, 0, 0, F.s->w - 1, inset, 4, 8, 10, va);
    boxRGBA(F.s, 0, F.s->h - 1 - inset, F.s->w - 1, F.s->h - 1, 4, 8, 10, va);
    boxRGBA(F.s, 0, 0, inset, F.s->h - 1, 4, 8, 10, va);
    boxRGBA(F.s, F.s->w - 1 - inset, 0, F.s->w - 1, F.s->h - 1, 4, 8, 10, va);
  }
  depth_fog(1, 4, 8, 0.35);
  particulate(70, 140, 160, 175, 0.35);
}

// The plankton fish's patrol path (shared by the fish and its wake).
static void bloom_path(double t, double *x, double *y) {
  *x = F.s->w * (0.5 + 0.40 * sin(t * 0.22));
  *y = F.s->h * (0.48 + 0.20 * sin(t * 0.35 + 1.0)) + (1.0 - swim_effort(t, 950)) * 4.0 * F.u;
}

// Kind 15: the plankton bloom. Bioluminescent blue fire over a low reef
// silhouette: a fish patrols a slow figure-of-eight in bursts, turning
// edge-on (never mirroring in place); every flick detonates light and the
// wake hangs glowing for ~2 s. Plankton remember where the fish HAS been.
static void fish_plankton_bloom(void) {
  water(2, 6, 14, 0, 1, 4, 0.99);
  // Moonlight barely reaches this deep — one wide faint shaft so the blue
  // fire has a cold ambient to play against.
  god_rays(1, F.s->w * 0.45, F.s->w * 0.2, 50, 70, 100, 0.03, 1200);
  // The reef silhouette below, kelp at the edges.
  floor_undulate(F.s->h * 0.90, 8.0 * F.u, 4, 10, 18, 20, 60, 90, 0.95);
  kelp(F.s->w * 0.12, F.s->h * 0.92, F.s->h * 0.35, 3.0 * F.u, 1.2, 6, 14, 20, 0.8);
  kelp(F.s->w * 0.88, F.s->h * 0.93, F.s->h * 0.3, 3.0 * F.u, 3.4, 6, 14, 20, 0.8);
  double fx, fy;
  bloom_path(F.t, &fx, &fy);
  double effort = swim_effort(F.t, 950);
  // Ambient plankton: flare from the fish AND from its recent wake.
  for (int i = 0; i < 160; i++) {
    double px = frnd(i, 181) * F.s->w, py = frnd(i, 182) * F.s->h;
    double flare = 0.0;
    for (int k = 0; k <= 12; k += 2) {
      double wx, wy;
      bloom_path(F.t - k * 0.14, &wx, &wy);
      double dx = px - wx, dy = py - wy;
      double d = sqrt(dx * dx + dy * dy) / F.u;
      double f2 = d < 90.0 ? (1.0 - d / 90.0) * (1.0 - k / 15.0) : 0.0;
      if (f2 > flare) flare = f2;
    }
    double twinkle = 0.3 + 0.15 * sin(F.t * 1.5 + i);
    pixelRGBA(F.s, (int)px, (int)py, 110, 205, 255, fa(twinkle + flare * 0.9));
    if (flare > 0.3)
      filledCircleRGBA(F.s, (int)px, (int)py, 1 + (int)(flare * 2.0 * F.u),
                       150, 225, 255, fa(flare * 0.6));
  }
  // Plankton on the reef crest light up as the fish passes low.
  for (int i = 0; i < 24; i++) {
    double px = frnd(i, 186) * F.s->w;
    double py = floor_h(px, F.s->h * 0.90, 8.0 * F.u) - 2.0 * F.u;
    double dx = px - fx, dy = py - fy;
    double d = sqrt(dx * dx + dy * dy) / F.u;
    double flare = d < 90.0 ? (1.0 - d / 90.0) : 0.0;
    pixelRGBA(F.s, (int)px, (int)py, 110, 205, 255, fa(0.2 + flare * 0.8));
  }
  // The fish: soft halo (no hard discs), smooth edge-on turn from velocity.
  filledCircleRGBA(F.s, (int)fx, (int)fy, (int)(26.0 * F.u), 60, 150, 220, fa(0.05));
  filledCircleRGBA(F.s, (int)fx, (int)fy, (int)(14.0 * F.u), 60, 150, 220, fa(0.09));
  double vx = F.s->w * 0.40 * 0.22 * cos(F.t * 0.22);
  double vy = F.s->h * 0.20 * 0.35 * cos(F.t * 0.35 + 1.0);
  double pitch;
  double face = turn_face(vx, vy, &pitch);
  fish(fx, fy, 26.0 * F.u * face, vx >= 0 ? 1 : -1, pitch,
       swim_beat(F.t, 950, 2.0, 7.0) + (1.0 - face) * F.t * 6.0, 40, 56, 74, 0.95, true);
  // The wake: soft circles along the actual path, kicked brighter on bursts.
  for (int k = 1; k <= 14; k++) {
    double wx, wy;
    bloom_path(F.t - k * 0.14, &wx, &wy);
    double strength = 1.0 - k / 15.0;
    double kick = k <= 3 && effort > 0.6 ? 1.6 : 1.0;
    filledCircleRGBA(F.s, (int)wx, (int)wy, (int)((2.0 + k * 0.5) * F.u * kick),
                     120, 210, 255, fa(0.45 * strength));
    pixelRGBA(F.s, (int)wx, (int)wy, 190, 235, 255, fa(0.5 * strength));
  }
  particulate(60, 90, 160, 220, 0.18);
}

// Kind 16: the turtle. A leatherback crossing open blue, huge and unhurried,
// flippers rowing, a remora riding the shell, jellyfish drifting ahead of it.
static void fish_turtle_crossing(void) {
  water(14, 40, 62, 4, 12, 28, 0.95);
  surface_shimmer(160, 200, 230, 0.25);
  god_rays(5, F.s->w * 0.2, F.s->w * 0.6, 140, 180, 210, 0.09, 1300);
  // Jellyfish ahead: small violet bells it is heading toward.
  for (int j = 0; j < 3; j++) {
    double jx = F.s->w * (0.75 + j * 0.08), jy = F.s->h * (0.25 + j * 0.12);
    double pulse = 0.8 + 0.2 * sin(F.t * 1.3 + j * 2.0);
    filledEllipseRGBA(F.s, (int)jx, (int)jy, (int)(10.0 * F.u * pulse),
                      (int)(7.0 * F.u / pulse), 160, 120, 200, fa(0.4));
    for (int tent = 0; tent < 3; tent++) {
      lineRGBA(F.s, (int)(jx + (tent - 1) * 4.0 * F.u), (int)(jy + 5.0 * F.u),
               (int)(jx + (tent - 1) * 4.0 * F.u + sin(F.t + tent) * 3.0 * F.u),
               (int)(jy + 18.0 * F.u), 150, 110, 190, fa(0.35));
    }
  }
  // The leatherback: stroke-synced surge — two powerful sweeps, then a long
  // glide where she rises slightly and the flippers hold raised. One shared
  // phase clock drives both the speed and the flipper sweep.
  double per = 2.6 + frnd(960, 231) * 2.4;
  double ph = fmod(F.t / per + frnd(960, 232), 1.0);
  double effort = swim_effort(F.t, 960);
  double dist = swim_distance(F.t, 960, 0.055);
  double tx = F.s->w * (fmod(dist, 1.5) - 0.25);
  double ty = F.s->h * 0.5 + sin(F.t * 0.13) * 6.0 * F.u - effort * 3.0 * F.u +
              (1.0 - effort) * 2.0 * F.u;
  double bl = 0.22 + frnd(960, 233) * 0.18;
  double tp = -0.05 * effort + 0.03 * (1.0 - effort);
  double tcp = cos(tp), tsp = sin(tp);
  #define TP(ox, oy) (tx + (ox) * tcp - (oy) * tsp), (ty + (ox) * tsp + (oy) * tcp)
  // Rear flippers: small, steering, behind the shell.
  for (int side = -1; side <= 1; side += 2) {
    double steer = sin(F.t * 0.5) * 3.0 * F.u;
    filledTrigonRGBA(F.s, (int)TP(-28.0 * F.u, side * 6.0 * F.u),
                     (int)TP(-44.0 * F.u, side * 16.0 * F.u + steer),
                     (int)TP(-34.0 * F.u, side * 2.0 * F.u), 34, 42, 50, fa(0.9));
  }
  // Front flippers: two-segment wings, power sweep then slow recovery.
  // Far flipper slightly ahead in phase, drawn before the carapace.
  for (int pass = 0; pass < 2; pass++) {
    int side = pass == 0 ? -1 : 1;
    double ph2 = fmod(ph + (side < 0 ? 0.94 : 0.0), 1.0);
    double sweep2 = smooth_step(0.0, 0.10, ph2) * (1.0 - smooth_step(bl, bl + 0.45, ph2));
    double th = 0.5 - 1.5 * sweep2;
    Uint8 shade = side < 0 ? 26 : 44;
    double shx = 12.0 * F.u, shy = side * 4.0 * F.u;
    double elx = shx + cos(th) * 20.0 * F.u * -1.0, ely = shy + side * fabs(sin(th)) * 20.0 * F.u;
    double tipx = elx + cos(th - 0.5) * 22.0 * F.u * -1.0;
    double tipy = ely + side * fabs(sin(th - 0.5)) * 22.0 * F.u;
    filledTrigonRGBA(F.s, (int)TP(shx, shy), (int)TP(elx, ely), (int)TP(tipx, tipy),
                     shade, (Uint8)(shade + 8), (Uint8)(shade + 14), fa(0.92));
    thickLineRGBA(F.s, (int)TP(shx, shy), (int)TP(elx, ely), (int)(5.0 * F.u),
                  shade, (Uint8)(shade + 8), (Uint8)(shade + 14), fa(0.92));
    thickLineRGBA(F.s, (int)TP(elx, ely), (int)TP(tipx, tipy), (int)(3.0 * F.u),
                  shade, (Uint8)(shade + 8), (Uint8)(shade + 14), fa(0.92));
    lineRGBA(F.s, (int)TP(shx, shy), (int)TP(tipx, tipy), 66, 76, 86, fa(0.5));
    if (pass == 0) {
      // Carapace between the far and near flipper.
      filledEllipseRGBA(F.s, (int)TP(4.0 * F.u, 0), (int)(30.0 * F.u), (int)(20.0 * F.u),
                        40, 48, 56, fa(0.95));
      filledTrigonRGBA(F.s, (int)TP(-8.0 * F.u, -17.0 * F.u), (int)TP(-46.0 * F.u, 0),
                       (int)TP(-8.0 * F.u, 17.0 * F.u), 40, 48, 56, fa(0.95));
      filledEllipseRGBA(F.s, (int)TP(6.0 * F.u, -6.0 * F.u), (int)(24.0 * F.u),
                        (int)(11.0 * F.u), 52, 62, 72, fa(0.55));
      for (int ridge = 0; ridge < 7; ridge++) {
        double rf = ridge / 6.0 - 0.5;
        lineRGBA(F.s, (int)TP(30.0 * F.u, rf * 16.0 * F.u),
                 (int)TP(-6.0 * F.u, rf * 34.0 * F.u), 62, 72, 82, fa(0.6));
        lineRGBA(F.s, (int)TP(-6.0 * F.u, rf * 34.0 * F.u),
                 (int)TP(-44.0 * F.u, rf * 3.0 * F.u), 62, 72, 82, fa(0.6));
      }
      for (int spot = 0; spot < 14; spot++) {
        double ox = (frnd(spot, 196) - 0.4) * 56.0 * F.u;
        double oy = (frnd(spot, 197) - 0.5) * 26.0 * F.u;
        pixelRGBA(F.s, (int)TP(ox, oy), 150, 165, 180, fa(0.5));
      }
      filledEllipseRGBA(F.s, (int)TP(32.0 * F.u, -1.0 * F.u), (int)(8.0 * F.u),
                        (int)(5.0 * F.u), 42, 50, 58, fa(0.95));
      filledEllipseRGBA(F.s, (int)TP(41.0 * F.u, -2.0 * F.u), (int)(8.0 * F.u),
                        (int)(5.5 * F.u), 48, 56, 64, fa(0.95));
      lineRGBA(F.s, (int)TP(36.0 * F.u, 1.0 * F.u), (int)TP(47.0 * F.u, -1.0 * F.u),
               26, 32, 38, fa(0.7));
      filledCircleRGBA(F.s, (int)TP(43.0 * F.u, -4.0 * F.u), (int)(1.4 * F.u),
                       14, 18, 22, fa(0.95));
      pixelRGBA(F.s, (int)TP(43.5 * F.u, -4.5 * F.u), 190, 200, 210, fa(0.9));
      // Remora rides the shell, motionless (tail beat 0), riding the pitch.
      fish(tx - 8.0 * F.u * tcp + 16.0 * F.u * tsp,
           ty - 8.0 * F.u * tsp - 16.0 * F.u * tcp, 12.0 * F.u, 1, tp, 0.0,
           60, 68, 76, 0.85, false);
    }
  }
  #undef TP
  depth_fog(3, 8, 18, 0.3);
  particulate(35, 150, 180, 210, 0.25);
}
// Kind 17: the eel garden. Sixty garden eels rise from undulating white
// sand, swaying in the current like grass. Every ~22 s a ray flies over:
// its WINGED shadow sweeps the sand and the eels duck in a travelling wave
// behind it, re-emerging slowly. Two wrasse patrol; eels near them flinch.
static void fish_eel_garden(void) {
  water(16, 40, 50, 6, 16, 22, 0.94);
  // Bright shallow day: shimmer, shafts, and a living caustic net on the
  // sand — the garden sits in clear sunlit water.
  surface_shimmer(170, 210, 230, 0.25);
  god_rays(4, F.s->w * 0.2, F.s->w * 0.5, 140, 180, 210, 0.07, 1400);
  double floor_y = F.s->h * 0.84;
  floor_undulate(floor_y, 12.0 * F.u, 88, 80, 62, 110, 100, 78, 0.9);
  // Ripples following the profile, shell fragments, a pebble.
  for (int row = 0; row < 7; row++) {
    for (int seg = 0; seg < 6; seg++) {
      double rx = (seg + frnd(row * 6 + seg, 41) * 0.6) * F.s->w / 6.0;
      double ry = floor_h(rx, floor_y, 12.0 * F.u) + (row + 1) * 9.0 * F.u;
      if (ry < F.s->h - 2)
        ellipseRGBA(F.s, (int)rx, (int)ry, (int)(22.0 * F.u), (int)(2.5 * F.u),
                    110, 100, 78, fa(0.3));
    }
  }
  for (int i = 0; i < 10; i++) {
    double sx2 = frnd(i, 42) * F.s->w;
    pixelRGBA(F.s, (int)sx2, (int)(floor_h(sx2, floor_y, 12.0 * F.u) + 3.0 * F.u),
              140, 130, 110, fa(0.6));
  }
  // Sunlight dancing on the sand: the same living caustic net as the tide
  // pool, tuned for this depth.
  caustic_net(floor_y - 14.0 * F.u, F.s->h, 52.0 * F.u, 0.22, 220, 215, 180);
  // The ray: a winged silhouette in the water AND its shadow on the sand.
  double shadow_t = fmod(F.t * 0.045, 1.0);
  double sx = F.s->w * (-0.2 + shadow_t * 1.4);
  double win = smooth_step(0.05, 0.15, shadow_t) * (1.0 - smooth_step(0.85, 0.95, shadow_t));
  double fl = sin(F.t * 1.8);
  if (win > 0.01) {
    // Faint body in the water.
    double ry2 = F.s->h * 0.16, S = 90.0 * F.u;
    filledEllipseRGBA(F.s, (int)sx, (int)ry2, (int)(18.0 * F.u), (int)(7.0 * F.u),
                      14, 22, 30, fa(0.30 * win));
    for (int side = -1; side <= 1; side += 2) {
      double tipy = ry2 + side * S * 0.5 * (1.0 + 0.12 * fl);
      filledTrigonRGBA(F.s, (int)(sx + 16.0 * F.u), (int)(ry2 + side * 5.0 * F.u),
                       (int)(sx - 14.0 * F.u), (int)(ry2 + side * 8.0 * F.u),
                       (int)(sx - 6.0 * F.u), (int)tipy, 14, 22, 30, fa(0.30 * win));
      filledTrigonRGBA(F.s, (int)(sx - 14.0 * F.u), (int)(ry2 + side * 8.0 * F.u),
                       (int)(sx - 26.0 * F.u), (int)(ry2 + side * 4.0 * F.u),
                       (int)(sx - 6.0 * F.u), (int)tipy, 14, 22, 30, fa(0.25 * win));
    }
    thickLineRGBA(F.s, (int)(sx - 18.0 * F.u), (int)ry2,
                  (int)(sx - 52.0 * F.u), (int)(ry2 + sin(F.t * 1.8 + 1.0) * 5.0 * F.u),
                  (int)(2.0 * F.u), 14, 22, 30, fa(0.3 * win));
    // The shadow on the sand — this is what triggers the duck wave.
    double shx = sx + 30.0 * F.u;
    double shy = floor_h(shx, floor_y, 12.0 * F.u) + 5.0 * F.u;
    double S2 = 120.0 * F.u;
    filledEllipseRGBA(F.s, (int)shx, (int)shy, (int)(20.0 * F.u), (int)(6.0 * F.u),
                      20, 18, 14, fa(0.35 * win));
    for (int side = -1; side <= 1; side += 2) {
      double tipy = shy + side * S2 * 0.28 * (1.0 + 0.12 * fl);
      filledTrigonRGBA(F.s, (int)(shx + 18.0 * F.u), (int)(shy + side * 3.0 * F.u),
                       (int)(shx - 16.0 * F.u), (int)(shy + side * 5.0 * F.u),
                       (int)(shx - 6.0 * F.u), (int)tipy, 20, 18, 14, fa(0.35 * win));
    }
  }
  // Two wrasse patrolling above the garden.
  double wrx[2], wry[2];
  for (int i = 0; i < 2; i++) {
    wrx[i] = F.s->w * (0.3 + 0.4 * i) + hover_dart(F.t, 197 + i, 20.0);
    wry[i] = F.s->h * 0.5 + hover_dart(F.t, 198 + i, 8.0);
    fish(wrx[i], wry[i], 14.0 * F.u, -1, 0.0, swim_beat(F.t, 197 + i, 2.0, 6.0),
         120, 140, 150, 0.7, true);
  }
  // The eels: planted ON the profile, far layer first, per-eel duck wave.
  for (int pass = 0; pass < 2; pass++) {
    for (int eel = 0; eel < 60; eel++) {
      double depth = frnd(eel, 192);
      if ((pass == 0) != (depth < 0.5)) continue;
      double ex = frnd(eel, 191) * F.s->w;
      double ey = floor_h(ex, floor_y, 12.0 * F.u) + depth * 10.0 * F.u;
      double sc = 0.6 + 0.4 * depth;
      // Duck wave propagates left-to-right behind the shadow.
      double passf = shadow_t - (ex / F.s->w) * 0.30;
      double duck_e = smooth_step(0.26, 0.31, passf) * (1.0 - smooth_step(0.40, 0.62, passf));
      // Local flinch near a wrasse.
      for (int i = 0; i < 2; i++) {
        double flinch = (1.0 - smooth_step(0.0, 70.0 * F.u, fabs(ex - wrx[i]))) * 0.7;
        if (flinch > duck_e) duck_e = flinch;
      }
      double eh = (34.0 + frnd(eel, 193) * 26.0) * F.u * sc * (1.0 - 0.9 * duck_e);
      double sway = sin(F.t * (1.0 + frnd(eel, 196) * 0.5) + eel * 0.7) * 5.0 * F.u * sc *
                    (1.0 - duck_e);
      Uint8 er = (Uint8)(188 + (frnd(eel, 194) - 0.5) * 24);
      Uint8 eg = (Uint8)(170 + (frnd(eel, 194) - 0.5) * 20);
      Uint8 eb = (Uint8)(132 + (frnd(eel, 194) - 0.5) * 20);
      double px = ex, py = ey;
      for (int seg = 1; seg <= 4; seg++) {
        double f = seg / 4.0;
        double nx = ex + sway * f * f, ny = ey - f * eh;
        Uint8 sr = seg == 1 ? 120 : er, sg = seg == 1 ? 108 : eg, sb = seg == 1 ? 84 : eb;
        thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                      (int)(2.0 * F.u * sc * (1.0 - f * 0.3) + 1), sr, sg, sb,
                      fa(0.5 + 0.4 * depth));
        if (frnd(eel, 195) > 0.7 && (seg == 2 || seg == 3))
          pixelRGBA(F.s, (int)nx, (int)ny, 210, 140, 70, fa(0.7));
        px = nx; py = ny;
      }
      filledCircleRGBA(F.s, (int)px, (int)py, (int)(1.5 * F.u * sc), 200, 188, 150,
                       fa(0.6 + 0.3 * depth));
      pixelRGBA(F.s, (int)(px - 1.0 * F.u), (int)(py - 1.0 * F.u), 30, 28, 24, fa(0.9));
      lineRGBA(F.s, (int)(px - 2.0 * F.u * sc), (int)py, (int)(px - 0.5 * F.u), (int)py,
               60, 54, 44, fa(0.7));
    }
  }
  // Faint current streaks.
  for (int i = 0; i < 6; i++) {
    double y = frnd(i, 43) * F.s->h * 0.6;
    double x = fmod(frnd(i, 44) * F.s->w + F.t * 30.0 * F.u, (double)F.s->w);
    double edge = smooth_step(0, 60.0 * F.u, x) * smooth_step(0, 60.0 * F.u, F.s->w - x);
    lineRGBA(F.s, (int)x, (int)y, (int)(x + 40.0 * F.u), (int)y, 140, 170, 180, fa(0.12 * edge));
  }
  particulate(30, 160, 180, 190, 0.25);
}

// Kind 18: the ice dive. Under the fast ice: a jagged white ceiling with
// three bright leads pouring cold light, a brinicle hanging like an ice
// finger. Pale icefish hover and dart; a seal undulates across under the
// ice, hesitates under the middle lead to breathe, then cruises off.
static void fish_ice_dive(void) {
  water(30, 60, 80, 4, 10, 20, 0.94);
  // Jagged ice ceiling: strips under a noisy profile, lit underside rim.
  #define ICEY(x) (F.s->h * 0.09 + sin((x) / (double)F.s->w * SCENE_TAU * 2.3 + 1.1) * 8.0 * F.u + \
                   sin((x) / (double)F.s->w * SCENE_TAU * 5.7 + 4.0) * 5.0 * F.u + \
                   sin((x) / (double)F.s->w * SCENE_TAU * 11.0 + 0.6) * 2.5 * F.u)
  int istep = (int)(4.0 * F.u);
  if (istep < 3) istep = 3;
  for (int x = 0; x < F.s->w; x += istep) {
    double iy = ICEY(x);
    boxRGBA(F.s, x, 0, x + istep - 1, (int)iy, 190, 210, 225, fa(0.9));
    boxRGBA(F.s, x, (int)(iy - 3.0 * F.u), x + istep - 1, (int)iy, 150, 178, 200, fa(0.7));
  }
  for (int x = 0; x < F.s->w - 8; x += 8)
    lineRGBA(F.s, x, (int)ICEY(x), x + 8, (int)ICEY(x + 8), 225, 240, 250, fa(0.5));
  // Ice keels: inverted ridges hanging down.
  for (int keel = 0; keel < 3; keel++) {
    double kx = frnd(keel, 205) * F.s->w;
    double kd = (20.0 + frnd(keel, 206) * 15.0) * F.u;
    filledTrigonRGBA(F.s, (int)(kx - 14.0 * F.u), (int)ICEY(kx),
                     (int)(kx + 14.0 * F.u), (int)ICEY(kx),
                     (int)kx, (int)(ICEY(kx) + kd), 160, 188, 208, fa(0.8));
  }
  // Cracks: jittered polylines.
  for (int crack = 0; crack < 8; crack++) {
    double cx = frnd(crack, 201) * F.s->w;
    double px2 = cx, py2 = 0;
    for (int seg = 1; seg <= 3; seg++) {
      double nx = cx + (frnd(crack * 3 + seg, 202) - 0.5) * 30.0 * F.u;
      double ny = ICEY(cx) * seg / 3.0;
      lineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny, 120, 150, 175, fa(0.5));
      px2 = nx; py2 = ny;
    }
  }
  // Three leads: bright gaps with light shafts and floor pools.
  double floor_y = F.s->h * 0.88;
  for (int lead = 0; lead < 3; lead++) {
    double lx = F.s->w * (0.22 + 0.28 * lead) + (frnd(lead, 206) - 0.5) * 40.0 * F.u;
    boxRGBA(F.s, (int)(lx - 13.0 * F.u), 0, (int)(lx + 13.0 * F.u), (int)ICEY(lx),
            230, 245, 255, fa(0.9));
    god_rays(1, lx, 10.0 * F.u, 170, 200, 220, 0.14, 1500 + lead);
    soft_glow(lx, floor_h(lx, floor_y, 8.0 * F.u), 80.0 * F.u, 170, 200, 220, 0.10);
  }
  // The brinicle: an ice finger with a frost web at its tip.
  {
    double bx2 = F.s->w * 0.72, by2 = ICEY(bx2);
    double px2 = bx2, py2 = by2;
    for (int seg = 1; seg <= 6; seg++) {
      double f = seg / 6.0;
      double nx = bx2 + sin(F.t * 0.2) * 1.5 * F.u * f;
      double ny = by2 + f * 90.0 * F.u;
      thickLineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny,
                    (int)((5.0 - f * 3.0) * F.u), 200, 225, 240, fa(0.7));
      px2 = nx; py2 = ny;
    }
    filledCircleRGBA(F.s, (int)px2, (int)py2, (int)(8.0 * F.u), 200, 230, 245, fa(0.08));
    for (int web = 0; web < 4; web++) {
      double wa = (web / 3.0 - 0.5) * 2.0;
      lineRGBA(F.s, (int)px2, (int)py2, (int)(px2 + wa * 20.0 * F.u),
               (int)(py2 + 6.0 * F.u), 210, 235, 248, fa(0.25));
    }
  }
  // The floor: dark sediment, pebbles, fallen ice boulders.
  floor_undulate(floor_y, 8.0 * F.u, 18, 26, 34, 34, 44, 54, 0.95);
  for (int i = 0; i < 8; i++) {
    double px2 = frnd(i, 207) * F.s->w;
    filledEllipseRGBA(F.s, (int)px2, (int)(floor_h(px2, floor_y, 8.0 * F.u) + 2.0 * F.u),
                      (int)((3.0 + frnd(i, 208) * 3.0) * F.u), (int)(2.0 * F.u),
                      40, 50, 58, fa(0.8));
  }
  for (int i = 0; i < 2; i++) {
    double px2 = F.s->w * (0.3 + i * 0.4);
    double py2 = floor_h(px2, floor_y, 8.0 * F.u);
    filledEllipseRGBA(F.s, (int)px2, (int)py2, (int)(14.0 * F.u), (int)(8.0 * F.u),
                      150, 180, 200, fa(0.5));
    filledEllipseRGBA(F.s, (int)(px2 - 3.0 * F.u), (int)(py2 - 4.0 * F.u),
                      (int)(8.0 * F.u), (int)(3.0 * F.u), 200, 225, 240, fa(0.4));
  }
  // The seal: undulating swim with a breathing pause under the middle lead.
  double sf = fmod(F.t * 0.033, 1.0);
  double hold = smooth_step(0.35, 0.40, sf) * (1.0 - smooth_step(0.46, 0.52, sf));
  double pace = sf < 0.35 ? sf * 0.9
              : sf < 0.50 ? 0.315 + (sf - 0.35) * 0.15
              : 0.3375 + smooth_step(0.50, 0.92, sf) * 0.95;
  double sx = F.s->w * (-0.2 + pace * 1.4);
  double sy = F.s->h * 0.18 + sin(F.t * 0.5) * 5.0 * F.u - hold * 4.0 * F.u;
  double effort = swim_effort(F.t, 970) * (1.0 - hold);
  double bend = sin(swim_beat(F.t, 970, 2.0, 5.0)) * 3.0 * F.u;
  // Hind flippers sculling.
  double scull = sin(swim_beat(F.t, 970, 2.0, 5.0) + 0.6) * 6.0 * F.u;
  filledTrigonRGBA(F.s, (int)(sx - 30.0 * F.u), (int)(sy + bend),
                   (int)(sx - 42.0 * F.u), (int)(sy + bend - 5.0 * F.u + scull),
                   (int)(sx - 42.0 * F.u), (int)(sy + bend + 5.0 * F.u + scull),
                   26, 32, 40, fa(0.9));
  // Body: three slices along the bending spine.
  filledEllipseRGBA(F.s, (int)(sx - 22.0 * F.u), (int)(sy + bend), (int)(12.0 * F.u),
                    (int)(6.0 * F.u), 30, 36, 44, fa(0.9));
  filledEllipseRGBA(F.s, (int)sx, (int)(sy + bend * 0.4), (int)(24.0 * F.u),
                    (int)(9.0 * F.u), 30, 36, 44, fa(0.9));
  filledEllipseRGBA(F.s, (int)sx, (int)(sy + bend * 0.4 + 3.0 * F.u), (int)(20.0 * F.u),
                    (int)(5.0 * F.u), 52, 60, 68, fa(0.7));
  // Head with snout, eye, whiskers.
  filledEllipseRGBA(F.s, (int)(sx + 26.0 * F.u), (int)(sy - 1.0 * F.u), (int)(8.0 * F.u),
                    (int)(5.0 * F.u), 34, 40, 48, fa(0.9));
  filledEllipseRGBA(F.s, (int)(sx + 32.0 * F.u), (int)(sy + 1.0 * F.u), (int)(4.0 * F.u),
                    (int)(3.0 * F.u), 40, 46, 54, fa(0.9));
  pixelRGBA(F.s, (int)(sx + 28.0 * F.u), (int)(sy - 3.0 * F.u), 10, 12, 14, fa(0.95));
  pixelRGBA(F.s, (int)(sx + 34.0 * F.u), (int)(sy + 1.0 * F.u), 120, 130, 140, fa(0.5));
  // Front flipper: tucked on burst, extended on glide.
  double fext = 6.0 * F.u + (1.0 - effort) * 6.0 * F.u;
  filledTrigonRGBA(F.s, (int)(sx + 8.0 * F.u), (int)(sy + 6.0 * F.u),
                   (int)(sx - 2.0 * F.u), (int)(sy + 6.0 * F.u + fext),
                   (int)(sx + 2.0 * F.u), (int)(sy + 7.0 * F.u), 26, 32, 40, fa(0.85));
  // Exhales at the lead, not constantly.
  if (hold > 0.05) bubbles(sx + 20.0 * F.u, sy - 6.0 * F.u, 4, 6.0 * F.u, 0.35 * hold);
  // The icefish: hover-dart, eyes ride the body, scatter from the seal.
  for (int i = 0; i < 4; i++) {
    double len = (22.0 + frnd(i, 205) * 8.0) * F.u;
    int dir = i % 2 ? 1 : -1;
    double fx = F.s->w * (0.2 + frnd(i, 203) * 0.6) + hover_dart(F.t, 980 + i, 12.0);
    double fy = F.s->h * (0.35 + frnd(i, 204) * 0.35) + hover_dart(F.t, 985 + i, 6.0);
    double pitch = hover_dart(F.t, 990 + i, 0.10) / F.u * 0.1;
    fx += (fx > sx ? 1 : -1) * (1.0 - smooth_step(0, 120.0 * F.u, fabs(fx - sx))) * 8.0 * F.u;
    fish(fx, fy, len, dir, pitch, swim_beat(F.t, 980 + i, 1.5, 4.0),
         170, 190, 205, 0.6, false);
    filledCircleRGBA(F.s, (int)(fx + dir * len * 0.30 * cos(pitch)),
                     (int)(fy + dir * len * 0.30 * sin(pitch) - 2.0 * F.u),
                     (int)(2.5 * F.u), 20, 26, 34, fa(0.85));
  }
  // One foreground icefish, bigger.
  fish(F.s->w * 0.6 + hover_dart(F.t, 999, 14.0), F.s->h * 0.62 + hover_dart(F.t, 998, 7.0),
       34.0 * F.u, -1, 0.0, swim_beat(F.t, 999, 1.5, 4.0), 180, 200, 215, 0.75, false);
  depth_fog(2, 6, 12, 0.3);
  particulate(40, 180, 200, 220, 0.3);
  #undef ICEY
}

// A hadal snailfish: soft spine slices rippling head-to-tail, translucent
// pink-white, a trailing tail filament rooted in the last slice.
static void snailfish(double fx, double fy, double scale, int dir, double pitch,
                      double alpha, bool glow) {
  double cp = cos(pitch), sp = sin(pitch);
  #define SP(ox, oy) (fx + dir * (ox) * cp - (oy) * sp), (fy + dir * (ox) * sp + (oy) * cp)
  if (glow) {
    filledCircleRGBA(F.s, (int)fx, (int)fy, (int)(14.0 * scale), 150, 140, 150, fa(alpha * 0.06));
    filledCircleRGBA(F.s, (int)fx, (int)fy, (int)(7.0 * scale), 150, 140, 150, fa(alpha * 0.10));
  }
  double last_oy = 0;
  for (int i = 0; i < 5; i++) {
    double ox = (10.0 - i * 7.0) * scale;
    double oy = sin(F.t * 2.2 - i * 0.55) * i * 0.8 * scale;
    double rw = (9.0 - i * 1.2) * scale, rh = (6.5 - i * 0.9) * scale;
    Uint8 r = i == 0 ? 220 : 210, g = i == 0 ? 205 : 196, b = i == 0 ? 210 : 200;
    filledEllipseRGBA(F.s, (int)SP(ox, oy), (int)rw, (int)rh, r, g, b, fa(alpha));
    last_oy = oy;
  }
  // Pectoral fan, translucent, fanning gently.
  double fan = sin(F.t * 1.5) * 2.0 * scale;
  filledTrigonRGBA(F.s, (int)SP(4.0 * scale, 3.0 * scale),
                   (int)SP(-4.0 * scale, 9.0 * scale + fan),
                   (int)SP(0.0, 5.0 * scale), 180, 170, 180, fa(alpha * 0.4));
  // Tail filament rooted at the last slice.
  double px = fx + dir * (-25.0 * scale) * cp - last_oy * sp;
  double py = fy + dir * (-25.0 * scale) * sp + last_oy * cp;
  for (int seg = 1; seg <= 8; seg++) {
    double nx = px - dir * 5.0 * scale * cp;
    double ny = py - dir * 5.0 * scale * sp +
                sin(F.t * 2.0 + seg * 0.6) * seg * 0.6 * scale;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                  (int)(3.0 * scale * (1.0 - seg / 9.0) + 1), 185, 170, 175, fa(alpha * 0.6));
    px = nx; py = ny;
  }
  if (glow) pixelRGBA(F.s, (int)SP(13.0 * scale, -2.0 * scale), 30, 26, 30, fa(alpha));
  #undef SP
}

// Kind 19: the trench. The hadal dark over undulating sediment with
// manganese nodules. A pale snailfish patrols just above the floor, body
// rippling, following the terrain, turning edge-on; a small fish-fall bait
// boils with amphipods that flare outward when it dips to peck. A second
// snailfish hangs far above; distant bioluminescent blooms breathe.
static void fish_trench(void) {
  water(2, 3, 6, 0, 0, 1, 0.995);
  // Hadal dark: no sun ever reaches here, but a barely-there cold ambient
  // gradient from above keeps the water from reading as flat black paint.
  soft_glow(F.s->w * 0.5, -F.s->h * 0.2, F.s->h * 0.9, 20, 30, 46, 0.05);
  double floor_y = F.s->h * 0.86;
  floor_undulate(floor_y, 9.0 * F.u, 10, 11, 14, 22, 24, 28, 0.95);
  // Trench wall rising on the right, for depth.
  filledTrigonRGBA(F.s, F.s->w, (int)(F.s->h * 0.45), F.s->w, F.s->h,
                   (int)(F.s->w * 0.78), F.s->h, 4, 5, 8, fa(0.6));
  // Manganese nodules.
  for (int i = 0; i < 10; i++) {
    double nx = frnd(i, 215) * F.s->w;
    double ny = floor_h(nx, floor_y, 9.0 * F.u) + 2.0 * F.u;
    filledCircleRGBA(F.s, (int)nx, (int)ny, (int)((2.0 + frnd(i, 216) * 2.0) * F.u),
                     24, 26, 30, fa(0.8));
    pixelRGBA(F.s, (int)(nx - 1.0 * F.u), (int)(ny - 1.0 * F.u), 60, 64, 70, fa(0.5));
  }
  // The bait fall: the amphipod magnet.
  double bx = F.s->w * 0.62, by = floor_h(bx, floor_y, 9.0 * F.u) - 3.0 * F.u;
  filledEllipseRGBA(F.s, (int)bx, (int)by, (int)(12.0 * F.u), (int)(5.0 * F.u),
                    150, 140, 140, fa(0.5));
  filledTrigonRGBA(F.s, (int)(bx - 10.0 * F.u), (int)by,
                   (int)(bx - 18.0 * F.u), (int)(by - 3.0 * F.u),
                   (int)(bx - 18.0 * F.u), (int)(by + 3.0 * F.u), 140, 130, 130, fa(0.45));
  pixelRGBA(F.s, (int)(bx + 8.0 * F.u), (int)(by - 1.0 * F.u), 30, 28, 28, fa(0.6));
  for (int rib = 0; rib < 3; rib++)
    lineRGBA(F.s, (int)(bx - 6.0 * F.u + rib * 5.0 * F.u), (int)(by - 3.0 * F.u),
             (int)(bx - 4.0 * F.u + rib * 5.0 * F.u), (int)(by + 3.0 * F.u),
             180, 175, 170, fa(0.4));
  // The snailfish: terrain-following patrol, smooth edge-on turns, peck dip.
  double fx = F.s->w * (0.5 + 0.32 * sin(F.t * 0.09));
  double fy = floor_h(fx, floor_y, 9.0 * F.u) - 26.0 * F.u + sin(F.t * 0.3) * 5.0 * F.u;
  double vx = F.s->w * 0.32 * 0.09 * cos(F.t * 0.09);
  double peck = 1.0 - smooth_step(0.0, 40.0 * F.u, fabs(fx - bx));
  double pitch;
  double face = turn_face(vx, 0.0, &pitch);
  pitch += (vx >= 0 ? 1 : -1) * 0.35 * peck;
  fy += peck * 8.0 * F.u;
  snailfish(fx, fy, F.u * face, vx >= 0 ? 1 : -1, pitch, 0.8, true);
  // The distant second snailfish.
  snailfish(F.s->w * (0.5 - 0.25 * sin(F.t * 0.05 + 2.0)),
            F.s->h * 0.35 + sin(F.t * 0.2) * 6.0 * F.u, F.u * 0.55,
            cos(F.t * 0.05 + 2.0) > 0 ? -1 : 1, 0.0, 0.25, false);
  // Amphipod cloud boiling over the bait, flaring when the snailfish nears.
  double scare = 1.0 - smooth_step(0.0, 100.0 * F.u, fabs(fx - bx));
  for (int i = 0; i < 90; i++) {
    double ang = frnd(i, 211) * SCENE_TAU + F.t * (0.3 + frnd(i, 212) * 0.5);
    double r = (8.0 + frnd(i, 213) * 40.0) * F.u * (1.0 + 0.8 * scare) *
               (1.0 + 0.2 * sin(F.t * 0.7 + i));
    double px = bx + cos(ang) * r * 1.3;
    double py = by + sin(ang) * r * 0.5 - frnd(i, 214) * 10.0 * F.u;
    pixelRGBA(F.s, (int)px, (int)py, 170, 175, 180, fa(0.3 + 0.3 * scare));
  }
  // Free drifters in the column, fading at the edges (no wrap pop).
  for (int i = 0; i < 20; i++) {
    double px = fmod(frnd(i, 217) * F.s->w + F.t * (2.0 + frnd(i, 218) * 4.0) * F.u,
                     (double)F.s->w);
    double py = frnd(i, 219) * F.s->h * 0.7 + sin(F.t * 0.5 + i) * 4.0 * F.u;
    double edge = smooth_step(0, 40.0 * F.u, px) * (1.0 - smooth_step(F.s->w - 40.0 * F.u, F.s->w, px));
    pixelRGBA(F.s, (int)px, (int)py, 160, 165, 170, fa(0.3 * edge));
  }
  // Two distant bioluminescent blooms on offset clocks.
  for (int b = 0; b < 2; b++) {
    double flick = fmod(F.t * 0.05 + b * 0.5, 1.0);
    if (flick > 0.8) {
      double fa2 = (flick - 0.8) / 0.2;
      double bloom = sin(fa2 * SCENE_PI);
      double px = F.s->w * (b == 0 ? 0.85 : 0.15), py = F.s->h * (b == 0 ? 0.3 : 0.2);
      filledCircleRGBA(F.s, (int)px, (int)py, (int)(4.0 * F.u), 120, 180, 200, fa(0.15 * bloom));
      pixelRGBA(F.s, (int)px, (int)py, 150, 210, 230, fa(0.5 * bloom));
    }
  }
  depth_fog(0, 0, 1, 0.4);
  particulate(35, 140, 145, 155, 0.2);
}

// One bigfin squid at (mx,my), body scale `body`, alpha multiplier `amul`.
// `strike` 0..1 drives the hunting behaviour: the arm curtain parts, two
// arms whip toward the prey point (px,py), the mantle flushes pale.
static void megapinna_at(double mx, double my, double body, double amul,
                         double strike, double prey_x, double prey_y, bool full) {
  // The huge fins: two overlapping lobes per side with offset flap phases,
  // so the membrane travels instead of scaling as one.
  double flap = sin(F.t * 0.55);
  for (int side = -1; side <= 1; side += 2) {
    for (int lobe = 0; lobe < 2; lobe++) {
      double fl2 = sin(F.t * 0.55 - lobe * 0.4);
      double fw = body * (2.1 + 0.25 * fl2 * side) * (1.0 - lobe * 0.25);
      double fh = body * (0.85 - 0.12 * fl2 * side) * (1.0 - lobe * 0.2);
      filledEllipseRGBA(F.s, (int)(mx + side * body * 1.15), (int)(my - body * 0.25),
                        (int)fw, (int)fh, 96, 74, 80, fa(amul * (0.30 - lobe * 0.1)));
    }
    double fw = body * (2.1 + 0.25 * flap * side);
    double fh = body * (0.85 - 0.12 * flap * side);
    ellipseRGBA(F.s, (int)(mx + side * body * 1.15), (int)(my - body * 0.25),
                (int)fw, (int)fh, 140, 112, 118, fa(amul * 0.4));
    if (full) {
      for (int rib = 0; rib < 3; rib++) {
        double rf = (rib + 1) / 4.0;
        lineRGBA(F.s, (int)(mx + side * body * 0.4), (int)(my - body * 0.25),
                 (int)(mx + side * (body * 0.4 + fw * 1.6 * rf)),
                 (int)(my - body * 0.25 + (rf - 0.5) * fh * 1.4), 120, 96, 102,
                 fa(amul * 0.22));
      }
    }
  }
  // Mantle, flushing pale on the strike.
  Uint8 mr = (Uint8)(128 + 60 * strike), mg = (Uint8)(102 + 60 * strike),
        mb = (Uint8)(106 + 55 * strike);
  filledEllipseRGBA(F.s, (int)mx, (int)(my - body * 0.3), (int)(body * 0.55),
                    (int)(body * 1.05), mr, mg, mb, fa(amul * 0.85));
  filledEllipseRGBA(F.s, (int)(mx - body * 0.1), (int)(my - body * 0.45),
                    (int)(body * 0.32), (int)(body * 0.7), 156, 130, 132, fa(amul * 0.6));
  // Head + big calm eyes.
  filledEllipseRGBA(F.s, (int)mx, (int)(my + body * 0.72), (int)(body * 0.62),
                    (int)(body * 0.4), 120, 96, 100, fa(amul * 0.9));
  for (int side = -1; side <= 1; side += 2) {
    filledCircleRGBA(F.s, (int)(mx + side * body * 0.48), (int)(my + body * 0.7),
                     (int)(body * 0.2), 16, 14, 20, fa(amul * 0.95));
    pixelRGBA(F.s, (int)(mx + side * body * 0.44), (int)(my + body * 0.62),
              200, 210, 220, fa(amul * 0.8));
  }
  // Ten elbow arms. On the strike the curtain parts (arms spread wider) and
  // arms 4/5 whip their tips toward the prey; the rest keep hanging.
  int segs = full ? 16 : 8;
  for (int arm = 0; arm < 10; arm++) {
    double depth = arm / 9.0;
    double spread = (arm / 9.0 - 0.5) * 2.0 * (1.0 + strike * 0.5);
    double dim = (0.4 + depth * 0.6) * amul;
    double root_x = mx + spread * body * 0.5;
    double root_y = my + body * 1.0;
    double ang = spread * 0.85 + sin(F.t * 0.11 + arm * 1.7) * 0.06 +
                 0.03 * sin(F.t * 0.09 + arm * 1.1);
    double prox = body * (1.5 + frnd(arm, 221) * 0.8);
    double ex = root_x + sin(ang) * prox;
    double ey = root_y + cos(ang) * prox * 0.8;
    Uint8 ar = (Uint8)(132 * dim), ag = (Uint8)(106 * dim), ab = (Uint8)(110 * dim);
    thickLineRGBA(F.s, (int)root_x, (int)root_y, (int)ex, (int)ey,
                  (int)(2.4 * F.u * dim + 1), ar, ag, ab, fa(0.8));
    filledCircleRGBA(F.s, (int)ex, (int)ey, (int)(1.6 * F.u * dim + 1),
                     (Uint8)(160 * dim), (Uint8)(132 * dim), (Uint8)(136 * dim), fa(0.8));
    double hang = F.s->h * (full ? 0.5 + frnd(arm, 222) * 0.28 : 0.22);
    bool hunter = full && (arm == 4 || arm == 5) && strike > 0.01;
    double px = ex, py = ey;
    for (int seg = 1; seg <= segs; seg++) {
      double f = seg / (double)segs;
      double sway = sin(F.t * 0.23 + arm * 1.3 + f * 2.2) * f * f * 14.0 * F.u +
                    sin(F.t * 0.07 + arm) * f * 6.0 * F.u;
      double curl = smooth_step(0.82, 1.0, f) * 9.0 * F.u * sin(F.t * 0.07 + arm * 2.1);
      double nx = ex + sway + curl;
      double ny = ey + f * hang;
      if (hunter) {
        // The hunting arms bend toward the prey, tip first.
        double reach = strike * f * f;
        nx += (prey_x - nx) * reach;
        ny += (prey_y - ny) * reach;
      }
      thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                    (int)(1.8 * F.u * dim * (1.0 - f * 0.65) + 1), ar, ag, ab,
                    fa(0.75 * (1.0 - f * 0.35)));
      px = nx; py = ny;
    }
  }
}

// Kind 20: Megapina — the hunt. The bigfin squid hangs in the bathyal dark
// like a puppet master, arms trailing straight down. Over a long loop a
// small prey fish drifts into the curtain; the arms part, two whips close
// on it, the mantle flushes — then the animal settles back to stillness.
// A second, far animal hangs in the distance. Three parallax snow layers.
static void fish_megapina(void) {
  water(4, 7, 13, 0, 1, 3, 0.99);
  double mx = F.s->w * (0.5 + 0.06 * sin(F.t * 0.05) + 0.02 * sin(F.t * 0.017));
  double my = F.s->h * (0.24 + 0.03 * sin(F.t * 0.04 + 1.0));
  double body = 34.0 * F.u;
  // The hunt clock: 60 s. Prey enters 8-24 s, drifts into the curtain
  // 24-38 s, is taken at 40 s, the animal settles 44-60 s.
  double ht = fmod(F.t, 60.0);
  double strike = smooth_step(38.5, 40.0, ht) * (1.0 - smooth_step(42, 46, ht));
  // Prey position: a small fish wandering in from the right, drawn down
  // toward the arm curtain, then to the capture point between the hunters.
  double prey_x = F.s->w * 0.9, prey_y = F.s->h * 0.55;
  double prey_a = 0.0;
  if (ht > 8.0 && ht < 40.5) {
    double enter = smooth_step(8, 24, ht);
    double drift = smooth_step(24, 38, ht);
    prey_x = F.s->w * (0.95 - 0.30 * enter - 0.13 * drift) + hover_dart(F.t, 228, 8.0);
    prey_y = F.s->h * (0.55 + 0.06 * sin(F.t * 0.3)) + hover_dart(F.t, 229, 6.0);
    prey_y += (my + body * 3.2 - prey_y) * drift * 0.6;
    double cap = smooth_step(38.5, 40.0, ht);
    prey_x += (mx - prey_x) * cap;
    prey_y += (my + body * 3.2 - prey_y) * cap;
    prey_a = 0.8 * (1.0 - smooth_step(39.8, 40.4, ht));
  }
  // The far animal first (behind the snow).
  megapinna_at(F.s->w * (0.82 + 0.02 * sin(F.t * 0.03)),
               F.s->h * (0.52 + 0.02 * sin(F.t * 0.025 + 1.0)),
               12.0 * F.u, 0.20, 0.0, 0, 0, false);
  // Downwelling light pool (gradient fan, not hard discs).
  soft_glow(mx, my, body * 2.6, 90, 80, 100, 0.10);
  // The main animal.
  megapinna_at(mx, my, body, 1.0, strike, prey_x, prey_y, true);
  // The prey.
  if (prey_a > 0.02) {
    fish(prey_x, prey_y, 12.0 * F.u, -1, 0.0, swim_beat(F.t, 228, 3.0, 7.0),
         90, 100, 115, prey_a, false);
    pixelRGBA(F.s, (int)prey_x, (int)(prey_y + 2.0 * F.u), 140, 200, 220, fa(prey_a * 0.7));
  }
  // Marine snow in three parallax layers.
  for (int i = 0; i < 40; i++) {
    double px = frnd(i, 223) * F.s->w + sin(F.t * 0.1 + i) * 4.0 * F.u;
    double py = fmod(frnd(i, 224) * F.s->h + F.t * 1.0 * F.u, (double)F.s->h);
    pixelRGBA(F.s, (int)px, (int)py, 150, 155, 165, fa(0.12));
  }
  for (int i = 0; i < 25; i++) {
    double px = frnd(i, 230) * F.s->w + sin(F.t * 0.12 + i) * 5.0 * F.u;
    double py = fmod(frnd(i, 236) * F.s->h + F.t * 2.5 * F.u, (double)F.s->h);
    pixelRGBA(F.s, (int)px, (int)py, 155, 160, 170, fa(0.25));
  }
  for (int i = 0; i < 8; i++) {
    double px = frnd(i, 237) * F.s->w + sin(F.t * 0.15 + i) * 6.0 * F.u;
    double py = fmod(frnd(i, 238) * F.s->h + F.t * 4.5 * F.u, (double)F.s->h);
    filledCircleRGBA(F.s, (int)px, (int)py, 2, 165, 170, 180, fa(0.4));
    if (frnd(i, 227) > 0.7) {
      pixelRGBA(F.s, (int)px + 2, (int)py + 1, 165, 170, 180, fa(0.3));
      pixelRGBA(F.s, (int)px - 1, (int)py + 2, 165, 170, 180, fa(0.3));
    }
  }
  depth_fog(0, 0, 2, 0.4);
}

// Kind 21: Megapina from the ROV. The same hunt, seen through a deep-sea
// rover's camera: the animal lit by the rover's lamps, marine snow blowing
// past, and the navigation display overlaid — depth, heading, temperature,
// a compass tape, crosshair, REC dot and timecode, like the real footage.
static void fish_megapina_rov(void) {
  water(3, 5, 10, 0, 1, 2, 0.99);
  // The rover holds station with a slight drift; the animal hangs ahead.
  double drift_x = sin(F.t * 0.11) * 8.0 * F.u;
  double drift_y = sin(F.t * 0.09 + 1.0) * 6.0 * F.u;
  double mx = F.s->w * 0.5 + drift_x;
  double my = F.s->h * 0.26 + drift_y;
  double body = 34.0 * F.u;
  double ht = fmod(F.t, 60.0);
  double strike = smooth_step(38.5, 40.0, ht) * (1.0 - smooth_step(42, 46, ht));
  double prey_x = F.s->w * 0.9, prey_y = F.s->h * 0.55, prey_a = 0.0;
  if (ht > 8.0 && ht < 40.5) {
    double enter = smooth_step(8, 24, ht);
    double drift = smooth_step(24, 38, ht);
    prey_x = F.s->w * (0.95 - 0.30 * enter - 0.13 * drift) + hover_dart(F.t, 228, 8.0);
    prey_y = F.s->h * (0.55 + 0.06 * sin(F.t * 0.3)) + hover_dart(F.t, 229, 6.0);
    prey_y += (my + body * 3.2 - prey_y) * drift * 0.6;
    double cap = smooth_step(38.5, 40.0, ht);
    prey_x += (mx - prey_x) * cap;
    prey_y += (my + body * 3.2 - prey_y) * cap;
    prey_a = 0.8 * (1.0 - smooth_step(39.8, 40.4, ht));
  }
  // The rover's lamps: two wide soft pools converging on the animal.
  soft_glow(mx - body * 1.5, my + body, body * 3.4, 150, 160, 175, 0.10);
  soft_glow(mx + body * 1.5, my + body, body * 3.4, 150, 160, 175, 0.10);
  megapinna_at(mx, my, body, 1.0, strike, prey_x, prey_y, true);
  if (prey_a > 0.02) {
    fish(prey_x, prey_y, 12.0 * F.u, -1, 0.0, swim_beat(F.t, 228, 3.0, 7.0),
         110, 120, 135, prey_a, false);
  }
  // Snow blowing past the camera (faster, nearer than kind 20).
  for (int i = 0; i < 50; i++) {
    double px = fmod(frnd(i, 240) * F.s->w + F.t * (6.0 + frnd(i, 243) * 10.0) * F.u,
                     (double)F.s->w);
    double py = fmod(frnd(i, 244) * F.s->h + F.t * (3.0 + frnd(i, 245) * 6.0) * F.u,
                     (double)F.s->h);
    double edge = smooth_step(0, 30.0 * F.u, px) * (1.0 - smooth_step(F.s->w - 30.0 * F.u, F.s->w, px));
    pixelRGBA(F.s, (int)px, (int)py, 190, 200, 210, fa(0.35 * edge));
  }
  // ---- The navigation display ----
  Uint8 hud_r = 170, hud_g = 220, hud_b = 190;
  double pad = 14.0 * F.u;
  // Glyph cell: 3x5 bits drawn as small rects so the HUD stays legible at
  // any scale (single pixels vanish when F.u > 1).
  double cw = 2.4 * F.u;   // bit cell width
  double ch = 2.0 * F.u;   // bit cell height
  double adv = cw * 3 + 2.0 * F.u;  // advance per character
  double lh = ch * 5 + 3.0 * F.u;   // line height
  // A tiny 3x5 bitmap font for the HUD (digits + the letters used below).
  static const Uint8 hud_glyphs[][5] = {
    {7,5,5,5,7}, // 0
    {2,6,2,2,7}, // 1
    {7,1,7,4,7}, // 2
    {7,1,3,1,7}, // 3
    {5,5,7,1,1}, // 4
    {7,4,7,1,7}, // 5
    {7,4,7,5,7}, // 6
    {7,1,1,2,2}, // 7
    {7,5,7,5,7}, // 8
    {7,5,7,1,7}, // 9
    {7,4,4,4,7}, // C
    {7,5,5,5,7}, // O
    {2,2,2,2,2}, // I
    {7,5,7,4,4}, // P
    {7,5,7,5,5}, // A
    {7,5,6,5,5}, // R
    {7,4,7,4,7}, // E
    {0,2,0,2,0}, // :
    {0,0,7,0,0}, // -
    {0,0,0,0,2}, // .
    {7,2,2,2,2}, // T
    {5,5,5,5,7}, // U
    {5,5,5,5,2}, // V
    {5,7,7,5,5}, // M
    {4,4,4,4,7}, // L
    {1,1,1,5,7}, // J
    {7,4,7,1,7}, // S
    {5,5,7,5,5}, // H
    {6,5,5,5,6}, // D
    {5,5,2,2,2}, // Y
    {7,4,5,5,7}, // G
    {5,7,7,5,5}, // N (approx M)
  };
  // Draw a HUD string: digits map 0-9, letters map into the table above.
  #define HUD_CH(c) ((c) >= '0' && (c) <= '9' ? (c) - '0' : \
                     (c) == 'C' ? 10 : (c) == 'O' ? 11 : (c) == 'I' ? 12 : \
                     (c) == 'P' ? 13 : (c) == 'A' ? 14 : (c) == 'R' ? 15 : \
                     (c) == 'E' ? 16 : (c) == ':' ? 17 : (c) == '-' ? 18 : \
                     (c) == '.' ? 19 : (c) == 'T' ? 20 : (c) == 'U' ? 21 : \
                     (c) == 'V' ? 22 : (c) == 'M' ? 23 : (c) == 'L' ? 24 : \
                     (c) == 'J' ? 25 : (c) == 'S' ? 26 : (c) == 'H' ? 27 : \
                     (c) == 'D' ? 28 : (c) == 'Y' ? 29 : (c) == 'G' ? 30 : \
                     (c) == 'N' ? 31 : 12)
  #define HUD_RECT(x, y, ww, hh, a) do { \
    SDL_FRect hr = {(float)(x), (float)(y), (float)(ww), (float)(hh)}; \
    SDL_SetRenderDrawColor(F.s->renderer, hud_r, hud_g, hud_b, fa(a)); \
    SDL_RenderFillRect(F.s->renderer, &hr); \
  } while (0)
  double hud_x = pad, hud_y = pad;
  const char *hud_text[] = {"DEPTH 2437M", "HDG 214", "TEMP 1.8C", "ALT 12M"};
  for (int line = 0; line < 4; line++) {
    double cx2 = hud_x;
    for (const char *p = hud_text[line]; *p; p++) {
      if (*p == ' ') { cx2 += adv * 0.7; continue; }
      int gi = HUD_CH(*p);
      for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 3; col++) {
          if (hud_glyphs[gi][row] & (4 >> col))
            HUD_RECT(cx2 + col * cw, hud_y + line * lh + row * ch, cw, ch, 0.85);
        }
      }
      cx2 += adv;
    }
  }
  // Compass tape across the top centre.
  {
    double tape_w = F.s->w * 0.3, tape_x = F.s->w * 0.5 - tape_w * 0.5, tape_y = pad;
    double tape_h = ch * 5;
    lineRGBA(F.s, (int)tape_x, (int)(tape_y + tape_h), (int)(tape_x + tape_w), (int)(tape_y + tape_h),
             hud_r, hud_g, hud_b, fa(0.5));
    double hdg = fmod(214.0 + F.t * 0.2, 360.0);
    for (int tick = -4; tick <= 4; tick++) {
      double tx = tape_x + tape_w * 0.5 + tick * tape_w * 0.1 - fmod(hdg, 10.0) * tape_w * 0.01;
      lineRGBA(F.s, (int)tx, (int)(tape_y + tape_h * 0.6), (int)tx, (int)(tape_y + tape_h),
               hud_r, hud_g, hud_b, fa(0.6));
    }
    filledTrigonRGBA(F.s, (int)(F.s->w * 0.5 - 3.0 * F.u), (int)(tape_y + tape_h + 3.0 * F.u),
                     (int)(F.s->w * 0.5 + 3.0 * F.u), (int)(tape_y + tape_h + 3.0 * F.u),
                     (int)(F.s->w * 0.5), (int)(tape_y + tape_h), hud_r, hud_g, hud_b, fa(0.8));
  }
  // Crosshair on the animal.
  {
    double chx = mx, chy = my + body * 0.5;
    double cr = body * 1.6;
    for (int q = 0; q < 4; q++) {
      double a0 = q * SCENE_PI / 2.0 + 0.3, a1 = q * SCENE_PI / 2.0 + SCENE_PI / 2.0 - 0.3;
      // Corner brackets.
      double x0 = chx + cos(a0) * cr, y0 = chy + sin(a0) * cr;
      double x1 = chx + cos(a1) * cr, y1 = chy + sin(a1) * cr;
      lineRGBA(F.s, (int)x0, (int)y0, (int)(x0 + (chx - x0) * 0.15), (int)(y0 + (chy - y0) * 0.15),
               hud_r, hud_g, hud_b, fa(0.5));
      lineRGBA(F.s, (int)x1, (int)y1, (int)(x1 + (chx - x1) * 0.15), (int)(y1 + (chy - y1) * 0.15),
               hud_r, hud_g, hud_b, fa(0.5));
    }
  }
  // REC dot + timecode, bottom left.
  {
    double blink = fmod(F.t, 1.0) < 0.6 ? 1.0 : 0.2;
    filledCircleRGBA(F.s, (int)pad, (int)(F.s->h - pad), (int)(3.0 * F.u),
                     230, 80, 70, fa(0.9 * blink));
    int secs = (int)F.t;
    char tc[16];
    snprintf(tc, sizeof tc, "%02d:%02d:%02d", secs / 3600, (secs / 60) % 60, secs % 60);
    double cx2 = pad + 8.0 * F.u;
    double ty = F.s->h - pad - ch * 5;
    for (const char *p = tc; *p; p++) {
      int gi = *p == ':' ? 17 : *p - '0';
      for (int row = 0; row < 5; row++)
        for (int col = 0; col < 3; col++)
          if (hud_glyphs[gi][row] & (4 >> col))
            HUD_RECT(cx2 + col * cw, ty + row * ch, cw, ch, 0.85);
      cx2 += adv;
    }
  }
  #undef HUD_CH
  #undef HUD_RECT
  // Frame corners + a faint vignette, like the camera housing.
  for (int corner = 0; corner < 4; corner++) {
    double cx2 = corner % 2 == 0 ? pad * 0.5 : F.s->w - pad * 0.5;
    double cy2 = corner < 2 ? pad * 0.5 : F.s->h - pad * 0.5;
    double dx = corner % 2 == 0 ? 1 : -1, dy = corner < 2 ? 1 : -1;
    lineRGBA(F.s, (int)cx2, (int)cy2, (int)(cx2 + dx * 10.0 * F.u), (int)cy2,
             hud_r, hud_g, hud_b, fa(0.4));
    lineRGBA(F.s, (int)cx2, (int)cy2, (int)cx2, (int)(cy2 + dy * 10.0 * F.u),
             hud_r, hud_g, hud_b, fa(0.4));
  }
}

// Kind 22: Bancho, David and Duff. A whimsical Blue Hole day trip: Dave —
// a big jolly diver — paddles down the reef with his harpoon while Bancho,
// wiry and buff, rises out of a giant sushi roll slicing as he drifts, and
// Duff the gun mechanic (same heavy build, orange jumpsuit, wrench) loops
// around them both. Bubbles, sparkles, a paper boat, and a little sushi rain.
// Name tags by each character and a title card make the ode legible.
static void fish_dave(void) {
  water(20, 60, 90, 8, 26, 44, 0.93);
  surface_shimmer(230, 245, 235, 0.4);
  god_rays(5, F.s->w * 0.2, F.s->w * 0.6, 220, 240, 210, 0.10, 1600);
  double floor_y = F.s->h * 0.86;
  floor_undulate(floor_y, 10.0 * F.u, 96, 88, 64, 130, 120, 90, 0.92);
  // Cheerful coral: pink, orange, teal domes with polka dots.
  for (int i = 0; i < 6; i++) {
    double cx = (i + 0.5) * F.s->w / 6.0 + (frnd(i, 250) - 0.5) * 30.0 * F.u;
    double cy = floor_h(cx, floor_y, 10.0 * F.u) + 2.0 * F.u;
    double cr = (18.0 + frnd(i, 251) * 16.0) * F.u;
    Uint8 cr2 = i % 3 == 0 ? 235 : i % 3 == 1 ? 240 : 90;
    Uint8 cg = i % 3 == 0 ? 120 : i % 3 == 1 ? 160 : 190;
    Uint8 cb = i % 3 == 0 ? 150 : i % 3 == 1 ? 90 : 180;
    filledCircleRGBA(F.s, (int)cx, (int)cy, (int)cr, cr2, cg, cb, fa(0.9));
    filledEllipseRGBA(F.s, (int)(cx - cr * 0.2), (int)(cy - cr * 0.4),
                      (int)(cr * 0.5), (int)(cr * 0.25),
                      (Uint8)(cr2 + 15), (Uint8)(cg + 15), (Uint8)(cb + 15), fa(0.6));
    for (int dot = 0; dot < 4; dot++)
      pixelRGBA(F.s, (int)(cx + (frnd(i * 4 + dot, 252) - 0.5) * cr * 1.4),
                (int)(cy + (frnd(i * 4 + dot, 253) - 0.5) * cr), 255, 255, 255, fa(0.7));
  }
  // Seaweed ribbons.
  for (int i = 0; i < 5; i++) {
    double gx = F.s->w * (0.1 + i * 0.2);
    kelp(gx, floor_h(gx, floor_y, 10.0 * F.u) + 4.0 * F.u,
         F.s->h * (0.25 + frnd(i, 254) * 0.15), 3.0 * F.u, i * 1.7, 60, 150, 90, 0.8);
  }
  // A school of happy little fish.
  for (int i = 0; i < 8; i++) {
    double f = fmod(swim_distance(F.t, 255 + i, 0.06) + i * 0.12, 1.3) - 0.15;
    double fx = f * F.s->w;
    double fy = F.s->h * (0.3 + 0.12 * sin(f * 6.0 + i)) + hover_dart(F.t, 255 + i, 4.0);
    Uint8 fr2 = i % 2 ? 250 : 120, fg2 = i % 2 ? 190 : 200, fb2 = i % 2 ? 90 : 240;
    fish(fx, fy, (10.0 + frnd(i, 256) * 5.0) * F.u, 1, 0.0,
         swim_beat(F.t, 255 + i, 3.0, 7.0), fr2, fg2, fb2, 0.85, true);
  }
  // ---- Dave: a big soft round diver paddling across, harpoon ready ----
  // The game's Dave: heavy white guy, belly first, tiny limbs, huge grin.
  double dvx = F.s->w * (-0.15 + fmod(swim_distance(F.t, 260, 0.045), 1.3));
  double dvy = F.s->h * 0.5 + sin(F.t * 0.7) * 8.0 * F.u;
  double kick = sin(F.t * 4.0);
  // Bubble trail.
  for (int b = 0; b < 5; b++) {
    double bf = fmod(F.t * 0.5 + b * 0.2, 1.0);
    circleRGBA(F.s, (int)(dvx - 16.0 * F.u - bf * 10.0 * F.u),
               (int)(dvy - 14.0 * F.u - bf * 26.0 * F.u), (int)((1.5 + bf * 2.0) * F.u),
               220, 240, 250, fa(0.5 * (1.0 - bf)));
  }
  // Stubby legs + yellow fins kicking behind the belly.
  for (int side = -1; side <= 1; side += 2) {
    thickLineRGBA(F.s, (int)(dvx - 10.0 * F.u), (int)(dvy + 6.0 * F.u + side * 3.0 * F.u),
                  (int)(dvx - 18.0 * F.u),
                  (int)(dvy + 7.0 * F.u + side * 4.0 * F.u + kick * side * 2.0 * F.u),
                  (int)(4.0 * F.u), 40, 60, 110, fa(0.95));
    filledTrigonRGBA(F.s, (int)(dvx - 17.0 * F.u),
                     (int)(dvy + 7.0 * F.u + side * 4.0 * F.u + kick * side * 2.0 * F.u),
                     (int)(dvx - 28.0 * F.u),
                     (int)(dvy + 7.0 * F.u + side * 6.0 * F.u + kick * side * 4.0 * F.u),
                     (int)(dvx - 19.0 * F.u),
                     (int)(dvy + 10.0 * F.u + side * 4.0 * F.u + kick * side * 2.0 * F.u),
                     240, 200, 60, fa(0.95));
  }
  // The belly: one big round wetsuit mass, pale gut panel on the front.
  filledEllipseRGBA(F.s, (int)dvx, (int)dvy, (int)(16.0 * F.u), (int)(13.0 * F.u),
                    40, 60, 110, fa(0.95));
  filledEllipseRGBA(F.s, (int)(dvx + 5.0 * F.u), (int)(dvy + 3.0 * F.u),
                    (int)(9.0 * F.u), (int)(8.0 * F.u), 70, 95, 150, fa(0.8));
  // Tank on the back.
  filledEllipseRGBA(F.s, (int)(dvx - 10.0 * F.u), (int)(dvy - 9.0 * F.u),
                    (int)(5.0 * F.u), (int)(8.0 * F.u), 200, 205, 215, fa(0.95));
  // Big round head, double chin, messy brown hair, huge grin.
  filledCircleRGBA(F.s, (int)(dvx + 10.0 * F.u), (int)(dvy - 12.0 * F.u), (int)(9.0 * F.u),
                   240, 205, 175, fa(0.95));
  filledEllipseRGBA(F.s, (int)(dvx + 10.0 * F.u), (int)(dvy - 5.0 * F.u),
                    (int)(6.0 * F.u), (int)(3.0 * F.u), 235, 198, 168, fa(0.9));
  filledEllipseRGBA(F.s, (int)(dvx + 8.0 * F.u), (int)(dvy - 19.0 * F.u),
                    (int)(8.0 * F.u), (int)(3.5 * F.u), 110, 75, 45, fa(0.95));
  // Dive mask pushed up on the forehead.
  filledEllipseRGBA(F.s, (int)(dvx + 13.0 * F.u), (int)(dvy - 17.0 * F.u),
                    (int)(4.5 * F.u), (int)(2.5 * F.u), 140, 200, 230, fa(0.9));
  pixelRGBA(F.s, (int)(dvx + 13.0 * F.u), (int)(dvy - 12.0 * F.u), 30, 40, 60, fa(0.95));
  lineRGBA(F.s, (int)(dvx + 11.0 * F.u), (int)(dvy - 8.0 * F.u),
           (int)(dvx + 16.0 * F.u), (int)(dvy - 8.0 * F.u), 150, 90, 80, fa(0.9));
  // Snorkel.
  lineRGBA(F.s, (int)(dvx + 4.0 * F.u), (int)(dvy - 17.0 * F.u),
           (int)(dvx + 3.0 * F.u), (int)(dvy - 24.0 * F.u), 240, 120, 60, fa(0.95));
  // Chubby harpoon arm + gun.
  thickLineRGBA(F.s, (int)(dvx + 12.0 * F.u), (int)(dvy + 1.0 * F.u),
                (int)(dvx + 22.0 * F.u), (int)(dvy), (int)(4.0 * F.u),
                240, 205, 175, fa(0.95));
  thickLineRGBA(F.s, (int)(dvx + 20.0 * F.u), (int)(dvy),
                (int)(dvx + 32.0 * F.u), (int)(dvy - 2.0 * F.u), (int)(2.0 * F.u),
                90, 95, 105, fa(0.95));
  filledTrigonRGBA(F.s, (int)(dvx + 32.0 * F.u), (int)(dvy - 4.0 * F.u),
                   (int)(dvx + 36.0 * F.u), (int)(dvy - 2.0 * F.u),
                   (int)(dvx + 32.0 * F.u), (int)(dvy), 180, 185, 195, fa(0.95));
  // ---- Bancho: drifting in a giant sushi roll, knife flashing ----
  double bx = F.s->w * (0.7 - fmod(swim_distance(F.t, 261, 0.03), 1.2));
  double by = F.s->h * 0.32 + sin(F.t * 0.5 + 2.0) * 10.0 * F.u;
  double roll_spin = F.t * 0.4;
  // The giant maki roll: nori ring, rice, salmon centre.
  filledCircleRGBA(F.s, (int)bx, (int)by, (int)(22.0 * F.u), 30, 40, 34, fa(0.95));
  filledCircleRGBA(F.s, (int)bx, (int)by, (int)(18.0 * F.u), 245, 242, 230, fa(0.95));
  filledCircleRGBA(F.s, (int)bx, (int)by, (int)(8.0 * F.u), 240, 130, 90, fa(0.95));
  // Rice grains around the ring.
  for (int grain = 0; grain < 10; grain++) {
    double ga = grain / 10.0 * SCENE_TAU + roll_spin;
    pixelRGBA(F.s, (int)(bx + cos(ga) * 13.0 * F.u), (int)(by + sin(ga) * 13.0 * F.u),
              255, 255, 250, fa(0.8));
  }
  // Bancho rising out of the roll: wiry buff black man — lean shoulders,
  // corded arms, white chef tank, red bandana, sunglasses, stern jaw.
  // Lean muscled torso out of the rice.
  filledEllipseRGBA(F.s, (int)(bx + 4.0 * F.u), (int)(by - 16.0 * F.u),
                    (int)(9.0 * F.u), (int)(10.0 * F.u), 92, 62, 44, fa(0.95));
  // White chef tank over the chest.
  filledEllipseRGBA(F.s, (int)(bx + 4.0 * F.u), (int)(by - 13.0 * F.u),
                    (int)(7.0 * F.u), (int)(7.0 * F.u), 235, 232, 222, fa(0.95));
  // Shoulder caps + the off arm braced on the nori rim, corded.
  filledCircleRGBA(F.s, (int)(bx - 4.0 * F.u), (int)(by - 21.0 * F.u), (int)(3.5 * F.u),
                   92, 62, 44, fa(0.95));
  filledCircleRGBA(F.s, (int)(bx + 12.0 * F.u), (int)(by - 21.0 * F.u), (int)(3.5 * F.u),
                   92, 62, 44, fa(0.95));
  thickLineRGBA(F.s, (int)(bx - 4.0 * F.u), (int)(by - 20.0 * F.u),
                (int)(bx - 12.0 * F.u), (int)(by - 12.0 * F.u), (int)(2.6 * F.u),
                92, 62, 44, fa(0.95));
  // Head: lean, dark, sharp jaw.
  filledCircleRGBA(F.s, (int)(bx + 4.0 * F.u), (int)(by - 28.0 * F.u), (int)(6.5 * F.u),
                   96, 66, 46, fa(0.95));
  filledEllipseRGBA(F.s, (int)(bx + 4.0 * F.u), (int)(by - 24.0 * F.u),
                    (int)(4.5 * F.u), (int)(2.5 * F.u), 88, 60, 42, fa(0.9));
  // Red bandana + knot tail.
  filledEllipseRGBA(F.s, (int)(bx + 4.0 * F.u), (int)(by - 33.0 * F.u),
                    (int)(7.0 * F.u), (int)(3.0 * F.u), 180, 40, 40, fa(0.95));
  lineRGBA(F.s, (int)(bx - 3.0 * F.u), (int)(by - 33.0 * F.u),
           (int)(bx - 7.0 * F.u), (int)(by - 30.0 * F.u), 160, 34, 34, fa(0.95));
  // Sunglasses: one stern bar, two lenses.
  lineRGBA(F.s, (int)(bx - 2.0 * F.u), (int)(by - 29.0 * F.u),
           (int)(bx + 10.0 * F.u), (int)(by - 29.0 * F.u), 20, 20, 25, fa(0.95));
  filledEllipseRGBA(F.s, (int)(bx + 1.0 * F.u), (int)(by - 29.0 * F.u),
                    (int)(2.6 * F.u), (int)(1.8 * F.u), 20, 20, 25, fa(0.95));
  filledEllipseRGBA(F.s, (int)(bx + 7.0 * F.u), (int)(by - 29.0 * F.u),
                    (int)(2.6 * F.u), (int)(1.8 * F.u), 20, 20, 25, fa(0.95));
  // The knife: flashes on a slice beat, driven by the knife arm.
  double slice = smooth_step(0.4, 0.45, fmod(F.t * 0.5, 1.0)) *
                 (1.0 - smooth_step(0.5, 0.6, fmod(F.t * 0.5, 1.0)));
  double ka = -0.6 + slice * 1.2;
  double kx = bx + 18.0 * F.u, ky = by - 18.0 * F.u;
  thickLineRGBA(F.s, (int)(bx + 12.0 * F.u), (int)(by - 20.0 * F.u),
                (int)kx, (int)ky, (int)(2.6 * F.u), 92, 62, 44, fa(0.95));
  thickLineRGBA(F.s, (int)kx, (int)ky,
                (int)(kx + cos(ka) * 16.0 * F.u), (int)(ky + sin(ka) * 16.0 * F.u),
                (int)(2.4 * F.u), 210, 215, 225, fa(0.95));
  lineRGBA(F.s, (int)kx, (int)ky, (int)(kx - 4.0 * F.u), (int)(ky + 3.0 * F.u),
           90, 60, 40, fa(0.95));
  if (slice > 0.3) {
    // A sparkle at the blade tip.
    double sx2 = kx + cos(ka) * 16.0 * F.u, sy2 = ky + sin(ka) * 16.0 * F.u;
    lineRGBA(F.s, (int)(sx2 - 4.0 * F.u), (int)sy2, (int)(sx2 + 4.0 * F.u), (int)sy2,
             255, 255, 240, fa(slice));
    lineRGBA(F.s, (int)sx2, (int)(sy2 - 4.0 * F.u), (int)sx2, (int)(sy2 + 4.0 * F.u),
             255, 255, 240, fa(slice));
  }
  // Sushi rain: little maki pieces falling from the slice, fading out.
  for (int piece = 0; piece < 4; piece++) {
    double pf = fmod(F.t * 0.5 + piece * 0.25, 1.0);
    double px2 = bx + 10.0 * F.u + pf * 20.0 * F.u + (frnd(piece, 262) - 0.5) * 10.0 * F.u;
    double py2 = by - 6.0 * F.u + pf * pf * F.s->h * 0.4;
    double pa = 0.8 * (1.0 - pf);
    filledCircleRGBA(F.s, (int)px2, (int)py2, (int)(4.0 * F.u), 30, 40, 34, fa(pa));
    filledCircleRGBA(F.s, (int)px2, (int)py2, (int)(3.0 * F.u), 245, 242, 230, fa(pa));
    pixelRGBA(F.s, (int)px2, (int)py2, 240, 130, 90, fa(pa));
  }
  // ---- Duff: the big jolly gun mechanic, looping around them both ----
  // Same heavy white build as Dave; orange mechanic jumpsuit, tool belt,
  // wrench in hand, red cap, bushy moustache. He swims the joyful loop.
  double da = F.t * 0.5;
  double dx = F.s->w * 0.5 + cos(da) * F.s->w * 0.3;
  double dy = F.s->h * 0.45 + sin(da * 1.3) * F.s->h * 0.18;
  double ddir = -sin(da) > 0 ? 1 : -1;
  double dpitch = cos(da * 1.3) * 0.4 * ddir;
  double dcp = cos(dpitch), dsp = sin(dpitch);
  #define DP(ox, oy) (dx + ddir * (ox) * dcp - (oy) * dsp), (dy + ddir * (ox) * dsp + (oy) * dcp)
  double dkick = sin(F.t * 4.0 + 1.0);
  // Stubby legs + fins trailing behind the belly.
  for (int side = -1; side <= 1; side += 2) {
    thickLineRGBA(F.s, (int)DP(-10.0 * F.u, (6.0 + side * 3.0) * F.u),
                  (int)DP(-18.0 * F.u, (7.0 + side * 4.0 + dkick * side * 2.0) * F.u),
                  (int)(4.0 * F.u), 200, 110, 40, fa(0.95));
    filledTrigonRGBA(F.s, (int)DP(-17.0 * F.u, (7.0 + side * 4.0 + dkick * side * 2.0) * F.u),
                     (int)DP(-28.0 * F.u, (7.0 + side * 6.0 + dkick * side * 4.0) * F.u),
                     (int)DP(-19.0 * F.u, (10.0 + side * 4.0 + dkick * side * 2.0) * F.u),
                     240, 200, 60, fa(0.95));
  }
  // The belly: orange jumpsuit, lighter chest panel, tool belt.
  filledEllipseRGBA(F.s, (int)DP(0, 0), (int)(16.0 * F.u), (int)(13.0 * F.u),
                    200, 110, 40, fa(0.95));
  filledEllipseRGBA(F.s, (int)DP(5.0 * F.u, 3.0 * F.u), (int)(9.0 * F.u),
                    (int)(8.0 * F.u), 225, 145, 70, fa(0.8));
  thickLineRGBA(F.s, (int)DP(-12.0 * F.u, 6.0 * F.u), (int)DP(10.0 * F.u, 8.0 * F.u),
                (int)(2.4 * F.u), 90, 60, 35, fa(0.95));
  pixelRGBA(F.s, (int)DP(-4.0 * F.u, 8.0 * F.u), 210, 215, 225, fa(0.95));
  pixelRGBA(F.s, (int)DP(2.0 * F.u, 9.0 * F.u), 210, 215, 225, fa(0.95));
  // Big round head, double chin, red cap, bushy moustache, grin.
  filledCircleRGBA(F.s, (int)DP(10.0 * F.u, -12.0 * F.u), (int)(9.0 * F.u),
                   240, 205, 175, fa(0.95));
  filledEllipseRGBA(F.s, (int)DP(10.0 * F.u, -5.0 * F.u), (int)(6.0 * F.u),
                    (int)(3.0 * F.u), 235, 198, 168, fa(0.9));
  filledEllipseRGBA(F.s, (int)DP(9.0 * F.u, -19.0 * F.u), (int)(8.5 * F.u),
                    (int)(3.5 * F.u), 190, 50, 45, fa(0.95));
  filledEllipseRGBA(F.s, (int)DP(15.0 * F.u, -18.0 * F.u), (int)(4.0 * F.u),
                    (int)(1.6 * F.u), 170, 42, 38, fa(0.95));
  pixelRGBA(F.s, (int)DP(13.0 * F.u, -12.0 * F.u), 30, 40, 60, fa(0.95));
  filledEllipseRGBA(F.s, (int)DP(14.0 * F.u, -8.5 * F.u), (int)(4.0 * F.u),
                    (int)(1.6 * F.u), 120, 80, 50, fa(0.95));
  lineRGBA(F.s, (int)DP(12.0 * F.u, -6.5 * F.u), (int)DP(17.0 * F.u, -6.5 * F.u),
           150, 90, 80, fa(0.9));
  // Chubby arm forward with the wrench — he's always fixing something.
  thickLineRGBA(F.s, (int)DP(12.0 * F.u, 1.0 * F.u), (int)DP(22.0 * F.u, 0.0),
                (int)(4.0 * F.u), 240, 205, 175, fa(0.95));
  thickLineRGBA(F.s, (int)DP(21.0 * F.u, 0.0), (int)DP(30.0 * F.u, -2.0 * F.u),
                (int)(2.4 * F.u), 150, 155, 165, fa(0.95));
  circleRGBA(F.s, (int)DP(31.5 * F.u, -2.5 * F.u), (int)(2.6 * F.u),
             150, 155, 165, fa(0.95));
  #undef DP
  // Duff's bubble ring when he passes the top of the loop.
  double ring = smooth_step(0.8, 0.9, fmod(da / SCENE_TAU, 1.0)) *
                (1.0 - smooth_step(0.95, 1.0, fmod(da / SCENE_TAU, 1.0)));
  if (ring > 0.02) {
    for (int b = 0; b < 8; b++) {
      double ba = b / 8.0 * SCENE_TAU;
      circleRGBA(F.s, (int)(dx + cos(ba) * 12.0 * F.u), (int)(dy - 14.0 * F.u + sin(ba) * 5.0 * F.u),
                 (int)(1.5 * F.u), 220, 240, 250, fa(0.6 * ring));
    }
  }
  // A little paper boat drifting on the surface.
  {
    double boat_x = fmod(F.s->w * 0.3 + F.t * 12.0 * F.u, F.s->w + 40.0 * F.u) - 20.0 * F.u;
    double boat_y = F.s->h * 0.035 + sin(F.t * 1.2) * 2.0 * F.u;
    filledTrigonRGBA(F.s, (int)(boat_x - 8.0 * F.u), (int)boat_y,
                     (int)(boat_x + 8.0 * F.u), (int)boat_y,
                     (int)boat_x, (int)(boat_y + 5.0 * F.u), 245, 245, 240, fa(0.9));
    filledTrigonRGBA(F.s, (int)boat_x, (int)(boat_y - 7.0 * F.u),
                     (int)(boat_x + 6.0 * F.u), (int)boat_y,
                     (int)boat_x, (int)boat_y, 235, 235, 230, fa(0.9));
  }
  // Sparkles everywhere — it's that kind of day.
  for (int i = 0; i < 20; i++) {
    double tw = 0.5 + 0.5 * sin(F.t * 2.0 + i * 1.7);
    if (tw > 0.7) {
      double sx2 = frnd(i, 263) * F.s->w, sy2 = frnd(i, 264) * F.s->h * 0.7;
      pixelRGBA(F.s, (int)sx2, (int)sy2, 255, 255, 230, fa((tw - 0.7) * 2.0));
    }
  }
  bubbles(F.s->w * 0.2, floor_y, 5, 10.0 * F.u, 0.4);
  bubbles(F.s->w * 0.8, floor_y, 4, 8.0 * F.u, 0.35);
  particulate(30, 220, 235, 220, 0.25);
}

// --- Sea cucumbers (kinds 23-24) -------------------------------------------
// A holothurian: a leathery muscular cylinder lying on the sediment, mouth
// end crowned with peltate feeding tentacles that sweep the sand, anus end
// slightly raised. The body wall creeps with a slow peristaltic wave; the
// sole bears rows of tube feet; the back carries papillae (warty in the
// California species, low and sparse in the tropical black one). Everything
// is a pure function of t — the animal barely moves, so the detail IS the
// scene. `warty` picks the species look; colours come in as the base triple.
static void sea_cucumber(double cx, double cy, double len, double dir, int warty,
                         double br, double bg, double bb, double a) {
  double hgt = len * 0.20;                 // body depth (a fat cylinder)
  // Peristalsis: a slow contraction wave travels mouth->anus, ~14 s period.
  // Local radius swells where the wave is; the whole body barely shifts.
  double wave_t = F.t * 0.45;
  #define CU_R(f) (1.0 + 0.08 * sin(wave_t - (f) * 5.0) * (0.3 + 0.7 * (f)))
  // Spine: the animal LIES on the sediment — a long low cylinder with only a
  // faint natural bow, not an arch. Mouth (f=0) and anus (f=1) rest at the
  // same level; the middle rises a touch.
  #define CU_Y(f) (cy - hgt * (0.12 * sin((f) * SCENE_PI)))
  #define CU_X(f) (cx + dir * len * ((f) - 0.5))
  int slices = 30;
  // Contact shadow: a wide thin band hugging the sole, not a detached disc.
  filledEllipseRGBA(F.s, (int)cx, (int)(cy + hgt * 0.52), (int)(len * 0.52),
                    (int)(hgt * 0.14), 8, 10, 12, fa(a * 0.45));
  // Body: ONE smooth filled silhouette. Sample the top and bottom profiles
  // into a closed polygon and fill it with a triangle fan — no per-slice
  // ellipses, so the outline is a continuous leathery cylinder, not coins.
  // Rounded ends: the radius falls off toward mouth and anus (sin^0.6 keeps
  // the middle full but narrows the tips), so the silhouette is a sausage,
  // not a loaf. A small floor keeps the very ends from vanishing to a point.
  #define CU_TAPER(f) (0.18 + 0.82 * pow(sin((f) * SCENE_PI), 0.6))
  #define CU_RH(f) (hgt * 0.5 * CU_TAPER(f) * CU_R(f))
  // Plain int, not enum: double/enum arithmetic is deprecated in C++ and the
  // offscreen harness compiles this file as C++.
  static const int CU_N = 30;
  double top_x[CU_N + 1], top_y[CU_N + 1], bot_x[CU_N + 1], bot_y[CU_N + 1];
  for (int i = 0; i <= CU_N; i++) {
    double f = (double)i / CU_N;
    double x = CU_X(f), y = CU_Y(f), rh = CU_RH(f);
    top_x[i] = x; top_y[i] = y - rh;
    bot_x[i] = x; bot_y[i] = y + rh;
  }
  // Fill the body as a quad strip between the top and bottom profiles — each
  // quad is two triangles, never degenerate, so the silhouette is solid.
  SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
  {
    SDL_Vertex v[2 * (CU_N + 1)];
    SDL_Color c = {(Uint8)br, (Uint8)bg, (Uint8)bb, fa(a)};
    for (int i = 0; i <= CU_N; i++) {
      v[i * 2].position = {(float)top_x[i], (float)top_y[i]};
      v[i * 2 + 1].position = {(float)bot_x[i], (float)bot_y[i]};
      v[i * 2].color = v[i * 2 + 1].color =
          (SDL_FColor){c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f};
      v[i * 2].tex_coord = v[i * 2 + 1].tex_coord = {0, 0};
    }
    int idx[6 * CU_N];
    for (int i = 0; i < CU_N; i++) {
      int a0 = i * 2, b0 = i * 2 + 1, a1 = (i + 1) * 2, b1 = (i + 1) * 2 + 1;
      idx[i * 6] = a0; idx[i * 6 + 1] = b0; idx[i * 6 + 2] = a1;
      idx[i * 6 + 3] = a1; idx[i * 6 + 4] = b0; idx[i * 6 + 5] = b1;
    }
    SDL_RenderGeometry(F.s->renderer, NULL, v, 2 * (CU_N + 1), idx, 6 * CU_N);
  }
  // Sole: a continuous paler ventral band (quad strip, lower half of body).
  {
    SDL_Vertex v[2 * (CU_N + 1)];
    SDL_FColor c = {(float)((br * 1.22 + 16) / 255.0), (float)((bg * 1.18 + 14) / 255.0),
                    (float)((bb * 1.12 + 12) / 255.0), (float)(fa(a * 0.7) / 255.0)};
    for (int i = 0; i <= CU_N; i++) {
      double f = (double)i / CU_N, rh = CU_RH(f);
      v[i * 2].position = {(float)CU_X(f), (float)(CU_Y(f) + rh * 0.15)};
      v[i * 2 + 1].position = {(float)bot_x[i], (float)bot_y[i]};
      v[i * 2].color = v[i * 2 + 1].color = c;
      v[i * 2].tex_coord = v[i * 2 + 1].tex_coord = {0, 0};
    }
    int idx[6 * CU_N];
    for (int i = 0; i < CU_N; i++) {
      int a0 = i * 2, b0 = i * 2 + 1, a1 = (i + 1) * 2, b1 = (i + 1) * 2 + 1;
      idx[i * 6] = a0; idx[i * 6 + 1] = b0; idx[i * 6 + 2] = a1;
      idx[i * 6 + 3] = a1; idx[i * 6 + 4] = b0; idx[i * 6 + 5] = b1;
    }
    SDL_RenderGeometry(F.s->renderer, NULL, v, 2 * (CU_N + 1), idx, 6 * CU_N);
  }
  // Dorsal sheen: a soft lit band along the top of the back (quad strip).
  {
    SDL_Vertex v[2 * (CU_N + 1)];
    SDL_FColor c = {(float)((br * 1.35 + 22) / 255.0), (float)((bg * 1.3 + 18) / 255.0),
                    (float)((bb * 1.25 + 14) / 255.0), (float)(fa(a * 0.3) / 255.0)};
    for (int i = 0; i <= CU_N; i++) {
      double f = (double)i / CU_N, rh = CU_RH(f);
      v[i * 2].position = {(float)top_x[i], (float)top_y[i]};
      v[i * 2 + 1].position = {(float)CU_X(f), (float)(CU_Y(f) - rh * 0.1)};
      v[i * 2].color = v[i * 2 + 1].color = c;
      v[i * 2].tex_coord = v[i * 2 + 1].tex_coord = {0, 0};
    }
    int idx[6 * CU_N];
    for (int i = 0; i < CU_N; i++) {
      int a0 = i * 2, b0 = i * 2 + 1, a1 = (i + 1) * 2, b1 = (i + 1) * 2 + 1;
      idx[i * 6] = a0; idx[i * 6 + 1] = b0; idx[i * 6 + 2] = a1;
      idx[i * 6 + 3] = a1; idx[i * 6 + 4] = b0; idx[i * 6 + 5] = b1;
    }
    SDL_RenderGeometry(F.s->renderer, NULL, v, 2 * (CU_N + 1), idx, 6 * CU_N);
  }
  // Faint leather mottle: a few soft darker patches, not per-slice bands.
  for (int i = 0; i < 10; i++) {
    double f = 0.1 + frnd(i, 806) * 0.8;
    double mx = CU_X(f), my = CU_Y(f) + (frnd(i, 807) - 0.5) * hgt * 0.5;
    filledEllipseRGBA(F.s, (int)mx, (int)my, (int)(len * 0.05), (int)(hgt * 0.18),
                      (Uint8)(br * 0.85), (Uint8)(bg * 0.85), (Uint8)(bb * 0.85), fa(a * 0.25));
  }
  // Ambulacral grooves: five faint longitudinal lines (the tube-feet rows).
  for (int row = 0; row < 3; row++) {
    double off = (row - 1) * hgt * 0.28;
    for (int i = 0; i < slices; i++) {
      double f0 = (double)i / slices, f1 = (double)(i + 1) / slices;
      lineRGBA(F.s, (int)CU_X(f0), (int)(CU_Y(f0) + off * CU_R(f0)),
               (int)CU_X(f1), (int)(CU_Y(f1) + off * CU_R(f1)),
               (Uint8)(br * 0.7), (Uint8)(bg * 0.7), (Uint8)(bb * 0.7), fa(a * 0.35));
    }
  }
  // Tube feet: small pale podia along the sole, each gently waving.
  for (int i = 0; i < 22; i++) {
    double f = 0.06 + (i / 21.0) * 0.88;
    double x = CU_X(f), y = CU_Y(f) + hgt * 0.5 * CU_R(f);
    double wig = sin(F.t * 1.3 + i * 0.9) * 2.0 * F.u;
    double fl = (3.0 + frnd(i, 802) * 3.0) * F.u;
    thickLineRGBA(F.s, (int)x, (int)y, (int)(x + wig), (int)(y + fl),
                  (int)(1.4 * F.u), (Uint8)(br * 1.3 + 30), (Uint8)(bg * 1.25 + 26),
                  (Uint8)(bb * 1.2 + 22), fa(a * 0.8));
    filledCircleRGBA(F.s, (int)(x + wig), (int)(y + fl), (int)(1.2 * F.u),
                     (Uint8)(br * 1.4 + 40), (Uint8)(bg * 1.35 + 34),
                     (Uint8)(bb * 1.3 + 28), fa(a * 0.8));
  }
  // Papillae: the dorsal bumps. Warty species = tall conical warts in rows;
  // tropical = low sparse knobs. Each catches a little light on its tip.
  int pap_n = warty ? 34 : 16;
  for (int i = 0; i < pap_n; i++) {
    double f = 0.08 + frnd(i, 803) * 0.84;
    double x = CU_X(f);
    double top = CU_Y(f) - hgt * 0.5 * CU_R(f);
    double ph = (warty ? 5.0 + frnd(i, 804) * 7.0 : 2.0 + frnd(i, 804) * 2.5) * F.u;
    double pw = (warty ? 2.6 : 2.0) * F.u;
    double sway = sin(F.t * 0.8 + i) * 0.8 * F.u;
    Uint8 pr = (Uint8)(br * 1.15 + 14), pg = (Uint8)(bg * 1.1 + 12), pb = (Uint8)(bb * 1.05 + 10);
    filledTrigonRGBA(F.s, (int)(x - pw), (int)top, (int)(x + pw), (int)top,
                     (int)(x + sway), (int)(top - ph), pr, pg, pb, fa(a * 0.9));
    // Lit tip (the wart's pale apex in the California species).
    pixelRGBA(F.s, (int)(x + sway), (int)(top - ph),
              (Uint8)(br * 1.5 + 50), (Uint8)(bg * 1.45 + 44), (Uint8)(bb * 1.4 + 38),
              fa(a * (warty ? 0.85 : 0.5)));
  }
  // Mouth end (f=0): a slightly recessed oral disc.
  double mx = CU_X(0.0), my = CU_Y(0.0);
  filledEllipseRGBA(F.s, (int)mx, (int)my, (int)(hgt * 0.30), (int)(hgt * 0.34),
                    (Uint8)(br * 0.6), (Uint8)(bg * 0.6), (Uint8)(bb * 0.6), fa(a * 0.9));
  // Feeding tentacles: a crown of peltate (shield-tipped) arms sweeping the
  // sediment. Each extends, dabs, and retracts on its own slow cycle; the
  // tips are little branched pads that pick up sediment.
  int tent_n = warty ? 12 : 10;
  for (int i = 0; i < tent_n; i++) {
    double spread = (i / (tent_n - 1.0) - 0.5) * 1.5;   // fan around the mouth
    double cyc = fmod(F.t * 0.22 + frnd(i, 805), 1.0);
    double reach = smooth_step(0.0, 0.35, cyc) * (1.0 - smooth_step(0.55, 0.95, cyc));
    double tl = (10.0 + reach * 16.0) * F.u;
    double ang = spread + sin(F.t * 0.5 + i * 1.3) * 0.12;
    // Tentacles point forward/down from the mouth toward the sand.
    double tx = mx + dir * cos(ang) * tl * 0.4 - dir * tl * 0.6;
    double ty = my + sin(ang) * tl * 0.5 + tl * 0.55;
    Uint8 tr = (Uint8)(br * 1.2 + 24), tg = (Uint8)(bg * 1.15 + 20), tb = (Uint8)(bb * 1.1 + 16);
    thickLineRGBA(F.s, (int)mx, (int)my, (int)tx, (int)ty, (int)(1.6 * F.u),
                  tr, tg, tb, fa(a * 0.85));
    // Peltate tip: a small fan of 3-4 dabs.
    for (int d = 0; d < 3; d++) {
      double da = ang + (d - 1) * 0.5;
      double dx = tx + cos(da) * 3.5 * F.u, dy = ty + sin(da) * 3.5 * F.u + 2.0 * F.u;
      filledCircleRGBA(F.s, (int)dx, (int)dy, (int)(1.6 * F.u),
                       (Uint8)(br * 1.35 + 36), (Uint8)(bg * 1.3 + 30),
                       (Uint8)(bb * 1.25 + 24), fa(a * 0.85));
    }
    // A picked-up sediment grain riding back to the mouth on retraction.
    if (cyc > 0.55 && cyc < 0.95) {
      double back = (cyc - 0.55) / 0.4;
      pixelRGBA(F.s, (int)(tx + (mx - tx) * back), (int)(ty + (my - ty) * back),
                150, 135, 100, fa(a * 0.7));
    }
  }
  // Anus end (f=1): a small raised opening, occasionally a respiratory bubble.
  double ax = CU_X(1.0), ay = CU_Y(1.0);
  filledEllipseRGBA(F.s, (int)ax, (int)ay, (int)(hgt * 0.16), (int)(hgt * 0.18),
                    (Uint8)(br * 0.55), (Uint8)(bg * 0.55), (Uint8)(bb * 0.55), fa(a * 0.9));
  #undef CU_TAPER
  #undef CU_RH
  #undef CU_R
  #undef CU_Y
  #undef CU_X
}

// Kind 23: the California sea cucumber (Apostichopus californicus). A big
// warty red-orange animal on a cold sediment plain, camera-close in the lower
// third. Kelp fronds drift in the green-gold light above; a rockfish hangs
// nearby for scale; the cucumber's tentacles work the sand. Slow, real, large.
static void fish_cucumber_california(void) {
  water(16, 46, 40, 6, 18, 16, 0.96);
  surface_shimmer(180, 210, 150, 0.22);
  god_rays(5, F.s->w * 0.2, F.s->w * 0.55, 150, 190, 120, 0.09, 1700);
  double floor_y = F.s->h * 0.80;
  floor_undulate(floor_y, 12.0 * F.u, 40, 46, 34, 70, 76, 56, 0.95);
  // Sediment detail: scattered grains and a few small pebbles.
  for (int i = 0; i < 60; i++) {
    double gx = frnd(i, 811) * F.s->w;
    double gy = floor_h(gx, floor_y, 12.0 * F.u) + frnd(i, 812) * (F.s->h - floor_y) * 0.8;
    pixelRGBA(F.s, (int)gx, (int)gy, 90, 88, 60, fa(0.3 + frnd(i, 813) * 0.3));
  }
  boulder(F.s->w * 0.12, floor_h(F.s->w * 0.12, floor_y, 12.0 * F.u) - 6.0 * F.u,
          26.0 * F.u, 46, 52, 44, 0.9);
  boulder(F.s->w * 0.9, floor_h(F.s->w * 0.9, floor_y, 12.0 * F.u) - 4.0 * F.u,
          20.0 * F.u, 42, 48, 40, 0.9);
  // A couple of kelp fronds rising from behind, swaying (the gold standard).
  kelp(F.s->w * 0.06, floor_y, F.s->h * 0.7, 3.0 * F.u, 1.3, 26, 58, 36, 0.5);
  kelp(F.s->w * 0.95, floor_y, F.s->h * 0.65, 3.0 * F.u, 4.1, 24, 54, 34, 0.45);
  // A rockfish holding station above the cucumber, for scale.
  double rx = F.s->w * 0.72, ry = F.s->h * 0.42 + glide_lane(F.t, 820, 10.0);
  fish(rx + hover_dart(F.t, 821, 5.0), ry, 26.0 * F.u, -1, 0.0,
       glide_beat(F.t, 820, 4.0), 120, 80, 55, 0.8, true);
  // THE cucumber: large, spanning most of the width, mouth to the left.
  double len = F.s->w * 0.62;
  double cx = F.s->w * 0.46, cy = floor_h(cx, floor_y, 12.0 * F.u) - 6.0 * F.u;
  sea_cucumber(cx, cy, len, 1, 1, 150, 62, 34, 0.95);
  // A hermit crab crossing the foreground, tiny against the cucumber.
  {
    double hx = F.s->w * (-0.1 + fmod(glide_distance(F.t, 822, 0.02), 1.3));
    double hy = floor_h(hx, floor_y, 12.0 * F.u) + 10.0 * F.u;
    filledEllipseRGBA(F.s, (int)hx, (int)hy, (int)(7.0 * F.u), (int)(5.0 * F.u),
                      120, 90, 60, fa(0.85));
    filledCircleRGBA(F.s, (int)(hx - 5.0 * F.u), (int)(hy + 1.0 * F.u), (int)(2.4 * F.u),
                     150, 80, 50, fa(0.85));
    for (int l = 0; l < 3; l++) {
      double lx = hx - 2.0 * F.u + l * 3.0 * F.u;
      lineRGBA(F.s, (int)lx, (int)(hy + 3.0 * F.u),
               (int)(lx + sin(F.t * 6.0 + l) * 2.0 * F.u), (int)(hy + 6.0 * F.u),
               130, 70, 45, fa(0.8));
    }
  }
  particulate(45, 180, 200, 160, 0.3);
  depth_fog(6, 16, 14, 0.35);
}

// Kind 24: the black sea cucumber (Holothuria atra) on a tropical sand flat.
// Smooth, dark, almost matte — a long charcoal cylinder with low sparse knobs,
// dusted with a fine film of sand. Bright shallow water, coral rubble, a few
// small damselfish flicking above. The animal is the still centre.
static void fish_cucumber_tropical(void) {
  water(20, 70, 90, 10, 40, 52, 0.96);
  surface_shimmer(200, 235, 240, 0.3);
  god_rays(6, F.s->w * 0.15, F.s->w * 0.7, 170, 215, 225, 0.11, 1800);
  double floor_y = F.s->h * 0.78;
  floor_undulate(floor_y, 8.0 * F.u, 150, 140, 110, 190, 180, 150, 0.95);
  // Bright tropical shallows: a strong caustic net on the white sand.
  caustic_net(floor_y - 8.0 * F.u, F.s->h, 44.0 * F.u, 0.28, 250, 250, 235);
  // Coral rubble: pale broken fragments scattered on the sand.
  for (int i = 0; i < 26; i++) {
    double gx = frnd(i, 831) * F.s->w;
    double gy = floor_h(gx, floor_y, 8.0 * F.u) + frnd(i, 832) * (F.s->h - floor_y) * 0.7;
    double gw = (3.0 + frnd(i, 833) * 6.0) * F.u;
    filledTrigonRGBA(F.s, (int)gx, (int)gy, (int)(gx + gw), (int)(gy + 1.0 * F.u),
                     (int)(gx + gw * 0.4), (int)(gy - gw * 0.5),
                     180, 175, 150, fa(0.5 + frnd(i, 834) * 0.3));
  }
  // A small coral head to one side, with a few lit polyps.
  boulder(F.s->w * 0.85, floor_h(F.s->w * 0.85, floor_y, 8.0 * F.u) - 8.0 * F.u,
          30.0 * F.u, 110, 95, 80, 0.9);
  for (int i = 0; i < 8; i++) {
    double px = F.s->w * 0.85 + (frnd(i, 835) - 0.5) * 40.0 * F.u;
    double py = floor_h(F.s->w * 0.85, floor_y, 8.0 * F.u) - 14.0 * F.u - frnd(i, 836) * 16.0 * F.u;
    filledCircleRGBA(F.s, (int)px, (int)py, (int)(1.6 * F.u),
                     220, 180, 120, fa(0.5 + 0.3 * sin(F.t * 1.5 + i)));
  }
  // Damselfish: three small bright fish flicking in the upper water.
  for (int i = 0; i < 3; i++) {
    double fx = F.s->w * (0.2 + 0.25 * i) + glide_lane(F.t, 840 + i, 20.0);
    double fy = F.s->h * (0.25 + 0.08 * i) + glide_lane(F.t, 843 + i, 12.0);
    fish(fx, fy, 12.0 * F.u, i % 2 ? 1 : -1, 0.0, glide_beat(F.t, 840 + i, 6.0),
         70, 130, 200, 0.7, false);
  }
  // THE cucumber: long, dark, smooth, mouth to the right this time.
  double len = F.s->w * 0.66;
  double cx = F.s->w * 0.48, cy = floor_h(cx, floor_y, 8.0 * F.u) - 4.0 * F.u;
  sea_cucumber(cx, cy, len, -1, 0, 40, 38, 40, 0.95);
  // A fine sand film dusting the back (the species' signature matte look).
  for (int i = 0; i < 40; i++) {
    double f = frnd(i, 837);
    double sx = cx - len * 0.5 + f * len;
    double sy = cy - len * 0.20 * (0.55 * sin(f * SCENE_PI) + 0.18 * f) - len * 0.10;
    pixelRGBA(F.s, (int)sx, (int)sy, 160, 150, 120, fa(0.25 + frnd(i, 838) * 0.2));
  }
  particulate(35, 210, 225, 215, 0.28);
  depth_fog(8, 34, 44, 0.3);
}

// Length of one fish kind in milliseconds. Every kind runs the family
// default (60 s) by owner decision — the Megapina hunt and the cucumber
// feeding loop inside it like every other scene's narrative beat.
Uint32 fish_kind_duration_ms(int kind) {
  (void)kind;
  return 60000;
}

// Photographic post-grade, applied to EVERY kind: water absorbs warm light
// with depth (a cool absorption gradient), the lens vignettes softly at the
// corners, and a fine static film grain breaks up the digital flatness.
// Cheap: two gradient quads + corner fans + sparse pixels.
static void photo_grade(void) {
  // Depth absorption: warm light dies first — a blue-green veil that
  // strengthens toward the bottom, like a real water column.
  {
    SDL_Vertex v[4];
    v[0].position = {0.0f, 0.0f};
    v[1].position = {(float)F.s->w, 0.0f};
    v[2].position = {(float)F.s->w, (float)F.s->h};
    v[3].position = {0.0f, (float)F.s->h};
    for (int i = 0; i < 4; i++) {
      v[i].color = {6 / 255.0f, 18 / 255.0f, 26 / 255.0f,
                    (float)(fa(i >= 2 ? 0.14 : 0.02) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4, idx, 6);
  }
  // Lens vignette: soft dark fans in the four corners.
  double vr = F.s->w * 0.42;
  soft_ellipse(0, 0, vr, vr * 0.8, 0, 0, 2, 0.16);
  soft_ellipse(F.s->w, 0, vr, vr * 0.8, 0, 0, 2, 0.16);
  soft_ellipse(0, F.s->h, vr, vr * 0.8, 0, 0, 2, 0.20);
  soft_ellipse(F.s->w, F.s->h, vr, vr * 0.8, 0, 0, 2, 0.20);
  // Film grain: static per-seed speckle, luminance-only, very low alpha.
  int grains = F.s->w * F.s->h / 900;
  for (int i = 0; i < grains; i++) {
    int gx = (int)(frnd(i, 777) * F.s->w);
    int gy = (int)(frnd(i, 778) * F.s->h);
    int lit = frnd(i, 779) > 0.5;
    Uint8 c = lit ? 255 : 0;
    pixelRGBA(F.s, gx, gy, c, c, c, fa(0.05));
  }
}

void render_fish_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed) {
  if (kind < 0 || kind >= FISH_GALLERY_KIND_COUNT) return;
  F.s = surface;
  F.u = scale / 768.0;
  if (F.u < 0.4) F.u = 0.4;
  F.fade = fade;
  F.t = phase / 1000.0;
  F.seed = seed;
  switch (kind) {
    case 0:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_kelp_forest();
      break;
    case 1:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_sardine_run();
      break;
    case 2:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_barracuda_pack();
      break;
    // These kinds keep their painted vector art by request — the per-pixel
    // pass is deliberately not attempted for them.
    case 3: fish_reef_night(); break;
    case 4: fish_jelly_drift(); break;
    case 5:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_abyss_lure();
      break;
    case 6:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_shark_pass();
      break;
    case 7: fish_tide_pool(); break;
    case 8:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_salmon_run();
      break;
    case 9: fish_whale_fall(); break;
    case 10: fish_octopus_den(); break;
    case 11:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_squid_hunt();
      break;
    case 12: fish_vent_field(); break;
    case 13:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_sargasso();
      break;
    case 14:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_wreck();
      break;
    case 15:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_plankton_bloom();
      break;
    case 16: fish_turtle_crossing(); break;
    case 17: fish_eel_garden(); break;
    case 18: fish_ice_dive(); break;
    case 19: fish_trench(); break;
    case 20:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed)) fish_megapina();
      break;
    case 21: fish_megapina_rov(); break;
    case 22: fish_dave(); break;
    case 23:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed))
        fish_cucumber_california();
      break;
    case 24:
      if (!render_fish_photo_scene(surface, kind, phase, scale, fade, seed))
        fish_cucumber_tropical();
      break;
    // Kind 25: the original painted anglerfish, kept as its own scene by
    // request — the line-art lure beside the photographic kind 5.
    case 25: fish_abyss_lure(); break;
    default: break;
  }
  // The photographic grade goes over every scene — one camera, one water.
  photo_grade();
}