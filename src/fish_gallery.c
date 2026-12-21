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

// Water column: top colour to bottom colour in thin bands, alpha scaled by fade.
static void water(double tr, double tg, double tb, double br, double bg, double bb, double a) {
  int h = F.s->h;
  int bands = 48;
  for (int i = 0; i < bands; i++) {
    double f0 = (double)i / bands, f1 = (double)(i + 1) / bands;
    double f = (f0 + f1) * 0.5;
    Uint8 r = (Uint8)(tr + (br - tr) * f), g = (Uint8)(tg + (bg - tg) * f),
          b = (Uint8)(tb + (bb - tb) * f);
    boxRGBA(F.s, 0, (int)(f0 * h), F.s->w - 1, (int)(f1 * h), r, g, b, fa(a));
  }
}

// Slanted light shafts from the surface, slowly breathing.
static void god_rays(int count, double base_x, double spread, double r, double g, double b,
                     double strength) {
  for (int ray = 0; ray < count; ray++) {
    double f = count > 1 ? (double)ray / (count - 1) : 0.5;
    double sway = sin(F.t * 0.11 + ray * 1.7) * 14.0 * F.u;
    double x0 = base_x + f * spread + sway;
    double w0 = (6.0 + frnd(ray, 11) * 10.0) * F.u;
    double w1 = w0 * (3.2 + frnd(ray, 12) * 2.0);
    double lean = (40.0 + frnd(ray, 13) * 60.0) * F.u;
    double breathe = 0.6 + 0.4 * sin(F.t * 0.23 + ray * 2.3);
    Uint8 a = fa(strength * breathe);
    double xs[4] = {x0 - w0, x0 + w0, x0 + lean + w1, x0 + lean - w1};
    double ys[4] = {0, 0, F.s->h * 0.85, F.s->h * 0.85};
    SDL_Vertex v[4];
    for (int i = 0; i < 4; i++) {
      v[i].position = {(float)xs[i], (float)ys[i]};
      v[i].color = {(float)(r / 255.0), (float)(g / 255.0), (float)(b / 255.0),
                    (float)(a / 255.0 * (i < 2 ? 1.0 : 0.15))};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(F.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(F.s->renderer, NULL, v, 4, idx, 6);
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

// A kelp ribbon: segments swaying with a travelling wave, blades off each joint.
static void kelp(double x, double base_y, double height, double width, double phase_off,
                 double r, double g, double b, double a) {
  int segs = 14;
  double px = x, py = base_y;
  for (int i = 1; i <= segs; i++) {
    double f = (double)i / segs;
    double sway = sin(F.t * 0.5 + phase_off + f * 2.6) * f * f * 26.0 * F.u;
    double nx = x + sway, ny = base_y - f * height;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                  (int)(width * (1.0 - f * 0.6) + 1), (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
    if (i % 2 == 0 && i < segs) {
      double side = (i % 4 == 0) ? 1.0 : -1.0;
      double bl = (10.0 + frnd(i, (int)(x)) * 8.0) * F.u * (1.0 - f * 0.4);
      filledTrigonRGBA(F.s, (int)nx, (int)ny,
                       (int)(nx + side * bl), (int)(ny - bl * 0.35 + sin(F.t * 0.7 + i) * 2.0 * F.u),
                       (int)(nx + side * bl * 0.3), (int)(ny + 3.0 * F.u),
                       (Uint8)(r * 0.85), (Uint8)(g * 0.95), (Uint8)(b * 0.8), fa(a * 0.9));
    }
    px = nx; py = ny;
  }
}

// A fish: the whole body rotates with `pitch` — tail, fins and eye ride the
// same axis, so a leaping or striking fish stays in one piece. dir = +1 swims
// right. Shaded: dark back, pale belly, a flank sheen, forked beating tail,
// dorsal and pectoral fins, gill line, dark eye with a glint.
static void fish(double x, double y, double len, double dir, double pitch, double tail_beat,
                 double r, double g, double b, double a, bool eye) {
  double hgt = len * 0.32;
  double cp = cos(pitch), sp = sin(pitch);
  // Body-local (along, across) -> screen. `along` grows toward the head.
  #define FP(ox, oy) (x + dir * (ox) * cp - (oy) * sp), (y + dir * (ox) * sp + (oy) * cp)
  double flap = sin(tail_beat) * hgt * 0.5;
  double beat2 = sin(tail_beat - 0.9) * hgt * 0.22;
  Uint8 fr = (Uint8)r, fg = (Uint8)g, fb = (Uint8)b;
  Uint8 dr = (Uint8)(r * 0.72), dg = (Uint8)(g * 0.72), db = (Uint8)(b * 0.74);
  Uint8 lr = (Uint8)(r + (255 - r) * 0.35), lg = (Uint8)(g + (255 - g) * 0.35),
        lb = (Uint8)(b + (255 - b) * 0.35);
  // Forked tail: two lobes sweeping from the caudal peduncle, beating.
  filledTrigonRGBA(F.s, (int)FP(-len * 0.42, beat2 * 0.3),
                   (int)FP(-len * 0.74, -hgt * 0.62 + flap),
                   (int)FP(-len * 0.56, flap * 0.4), dr, dg, db, fa(a * 0.9));
  filledTrigonRGBA(F.s, (int)FP(-len * 0.42, beat2 * 0.3),
                   (int)FP(-len * 0.74, hgt * 0.62 + flap),
                   (int)FP(-len * 0.56, flap * 0.4), dr, dg, db, fa(a * 0.9));
  // Dorsal fin, swept back.
  filledTrigonRGBA(F.s, (int)FP(len * 0.12, -hgt * 0.34),
                   (int)FP(-len * 0.16, -hgt * 0.38),
                   (int)FP(-len * 0.24, -hgt * 0.95 + beat2), dr, dg, db, fa(a * 0.9));
  // Anal fin, small, mirrored below.
  filledTrigonRGBA(F.s, (int)FP(-len * 0.14, hgt * 0.32),
                   (int)FP(-len * 0.3, hgt * 0.34),
                   (int)FP(-len * 0.32, hgt * 0.7 + beat2), dr, dg, db, fa(a * 0.8));
  // Body: three stacked ellipses — dark back, mid flank, pale belly — clipped
  // by drawing largest first so the silhouette stays one smooth curve.
  filledEllipseRGBA(F.s, (int)FP(0, 0), (int)(len * 0.5), (int)(hgt * 0.5), dr, dg, db, fa(a));
  filledEllipseRGBA(F.s, (int)FP(len * 0.01, hgt * 0.08), (int)(len * 0.47), (int)(hgt * 0.42),
                    fr, fg, fb, fa(a));
  filledEllipseRGBA(F.s, (int)FP(len * 0.02, hgt * 0.2), (int)(len * 0.4), (int)(hgt * 0.26),
                    lr, lg, lb, fa(a * 0.8));
  // Flank sheen: a bright lateral line catching the light.
  lineRGBA(F.s, (int)FP(-len * 0.34, -hgt * 0.02), (int)FP(len * 0.3, -hgt * 0.06),
           (Uint8)(r + (255 - r) * 0.55), (Uint8)(g + (255 - g) * 0.55),
           (Uint8)(b + (255 - b) * 0.55), fa(a * 0.5));
  // Pectoral fin, paddling gently behind the gill.
  double paddle = sin(tail_beat * 0.7) * hgt * 0.12;
  filledTrigonRGBA(F.s, (int)FP(len * 0.14, hgt * 0.1),
                   (int)FP(-len * 0.02, hgt * 0.5 + paddle),
                   (int)FP(len * 0.02, hgt * 0.16), dr, dg, db, fa(a * 0.85));
  // Gill line.
  lineRGBA(F.s, (int)FP(len * 0.22, -hgt * 0.24), (int)FP(len * 0.18, hgt * 0.24),
           dr, dg, db, fa(a * 0.6));
  if (eye) {
    int er = len > 24.0 * F.u ? (int)(1.6 * F.u) : 1;
    if (er < 1) er = 1;
    filledCircleRGBA(F.s, (int)FP(len * 0.34, -hgt * 0.12), er, 18, 22, 28, fa(a * 0.9));
    pixelRGBA(F.s, (int)FP(len * 0.35, -hgt * 0.16), 225, 232, 240, fa(a * 0.9));
  }
  #undef FP
}

// A slow shark: long torso, high dorsal, crescent tail. Countershaded — dark
// steel back over a pale belly with a soft waterline between — gill slits,
// a second dorsal and anal fin, a black eye. Menace, but a real animal.
static void shark(double x, double y, double len, double dir, double beat, double shade,
                  double a) {
  double hgt = len * 0.22;
  double flap = sin(beat) * hgt * 0.7;
  double tx = x - dir * len * 0.55;
  Uint8 br = (Uint8)shade, bg = (Uint8)(shade + 4), bb = (Uint8)(shade + 8);
  Uint8 vr = (Uint8)(shade + 46), vg = (Uint8)(shade + 50), vb = (Uint8)(shade + 52);
  // Crescent tail: upper lobe long, lower short.
  filledTrigonRGBA(F.s, (int)tx, (int)y,
                   (int)(tx - dir * len * 0.22), (int)(y - hgt * 1.3 + flap),
                   (int)(tx - dir * len * 0.08), (int)(y + flap * 0.3), br, bg, bb, fa(a));
  filledTrigonRGBA(F.s, (int)tx, (int)y,
                   (int)(tx - dir * len * 0.14), (int)(y + hgt * 0.7 + flap),
                   (int)(tx - dir * len * 0.04), (int)(y + flap * 0.3), br, bg, bb, fa(a));
  // Second dorsal + anal fin, small, far back — the real shark silhouette.
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.3), (int)(y - hgt * 0.32),
                   (int)(x - dir * len * 0.2), (int)(y - hgt * 0.32),
                   (int)(x - dir * len * 0.31), (int)(y - hgt * 0.75), br, bg, bb, fa(a));
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.3), (int)(y + hgt * 0.3),
                   (int)(x - dir * len * 0.22), (int)(y + hgt * 0.3),
                   (int)(x - dir * len * 0.3), (int)(y + hgt * 0.65), br, bg, bb, fa(a));
  // Torso: dark back, pale belly, the countershade waterline along the flank.
  filledEllipseRGBA(F.s, (int)x, (int)y, (int)(len * 0.5), (int)(hgt * 0.5), br, bg, bb, fa(a));
  filledEllipseRGBA(F.s, (int)(x + dir * len * 0.02), (int)(y + hgt * 0.18),
                    (int)(len * 0.44), (int)(hgt * 0.3), vr, vg, vb, fa(a * 0.9));
  lineRGBA(F.s, (int)(x - dir * len * 0.42), (int)(y + hgt * 0.04),
           (int)(x + dir * len * 0.4), (int)(y + hgt * 0.02),
           (Uint8)(shade + 26), (Uint8)(shade + 30), (Uint8)(shade + 34), fa(a * 0.5));
  // Snout, countershaded too.
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.42), (int)(y - hgt * 0.2),
                   (int)(x + dir * len * 0.62), (int)(y + hgt * 0.05),
                   (int)(x + dir * len * 0.42), (int)(y + hgt * 0.25), br, bg, bb, fa(a));
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.44), (int)(y + hgt * 0.08),
                   (int)(x + dir * len * 0.6), (int)(y + hgt * 0.06),
                   (int)(x + dir * len * 0.44), (int)(y + hgt * 0.22), vr, vg, vb, fa(a * 0.8));
  // Mouth line under the snout.
  lineRGBA(F.s, (int)(x + dir * len * 0.46), (int)(y + hgt * 0.18),
           (int)(x + dir * len * 0.58), (int)(y + hgt * 0.1),
           (Uint8)(shade > 10 ? shade - 10 : 0), (Uint8)(shade > 6 ? shade - 6 : 0),
           (Uint8)shade, fa(a * 0.8));
  // Gill slits: five short arcs behind the head.
  for (int gill = 0; gill < 5; gill++) {
    double gx = x + dir * len * (0.24 - gill * 0.035);
    lineRGBA(F.s, (int)gx, (int)(y - hgt * 0.22), (int)(gx - dir * len * 0.012),
             (int)(y + hgt * 0.2), (Uint8)(shade > 12 ? shade - 12 : 0),
             (Uint8)(shade > 8 ? shade - 8 : 0), (Uint8)(shade > 4 ? shade - 4 : 0),
             fa(a * 0.6));
  }
  // Dorsal: the signature, with a lit leading edge.
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.05), (int)(y - hgt * 0.4),
                   (int)(x + dir * len * 0.16), (int)(y - hgt * 0.4),
                   (int)(x - dir * len * 0.14), (int)(y - hgt * 1.5), br, bg, bb, fa(a));
  lineRGBA(F.s, (int)(x + dir * len * 0.16), (int)(y - hgt * 0.4),
           (int)(x - dir * len * 0.14), (int)(y - hgt * 1.5),
           (Uint8)(shade + 22), (Uint8)(shade + 26), (Uint8)(shade + 30), fa(a * 0.5));
  // Pectoral, long and swept.
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.1), (int)(y + hgt * 0.3),
                   (int)(x - dir * len * 0.12), (int)(y + hgt * 1.1),
                   (int)(x - dir * len * 0.05), (int)(y + hgt * 0.3),
                   (Uint8)(shade > 2 ? shade - 2 : 0), (Uint8)(shade + 2), (Uint8)(shade + 6),
                   fa(a));
  // The eye: small, black, dead calm.
  filledCircleRGBA(F.s, (int)(x + dir * len * 0.44), (int)(y - hgt * 0.06),
                   len > 100.0 * F.u ? 2 : 1, 6, 8, 10, fa(a * 0.95));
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

// Depth fog: the bottom of the column sinks into darkness, so scenes read as
// deep water instead of a flat painted tank. Two soft bands, cheap.
static void depth_fog(double r, double g, double b, double a) {
  int h = F.s->h;
  boxRGBA(F.s, 0, (int)(h * 0.62), F.s->w - 1, (int)(h * 0.82), (Uint8)r, (Uint8)g, (Uint8)b,
          fa(a * 0.5));
  boxRGBA(F.s, 0, (int)(h * 0.82), F.s->w - 1, h - 1, (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
}

// The surface far above: a wavering bright line with light pooling under it.
// Gives every open-water scene a "somewhere up there is the sun" ceiling.
static void surface_shimmer(double r, double g, double b, double strength) {
  double y0 = F.s->h * 0.035;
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

// Sandy floor with ripple marks.
static void sand_floor(double floor_y, double r, double g, double b, double a) {
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
  for (int ripple = 0; ripple < 9; ripple++) {
    double ry = floor_y + (ripple + 1) * (F.s->h - floor_y) / 10.0;
    double off = sin(F.t * 0.07 + ripple) * 6.0 * F.u;
    for (int seg = 0; seg < 6; seg++) {
      double rx = (seg + frnd(ripple * 6 + seg, 41) * 0.6) * F.s->w / 6.0 + off;
      ellipseRGBA(F.s, (int)rx, (int)ry, (int)(22.0 * F.u), (int)(2.5 * F.u),
                  (Uint8)(r * 1.25), (Uint8)(g * 1.25), (Uint8)(b * 1.2), fa(a * 0.35));
    }
  }
}

// Kind 0: the kelp forest. Green-gold light through tall swaying ribbons,
// a small school of silver fish threading between the stalks.
static void fish_kelp_forest(void) {
  water(14, 42, 38, 4, 14, 12, 0.96);
  surface_shimmer(180, 210, 150, 0.25);
  god_rays(5, F.s->w * 0.15, F.s->w * 0.6, 150, 190, 120, 0.10);
  // Back kelp, dim.
  for (int i = 0; i < 7; i++) {
    double x = (i + 0.3 + frnd(i, 51) * 0.5) * F.s->w / 7.0;
    kelp(x, F.s->h + 4, F.s->h * (0.75 + frnd(i, 52) * 0.25), 3.0 * F.u, i * 1.3,
         22, 52, 34, 0.55);
  }
  // The school: silver fish on a shared sine path.
  for (int i = 0; i < 9; i++) {
    double f = fmod(F.t * 0.03 + i * 0.045, 1.3) - 0.15;
    double fx = f * F.s->w;
    double fy = F.s->h * (0.38 + 0.1 * sin(f * 5.0 + i * 0.7));
    fish(fx, fy, (16.0 + frnd(i, 53) * 8.0) * F.u, 1, 0.0, F.t * 6.0 + i,
         168, 186, 190, 0.8, true);
  }
  // Front kelp, bright.
  for (int i = 0; i < 5; i++) {
    double x = (i + 0.6 + frnd(i, 54) * 0.4) * F.s->w / 5.0;
    kelp(x, F.s->h + 4, F.s->h * (0.9 + frnd(i, 55) * 0.15), 4.5 * F.u, i * 2.1 + 3.0,
         38, 84, 46, 0.85);
  }
  particulate(50, 180, 200, 160, 0.35);
}

// Kind 1: the sardine run. A vast bait ball wheeling in the blue, turning as
// one body, a dark tuna shadow cutting the edge of the frame.
static void fish_sardine_run(void) {
  water(10, 34, 62, 3, 10, 26, 0.96);
  surface_shimmer(150, 195, 230, 0.28);
  god_rays(4, F.s->w * 0.3, F.s->w * 0.5, 120, 170, 210, 0.08);
  double cx = F.s->w * 0.5, cy = F.s->h * 0.45;
  double spin = F.t * 0.35;
  for (int i = 0; i < 120; i++) {
    double rr = (0.25 + frnd(i, 61) * 0.75);
    double ang = frnd(i, 62) * SCENE_TAU + spin * (0.7 + rr * 0.5);
    double rx = rr * F.s->w * 0.22, ry = rr * F.s->h * 0.18;
    double fx = cx + cos(ang) * rx, fy = cy + sin(ang) * ry;
    double dir = cos(ang + SCENE_PI / 2.0) > 0 ? 1 : -1;
    double glint = 0.5 + 0.5 * sin(ang * 3.0 + F.t * 2.0);
    fish(fx, fy, (7.0 + frnd(i, 63) * 4.0) * F.u, dir, 0.0, F.t * 8.0 + i,
         140 + glint * 70, 160 + glint * 60, 180 + glint * 50, 0.55 + glint * 0.3, false);
  }
  // The tuna: a fast dark shape passing the near edge.
  double tf = fmod(F.t * 0.06, 1.6) - 0.3;
  shark(tf * F.s->w, F.s->h * 0.82, 90.0 * F.u, 1, F.t * 3.0, 16, 0.85);
  depth_fog(2, 6, 16, 0.35);
  particulate(40, 150, 180, 210, 0.3);
}

// Kind 2: the hunting pack. Barracuda in loose echelon, silver blades in
// dark water, one breaking formation to strike at a scatter of fry.
static void fish_barracuda_pack(void) {
  water(12, 32, 48, 3, 9, 18, 0.97);
  god_rays(3, F.s->w * 0.5, F.s->w * 0.4, 120, 160, 190, 0.08);
  // Fry scatter, nervous.
  for (int i = 0; i < 16; i++) {
    double jx = sin(F.t * 3.0 + i * 2.7) * 6.0 * F.u;
    double fx = F.s->w * (0.72 + frnd(i, 71) * 0.2) + jx;
    double fy = F.s->h * (0.25 + frnd(i, 72) * 0.2);
    fish(fx, fy, 6.0 * F.u, -1, 0.0, F.t * 10.0 + i, 170, 185, 195, 0.6, false);
  }
  // The pack: long thin bodies, steady beat.
  for (int i = 0; i < 5; i++) {
    double f = fmod(F.t * 0.045 + i * 0.09, 1.4) - 0.2;
    double fx = f * F.s->w;
    double fy = F.s->h * (0.5 + i * 0.07) + sin(F.t * 0.8 + i) * 8.0 * F.u;
    double len = (56.0 + frnd(i, 73) * 16.0) * F.u;
    fish(fx, fy, len, 1, 0.0, F.t * 4.5 + i * 1.1, 168, 186, 200, 0.95, true);
    // Pale flank stripe.
    lineRGBA(F.s, (int)(fx - len * 0.4), (int)fy, (int)(fx + len * 0.4), (int)fy,
             225, 235, 245, fa(0.6));
  }
  // The striker: one full pass, entering off the left edge low and leaving
  // off the right edge high, angled up toward the fry. The wrap happens far
  // off screen, so it never teleports in view.
  double sf = fmod(F.t * 0.09, 1.0);
  double sx = F.s->w * (-0.15 + sf * 1.3), sy = F.s->h * (0.78 - sf * 0.5);
  fish(sx, sy, 52.0 * F.u, 1, -0.38, F.t * 9.0, 150, 168, 180, 0.9, true);
  depth_fog(2, 6, 12, 0.35);
  particulate(30, 140, 160, 180, 0.25);
}

// Kind 3: the reef at night. Moonlight on the coral: branching staghorn,
// brain-coral domes with maze grooves, sea fans, anemone tendrils, a moray
// ribbon threading out of a crevice, cleaner-shrimp lights blinking.
static void fish_reef_night(void) {
  water(8, 18, 32, 2, 5, 12, 0.97);
  // A faint moon shaft down onto the reef — the night diver's torch beam.
  god_rays(2, F.s->w * 0.3, F.s->w * 0.3, 120, 160, 200, 0.07);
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
      // Moonlit crown on each lobe.
      filledEllipseRGBA(F.s, (int)(lx - cr * 0.08), (int)(ly - cr * 0.22),
                        (int)(cr * 0.32), (int)(cr * 0.16), 52, 62, 86, fa(0.55));
      // Brain-coral grooves: short wandering lines over the dome.
      for (int groove = 0; groove < 3; groove++) {
        double gx = lx + (frnd(i * 12 + lobe * 3 + groove, 89) - 0.5) * cr * 0.6;
        double gy = ly + (frnd(i * 12 + lobe * 3 + groove, 90) - 0.5) * cr * 0.4;
        lineRGBA(F.s, (int)(gx - cr * 0.14), (int)gy,
                 (int)(gx + cr * 0.14), (int)(gy + cr * 0.06), 22, 26, 40, fa(0.7));
      }
    }
    // Staghorn branches rising from every other head, pale tips.
    if (i % 2 == 0) {
      for (int branch = 0; branch < 4; branch++) {
        double bx = cx + (branch - 1.5) * cr * 0.3;
        double bh = (18.0 + frnd(i * 4 + branch, 92) * 16.0) * F.u;
        double sway = sin(F.t * 0.4 + branch + i) * 1.5 * F.u;
        lineRGBA(F.s, (int)bx, (int)(cy - cr * 0.4), (int)(bx + sway),
                 (int)(cy - cr * 0.4 - bh), 58, 66, 92, fa(0.85));
        lineRGBA(F.s, (int)(bx + sway * 0.5), (int)(cy - cr * 0.4 - bh * 0.55),
                 (int)(bx + sway + cr * 0.16), (int)(cy - cr * 0.4 - bh * 0.8),
                 58, 66, 92, fa(0.8));
        pixelRGBA(F.s, (int)(bx + sway), (int)(cy - cr * 0.4 - bh), 150, 170, 210, fa(0.8));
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
  boxRGBA(F.s, 0, (int)floor_y + (int)(14.0 * F.u), F.s->w - 1, F.s->h - 1, 10, 12, 20, fa(0.95));
  // The moray: a thick patterned ribbon emerging from a crevice, head weaving,
  // jaw slightly open, a pale dorsal edge catching the moonlight.
  double mx = F.s->w * 0.32, my = floor_y + 6.0 * F.u;
  double px = mx, py = my;
  double hx = mx, hy = my, hpx = mx, hpy = my;
  for (int seg = 1; seg <= 12; seg++) {
    double f = seg / 12.0;
    double nx = mx + f * 70.0 * F.u + sin(F.t * 0.9 + f * 3.0) * 8.0 * F.u;
    double ny = my - f * 46.0 * F.u + sin(F.t * 0.7 + f * 4.0) * 5.0 * F.u;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny, (int)(7.0 * F.u * (1.0 - f * 0.5) + 1),
                  66, 74, 56, fa(0.9));
    // Mottling: dark blotches along the body.
    if (seg % 2 == 0)
      filledCircleRGBA(F.s, (int)((px + nx) * 0.5), (int)((py + ny) * 0.5),
                       (int)(2.0 * F.u), 44, 50, 38, fa(0.7));
    // Dorsal light edge.
    lineRGBA(F.s, (int)(px - 1.0), (int)(py - 3.0 * F.u * (1.0 - f * 0.5)),
             (int)(nx - 1.0), (int)(ny - 3.0 * F.u * (1.0 - f * 0.5)), 96, 106, 82, fa(0.4));
    hpx = px; hpy = py; hx = nx; hy = ny;
    px = nx; py = ny;
  }
  // Head: a wedge along the last segment's direction, with jaw and eye.
  {
    double dx = hx - hpx, dy = hy - hpy;
    double dl = sqrt(dx * dx + dy * dy);
    if (dl < 1.0) dl = 1.0;
    dx /= dl; dy /= dl;
    double snout_x = hx + dx * 10.0 * F.u, snout_y = hy + dy * 10.0 * F.u;
    filledTrigonRGBA(F.s, (int)(hx - dy * 4.0 * F.u), (int)(hy + dx * 4.0 * F.u),
                     (int)(hx + dy * 4.0 * F.u), (int)(hy - dx * 4.0 * F.u),
                     (int)snout_x, (int)snout_y, 74, 82, 62, fa(0.95));
    // The open jaw: a dark notch under the snout.
    double gape = 0.5 + 0.5 * sin(F.t * 0.8);
    lineRGBA(F.s, (int)(hx + dx * 4.0 * F.u + dy * 1.0 * F.u),
             (int)(hy + dy * 4.0 * F.u - dx * 1.0 * F.u),
             (int)(snout_x + dy * (1.0 + gape * 2.0) * F.u),
             (int)(snout_y - dx * (1.0 + gape * 2.0) * F.u), 20, 24, 16, fa(0.9));
    filledCircleRGBA(F.s, (int)(hx + dx * 3.0 * F.u - dy * 2.0 * F.u),
                     (int)(hy + dy * 3.0 * F.u + dx * 2.0 * F.u), (int)(1.4 * F.u),
                     16, 18, 12, fa(0.95));
    pixelRGBA(F.s, (int)(hx + dx * 3.5 * F.u - dy * 2.5 * F.u),
              (int)(hy + dy * 3.5 * F.u + dx * 2.5 * F.u), 220, 230, 190, fa(0.9));
  }
  // Anemone tendrils on the right.
  for (int i = 0; i < 12; i++) {
    double ax = F.s->w * 0.78 + (frnd(i, 88) - 0.5) * 30.0 * F.u;
    double ay = floor_y + 8.0 * F.u;
    double sway = sin(F.t * 0.8 + i * 0.9) * 6.0 * F.u;
    lineRGBA(F.s, (int)ax, (int)ay, (int)(ax + sway), (int)(ay - (16.0 + frnd(i, 89) * 12.0) * F.u),
             90, 60, 96, fa(0.7));
    pixelRGBA(F.s, (int)(ax + sway), (int)(ay - (16.0 + frnd(i, 89) * 12.0) * F.u),
              190, 140, 200, fa(0.6));
  }
  particulate(35, 120, 150, 170, 0.25);
}

// Kind 4: the jellyfish drift. Cold violet water, a bloom of translucent
// bells pulsing upward, long trailing tentacles. Beautiful and indifferent.
static void fish_jelly_drift(void) {
  water(12, 10, 30, 3, 2, 10, 0.97);
  depth_fog(2, 1, 8, 0.35);
  for (int j = 0; j < 6; j++) {
    double jx = F.s->w * (0.12 + frnd(j, 91) * 0.76);
    double rise = fmod(F.t * (0.02 + frnd(j, 92) * 0.02) + frnd(j, 93), 1.2);
    double jy = F.s->h * (1.1 - rise);
    double size = (16.0 + frnd(j, 94) * 16.0) * F.u;
    double pulse = 0.8 + 0.2 * sin(F.t * 1.4 + j * 1.9);
    double hue = frnd(j, 95);
    Uint8 r = (Uint8)(150 + hue * 60), g = (Uint8)(110 + hue * 40), b = (Uint8)(200 + hue * 40);
    filledEllipseRGBA(F.s, (int)jx, (int)jy, (int)(size * pulse), (int)(size * 0.7 / pulse),
                      r, g, b, fa(0.28));
    ellipseRGBA(F.s, (int)jx, (int)jy, (int)(size * pulse), (int)(size * 0.7 / pulse),
                r + 40, g + 40, b + 30, fa(0.5));
    filledEllipseRGBA(F.s, (int)jx, (int)(jy - size * 0.12), (int)(size * 0.45 * pulse),
                      (int)(size * 0.28), r + 60, g + 60, b + 40, fa(0.35));
    const Uint8 bell_color[3] = {r, g, b};
    weapon_glow(F.s, jx, jy, size * 0.5, bell_color, 30.0 * F.fade);
    for (int tent = 0; tent < 5; tent++) {
      double tf = tent / 4.0 - 0.5;
      double bx = jx + tf * size * 1.3 * pulse;
      double px2 = bx, py2 = jy + size * 0.4;
      for (int seg = 1; seg <= 6; seg++) {
        double nx = bx + sin(F.t * 0.9 + j + tent * 1.3 + seg * 0.6) * size * 0.14 * seg / 2.0;
        double ny = py2 + size * 0.32;
        lineRGBA(F.s, (int)px2, (int)py2, (int)nx, (int)ny, r, g, b, fa(0.4 - seg * 0.05));
        px2 = nx; py2 = ny;
      }
    }
  }
  particulate(45, 150, 140, 200, 0.3);
}

// Kind 5: the abyss. Near-black water, a lure: one anglerfish light drifting
// in the dark, its faint halo the only thing visible, marine snow falling.
static void fish_abyss_lure(void) {
  water(3, 4, 8, 0, 0, 2, 0.99);
  particulate(70, 140, 150, 165, 0.3);
  // The lure wanders slowly, blinking on its own schedule.
  double lx = F.s->w * (0.5 + 0.22 * sin(F.t * 0.07) + 0.08 * sin(F.t * 0.23));
  double ly = F.s->h * (0.45 + 0.12 * sin(F.t * 0.11 + 2.0));
  double blink = smooth_step(0.3, 0.5, fmod(F.t * 0.13, 1.0)) *
                 (1.0 - smooth_step(0.8, 1.0, fmod(F.t * 0.13, 1.0)));
  if (blink > 0.01) {
    weapon_glow(F.s, lx, ly, 10.0 * F.u, (const Uint8[]){170, 210, 230}, 60.0 * blink * F.fade);
    filledCircleRGBA(F.s, (int)lx, (int)ly, (int)(1.5 * F.u), 220, 240, 250, fa(0.95 * blink));
    // The faintest suggestion of a jaw below the light.
    double jaw = 14.0 * F.u;
    ellipseRGBA(F.s, (int)(lx + jaw * 0.4), (int)(ly + jaw * 0.9), (int)(jaw * 1.2),
                (int)(jaw * 0.6), 30, 36, 44, fa(0.35 * blink));
    for (int tooth = 0; tooth < 5; tooth++) {
      double tx = lx + jaw * (0.1 + tooth * 0.25);
      lineRGBA(F.s, (int)tx, (int)(ly + jaw * 0.6), (int)(tx + 1.0 * F.u),
               (int)(ly + jaw * 0.9), 90, 100, 110, fa(0.4 * blink));
    }
  }
  // A second, far lure, barely there.
  double l2x = F.s->w * 0.82, l2y = F.s->h * 0.7;
  double b2 = 0.5 + 0.5 * sin(F.t * 0.4 + 3.0);
  pixelRGBA(F.s, (int)l2x, (int)l2y, 150, 190, 210, fa(0.35 * b2));
}

// Kind 6: the shark pass. Open blue-grey water, a great silhouette crossing
// the whole frame in slow silence, remoras keeping station beneath.
static void fish_shark_pass(void) {
  water(16, 26, 38, 4, 8, 14, 0.96);
  surface_shimmer(160, 190, 210, 0.22);
  god_rays(4, F.s->w * 0.2, F.s->w * 0.6, 130, 160, 180, 0.06);
  double f = fmod(F.t * 0.025, 1.5) - 0.25;
  double sx = f * F.s->w, sy = F.s->h * 0.45 + sin(F.t * 0.3) * 10.0 * F.u;
  double len = 200.0 * F.u;
  shark(sx, sy, len, 1, F.t * 1.6, 22, 0.92);
  // Remoras.
  for (int i = 0; i < 3; i++) {
    fish(sx - len * (0.1 + i * 0.15), sy + len * 0.14 + i * 3.0 * F.u, 16.0 * F.u, 1, 0.0,
         F.t * 5.0 + i, 40, 46, 54, 0.8, false);
  }
  depth_fog(3, 6, 10, 0.35);
  particulate(40, 150, 170, 190, 0.25);
}

// Kind 7: the tide pool. Shallow sunlit water over sand, anemones and a
// sculpin resting on the bottom, surface caustics rippling overhead.
static void fish_tide_pool(void) {
  water(30, 66, 70, 14, 34, 38, 0.9);
  double floor_y = F.s->h * 0.72;
  sand_floor(floor_y, 96, 84, 60, 0.9);
  // Caustic web: bright wavering lines near the surface.
  for (int i = 0; i < 10; i++) {
    double y0 = F.s->h * 0.06 + i * F.s->h * 0.02;
    for (int seg = 0; seg < 8; seg++) {
      double x0 = seg * F.s->w / 8.0;
      double wob = sin(F.t * 1.1 + i * 1.7 + seg * 0.9) * 8.0 * F.u;
      lineRGBA(F.s, (int)x0, (int)(y0 + wob), (int)(x0 + F.s->w / 8.0),
               (int)(y0 + sin(F.t * 1.1 + i * 1.7 + (seg + 1) * 0.9) * 8.0 * F.u),
               180, 220, 215, fa(0.18));
    }
  }
  // Anemones.
  for (int a = 0; a < 3; a++) {
    double ax = F.s->w * (0.2 + a * 0.3), ay = floor_y + 8.0 * F.u;
    for (int i = 0; i < 14; i++) {
      double ang = -SCENE_PI / 2.0 + (i / 13.0 - 0.5) * 2.2;
      double sway = sin(F.t * 0.9 + i + a * 2.0) * 0.12;
      double len = (14.0 + frnd(a * 14 + i, 101) * 10.0) * F.u;
      lineRGBA(F.s, (int)ax, (int)ay, (int)(ax + cos(ang + sway) * len),
               (int)(ay + sin(ang + sway) * len), 150, 90, 110, fa(0.75));
      pixelRGBA(F.s, (int)(ax + cos(ang + sway) * len), (int)(ay + sin(ang + sway) * len),
                220, 170, 190, fa(0.7));
    }
  }
  // The sculpin: mottled, resting, fins spread, gill breathing.
  double sx = F.s->w * 0.55, sy = floor_y + 16.0 * F.u;
  double breathe = 1.0 + 0.04 * sin(F.t * 1.8);
  filledEllipseRGBA(F.s, (int)sx, (int)sy, (int)(26.0 * F.u), (int)(9.0 * F.u * breathe),
                    84, 74, 56, fa(0.95));
  filledEllipseRGBA(F.s, (int)(sx + 20.0 * F.u), (int)(sy - 2.0 * F.u), (int)(10.0 * F.u),
                    (int)(7.0 * F.u), 92, 82, 62, fa(0.95));
  for (int spot = 0; spot < 6; spot++) {
    pixelRGBA(F.s, (int)(sx + (frnd(spot, 102) - 0.5) * 40.0 * F.u),
              (int)(sy + (frnd(spot, 103) - 0.5) * 10.0 * F.u), 56, 48, 36, fa(0.8));
  }
  filledTrigonRGBA(F.s, (int)(sx - 6.0 * F.u), (int)(sy + 4.0 * F.u),
                   (int)(sx - 20.0 * F.u), (int)(sy + 12.0 * F.u),
                   (int)(sx + 2.0 * F.u), (int)(sy + 6.0 * F.u), 76, 66, 50, fa(0.85));
  pixelRGBA(F.s, (int)(sx + 24.0 * F.u), (int)(sy - 4.0 * F.u), 200, 190, 150, fa(0.9));
  bubbles(F.s->w * 0.15, floor_y, 6, 10.0 * F.u, 0.5);
}

// Kind 8: the salmon run. Cold river-green water under a bright surface,
// boulders on the riverbed, strong red-flanked fish holding station against
// the current, and every so often one leaping the full width of the frame.
static void fish_salmon_run(void) {
  water(18, 44, 40, 6, 18, 18, 0.95);
  surface_shimmer(170, 215, 195, 0.30);
  god_rays(4, F.s->w * 0.2, F.s->w * 0.55, 150, 200, 170, 0.07);
  // The riverbed: rounded boulders in the gloom, a few catching the light.
  double floor_y = F.s->h * 0.88;
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, 14, 24, 22, fa(0.9));
  for (int i = 0; i < 8; i++) {
    double bx = (i + 0.2 + frnd(i, 110) * 0.6) * F.s->w / 8.0;
    double br = (14.0 + frnd(i, 119) * 20.0) * F.u;
    double by = floor_y + 4.0 * F.u;
    filledEllipseRGBA(F.s, (int)bx, (int)by, (int)br, (int)(br * 0.6), 26, 38, 34, fa(0.9));
    ellipseRGBA(F.s, (int)bx, (int)(by - br * 0.12), (int)(br * 0.8), (int)(br * 0.4),
                48, 66, 58, fa(0.5));
  }
  // Current streaks.
  for (int i = 0; i < 14; i++) {
    double y = frnd(i, 111) * F.s->h;
    double x = fmod(frnd(i, 112) * F.s->w - F.t * 60.0 * F.u, (double)F.s->w);
    if (x < 0) x += F.s->w;
    lineRGBA(F.s, (int)x, (int)y, (int)(x + (30.0 + frnd(i, 113) * 40.0) * F.u), (int)y,
             120, 170, 160, fa(0.2));
  }
  // The run: fish facing left, holding against the flow, flexing. Spawning
  // colours — dark olive backs over red flanks — with a pale belly.
  for (int i = 0; i < 10; i++) {
    double depth = frnd(i, 117);
    double fx = F.s->w * (0.15 + frnd(i, 114) * 0.7) + sin(F.t * 0.6 + i * 2.0) * 10.0 * F.u;
    double fy = F.s->h * (0.25 + frnd(i, 115) * 0.55);
    double flex = sin(F.t * 3.5 + i * 1.4) * 0.12;
    double len = (30.0 + frnd(i, 116) * 12.0) * F.u;
    double dim = 0.55 + depth * 0.45;
    fish(fx, fy, len, -1, flex, F.t * 5.0 + i, 118 * dim, 116 * dim, 104 * dim,
         0.55 + depth * 0.4, true);
    // Red spawning flank, riding the body axis.
    double cp = cos(flex), sp = sin(flex);
    lineRGBA(F.s, (int)(fx + len * 0.3 * cp), (int)(fy - len * 0.3 * sp + len * 0.04),
             (int)(fx - len * 0.32 * cp), (int)(fy + len * 0.32 * sp + len * 0.04),
             165, 74, 60, fa(0.45 * dim));
  }
  // The leaper: a full crossing, entering off the left edge and leaving off
  // the right, arcing through the upper water. The cycle wraps far off
  // screen — the fish never vanishes in view. Between passes it is simply
  // away, and the spray marks where it broke the surface.
  double lf = fmod(F.t * 0.09, 1.0);
  double lx = F.s->w * (-0.15 + lf * 1.3);
  double arc = sin(lf * SCENE_PI);
  double ly = F.s->h * 0.34 - arc * F.s->h * 0.2;
  double pitch = -0.55 + lf * 1.1;
  fish(lx, ly, 36.0 * F.u, 1, pitch, F.t * 10.0, 150, 120, 108, 0.95, true);
  // A little bubble wake trailing the leaper.
  for (int d = 0; d < 5; d++) {
    double wf = lf - d * 0.012;
    if (wf < 0.0 || wf > 1.0) continue;
    double wx = F.s->w * (-0.15 + wf * 1.3);
    double wy = F.s->h * 0.34 - sin(wf * SCENE_PI) * F.s->h * 0.2 + 6.0 * F.u;
    circleRGBA(F.s, (int)wx, (int)wy, 1 + (int)(F.u), 190, 220, 210,
               fa(0.35 * (1.0 - d / 5.0)));
  }
  // Spray where it enters and exits, eased in and out with the arc.
  double spray = 1.0 - smooth_step(0.0, 0.18, arc);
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
static void fish_whale_fall(void) {
  water(4, 6, 10, 1, 1, 3, 0.99);
  double floor_y = F.s->h * 0.78;
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, 12, 13, 16, fa(0.95));
  double cx = F.s->w * 0.5, cy = floor_y + 6.0 * F.u;
  // The submersible's light: a cold shaft from above, pooling on the floor.
  // (Vertex-gradient quad like god_rays — a big weapon_glow reads as hard discs.)
  {
    double x0 = cx - F.s->w * 0.1, x1 = cx + F.s->w * 0.1;
    double x2 = cx + F.s->w * 0.3, x3 = cx - F.s->w * 0.3;
    SDL_Vertex v[4];
    double xs[4] = {x0, x1, x2, x3};
    double ys[4] = {0, 0, floor_y + 10.0 * F.u, floor_y + 10.0 * F.u};
    for (int i = 0; i < 4; i++) {
      v[i].position = {(float)xs[i], (float)ys[i]};
      v[i].color = {70.0f / 255.0f, 85.0f / 255.0f, 100.0f / 255.0f,
                    (float)(fa(i < 2 ? 0.05 : 0.12) / 255.0)};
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
  double px = cx - F.s->w * 0.26, py = cy;
  for (int seg = 1; seg <= 18; seg++) {
    double f = seg / 18.0;
    double nx = cx - F.s->w * 0.26 + f * F.s->w * 0.56;
    double ny = cy - sin(f * SCENE_PI) * 12.0 * F.u;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny, (int)(2.4 * F.u),
                  150, 148, 138, fa(0.8));
    // The vertebra centrum: a small pale knob.
    filledCircleRGBA(F.s, (int)nx, (int)ny, (int)(2.6 * F.u), 168, 166, 154, fa(0.85));
    // Neural spine sticking up, shorter toward the tail.
    double spine_h = (7.0 + sin(f * SCENE_PI) * 7.0) * F.u;
    lineRGBA(F.s, (int)nx, (int)ny, (int)(nx + 1.5 * F.u), (int)(ny - spine_h),
             140, 138, 128, fa(0.7));
    // Ribs: curved arcs of three segments, sweeping down and inward.
    if (seg % 2 == 0 && seg > 2 && seg < 15) {
      double rib_len = (26.0 + sin(f * SCENE_PI) * 30.0) * F.u;
      for (int side = -1; side <= 1; side += 2) {
        double r1x = nx + side * rib_len * 0.3, r1y = ny + rib_len * 0.35;
        double r2x = nx + side * rib_len * 0.42, r2y = ny + rib_len * 0.7;
        double r3x = nx + side * rib_len * 0.3, r3y = ny + rib_len * 0.95;
        lineRGBA(F.s, (int)nx, (int)ny, (int)r1x, (int)r1y, 136, 134, 126, fa(0.7));
        lineRGBA(F.s, (int)r1x, (int)r1y, (int)r2x, (int)r2y, 136, 134, 126, fa(0.65));
        lineRGBA(F.s, (int)r2x, (int)r2y, (int)r3x, (int)r3y, 126, 124, 116, fa(0.55));
      }
    }
    px = nx; py = ny;
  }
  // Tail fluke bones: two small fans at the far end.
  for (int side = -1; side <= 1; side += 2) {
    for (int finger = 0; finger < 3; finger++) {
      double ang = side * (0.3 + finger * 0.25);
      lineRGBA(F.s, (int)px, (int)py,
               (int)(px + cos(ang) * 14.0 * F.u), (int)(py + sin(ang) * 14.0 * F.u * side),
               120, 118, 110, fa(0.5));
    }
  }
  // Skull: the long whale rostrum — a tapered flat snout, jaw line, eye socket.
  double skx = cx - F.s->w * 0.28;
  filledTrigonRGBA(F.s, (int)(skx - 46.0 * F.u), (int)(cy + 2.0 * F.u),
                   (int)(skx + 16.0 * F.u), (int)(cy - 10.0 * F.u),
                   (int)(skx + 16.0 * F.u), (int)(cy + 8.0 * F.u), 150, 148, 138, fa(0.85));
  filledEllipseRGBA(F.s, (int)(skx + 12.0 * F.u), (int)(cy - 2.0 * F.u),
                    (int)(16.0 * F.u), (int)(11.0 * F.u), 158, 156, 146, fa(0.85));
  // Jaw line and the dark eye socket.
  lineRGBA(F.s, (int)(skx - 44.0 * F.u), (int)(cy + 3.0 * F.u),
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
  // Hagfish: dark ribbons knotting at the ribs, pale slime hint at the knots.
  for (int h = 0; h < 4; h++) {
    double hx = cx + (frnd(h, 121) - 0.5) * F.s->w * 0.4;
    double hy = cy - 4.0 * F.u;
    double ppx = hx, ppy = hy;
    for (int seg = 1; seg <= 8; seg++) {
      double nx = hx + sin(F.t * 0.7 + h * 2.0 + seg * 0.9) * 10.0 * F.u;
      double ny = hy - seg * 3.0 * F.u + cos(F.t * 0.5 + h + seg) * 3.0 * F.u;
      thickLineRGBA(F.s, (int)ppx, (int)ppy, (int)nx, (int)ny, (int)(2.0 * F.u),
                    72, 64, 74, fa(0.8));
      ppx = nx; ppy = ny;
    }
    pixelRGBA(F.s, (int)ppx, (int)ppy, 150, 140, 150, fa(0.6));
  }
  // Bone-white snow, slower than usual.
  for (int i = 0; i < 50; i++) {
    double pxx = frnd(i, 122) * F.s->w;
    double pyy = fmod(frnd(i, 123) * F.s->h + F.t * 2.5 * F.u, (double)F.s->h);
    pixelRGBA(F.s, (int)pxx, (int)pyy, 170, 168, 158, fa(0.3 * (0.4 + frnd(i, 124) * 0.6)));
  }
  // One scavenger shark passing far above, barely visible.
  double sf = fmod(F.t * 0.02, 1.4) - 0.2;
  shark(sf * F.s->w, F.s->h * 0.15, 70.0 * F.u, 1, F.t * 1.2, 10, 0.5);
}

// Kind 10: the octopus. A dark red den in the rock, eight arms testing the
// water, skin flickering through patterns as it decides whether to move.
static void fish_octopus_den(void) {
  water(8, 18, 30, 2, 5, 10, 0.97);
  double floor_y = F.s->h * 0.78;
  // Rock den.
  for (int rock = 0; rock < 5; rock++) {
    double rx = F.s->w * (0.25 + rock * 0.12), ry = floor_y + frnd(rock, 131) * 14.0 * F.u;
    filledEllipseRGBA(F.s, (int)rx, (int)ry, (int)((30.0 + frnd(rock, 132) * 24.0) * F.u),
                      (int)(18.0 * F.u), 24, 28, 36, fa(0.95));
  }
  boxRGBA(F.s, 0, (int)floor_y + (int)(16.0 * F.u), F.s->w - 1, F.s->h - 1, 10, 12, 18, fa(0.95));
  double ox = F.s->w * 0.45, oy = floor_y - 6.0 * F.u;
  // Skin pattern cycles: pale, mottled, dark.
  double mood = fmod(F.t * 0.08, 3.0);
  Uint8 sr = (Uint8)(110 + 40 * sin(mood * 2.1)), sg = (Uint8)(48 + 16 * sin(mood * 1.7)),
        sb = (Uint8)(44 + 12 * sin(mood * 1.3));
  // Mantle.
  filledEllipseRGBA(F.s, (int)ox, (int)(oy - 22.0 * F.u), (int)(16.0 * F.u), (int)(20.0 * F.u),
                    sr, sg, sb, fa(0.92));
  // The eye: horizontal pupil, watching.
  filledCircleRGBA(F.s, (int)(ox + 10.0 * F.u), (int)(oy - 24.0 * F.u), (int)(3.5 * F.u),
                   200, 190, 150, fa(0.95));
  lineRGBA(F.s, (int)(ox + 7.0 * F.u), (int)(oy - 24.0 * F.u),
           (int)(ox + 13.0 * F.u), (int)(oy - 24.0 * F.u), 16, 14, 12, fa(0.95));
  // Eight arms: curling, suckered, each on its own slow question.
  for (int arm = 0; arm < 8; arm++) {
    double spread = (arm / 7.0 - 0.5) * 2.4;
    double px = ox, py = oy;
    for (int seg = 1; seg <= 10; seg++) {
      double f = seg / 10.0;
      double curl = sin(F.t * 0.6 + arm * 1.4 + f * 3.2) * f * 14.0 * F.u;
      double nx = ox + spread * f * 42.0 * F.u + curl;
      double ny = oy + f * 26.0 * F.u - sin(f * SCENE_PI) * 10.0 * F.u +
                  cos(F.t * 0.5 + arm) * f * 4.0 * F.u;
      thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                    (int)(5.0 * F.u * (1.0 - f * 0.75) + 1), sr, sg, sb, fa(0.9));
      if (seg % 2 == 0) {
        pixelRGBA(F.s, (int)nx, (int)(ny + 1.0 * F.u), 200, 170, 160, fa(0.5));
      }
      px = nx; py = ny;
    }
  }
  particulate(30, 130, 150, 170, 0.25);
}

// Kind 11: the squid hunt. Black water. A shoal of lanternfish, then the
// squid strike: jetting shapes with trailing arms and one flash of ink.
static void fish_squid_hunt(void) {
  water(4, 8, 16, 1, 2, 5, 0.98);
  // Lanternfish: photophore dots in nervous formation.
  for (int i = 0; i < 14; i++) {
    double fx = F.s->w * (0.55 + frnd(i, 141) * 0.35) + sin(F.t * 2.4 + i * 2.0) * 5.0 * F.u;
    double fy = F.s->h * (0.2 + frnd(i, 142) * 0.35);
    fish(fx, fy, 8.0 * F.u, -1, 0.0, F.t * 9.0 + i, 60, 70, 84, 0.7, false);
    pixelRGBA(F.s, (int)fx, (int)(fy + 2.0 * F.u), 140, 220, 230, fa(0.8));
  }
  // Two squid jetting the full width, arms streamed behind. They enter off
  // the left edge and exit off the right, so the cycle wrap is never in view.
  for (int sq = 0; sq < 2; sq++) {
    double cycle = fmod(F.t * 0.1 + sq * 0.5, 1.0);
    double jet = smooth_step(0.0, 0.25, cycle) * (1.0 - smooth_step(0.7, 1.0, cycle));
    double sx = F.s->w * (-0.15 + cycle * 1.3), sy = F.s->h * (0.45 + sq * 0.18);
    // Mantle: a torpedo, fins at the back.
    filledEllipseRGBA(F.s, (int)sx, (int)sy, (int)(20.0 * F.u), (int)(6.0 * F.u),
                      150, 90, 96, fa(0.9));
    filledTrigonRGBA(F.s, (int)(sx - 14.0 * F.u), (int)sy,
                     (int)(sx - 26.0 * F.u), (int)(sy - 7.0 * F.u),
                     (int)(sx - 26.0 * F.u), (int)(sy + 7.0 * F.u), 130, 76, 84, fa(0.85));
    // Arms streamed behind the head.
    for (int arm = 0; arm < 6; arm++) {
      double spread = (arm / 5.0 - 0.5) * 8.0 * F.u;
      lineRGBA(F.s, (int)(sx + 18.0 * F.u), (int)(sy + spread * 0.4),
               (int)(sx + (30.0 + jet * 10.0) * F.u),
               (int)(sy + spread + sin(F.t * 5.0 + arm) * 2.0 * F.u), 140, 84, 90, fa(0.8));
    }
    filledCircleRGBA(F.s, (int)(sx + 12.0 * F.u), (int)sy, (int)(2.5 * F.u),
                     210, 200, 170, fa(0.95));
  }
  // The ink: a dark bloom left at the strike point, slowly dispersing.
  double ink_t = fmod(F.t * 0.1, 1.0);
  if (ink_t > 0.3) {
    double spread = (ink_t - 0.3) / 0.7;
    for (int puff = 0; puff < 6; puff++) {
      double ix = F.s->w * 0.4 + (frnd(puff, 143) - 0.5) * spread * 60.0 * F.u;
      double iy = F.s->h * 0.5 + (frnd(puff, 144) - 0.5) * spread * 40.0 * F.u;
      filledCircleRGBA(F.s, (int)ix, (int)iy, (int)((6.0 + spread * 14.0) * F.u),
                       6, 6, 10, fa(0.7 * (1.0 - spread)));
    }
  }
  particulate(25, 120, 140, 160, 0.2);
}

// Kind 12: hydrothermal vents. The black smokers: mineral chimneys on the
// abyssal floor, shimmering superheated plumes, pale vent crabs picking over
// the tube-worm garden.
static void fish_vent_field(void) {
  water(3, 4, 7, 1, 1, 2, 0.99);
  double floor_y = F.s->h * 0.8;
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, 14, 12, 12, fa(0.95));
  for (int vent = 0; vent < 3; vent++) {
    double vx = F.s->w * (0.22 + vent * 0.28), vh = (60.0 + frnd(vent, 151) * 40.0) * F.u;
    // Chimney: stacked tapering mineral lumps.
    for (int lump = 0; lump < 6; lump++) {
      double f = lump / 5.0;
      double lw = (16.0 - f * 9.0) * F.u;
      filledEllipseRGBA(F.s, (int)(vx + sin(lump * 2.7) * 3.0 * F.u),
                        (int)(floor_y - f * vh), (int)lw, (int)(8.0 * F.u),
                        40, 34, 30, fa(0.95));
    }
    // The black plume: rising, widening, wavering.
    for (int puff = 0; puff < 10; puff++) {
      double f = fmod(F.t * 0.07 + puff / 10.0, 1.0);
      double px = vx + sin(f * 7.0 + vent * 2.0) * f * 16.0 * F.u;
      double py = floor_y - vh - f * F.s->h * 0.5;
      filledCircleRGBA(F.s, (int)px, (int)py, (int)((3.0 + f * 12.0) * F.u),
                       18, 16, 16, fa(0.65 * (1.0 - f * 0.6)));
    }
    // Heat shimmer at the mouth: a faint orange glow.
    double breathe = 0.6 + 0.4 * sin(F.t * 1.7 + vent);
    weapon_glow(F.s, vx, floor_y - vh, 4.0 * F.u, (const Uint8[]){200, 110, 50},
                25.0 * breathe * F.fade);
    // Tube worms: white stalks, red plumes, swaying.
    for (int worm = 0; worm < 7; worm++) {
      double wx = vx + (frnd(vent * 7 + worm, 152) - 0.5) * 50.0 * F.u;
      double wl = (10.0 + frnd(vent * 7 + worm, 153) * 10.0) * F.u;
      double sway = sin(F.t * 0.8 + worm) * 2.0 * F.u;
      lineRGBA(F.s, (int)wx, (int)floor_y, (int)(wx + sway), (int)(floor_y - wl),
               190, 185, 175, fa(0.8));
      pixelRGBA(F.s, (int)(wx + sway), (int)(floor_y - wl), 210, 60, 50, fa(0.9));
    }
  }
  // A pale crab picking across the floor, entering and leaving off the edges.
  double cx = F.s->w * (-0.05 + fmod(F.t * 0.02, 1.0) * 1.1), cy = floor_y + 10.0 * F.u;
  filledEllipseRGBA(F.s, (int)cx, (int)cy, (int)(5.0 * F.u), (int)(3.0 * F.u),
                    180, 175, 165, fa(0.85));
  for (int leg = 0; leg < 4; leg++) {
    double side = leg < 2 ? -1 : 1;
    double step = sin(F.t * 4.0 + leg * 1.6) * 2.0 * F.u;
    lineRGBA(F.s, (int)cx, (int)cy, (int)(cx + side * (6.0 + leg % 2 * 3.0) * F.u),
             (int)(cy + 3.0 * F.u + step), 170, 165, 155, fa(0.8));
  }
  particulate(40, 150, 140, 130, 0.25);
}

// Kind 13: the sargasso. A floating meadow of golden weed at the surface,
// light through the rafts, a sargassum fish perfectly disguised, waiting.
static void fish_sargasso(void) {
  water(24, 52, 48, 8, 22, 22, 0.93);
  god_rays(5, F.s->w * 0.1, F.s->w * 0.7, 190, 200, 130, 0.10);
  // Weed rafts: chains of leaf-bladders across the upper water.
  for (int raft = 0; raft < 6; raft++) {
    double ry = F.s->h * (0.08 + raft * 0.09);
    double drift = sin(F.t * 0.15 + raft * 1.8) * 12.0 * F.u;
    for (int leaf = 0; leaf < 14; leaf++) {
      double lx = (leaf + frnd(raft * 14 + leaf, 161) * 0.7) * F.s->w / 14.0 + drift;
      double ly = ry + sin(F.t * 0.4 + leaf * 0.8 + raft) * 4.0 * F.u;
      filledEllipseRGBA(F.s, (int)lx, (int)ly, (int)(6.0 * F.u), (int)(3.0 * F.u),
                        150, 130, 50, fa(0.75));
      filledCircleRGBA(F.s, (int)(lx + 4.0 * F.u), (int)(ly - 2.0 * F.u), (int)(1.5 * F.u),
                       180, 160, 70, fa(0.8));
      if (leaf % 3 == 0) {
        lineRGBA(F.s, (int)lx, (int)ly, (int)(lx + 3.0 * F.u),
                 (int)(ly + (8.0 + frnd(leaf, 162) * 8.0) * F.u), 130, 115, 45, fa(0.6));
      }
    }
  }
  // The sargassum fish: ragged, weed-coloured, motionless but for the eye.
  double fx = F.s->w * 0.6, fy = F.s->h * 0.42;
  for (int rag = 0; rag < 8; rag++) {
    double ang = frnd(rag, 163) * SCENE_TAU;
    double rl = (6.0 + frnd(rag, 164) * 8.0) * F.u;
    lineRGBA(F.s, (int)fx, (int)fy, (int)(fx + cos(ang) * rl), (int)(fy + sin(ang) * rl),
             140, 122, 48, fa(0.8));
  }
  filledEllipseRGBA(F.s, (int)fx, (int)fy, (int)(10.0 * F.u), (int)(7.0 * F.u),
                    146, 128, 52, fa(0.9));
  // The eye moves. Nothing else does.
  double look = sin(F.t * 0.3) * 1.5 * F.u;
  filledCircleRGBA(F.s, (int)(fx + 4.0 * F.u), (int)(fy - 2.0 * F.u), (int)(2.0 * F.u),
                   40, 36, 20, fa(0.95));
  pixelRGBA(F.s, (int)(fx + 4.0 * F.u + look), (int)(fy - 2.0 * F.u), 220, 210, 160, fa(0.9));
  particulate(35, 180, 190, 130, 0.3);
}

// Kind 14: the wreck. A trawler lying canted on the sand: raked bow, planked
// hull with a rust waterline, deckhouse and wheelhouse with dark windows, a
// funnel, a broken mast with slack rigging and a hanging net, torn plates at
// the stern showing her ribs, an anchor on its chain, kelp on the rail, one
// porthole still holding a faint green light, fish sheltering in the hold.
static void fish_wreck(void) {
  water(10, 26, 38, 3, 8, 14, 0.97);
  // A single wide shaft of moonlight finding the wreck.
  god_rays(2, F.s->w * 0.38, F.s->w * 0.2, 140, 170, 200, 0.10);
  double floor_y = F.s->h * 0.82;
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, 16, 18, 20, fa(0.95));
  // Silt mound the hull has settled into.
  filledEllipseRGBA(F.s, (int)(F.s->w * 0.5), (int)(floor_y + 8.0 * F.u),
                    (int)(F.s->w * 0.36), (int)(14.0 * F.u), 22, 24, 24, fa(0.9));
  double wx = F.s->w * 0.5, wy = floor_y - 6.0 * F.u;
  double hl = F.s->w * 0.30;          // half length of the hull
  double hh = 44.0 * F.u;             // hull depth (deck to keel)
  // The whole ship lies canted a few degrees, bow (right) lifted.
  double cant = -0.06, cc = cos(cant), cs = sin(cant);
  #define WP(ox, oy) (wx + (ox) * cc - (oy) * cs), (wy + (ox) * cs + (oy) * cc)
  // Hull: a real ship profile — sheer line rising to the raked bow, flat
  // keel, transom stern. Two trigons + a box make the polygon.
  double bow_x = hl, stern_x = -hl;
  double deck_bow = -hh * 0.75, deck_stern = -hh * 0.45, deck_mid = -hh * 0.3;
  filledTrigonRGBA(F.s, (int)WP(stern_x, deck_stern), (int)WP(-hl * 0.35, deck_mid),
                   (int)WP(stern_x, 0), 64, 72, 80, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(-hl * 0.35, deck_mid), (int)WP(bow_x, deck_bow),
                   (int)WP(bow_x * 0.72, 0), 64, 72, 80, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(-hl * 0.35, deck_mid), (int)WP(bow_x * 0.72, 0),
                   (int)WP(stern_x, 0), 64, 72, 80, fa(0.97));
  // The raked stem: bow overhang curving forward.
  filledTrigonRGBA(F.s, (int)WP(bow_x, deck_bow), (int)WP(bow_x * 1.12, deck_bow * 0.55),
                   (int)WP(bow_x * 0.72, 0), 70, 78, 86, fa(0.97));
  // Keel line, dark, grounding her in the silt.
  thickLineRGBA(F.s, (int)WP(stern_x, 0), (int)WP(bow_x * 0.72, 0), (int)(3.0 * F.u),
                24, 28, 32, fa(0.95));
  // Hull planking: strake lines following the sheer.
  for (int plank = 1; plank <= 4; plank++) {
    double f = plank / 5.0;
    lineRGBA(F.s, (int)WP(stern_x, deck_stern * (1.0 - f)),
             (int)WP(-hl * 0.35, deck_mid * (1.0 - f)), 46, 54, 62, fa(0.8));
    lineRGBA(F.s, (int)WP(-hl * 0.35, deck_mid * (1.0 - f)),
             (int)WP(bow_x, deck_bow * (1.0 - f)), 46, 54, 62, fa(0.8));
  }
  // Rust waterline streak and patches.
  lineRGBA(F.s, (int)WP(stern_x, deck_stern * 0.45), (int)WP(bow_x, deck_bow * 0.45),
           122, 78, 48, fa(0.6));
  for (int patch = 0; patch < 7; patch++) {
    double ox = stern_x + frnd(patch, 174) * hl * 1.9;
    double oy = -hh * 0.1 - frnd(patch, 175) * hh * 0.35;
    filledEllipseRGBA(F.s, (int)WP(ox, oy), (int)((4.0 + frnd(patch, 176) * 7.0) * F.u),
                      (int)(3.0 * F.u), 110, 72, 46, fa(0.45));
  }
  // Moonlit sheer rail: the top edge catches the light.
  thickLineRGBA(F.s, (int)WP(stern_x, deck_stern), (int)WP(-hl * 0.35, deck_mid),
                (int)(1.6 * F.u), 130, 144, 156, fa(0.8));
  thickLineRGBA(F.s, (int)WP(-hl * 0.35, deck_mid), (int)WP(bow_x, deck_bow),
                (int)(1.6 * F.u), 130, 144, 156, fa(0.8));
  // Torn stern plates: a jagged bite out of the hull aft, ribs showing.
  filledTrigonRGBA(F.s, (int)WP(stern_x, deck_stern), (int)WP(stern_x + hl * 0.22, -hh * 0.1),
                   (int)WP(stern_x, 0), 8, 14, 20, fa(0.95));
  for (int rib = 0; rib < 4; rib++) {
    double rx = stern_x + hl * (0.03 + rib * 0.05);
    lineRGBA(F.s, (int)WP(rx, deck_stern * 0.9), (int)WP(rx + hl * 0.02, -hh * 0.04),
             70, 78, 84, fa(0.85));
  }
  // Deckhouse aft of midships: a box with a door and two dark windows.
  double dh_x = -hl * 0.32, dh_w = hl * 0.42, dh_h = 26.0 * F.u;
  filledTrigonRGBA(F.s, (int)WP(dh_x, deck_mid), (int)WP(dh_x + dh_w, deck_mid),
                   (int)WP(dh_x + dh_w, deck_mid - dh_h), 78, 86, 94, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(dh_x, deck_mid), (int)WP(dh_x + dh_w, deck_mid - dh_h),
                   (int)WP(dh_x, deck_mid - dh_h), 78, 86, 94, fa(0.97));
  lineRGBA(F.s, (int)WP(dh_x, deck_mid - dh_h), (int)WP(dh_x + dh_w, deck_mid - dh_h),
           136, 148, 160, fa(0.8));
  for (int win = 0; win < 2; win++) {
    double ox = dh_x + dh_w * (0.2 + win * 0.4);
    filledTrigonRGBA(F.s, (int)WP(ox, deck_mid - dh_h * 0.7),
                     (int)WP(ox + dh_w * 0.16, deck_mid - dh_h * 0.7),
                     (int)WP(ox + dh_w * 0.16, deck_mid - dh_h * 0.35), 10, 14, 18, fa(0.95));
    filledTrigonRGBA(F.s, (int)WP(ox, deck_mid - dh_h * 0.7),
                     (int)WP(ox + dh_w * 0.16, deck_mid - dh_h * 0.35),
                     (int)WP(ox, deck_mid - dh_h * 0.35), 10, 14, 18, fa(0.95));
  }
  // Wheelhouse on top, smaller, with a wide dark bridge window.
  double wh_x = dh_x + dh_w * 0.15, wh_w = dh_w * 0.6, wh_h = 16.0 * F.u;
  filledTrigonRGBA(F.s, (int)WP(wh_x, deck_mid - dh_h), (int)WP(wh_x + wh_w, deck_mid - dh_h),
                   (int)WP(wh_x + wh_w, deck_mid - dh_h - wh_h), 88, 96, 104, fa(0.97));
  filledTrigonRGBA(F.s, (int)WP(wh_x, deck_mid - dh_h),
                   (int)WP(wh_x + wh_w, deck_mid - dh_h - wh_h),
                   (int)WP(wh_x, deck_mid - dh_h - wh_h), 88, 96, 104, fa(0.97));
  lineRGBA(F.s, (int)WP(wh_x + wh_w * 0.1, deck_mid - dh_h - wh_h * 0.65),
           (int)WP(wh_x + wh_w * 0.9, deck_mid - dh_h - wh_h * 0.65), 10, 14, 18, fa(0.95));
  thickLineRGBA(F.s, (int)WP(wh_x + wh_w * 0.1, deck_mid - dh_h - wh_h * 0.65),
                (int)WP(wh_x + wh_w * 0.9, deck_mid - dh_h - wh_h * 0.65),
                (int)(2.4 * F.u), 10, 14, 18, fa(0.95));
  // Funnel behind the wheelhouse, canted, with a dark band.
  double fu_x = dh_x + dh_w * 0.85;
  thickLineRGBA(F.s, (int)WP(fu_x, deck_mid - dh_h), (int)WP(fu_x + 6.0 * F.u, deck_mid - dh_h - 22.0 * F.u),
                (int)(7.0 * F.u), 72, 78, 84, fa(0.97));
  thickLineRGBA(F.s, (int)WP(fu_x + 4.0 * F.u, deck_mid - dh_h - 15.0 * F.u),
                (int)WP(fu_x + 5.5 * F.u, deck_mid - dh_h - 20.0 * F.u),
                (int)(7.0 * F.u), 26, 28, 30, fa(0.9));
  // The broken mast forward: rises, snaps, the top section hangs on rigging.
  double mast_x = hl * 0.35, mast_top = deck_bow * 0.8 - 70.0 * F.u;
  thickLineRGBA(F.s, (int)WP(mast_x, deck_bow * 0.8), (int)WP(mast_x - 4.0 * F.u, mast_top),
                (int)(2.6 * F.u), 68, 74, 80, fa(0.95));
  double hang_sway = sin(F.t * 0.4) * 3.0 * F.u;
  thickLineRGBA(F.s, (int)WP(mast_x - 4.0 * F.u, mast_top),
                (int)WP(mast_x + 26.0 * F.u + hang_sway, mast_top + 34.0 * F.u),
                (int)(2.2 * F.u), 62, 68, 74, fa(0.9));
  // Rigging: slack lines from the mast stump to bow and deckhouse, swaying.
  for (int wire = 0; wire < 2; wire++) {
    double tx = wire == 0 ? bow_x * 0.95 : dh_x + dh_w * 0.5;
    double ty = wire == 0 ? deck_bow : deck_mid - dh_h - wh_h;
    double sag = 10.0 * F.u + sin(F.t * 0.3 + wire * 2.0) * 2.0 * F.u;
    double mx2 = (mast_x - 4.0 * F.u + tx) * 0.5, my2 = (mast_top + ty) * 0.5 + sag;
    lineRGBA(F.s, (int)WP(mast_x - 4.0 * F.u, mast_top), (int)WP(mx2, my2), 60, 66, 72, fa(0.6));
    lineRGBA(F.s, (int)WP(mx2, my2), (int)WP(tx, ty), 60, 66, 72, fa(0.6));
  }
  // A torn net hanging from the broken mast section: a loose diamond mesh.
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
  // Anchor on its chain at the bow, half-buried.
  double an_x = bow_x * 0.9, an_y = deck_bow * 0.4;
  for (int link = 0; link < 5; link++) {
    double lf = link / 4.0;
    circleRGBA(F.s, (int)WP(an_x + lf * 8.0 * F.u, an_y + lf * (hh * 0.5)),
               (int)(1.6 * F.u), 66, 72, 78, fa(0.7));
  }
  double ax = an_x + 8.0 * F.u, ay = an_y + hh * 0.5;
  thickLineRGBA(F.s, (int)WP(ax, ay), (int)WP(ax, ay + 12.0 * F.u), (int)(2.0 * F.u),
                58, 64, 70, fa(0.9));
  lineRGBA(F.s, (int)WP(ax - 6.0 * F.u, ay + 8.0 * F.u), (int)WP(ax, ay + 12.0 * F.u),
           58, 64, 70, fa(0.9));
  lineRGBA(F.s, (int)WP(ax + 6.0 * F.u, ay + 8.0 * F.u), (int)WP(ax, ay + 12.0 * F.u),
           58, 64, 70, fa(0.9));
  // Kelp growing on the rail and the mast stump.
  #undef WP
  {
    double kx = wx - hl * 0.7 * cc, ky = wy + deck_stern * cc;
    kelp(kx, ky + 6.0 * F.u, 40.0 * F.u, 2.0 * F.u, 1.7, 30, 62, 40, 0.6);
    kelp(wx + hl * 0.55, wy - hh * 0.5, 30.0 * F.u, 2.0 * F.u, 4.1, 30, 62, 40, 0.55);
  }
  // The porthole: a brass ring on the hull side, a faint green light inside.
  double px = wx + hl * 0.35, py = wy - hh * 0.32;
  circleRGBA(F.s, (int)px, (int)py, (int)(5.0 * F.u), 110, 100, 66, fa(0.9));
  circleRGBA(F.s, (int)px, (int)py, (int)(3.6 * F.u), 70, 76, 80, fa(0.9));
  double glow = 0.5 + 0.5 * sin(F.t * 0.4);
  filledCircleRGBA(F.s, (int)px, (int)py, (int)(3.0 * F.u), 60, 140, 100, fa(0.4 * glow));
  weapon_glow(F.s, px, py, 6.0 * F.u, (const Uint8[]){80, 180, 120}, 30.0 * glow * F.fade);
  // Sheltering fish in the torn hold and along the hull, drifting slightly.
  for (int i = 0; i < 8; i++) {
    double fx = wx - hl * 0.85 + frnd(i, 171) * hl * 0.7 + sin(F.t * 0.5 + i) * 4.0 * F.u;
    double fy = wy - hh * 0.2 + (frnd(i, 172) - 0.5) * 16.0 * F.u;
    fish(fx, fy, (10.0 + frnd(i, 173) * 6.0) * F.u, i % 2 ? 1 : -1, 0.0, F.t * 3.0 + i,
         70, 84, 92, 0.75, true);
  }
  bubbles(wx - hl * 0.8, wy - hh * 0.3, 4, 8.0 * F.u, 0.3);
  depth_fog(1, 4, 8, 0.2);
  particulate(45, 140, 160, 175, 0.3);
}

// Kind 15: the plankton bloom. Bioluminescent blue fire: every disturbance
// lights up. A fish sweeps through and leaves a glowing wake behind it.
static void fish_plankton_bloom(void) {
  water(2, 6, 14, 0, 1, 4, 0.99);
  // Ambient plankton: dim points that flare when the fish passes near.
  double fx = F.s->w * (0.5 + 0.4 * sin(F.t * 0.25));
  double fy = F.s->h * (0.5 + 0.2 * sin(F.t * 0.4 + 1.0));
  for (int i = 0; i < 160; i++) {
    double px = frnd(i, 181) * F.s->w, py = frnd(i, 182) * F.s->h;
    double dx = px - fx, dy = py - fy;
    double dist = sqrt(dx * dx + dy * dy) / F.u;
    double flare = dist < 90.0 ? (1.0 - dist / 90.0) : 0.0;
    double twinkle = 0.3 + 0.15 * sin(F.t * 1.5 + i);
    Uint8 a = fa(twinkle + flare * 0.9);
    pixelRGBA(F.s, (int)px, (int)py, 110, 205, 255, a);
    if (flare > 0.3) {
      filledCircleRGBA(F.s, (int)px, (int)py, 1 + (int)(flare * 2.0 * F.u),
                       150, 225, 255, fa(flare * 0.6));
    }
  }
  // The fish itself: dark, but wrapped in the blue fire it disturbs.
  double dir = cos(F.t * 0.25) > 0 ? 1 : -1;
  const Uint8 bloom_color[3] = {80, 185, 250};
  weapon_glow(F.s, fx, fy, 34.0 * F.u, bloom_color, 85.0 * F.fade);
  fish(fx, fy, 26.0 * F.u, dir, sin(F.t * 0.4) * 0.3, F.t * 6.0, 40, 56, 74, 0.95, true);
  // The wake: a bright trail of glowing disturbance behind it.
  for (int w = 1; w <= 18; w++) {
    double past_t = F.t - w * 0.1;
    double wx = F.s->w * (0.5 + 0.4 * sin(past_t * 0.25));
    double wy = F.s->h * (0.5 + 0.2 * sin(past_t * 0.4 + 1.0));
    double strength = 1.0 - w / 19.0;
    weapon_glow(F.s, wx, wy, (6.0 + w * 0.8) * F.u, bloom_color, 55.0 * strength * F.fade);
    filledCircleRGBA(F.s, (int)wx, (int)wy, (int)((2.0 + w * 0.4) * F.u),
                     150, 225, 255, fa(0.7 * strength));
  }
}

// Kind 16: the turtle. A leatherback crossing open blue, huge and unhurried,
// flippers rowing, a remora riding the shell, jellyfish drifting ahead of it.
static void fish_turtle_crossing(void) {
  water(14, 40, 62, 4, 12, 28, 0.95);
  surface_shimmer(160, 200, 230, 0.25);
  god_rays(5, F.s->w * 0.2, F.s->w * 0.6, 140, 180, 210, 0.09);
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
  // The leatherback: a teardrop carapace tapering to the tail, seven
  // longitudinal keels converging aft, pale spots, rowing flippers.
  double tx = F.s->w * fmod(F.t * 0.03, 1.3) - F.s->w * 0.15;
  double ty = F.s->h * 0.5 + sin(F.t * 0.4) * 8.0 * F.u;
  double row = sin(F.t * 1.1);
  // Rear flippers: small, steering, behind the shell.
  for (int side = -1; side <= 1; side += 2) {
    filledTrigonRGBA(F.s, (int)(tx - 28.0 * F.u), (int)(ty + side * 6.0 * F.u),
                     (int)(tx - 44.0 * F.u), (int)(ty + side * 16.0 * F.u + row * side * 4.0 * F.u),
                     (int)(tx - 34.0 * F.u), (int)(ty + side * 2.0 * F.u), 34, 42, 50, fa(0.9));
  }
  // Front flippers: long wings sweeping up and down, drawn far-side first.
  for (int side = -1; side <= 1; side += 2) {
    double flap = row * side * 18.0 * F.u;
    Uint8 shade = side < 0 ? 30 : 40;
    filledTrigonRGBA(F.s, (int)(tx + 12.0 * F.u), (int)(ty + side * 4.0 * F.u),
                     (int)(tx - 16.0 * F.u), (int)(ty + side * 38.0 * F.u + flap),
                     (int)(tx - 4.0 * F.u), (int)(ty + side * 10.0 * F.u),
                     shade, (Uint8)(shade + 8), (Uint8)(shade + 14), fa(0.92));
    // A lit leading edge on the wing.
    lineRGBA(F.s, (int)(tx + 12.0 * F.u), (int)(ty + side * 4.0 * F.u),
             (int)(tx - 16.0 * F.u), (int)(ty + side * 38.0 * F.u + flap),
             66, 76, 86, fa(0.5));
  }
  // Carapace: broad at the shoulders, tapering to a point at the tail — the
  // leatherback profile, not an oval. Dome highlight on top.
  filledEllipseRGBA(F.s, (int)(tx + 4.0 * F.u), (int)ty, (int)(30.0 * F.u), (int)(20.0 * F.u),
                    40, 48, 56, fa(0.95));
  filledTrigonRGBA(F.s, (int)(tx - 8.0 * F.u), (int)(ty - 17.0 * F.u),
                   (int)(tx - 46.0 * F.u), (int)ty,
                   (int)(tx - 8.0 * F.u), (int)(ty + 17.0 * F.u), 40, 48, 56, fa(0.95));
  filledEllipseRGBA(F.s, (int)(tx + 6.0 * F.u), (int)(ty - 6.0 * F.u),
                    (int)(24.0 * F.u), (int)(11.0 * F.u), 52, 62, 72, fa(0.55));
  // Seven keels running head-to-tail, converging at the tail point.
  for (int ridge = 0; ridge < 7; ridge++) {
    double rf = ridge / 6.0 - 0.5;               // -0.5..0.5 across the shell
    double ry0 = ty + rf * 34.0 * F.u;
    lineRGBA(F.s, (int)(tx + 30.0 * F.u), (int)(ty + rf * 16.0 * F.u),
             (int)(tx - 6.0 * F.u), (int)ry0, 62, 72, 82, fa(0.6));
    lineRGBA(F.s, (int)(tx - 6.0 * F.u), (int)ry0, (int)(tx - 44.0 * F.u),
             (int)(ty + rf * 3.0 * F.u), 62, 72, 82, fa(0.6));
  }
  // The leatherback's pale spots, scattered over the carapace.
  for (int spot = 0; spot < 14; spot++) {
    double ox = (frnd(spot, 196) - 0.4) * 56.0 * F.u;
    double oy = (frnd(spot, 197) - 0.5) * 26.0 * F.u;
    pixelRGBA(F.s, (int)(tx + ox), (int)(ty + oy), 150, 165, 180, fa(0.5));
  }
  // Neck and head: the head sits proud of the shell, with a jaw line.
  filledEllipseRGBA(F.s, (int)(tx + 32.0 * F.u), (int)(ty - 1.0 * F.u), (int)(8.0 * F.u),
                    (int)(5.0 * F.u), 42, 50, 58, fa(0.95));
  filledEllipseRGBA(F.s, (int)(tx + 41.0 * F.u), (int)(ty - 2.0 * F.u), (int)(8.0 * F.u),
                    (int)(5.5 * F.u), 48, 56, 64, fa(0.95));
  lineRGBA(F.s, (int)(tx + 36.0 * F.u), (int)(ty + 1.0 * F.u),
           (int)(tx + 47.0 * F.u), (int)(ty - 1.0 * F.u), 26, 32, 38, fa(0.7));
  filledCircleRGBA(F.s, (int)(tx + 43.0 * F.u), (int)(ty - 4.0 * F.u), (int)(1.4 * F.u),
                   14, 18, 22, fa(0.95));
  pixelRGBA(F.s, (int)(tx + 43.5 * F.u), (int)(ty - 4.5 * F.u), 190, 200, 210, fa(0.9));
  // Remora on the shell.
  fish(tx - 8.0 * F.u, ty - 16.0 * F.u, 12.0 * F.u, 1, 0.0, F.t * 4.0, 60, 68, 76, 0.85, false);
  depth_fog(3, 8, 18, 0.3);
  particulate(35, 150, 180, 210, 0.25);
}

// Kind 17: the eel garden. Hundreds of garden eels rising from the sand,
// swaying in the current like grass, all ducking down when a shadow passes.
static void fish_eel_garden(void) {
  water(16, 40, 50, 6, 16, 22, 0.94);
  double floor_y = F.s->h * 0.86;
  sand_floor(floor_y, 88, 80, 62, 0.9);
  // The shadow: a ray passing overhead on a slow cycle.
  double shadow_t = fmod(F.t * 0.06, 1.0);
  double duck = shadow_t > 0.4 && shadow_t < 0.7 ? 1.0 : 0.0;
  double duck_smooth = duck * smooth_step(0.4, 0.45, shadow_t) *
                       (1.0 - smooth_step(0.65, 0.7, shadow_t));
  if (duck_smooth > 0.01) {
    double sx = F.s->w * (shadow_t - 0.4) / 0.3;
    filledEllipseRGBA(F.s, (int)sx, (int)(F.s->h * 0.2), (int)(60.0 * F.u), (int)(16.0 * F.u),
                      8, 14, 20, fa(0.5 * duck_smooth));
  }
  // The eels: a field of swaying stalks with small heads.
  for (int eel = 0; eel < 60; eel++) {
    double ex = frnd(eel, 191) * F.s->w;
    double depth = frnd(eel, 192);
    double ey = floor_y + depth * (F.s->h - floor_y) * 0.5;
    double eh = (34.0 + frnd(eel, 193) * 26.0) * F.u * (1.0 - duck_smooth * 0.85);
    double sway = sin(F.t * 1.2 + eel * 0.7) * 5.0 * F.u * (1.0 - duck_smooth);
    double px = ex, py = ey;
    for (int seg = 1; seg <= 4; seg++) {
      double f = seg / 4.0;
      double nx = ex + sway * f * f, ny = ey - f * eh;
      thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                    (int)(2.0 * F.u * (1.0 - f * 0.3) + 1), 170, 160, 130, fa(0.8));
      px = nx; py = ny;
    }
    // Head: tiny, facing the current.
    filledCircleRGBA(F.s, (int)px, (int)py, (int)(1.5 * F.u), 185, 175, 145, fa(0.9));
    pixelRGBA(F.s, (int)(px - 1.0 * F.u), (int)(py - 1.0 * F.u), 30, 28, 24, fa(0.9));
  }
  particulate(30, 160, 180, 190, 0.25);
}

// Kind 18: the ice dive. Under the polar ice: a white ceiling, blue-black
// water, an icefish with antifreeze blood drifting pale, a seal shadow above.
static void fish_ice_dive(void) {
  water(30, 60, 80, 4, 10, 20, 0.94);
  // The ice ceiling: a bright irregular band with cracks.
  boxRGBA(F.s, 0, 0, F.s->w - 1, (int)(F.s->h * 0.1), 190, 210, 225, fa(0.9));
  for (int crack = 0; crack < 8; crack++) {
    double cx = frnd(crack, 201) * F.s->w;
    lineRGBA(F.s, (int)cx, 0, (int)(cx + (frnd(crack, 202) - 0.5) * 40.0 * F.u),
             (int)(F.s->h * 0.1), 140, 165, 185, fa(0.6));
  }
  // Light through the ice: cold shafts.
  god_rays(4, F.s->w * 0.3, F.s->w * 0.5, 170, 200, 220, 0.10);
  // The icefish: pale, almost translucent, big eyes.
  for (int i = 0; i < 4; i++) {
    double fx = F.s->w * (0.2 + frnd(i, 203) * 0.6) + sin(F.t * 0.4 + i * 2.0) * 10.0 * F.u;
    double fy = F.s->h * (0.35 + frnd(i, 204) * 0.35);
    fish(fx, fy, (22.0 + frnd(i, 205) * 8.0) * F.u, i % 2 ? 1 : -1, 0.0, F.t * 3.0 + i,
         170, 190, 205, 0.6, false);
    filledCircleRGBA(F.s, (int)(fx + (i % 2 ? 1 : -1) * 8.0 * F.u), (int)(fy - 2.0 * F.u),
                     (int)(2.5 * F.u), 20, 26, 34, fa(0.85));
  }
  // The seal: a fast dark torpedo crossing near the ice.
  double sf = fmod(F.t * 0.08, 1.4) - 0.2;
  double sx = sf * F.s->w, sy = F.s->h * 0.16;
  filledEllipseRGBA(F.s, (int)sx, (int)sy, (int)(30.0 * F.u), (int)(9.0 * F.u),
                    26, 32, 40, fa(0.9));
  filledTrigonRGBA(F.s, (int)(sx - 26.0 * F.u), (int)sy,
                   (int)(sx - 38.0 * F.u), (int)(sy - 6.0 * F.u),
                   (int)(sx - 38.0 * F.u), (int)(sy + 6.0 * F.u), 26, 32, 40, fa(0.9));
  // Bubble trail from the seal.
  bubbles(sx - 30.0 * F.u, sy + 20.0 * F.u, 5, 8.0 * F.u, 0.4);
  particulate(40, 180, 200, 220, 0.3);
}

// Kind 19: the trench. The hadal dark: a snailfish, pale and soft, drifting
// over the bottom of the world, an amphipod swarm like snow, nothing else.
static void fish_trench(void) {
  water(2, 3, 6, 0, 0, 1, 0.995);
  double floor_y = F.s->h * 0.85;
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, 8, 9, 11, fa(0.95));
  // Amphipod swarm: tiny pale flecks drifting up and sideways.
  for (int i = 0; i < 80; i++) {
    double px = fmod(frnd(i, 211) * F.s->w + F.t * (2.0 + frnd(i, 212) * 4.0) * F.u,
                     (double)F.s->w);
    double py = frnd(i, 213) * F.s->h + sin(F.t * 0.5 + i) * 4.0 * F.u;
    pixelRGBA(F.s, (int)px, (int)py, 160, 165, 170, fa(0.35 * (0.4 + frnd(i, 214) * 0.6)));
  }
  // The snailfish: soft, tadpole-shaped, translucent pink-white, unhurried.
  double fx = F.s->w * (0.5 + 0.3 * sin(F.t * 0.1));
  double fy = floor_y - 30.0 * F.u + sin(F.t * 0.3) * 8.0 * F.u;
  double dir = cos(F.t * 0.1) > 0 ? 1 : -1;
  // Body: a soft teardrop, tail trailing into a filament, faintly lit.
  weapon_glow(F.s, fx, fy, 16.0 * F.u, (const Uint8[]){150, 140, 150}, 25.0 * F.fade);
  filledEllipseRGBA(F.s, (int)fx, (int)fy, (int)(16.0 * F.u), (int)(8.0 * F.u),
                    205, 190, 195, fa(0.8));
  filledEllipseRGBA(F.s, (int)(fx + dir * 10.0 * F.u), (int)(fy - 1.0 * F.u),
                    (int)(8.0 * F.u), (int)(6.0 * F.u), 220, 205, 210, fa(0.85));
  double px = fx - dir * 14.0 * F.u, py = fy;
  for (int seg = 1; seg <= 8; seg++) {
    double nx = px - dir * 5.0 * F.u;
    double ny = fy + sin(F.t * 2.0 + seg * 0.6) * seg * 0.6 * F.u;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                  (int)(3.0 * F.u * (1.0 - seg / 9.0) + 1), 185, 170, 175, fa(0.5));
    px = nx; py = ny;
  }
  // The eye: small, dark, calm.
  pixelRGBA(F.s, (int)(fx + dir * 13.0 * F.u), (int)(fy - 2.0 * F.u), 30, 26, 30, fa(0.8));
  // A faint bioluminescent flicker far off, once in a while.
  double flick = fmod(F.t * 0.05, 1.0);
  if (flick > 0.8) {
    double fa2 = (flick - 0.8) / 0.2;
    pixelRGBA(F.s, (int)(F.s->w * 0.85), (int)(F.s->h * 0.3), 120, 180, 200,
              fa(0.5 * sin(fa2 * SCENE_PI)));
  }
}

// Kind 20: Megapina. The bigfin squid (Magnapinna) hanging in the bathyal
// dark, filmed only a handful of times: a small mantle with huge lateral
// fins, big calm eyes, and ten impossibly long arms that drop a short way,
// bend at a sharp elbow, and trail straight down into the black like puppet
// strings, drifting almost motionless. Nothing else lives here.
static void fish_megapina(void) {
  water(4, 7, 13, 0, 1, 3, 0.99);
  // The animal hovers: a slow figure-of-eight drift, barely moving.
  double mx = F.s->w * (0.5 + 0.06 * sin(F.t * 0.05) + 0.02 * sin(F.t * 0.017));
  double my = F.s->h * (0.24 + 0.03 * sin(F.t * 0.04 + 1.0));
  double body = 34.0 * F.u;
  // The huge fins: wide translucent lobes off the mantle, rippling slowly —
  // the "bigfin" that names it. They flap like a moth at rest.
  double flap = sin(F.t * 0.55);
  for (int side = -1; side <= 1; side += 2) {
    double fw = body * (2.1 + 0.25 * flap * side);
    double fh = body * (0.85 - 0.12 * flap * side);
    filledEllipseRGBA(F.s, (int)(mx + side * body * 1.15), (int)(my - body * 0.25),
                      (int)fw, (int)fh, 96, 74, 80, fa(0.30));
    ellipseRGBA(F.s, (int)(mx + side * body * 1.15), (int)(my - body * 0.25),
                (int)fw, (int)fh, 140, 112, 118, fa(0.4));
    // Fin ribs, faint.
    for (int rib = 0; rib < 3; rib++) {
      double rf = (rib + 1) / 4.0;
      lineRGBA(F.s, (int)(mx + side * body * 0.4), (int)(my - body * 0.25),
               (int)(mx + side * (body * 0.4 + fw * 1.6 * rf)),
               (int)(my - body * 0.25 + (rf - 0.5) * fh * 1.4), 120, 96, 102, fa(0.22));
    }
  }
  // The mantle: a short pale torpedo, tapering up, faintly lit from above.
  filledEllipseRGBA(F.s, (int)mx, (int)(my - body * 0.3), (int)(body * 0.55), (int)(body * 1.05),
                    128, 102, 106, fa(0.85));
  filledEllipseRGBA(F.s, (int)(mx - body * 0.1), (int)(my - body * 0.45),
                    (int)(body * 0.32), (int)(body * 0.7), 156, 130, 132, fa(0.6));
  // The head, wider than the mantle, with the big dark eyes on its sides.
  filledEllipseRGBA(F.s, (int)mx, (int)(my + body * 0.72), (int)(body * 0.62),
                    (int)(body * 0.4), 120, 96, 100, fa(0.9));
  for (int side = -1; side <= 1; side += 2) {
    filledCircleRGBA(F.s, (int)(mx + side * body * 0.48), (int)(my + body * 0.7),
                     (int)(body * 0.2), 16, 14, 20, fa(0.95));
    pixelRGBA(F.s, (int)(mx + side * body * 0.44), (int)(my + body * 0.62),
              200, 210, 220, fa(0.8));
  }
  // Ten arms. Each drops a short proximal segment, bends at a hard elbow
  // (the Magnapinna signature), then hangs straight down for most of the
  // screen height, swaying almost imperceptibly. Drawn back-to-front: the
  // far arms dimmer and thinner, the near arms brighter.
  for (int arm = 0; arm < 10; arm++) {
    double depth = arm / 9.0;                     // 0 = far, 1 = near
    double spread = (arm / 9.0 - 0.5) * 2.0;      // -1..1 across the head
    double dim = 0.4 + depth * 0.6;
    double root_x = mx + spread * body * 0.5;
    double root_y = my + body * 1.0;
    // Proximal segment: out and down at an angle, each arm its own.
    double ang = spread * 0.85 + sin(F.t * 0.11 + arm * 1.7) * 0.06;
    double prox = body * (1.5 + frnd(arm, 221) * 0.8);
    double ex = root_x + sin(ang) * prox;
    double ey = root_y + cos(ang) * prox * 0.8;
    Uint8 ar = (Uint8)(132 * dim), ag = (Uint8)(106 * dim), ab = (Uint8)(110 * dim);
    thickLineRGBA(F.s, (int)root_x, (int)root_y, (int)ex, (int)ey,
                  (int)(2.4 * F.u * dim + 1), ar, ag, ab, fa(0.8));
    // The elbow: a small bright joint, then the long trailing filament.
    filledCircleRGBA(F.s, (int)ex, (int)ey, (int)(1.6 * F.u * dim + 1),
                     (Uint8)(160 * dim), (Uint8)(132 * dim), (Uint8)(136 * dim), fa(0.8));
    double hang = F.s->h * (0.5 + frnd(arm, 222) * 0.28);
    double px = ex, py = ey;
    int segs = 16;
    for (int seg = 1; seg <= segs; seg++) {
      double f = seg / (double)segs;
      // Nearly straight down; a slow travelling wave grows toward the tip.
      double sway = sin(F.t * 0.23 + arm * 1.3 + f * 2.2) * f * f * 14.0 * F.u +
                    sin(F.t * 0.07 + arm) * f * 6.0 * F.u;
      double nx = ex + sway;
      double ny = ey + f * hang;
      thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny,
                    (int)(1.8 * F.u * dim * (1.0 - f * 0.5) + 1), ar, ag, ab,
                    fa(0.75 * (1.0 - f * 0.35)));
      px = nx; py = ny;
    }
  }
  // A faint halo of downwelling light around the animal — the only light
  // for a kilometre in any direction.
  weapon_glow(F.s, mx, my, body * 2.2, (const Uint8[]){90, 80, 100}, 16.0 * F.fade);
  // Marine snow, slow and sparse: the bathyal blizzard.
  for (int i = 0; i < 55; i++) {
    double px = frnd(i, 223) * F.s->w + sin(F.t * 0.1 + i) * 4.0 * F.u;
    double py = fmod(frnd(i, 224) * F.s->h + F.t * (1.5 + frnd(i, 225) * 2.5) * F.u,
                     (double)F.s->h);
    pixelRGBA(F.s, (int)px, (int)py, 150, 155, 165, fa(0.28 * (0.4 + frnd(i, 226) * 0.6)));
  }
  depth_fog(0, 0, 2, 0.4);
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
    case 0: fish_kelp_forest(); break;
    case 1: fish_sardine_run(); break;
    case 2: fish_barracuda_pack(); break;
    case 3: fish_reef_night(); break;
    case 4: fish_jelly_drift(); break;
    case 5: fish_abyss_lure(); break;
    case 6: fish_shark_pass(); break;
    case 7: fish_tide_pool(); break;
    case 8: fish_salmon_run(); break;
    case 9: fish_whale_fall(); break;
    case 10: fish_octopus_den(); break;
    case 11: fish_squid_hunt(); break;
    case 12: fish_vent_field(); break;
    case 13: fish_sargasso(); break;
    case 14: fish_wreck(); break;
    case 15: fish_plankton_bloom(); break;
    case 16: fish_turtle_crossing(); break;
    case 17: fish_eel_garden(); break;
    case 18: fish_ice_dive(); break;
    case 19: fish_trench(); break;
    default: fish_megapina(); break;
  }
}