#include "scene_gallery.h"
#include "gfx_primitives.h"

/*
 * Moon gallery: whole-screen night scenes, kinds 0-11. Each scene is a pure
 * function of (kind, phase, scale, fade, seed) and repaints the whole surface,
 * fading in and out with `fade` over the landscape. The moon is the subject:
 * a real phase-correct disc (terminator ellipse, maria, craters with lit rims,
 * limb darkening, earthshine on the dark side), honest slow motion — libration
 * wobble, drifting cloud banks, a tide that answers the moon. Nothing cute.
 *
 * Shared helpers: a banded night-sky gradient, a seeded star field that dims
 * near the moon, soft halos, drifting cloud banks, ridge silhouettes, a still
 * sea with a broken moon path, and the phase moon itself. All sizes are in
 * u = scale/768 units. Moving things always enter and leave off the screen
 * edges — nothing ever teleports or vanishes in view.
 */

typedef struct {
  RenderTarget *s;
  double u, fade, t;
  Uint32 seed;
} MoonCtx;

static MoonCtx M;

static inline Uint8 ma(double a) { return weapon_alpha(a * 255.0 * M.fade); }

static double mrnd(int i, int salt) {
  return (fx_hash(M.seed + (Uint32)salt * 7919u, (Uint32)i) % 1000) / 1000.0;
}

// Night sky: top colour to horizon colour as ONE vertex-colour gradient quad
// — per-pixel interpolation, no banding at any window size.
static void night(double tr, double tg, double tb, double br, double bg, double bb, double a) {
  double af = ma(a) / 255.0;
  SDL_Vertex v[4];
  v[0].position = {0.0f, 0.0f};
  v[1].position = {(float)M.s->w, 0.0f};
  v[2].position = {(float)M.s->w, (float)M.s->h};
  v[3].position = {0.0f, (float)M.s->h};
  for (int i = 0; i < 4; i++) {
    double f = i >= 2 ? 1.0 : 0.0;
    v[i].color = {(float)((tr + (br - tr) * f) / 255.0),
                  (float)((tg + (bg - tg) * f) / 255.0),
                  (float)((tb + (bb - tb) * f) / 255.0), (float)af};
    v[i].tex_coord = {0, 0};
  }
  static const int idx[6] = {0, 1, 2, 0, 2, 3};
  SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
}

// Seeded star field. Stars dim inside `wash` pixels of (wx, wy) — the moon's
// glare eats the faint ones — and twinkle on their own clocks.
static void stars(int count, double top_frac, double wx, double wy, double wash, double a) {
  for (int i = 0; i < count; i++) {
    double sx = mrnd(i, 31) * M.s->w;
    double sy = mrnd(i, 32) * M.s->h * top_frac;
    double dx = sx - wx, dy = sy - wy;
    double d = sqrt(dx * dx + dy * dy);
    double near = smooth_step(wash * 0.4, wash, d);
    double tw = 0.55 + 0.45 * sin(M.t * (0.6 + mrnd(i, 33) * 1.4) + i * 1.73);
    double alpha = a * (0.3 + mrnd(i, 34) * 0.7) * tw * (0.15 + 0.85 * near);
    if (alpha < 0.02) continue;
    pixelRGBA(M.s, (int)sx, (int)sy, 205, 214, 235, ma(alpha));
    if (i % 23 == 0) {
      filledCircleRGBA(M.s, (int)sx, (int)sy, 2, 150, 170, 220, ma(alpha * 0.25));
      pixelRGBA(M.s, (int)sx, (int)sy, 237, 235, 226, ma(alpha));
    }
  }
}

// Soft round glow: a true radial gradient fan — centre bright, rim
// transparent, per-pixel interpolation. No stacked-circle rings.
static void halo(double x, double y, double r, double cr, double cg, double cb, double a) {
  if (a <= 0.003 || r < 1.0) return;
  SDL_Vertex v[18];
  v[0].position = {(float)x, (float)y};
  v[0].color = {(float)(cr / 255.0), (float)(cg / 255.0), (float)(cb / 255.0),
                (float)(ma(a * 0.55) / 255.0)};
  v[0].tex_coord = {0, 0};
  for (int i = 0; i < 17; i++) {
    double ang = i / 16.0 * 2.0 * M_PI;
    v[i + 1].position = {(float)(x + cos(ang) * r), (float)(y + sin(ang) * r)};
    v[i + 1].color = {(float)(cr / 255.0), (float)(cg / 255.0), (float)(cb / 255.0), 0.0f};
    v[i + 1].tex_coord = {0, 0};
  }
  int idx[48];
  for (int i = 0; i < 16; i++) {
    idx[i * 3] = 0;
    idx[i * 3 + 1] = i + 1;
    idx[i * 3 + 2] = i + 2;
  }
  SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(M.s->renderer, NULL, v, 18, idx, 48);
}

// The moon. `phase` in 0..1: 0 new, 0.25 first quarter, 0.5 full, 0.75 last.
// The terminator is a true ellipse: for each row the lit span runs from the
// bright limb to cos(2*pi*phase)*sqrt(r²-dy²). Maria and craters are hashed
// once from the seed, rotate with a slow libration wobble, and only show on
// the lit side; craters near the terminator catch a lit rim. The dark side
// keeps a faint earthshine disc so the whole body reads as one sphere.
static void moon(double x, double y, double r, double phase, double warm, double a) {
  double lib = sin(M.t * 0.05) * 0.05;              // slow libration in longitude
  double liby = sin(M.t * 0.037 + 1.2) * 0.04;      // and latitude
  double term = cos(SCENE_TAU * phase);             // terminator ellipse factor
  bool waxing = phase < 0.5;                        // lit side: right when waxing
  double side = waxing ? 1.0 : -1.0;
  // Warmth: harvest moons sit low and amber; high moons are cold silver.
  Uint8 lr = (Uint8)(214 + warm * 34), lg = (Uint8)(216 + warm * 10),
        lb = (Uint8)(222 - warm * 60);
  Uint8 mr = (Uint8)(lr * 0.80), mg = (Uint8)(lg * 0.80), mb = (Uint8)(lb * 0.82);
  // Halo first, under everything.
  halo(x, y, r * 2.6, lr, lg, lb, a * 0.16);
  halo(x, y, r * 1.35, lr, lg, lb, a * 0.22);
  // Earthshine: the whole disc, barely there.
  filledCircleRGBA(M.s, (int)x, (int)y, (int)r, 30, 36, 48, ma(a * 0.55));
  // Maria: broad dark basalt plains, fixed to the moon's face. Positions
  // roughly match the real near side (Imbrium, Serenitatis, Tranquillitatis,
  // Crisium, the Oceanus Procellarum sweep down the left).
  static const double maria[][3] = {
      {-0.32, -0.30, 0.26}, {0.06, -0.34, 0.16}, {0.24, -0.12, 0.17},
      {-0.38, 0.06, 0.22}, {-0.16, 0.10, 0.26}, {0.44, -0.28, 0.10},
      {-0.10, 0.38, 0.16}, {0.14, 0.22, 0.12}};
  // Craters: small rings with a bright rim on the sunward side. Tycho low
  // with its rays, Copernicus mid-left, a scatter of the rest.
  static const double crater[][3] = {
      {-0.12, 0.62, 0.06}, {-0.34, -0.02, 0.05}, {0.52, 0.18, 0.045},
      {0.30, 0.48, 0.04}, {-0.58, -0.34, 0.04}, {0.62, -0.06, 0.035},
      {-0.02, -0.62, 0.035}, {0.36, -0.52, 0.03}};
  double cl = cos(lib), sl = sin(lib);
  int ri = (int)r;
  for (int dy = -ri; dy <= ri; dy++) {
    double half = sqrt(fmax(0.0, r * r - (double)dy * dy));
    double tx = term * half;
    double x0, x1;
    if (waxing) { x0 = x + tx; x1 = x + half; }
    else        { x0 = x - half; x1 = x - tx; }
    if (x1 <= x0) continue;
    // Limb darkening per row: the edge of the sphere catches less light.
    double limb = 1.0 - 0.22 * ((double)dy * dy) / (r * r);
    Uint8 rr = (Uint8)(lr * limb), gg = (Uint8)(lg * limb), bb = (Uint8)(lb * limb);
    boxRGBA(M.s, (int)x0, (int)(y + dy), (int)x1, (int)(y + dy), rr, gg, bb, ma(a));
  }
  // Maria, clipped to the lit span row by row (cheap: ellipse rows again).
  for (int m = 0; m < 8; m++) {
    double mx = maria[m][0], my = maria[m][1] + liby, mr2 = maria[m][2];
    double rx = mx * cl - my * sl * 0.3;           // libration slides the face
    double cx = x + rx * r, cy = y + my * r, cr = mr2 * r;
    for (int dy = -(int)cr; dy <= (int)cr; dy++) {
      double half = sqrt(fmax(0.0, cr * cr - (double)dy * dy));
      double sy = y + dy + (cy - y);
      double ddy = sy - y;
      if (fabs(ddy) >= r) continue;
      double dhalf = sqrt(r * r - ddy * ddy);
      double tx = term * dhalf;
      double l0 = waxing ? x + tx : x - dhalf;
      double l1 = waxing ? x + dhalf : x - tx;
      double a0 = fmax(cx - half, l0), a1 = fmin(cx + half, l1);
      if (a1 <= a0) continue;
      // Soft edge: the outer 25% of each plain fades into the highlands.
      double edge = fabs(dy) / cr;
      double soft = 1.0 - smooth_step(0.75, 1.0, edge);
      boxRGBA(M.s, (int)a0, (int)sy, (int)a1, (int)sy, mr, mg, mb, ma(a * 0.34 * soft));
    }
  }
  // Craters: a dark floor and a rim lit from the sunward side.
  for (int c = 0; c < 8; c++) {
    double cx0 = crater[c][0], cy0 = crater[c][1] + liby, cr0 = crater[c][2];
    double rx = cx0 * cl - cy0 * sl * 0.3;
    double cx = x + rx * r, cy = y + cy0 * r, cr = fmax(1.5, cr0 * r);
    double dx = cx - x, dy = cy - y;
    if (dx * dx + dy * dy > (r - cr) * (r - cr)) continue;
    // Lit-side test at the crater centre.
    double dhalf = sqrt(fmax(0.0, r * r - dy * dy));
    double tx = term * dhalf;
    bool lit = waxing ? (dx > tx) : (dx < -tx);
    if (!lit) continue;
    // Floor: a soft darkening, not a stamped disc.
    filledCircleRGBA(M.s, (int)cx, (int)cy, (int)cr, mr, mg, mb, ma(a * 0.30));
    filledCircleRGBA(M.s, (int)cx, (int)cy, (int)(cr * 0.6),
                     (Uint8)(mr * 0.9), (Uint8)(mg * 0.9), (Uint8)(mb * 0.92), ma(a * 0.25));
    // Rim: a thin bright arc on the limb-facing edge only.
    for (int ang = 0; ang < 12; ang++) {
      double th = SCENE_PI * (0.6 + ang / 12.0 * 0.8);   // the limb-facing half
      double rxp = cx - side * cos(th) * cr * 0.9;
      double ryp = cy + sin(th) * cr * 0.9;
      pixelRGBA(M.s, (int)rxp, (int)ryp, lr, lg, lb, ma(a * 0.55));
    }
    // Tycho's rays: the first crater throws faint bright streaks outward.
    if (c == 0 && r > 40.0 * M.u) {
      for (int ray = 0; ray < 7; ray++) {
        double ra = ray / 7.0 * SCENE_TAU + 0.4;
        double rlen = cr * (3.0 + mrnd(ray, 121) * 4.0);
        double ex = cx + cos(ra) * rlen, ey = cy + sin(ra) * rlen;
        double ddx = ex - x, ddy = ey - y;
        if (ddx * ddx + ddy * ddy < r * r * 0.92)
          lineRGBA(M.s, (int)cx, (int)cy, (int)ex, (int)ey, lr, lg, lb, ma(a * 0.10));
      }
    }
  }
  // A fine bright limb on the sunward edge.
  for (int dy = -ri; dy <= ri; dy++) {
    double half = sqrt(fmax(0.0, r * r - (double)dy * dy));
    pixelRGBA(M.s, (int)(x + side * half), (int)(y + dy), 240, 240, 238, ma(a * 0.5));
  }
}

// A drifting cloud bank: a chain of soft ellipses crossing the whole sky.
// `f` is the wrap fraction; banks enter and leave off both edges.
static void cloud_bank(double y, double speed, double width, double thick,
                       double r, double g, double b, double a, int id) {
  double span = M.s->w * 1.6;
  double x = fmod(mrnd(id, 41) * span + M.t * speed * M.u, span) - M.s->w * 0.3;
  int puffs = 7;
  for (int i = 0; i < puffs; i++) {
    double f = i / (double)(puffs - 1);
    double px = x + f * width;
    double py = y + sin(f * SCENE_PI) * -thick * 0.4 + mrnd(id * 9 + i, 42) * thick * 0.5;
    double pr = thick * (0.5 + 0.5 * sin(f * SCENE_PI)) * (0.7 + mrnd(id * 9 + i, 43) * 0.6);
    filledEllipseRGBA(M.s, (int)px, (int)py, (int)(pr * 2.2), (int)pr,
                      (Uint8)r, (Uint8)g, (Uint8)b, ma(a * 0.5));
    filledEllipseRGBA(M.s, (int)px, (int)(py - pr * 0.3), (int)(pr * 1.6), (int)(pr * 0.7),
                      (Uint8)(r + 14), (Uint8)(g + 14), (Uint8)(b + 16), ma(a * 0.35));
  }
}

// A ridge silhouette: three static sines, one smooth quad-strip filled to
// the bottom — moonlit crest fading into darkness below, no 2px steps.
static void ridge(double base, double amp, double r, double g, double b, double a, int salt) {
  int w = M.s->w;
  int step = (int)(3.0 * M.u);
  if (step < 2) step = 2;
  int n = w / step + 2;
  if (n > 512) { n = 512; step = w / 510 + 1; }
  SDL_Vertex v[1024];
  for (int i = 0; i < n; i++) {
    double x = i * step;
    double fx = x / (double)w;
    double y = base + amp * (0.55 * sin(fx * 5.1 + salt * 1.7) +
                             0.30 * sin(fx * 11.3 + salt * 4.2) +
                             0.15 * sin(fx * 23.7 + salt * 2.9));
    v[i].position = {(float)x, (float)y};
    v[i].color = {(float)((r + 14) / 255.0), (float)((g + 14) / 255.0),
                  (float)((b + 16) / 255.0), (float)(ma(a) / 255.0)};
    v[i].tex_coord = {0, 0};
    v[n + i].position = {(float)x, (float)M.s->h};
    v[n + i].color = {(float)(r * 0.45 / 255.0), (float)(g * 0.45 / 255.0),
                    (float)(b * 0.45 / 255.0), (float)(ma(a) / 255.0)};
    v[n + i].tex_coord = {0, 0};
  }
  int idx[3066];
  int o = 0;
  for (int i = 0; i < n - 1; i++) {
    idx[o++] = i; idx[o++] = i + 1; idx[o++] = n + i + 1;
    idx[o++] = i; idx[o++] = n + i + 1; idx[o++] = n + i;
  }
  SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(M.s->renderer, NULL, v, 2 * n, idx, o);
}

// A still sea from `top` down, with a broken moon path under (px, py): a
// column of horizontal glints that waver and widen toward the viewer.
static void sea(double top, double r, double g, double b, double px, double path_a, double a) {
  int h = M.s->h;
  // Water body: ONE vertex-gradient quad, lit at the horizon and sinking
  // into darkness toward the viewer — no bands.
  {
    SDL_Vertex v[4];
    v[0].position = {0.0f, (float)top};
    v[1].position = {(float)M.s->w, (float)top};
    v[2].position = {(float)M.s->w, (float)h};
    v[3].position = {0.0f, (float)h};
    for (int i = 0; i < 4; i++) {
      double f = i >= 2 ? 1.0 : 0.0;
      v[i].color = {(float)(r * (1.0 - f * 0.5) / 255.0),
                    (float)(g * (1.0 - f * 0.5) / 255.0),
                    (float)(b * (1.0 - f * 0.45) / 255.0), (float)(ma(a) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
  }
  // A soft vertical sheen under the moon: one widening gradient trapezoid,
  // bright at the horizon and dissolving toward the viewer.
  {
    double w0 = 10.0 * M.u, w1 = 70.0 * M.u;
    SDL_Vertex v[4];
    v[0].position = {(float)(px - w0), (float)top};
    v[1].position = {(float)(px + w0), (float)top};
    v[2].position = {(float)(px + w1), (float)h};
    v[3].position = {(float)(px - w1), (float)h};
    for (int i = 0; i < 4; i++) {
      v[i].color = {150 / 255.0f, 165 / 255.0f, 190 / 255.0f,
                    (float)(ma(path_a * (i < 2 ? 0.10 : 0.04)) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
  }
  // The moon path: glints scatter wider and longer as they come forward.
  for (int i = 0; i < 160; i++) {
    double f = mrnd(i, 51);
    double gy = top + f * (h - top);
    double spread = (6.0 + f * 70.0) * M.u;
    double gx = px + (mrnd(i, 52) - 0.5) * 2.0 * spread +
                sin(M.t * (0.4 + mrnd(i, 53) * 0.5) + i) * 4.0 * M.u;
    double gw = (2.0 + f * 16.0 * mrnd(i, 54)) * M.u;
    double tw = 0.4 + 0.6 * sin(M.t * (0.8 + mrnd(i, 55)) + i * 2.1);
    boxRGBA(M.s, (int)(gx - gw), (int)gy, (int)(gx + gw), (int)(gy + 1),
            222, 226, 232, ma(path_a * tw * (0.35 + 0.65 * (1.0 - f))));
  }
}

// A bat: two scalloped wings on a flap clock, small and honest.
static void bat(double x, double y, double span, double flap, double a) {
  double lift = sin(flap) * span * 0.45;
  filledTrigonRGBA(M.s, (int)x, (int)y,
                   (int)(x - span), (int)(y - lift),
                   (int)(x - span * 0.45), (int)(y + span * 0.18), 12, 14, 20, ma(a));
  filledTrigonRGBA(M.s, (int)x, (int)y,
                   (int)(x + span), (int)(y - lift),
                   (int)(x + span * 0.45), (int)(y + span * 0.18), 12, 14, 20, ma(a));
  filledEllipseRGBA(M.s, (int)x, (int)y, (int)(span * 0.16), (int)(span * 0.24),
                    14, 16, 22, ma(a));
}

// A pine silhouette: stacked dark triangles on a trunk.
static void pine(double x, double base_y, double h, double a) {
  double w = h * 0.34;
  // Trunk: a lit sliver on the moon side, not a flat box.
  boxRGBA(M.s, (int)(x - h * 0.03), (int)(base_y - h * 0.15),
          (int)(x + h * 0.03), (int)base_y, 6, 10, 14, ma(a));
  boxRGBA(M.s, (int)(x - h * 0.03), (int)(base_y - h * 0.15),
          (int)(x - h * 0.01), (int)base_y, 14, 20, 28, ma(a * 0.7));
  // Tiers: each a gradient trigon — moonlit upper-left edge fading into
  // the dark mass — plus a soft shadow skirt under the boughs.
  for (int tier = 0; tier < 4; tier++) {
    double f = tier / 4.0;
    double ty = base_y - h * (0.15 + f * 0.75);
    double tw = w * (1.0 - f * 0.62);
    SDL_Vertex v[3];
    v[0].position = {(float)(x - tw), (float)ty};
    v[0].color = {22 / 255.0f, 30 / 255.0f, 42 / 255.0f, (float)(ma(a) / 255.0)};
    v[1].position = {(float)(x + tw), (float)ty};
    v[1].color = {5 / 255.0f, 9 / 255.0f, 13 / 255.0f, (float)(ma(a) / 255.0)};
    v[2].position = {(float)x, (float)(ty - h * 0.34)};
    v[2].color = {16 / 255.0f, 24 / 255.0f, 34 / 255.0f, (float)(ma(a) / 255.0)};
    for (int i = 0; i < 3; i++) v[i].tex_coord = {0, 0};
    static const int idx[3] = {0, 1, 2};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 3, idx, 3);
    // Bough shadow: a faint dark skirt under each tier's edge.
    halo(x, ty + h * 0.02, tw * 0.9, 2, 4, 6, a * 0.25);
  }
}

// Kind 0: the full moon over a still sea. The classic — a high silver disc,
// a broken path of light on the water, two ridges headlanding the bay, a
// slow cloud bank that dims the path as it crosses.
static void moon_full_sea(void) {
  night(4, 8, 20, 12, 22, 44, 0.97);
  double mx = M.s->w * 0.62, my = M.s->h * 0.26, r = 52.0 * M.u;
  stars(140, 0.6, mx, my, r * 4.0, 0.8);
  double top = M.s->h * 0.66;
  // Cloud cover dims the path while it crosses the moon's column.
  double cover = 0.0;
  {
    double span = M.s->w * 1.6;
    double cx = fmod(mrnd(1, 41) * span + M.t * 9.0 * M.u, span) - M.s->w * 0.3;
    cover = 1.0 - smooth_step(60.0 * M.u, 220.0 * M.u, fabs(cx + 90.0 * M.u - mx));
  }
  // Headlands first, so the sea laps over their feet.
  ridge(top - 6.0 * M.u, 16.0 * M.u, 8, 14, 24, 0.95, 2);
  sea(top, 16, 30, 52, mx, 0.75 * (1.0 - cover * 0.7), 0.95);
  moon(mx, my, r, 0.5, 0.0, 0.95);
  cloud_bank(M.s->h * 0.24, 9.0, 180.0 * M.u, 22.0 * M.u, 40, 48, 66, 0.5, 1);
  cloud_bank(M.s->h * 0.44, 5.0, 240.0 * M.u, 16.0 * M.u, 30, 38, 54, 0.4, 2);
}

// Kind 1: the phase cycle. One synodic month in 120 s: new to crescent to
// quarter to gibbous to full and back, the terminator a true ellipse. The
// landscape holds still; only the light changes. Earthshine keeps the dark
// side visible through the new moon.
static void moon_phases(void) {
  night(3, 6, 16, 10, 16, 34, 0.97);
  double mx = M.s->w * 0.5, my = M.s->h * 0.34, r = 84.0 * M.u;
  double phase = fmod(M.t / 120.0, 1.0);
  double lit = 0.5 * (1.0 - cos(SCENE_TAU * phase));   // illuminated fraction
  stars(160, 0.75, mx, my, r * (2.0 + lit * 3.0), 0.5 + lit * 0.4);
  ridge(M.s->h * 0.80, 20.0 * M.u, 7, 12, 20, 0.96, 5);
  ridge(M.s->h * 0.88, 14.0 * M.u, 5, 9, 15, 0.97, 9);
  moon(mx, my, r, phase, 0.0, 0.95);
  // A faint ground wash that breathes with the phase.
  boxRGBA(M.s, 0, (int)(M.s->h * 0.80), M.s->w - 1, M.s->h - 1,
          60, 70, 96, ma(0.05 + lit * 0.08));
}

// Kind 2: the harvest moon. A huge amber disc rising out of a wheat field,
// low and warm, with heat-haze shimmer at the horizon, drifting chaff, and
// a combine's silhouette parked at the field edge. It climbs, slowly.
static void moon_harvest(void) {
  night(10, 8, 18, 44, 28, 26, 0.97);
  double rise = smooth_step(0.0, 90.0, fmod(M.t, 120.0));
  double mx = M.s->w * 0.44, r = 96.0 * M.u;
  double my = M.s->h * (0.78 - rise * 0.30);
  stars(90, 0.45, mx, my, r * 3.5, 0.5);
  // Horizon haze: warm bands that waver.
  for (int i = 0; i < 6; i++) {
    double y = M.s->h * (0.62 + i * 0.03) + sin(M.t * 0.7 + i * 1.9) * 1.5 * M.u;
    boxRGBA(M.s, 0, (int)y, M.s->w - 1, (int)(y + 2.0 * M.u),
            120, 70, 40, ma(0.06 - i * 0.008));
  }
  moon(mx, my, r, 0.5, 0.85, 0.95);
  // The wheat field: a gradient body — moonlit gold at the horizon sinking
  // into dark earth toward the viewer — with swaying lit rows on top.
  double top = M.s->h * 0.72;
  {
    SDL_Vertex v[4];
    v[0].position = {0.0f, (float)top};
    v[1].position = {(float)M.s->w, (float)top};
    v[2].position = {(float)M.s->w, (float)M.s->h};
    v[3].position = {0.0f, (float)M.s->h};
    for (int i = 0; i < 4; i++) {
      double f = i >= 2 ? 1.0 : 0.0;
      v[i].color = {(float)((52 - 34 * f) / 255.0), (float)((40 - 26 * f) / 255.0),
                    (float)((22 - 14 * f) / 255.0), (float)(ma(0.97) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
  }
  for (int i = 0; i < 26; i++) {
    double f = i / 26.0;
    double y = top + f * f * (M.s->h - top);
    double sway = sin(M.t * 0.9 + i * 0.7) * (1.0 + f * 3.0) * M.u;
    // Each row: a lit crest line with a dark furrow shadow beneath it.
    boxRGBA(M.s, 0, (int)(y + sway), M.s->w - 1, (int)(y + sway + 1),
            (Uint8)(84 - f * 30), (Uint8)(64 - f * 24), (Uint8)(32 - f * 12),
            ma(0.35 + f * 0.2));
    boxRGBA(M.s, 0, (int)(y + sway + 1), M.s->w - 1, (int)(y + sway + 2 + f * 2.0 * M.u),
            12, 9, 5, ma(0.25 + f * 0.15));
  }
  // Grain: static speckle so the field has material, denser near the viewer.
  for (int i = 0; i < 220; i++) {
    double gx = mrnd(i, 65) * M.s->w;
    double gf = mrnd(i, 66);
    double gy = top + gf * gf * (M.s->h - top);
    int lit = mrnd(i, 67) > 0.55;
    pixelRGBA(M.s, (int)gx, (int)gy, lit ? 120 : 16, lit ? 95 : 12, lit ? 50 : 7,
              ma(0.3 * (1.0 - gf * 0.5)));
  }
  // Stubble rows and a parked combine silhouette at the right edge.
  double cx = M.s->w * 0.86, cy = top + 8.0 * M.u;
  boxRGBA(M.s, (int)(cx - 34.0 * M.u), (int)(cy - 16.0 * M.u),
          (int)(cx + 20.0 * M.u), (int)cy, 10, 8, 8, ma(0.95));
  boxRGBA(M.s, (int)(cx + 6.0 * M.u), (int)(cy - 26.0 * M.u),
          (int)(cx + 20.0 * M.u), (int)(cy - 16.0 * M.u), 10, 8, 8, ma(0.95));
  filledCircleRGBA(M.s, (int)(cx - 20.0 * M.u), (int)cy, (int)(7.0 * M.u), 8, 6, 6, ma(0.95));
  filledCircleRGBA(M.s, (int)(cx + 12.0 * M.u), (int)cy, (int)(5.0 * M.u), 8, 6, 6, ma(0.95));
  boxRGBA(M.s, (int)(cx - 52.0 * M.u), (int)(cy - 8.0 * M.u),
          (int)(cx - 34.0 * M.u), (int)(cy - 4.0 * M.u), 10, 8, 8, ma(0.95));
  // Chaff drifting in the moonlight.
  for (int i = 0; i < 30; i++) {
    double px = fmod(mrnd(i, 61) * M.s->w + M.t * (6.0 + mrnd(i, 62) * 8.0) * M.u,
                     (double)M.s->w);
    double py = M.s->h * (0.5 + mrnd(i, 63) * 0.3) + sin(M.t * 0.8 + i) * 4.0 * M.u;
    pixelRGBA(M.s, (int)px, (int)py, 200, 170, 110, ma(0.2 + mrnd(i, 64) * 0.25));
  }
}

// Kind 3: the moon through cloud. A bright disc behind a fast procession of
// torn banks — silver linings flare where a bank's edge crosses the disc,
// and the whole sky breathes between clear and veiled.
static void moon_clouds(void) {
  night(5, 9, 22, 14, 22, 40, 0.97);
  double mx = M.s->w * 0.55, my = M.s->h * 0.30, r = 46.0 * M.u;
  stars(110, 0.7, mx, my, r * 4.0, 0.6);
  moon(mx, my, r, 0.62, 0.0, 0.9);
  // Five banks at different heights and speeds; the one crossing the moon
  // gets a lit rim on its moonward edge.
  for (int b = 0; b < 5; b++) {
    double y = M.s->h * (0.16 + b * 0.11);
    double speed = (14.0 + b * 6.0) * M.u;
    double span = M.s->w * 1.7;
    double x = fmod(mrnd(b, 71) * span + M.t * speed, span) - M.s->w * 0.35;
    double width = (160.0 + mrnd(b, 72) * 120.0) * M.u;
    double thick = (16.0 + mrnd(b, 73) * 12.0) * M.u;
    cloud_bank(y, speed, width, thick, 26, 32, 48, 0.75, b + 10);
    // Silver lining: if the bank overlaps the moon's row, light its top edge.
    if (fabs(y - my) < thick * 2.0 && x < mx + r && x + width > mx - r) {
      double near = 1.0 - smooth_step(0.0, thick * 2.0, fabs(y - my));
      for (int i = 0; i < 9; i++) {
        double f = i / 8.0;
        double px = x + f * width;
        if (fabs(px - mx) > r * 2.2) continue;
        double py = y - thick * 0.5 + sin(f * SCENE_PI) * -thick * 0.4;
        filledEllipseRGBA(M.s, (int)px, (int)py, (int)(thick * 0.9), (int)(thick * 0.35),
                          190, 200, 220, ma(0.30 * near));
      }
    }
  }
  ridge(M.s->h * 0.86, 18.0 * M.u, 6, 10, 18, 0.96, 3);
}

// Kind 4: earthshine — the old moon in the new moon's arms. A thin waxing
// crescent, the whole dark disc glowing faintly blue-grey from Earth-light,
// Venus bright beside it, and the sea below holding one thin path.
static void moon_earthshine(void) {
  night(3, 6, 18, 10, 18, 38, 0.97);
  double mx = M.s->w * 0.42, my = M.s->h * 0.30, r = 64.0 * M.u;
  stars(150, 0.7, mx, my, r * 2.5, 0.85);
  // Venus: bright, steady, with a small cross of glare.
  double vx = mx + r * 2.4, vy = my + r * 0.9;
  filledCircleRGBA(M.s, (int)vx, (int)vy, 2, 240, 240, 235, ma(0.95));
  lineRGBA(M.s, (int)vx - 6, (int)vy, (int)vx + 6, (int)vy, 220, 225, 235, ma(0.35));
  lineRGBA(M.s, (int)vx, (int)vy - 6, (int)vx, (int)vy + 6, 220, 225, 235, ma(0.35));
  halo(vx, vy, 10.0 * M.u, 200, 210, 230, 0.25);
  double top = M.s->h * 0.72;
  ridge(top - 4.0 * M.u, 12.0 * M.u, 6, 11, 20, 0.95, 7);
  sea(top, 12, 24, 44, mx, 0.35, 0.95);
  moon(mx, my, r, 0.09, 0.0, 0.95);
  // Extra earthshine: the dark disc a touch stronger than the default,
  // with the maria just readable in the blue-grey.
  filledCircleRGBA(M.s, (int)mx, (int)my, (int)(r * 0.97), 44, 52, 70, ma(0.30));
  filledEllipseRGBA(M.s, (int)(mx - r * 0.25), (int)(my - r * 0.15),
                    (int)(r * 0.4), (int)(r * 0.3), 36, 42, 58, ma(0.35));
  filledEllipseRGBA(M.s, (int)(mx + r * 0.2), (int)(my + r * 0.25),
                    (int)(r * 0.25), (int)(r * 0.2), 36, 42, 58, ma(0.3));
}

// Kind 5: the supermoon. A perigee full moon, a third again larger than
// usual, hanging over a city skyline; windows lit, a plane's blinking light
// crossing, and the disc's maria plainly visible. It breathes very slowly.
static void moon_supermoon(void) {
  night(6, 10, 24, 18, 26, 48, 0.97);
  double breathe = 1.0 + 0.015 * sin(M.t * 0.15);
  double mx = M.s->w * 0.5, my = M.s->h * 0.36, r = 118.0 * M.u * breathe;
  stars(80, 0.5, mx, my, r * 2.2, 0.45);
  moon(mx, my, r, 0.5, 0.1, 0.95);
  // The skyline: hashed towers, a few lit windows each.
  double base = M.s->h * 0.90;
  for (int i = 0; i < 14; i++) {
    double bw = (30.0 + mrnd(i, 81) * 40.0) * M.u;
    double bx = i / 14.0 * M.s->w + mrnd(i, 82) * 10.0 * M.u;
    double bh = (40.0 + mrnd(i, 83) * 110.0) * M.u;
    boxRGBA(M.s, (int)bx, (int)(base - bh), (int)(bx + bw), M.s->h - 1,
            8, 12, 20, ma(0.97));
    for (int wnd = 0; wnd < 8; wnd++) {
      if (mrnd(i * 8 + wnd, 84) < 0.55) continue;
      double wx = bx + 4.0 * M.u + mrnd(i * 8 + wnd, 85) * (bw - 8.0 * M.u);
      double wy = base - bh + 6.0 * M.u + mrnd(i * 8 + wnd, 86) * (bh - 12.0 * M.u);
      boxRGBA(M.s, (int)wx, (int)wy, (int)(wx + 2.0 * M.u), (int)(wy + 2.0 * M.u),
              220, 190, 120, ma(0.5 + 0.3 * sin(M.t * 0.3 + wnd)));
    }
  }
  // A plane crossing high, nav lights blinking, entering and leaving off-edge.
  double px = fmod(M.t * 26.0 * M.u, M.s->w * 1.4) - M.s->w * 0.2;
  double py = M.s->h * 0.12 + sin(M.t * 0.4) * 3.0 * M.u;
  pixelRGBA(M.s, (int)px, (int)py, 200, 205, 215, ma(0.7));
  if (fmod(M.t, 1.2) < 0.15)
    pixelRGBA(M.s, (int)px - 3, (int)py, 255, 90, 80, ma(0.9));
  if (fmod(M.t + 0.6, 1.2) < 0.15)
    pixelRGBA(M.s, (int)px + 3, (int)py, 90, 255, 120, ma(0.9));
}

// Kind 6: the wolf moon. A cold January full moon over snow fields and black
// pines; a wolf's silhouette on the near ridge lifts its head and howls on a
// 26 s clock, and snow drifts through the moonlight.
static void moon_wolf(void) {
  night(4, 7, 18, 14, 22, 42, 0.97);
  double mx = M.s->w * 0.68, my = M.s->h * 0.22, r = 44.0 * M.u;
  stars(130, 0.6, mx, my, r * 4.0, 0.8);
  moon(mx, my, r, 0.5, 0.0, 0.95);
  // Snow fields: pale undulating bands.
  double far = M.s->h * 0.68, near = M.s->h * 0.82;
  ridge(far, 14.0 * M.u, 46, 54, 74, 0.95, 4);
  ridge(near, 10.0 * M.u, 62, 70, 92, 0.96, 8);
  // Black pines on the far ridge.
  for (int i = 0; i < 9; i++) {
    double px = (i + 0.3 + mrnd(i, 91) * 0.5) * M.s->w / 9.0;
    double py = far + 14.0 * M.u * (0.55 * sin(px / (double)M.s->w * 5.1 + 4 * 1.7) +
                                   0.30 * sin(px / (double)M.s->w * 11.3 + 4 * 4.2));
    pine(px, py + 4.0 * M.u, (26.0 + mrnd(i, 92) * 18.0) * M.u, 0.95);
  }
  // The wolf on the near ridge: a lean howling silhouette traced from the
  // reference — deep chest, tucked waist, long legs with hocks, brush tail
  // hanging low, neck rising into the raised muzzle. Built from overlapping
  // shapes in one near-black ink so it reads as a single silhouette.
  double t26 = fmod(M.t, 26.0);
  double howl = smooth_step(8, 10, t26) * (1.0 - smooth_step(14, 17, t26));
  // Stand on the ridge crest at the wolf's x, not a fixed height: the ridge
  // undulates, and a fixed wy buried the legs and clipped the head.
  double wx = M.s->w * 0.30;
  double fx = wx / (double)M.s->w;
  double wy = near + 10.0 * M.u * (0.55 * sin(fx * 5.1 + 8 * 1.7) +
                                   0.30 * sin(fx * 11.3 + 8 * 4.2) +
                                   0.15 * sin(fx * 23.7 + 8 * 2.9)) + 2.0 * M.u;
  double s = 16.0 * M.u;
  Uint8 wr = 8, wg = 9, wb = 14;
  Uint8 wa = ma(0.98);
  #define WTRI(x1, y1, x2, y2, x3, y3) \
    filledTrigonRGBA(M.s, (int)(x1), (int)(y1), (int)(x2), (int)(y2), (int)(x3), (int)(y3), wr, wg, wb, wa)
  #define WBOX(x1, y1, x2, y2) \
    boxRGBA(M.s, (int)(x1), (int)(y1), (int)(x2), (int)(y2), wr, wg, wb, wa)
  #define WLINE(x1, y1, x2, y2, w) \
    thickLineRGBA(M.s, (int)(x1), (int)(y1), (int)(x2), (int)(y2), (int)(w), wr, wg, wb, wa)
  // Body: chest deep at the front, waist tucked at the back — two overlapping
  // ellipses plus a connecting quad, not one fat blob.
  double by = wy - s * 1.05;                     // back line
  filledEllipseRGBA(M.s, (int)(wx + s * 0.45), (int)(by + s * 0.18),
                    (int)(s * 0.55), (int)(s * 0.42), wr, wg, wb, wa);   // chest
  filledEllipseRGBA(M.s, (int)(wx - s * 0.55), (int)(by + s * 0.10),
                    (int)(s * 0.48), (int)(s * 0.30), wr, wg, wb, wa);   // hindquarter
  WTRI(wx - s * 0.55, by - s * 0.10, wx + s * 0.50, by - s * 0.18,
       wx + s * 0.40, by + s * 0.45);
  WTRI(wx - s * 0.55, by - s * 0.10, wx + s * 0.40, by + s * 0.45,
       wx - s * 0.50, by + s * 0.32);
  // Legs: front pair straight and long; hind pair with the hock angle.
  // Front legs (near + far, far slightly shorter and offset).
  WLINE(wx + s * 0.52, by + s * 0.30, wx + s * 0.50, wy, s * 0.13);
  WLINE(wx + s * 0.30, by + s * 0.35, wx + s * 0.26, wy, s * 0.12);
  WBOX(wx + s * 0.44, wy - s * 0.06, wx + s * 0.62, wy);   // front paw
  WBOX(wx + s * 0.20, wy - s * 0.06, wx + s * 0.38, wy);
  // Hind legs: thigh down-back to the hock, then the metatarsus forward-down.
  WLINE(wx - s * 0.55, by + s * 0.20, wx - s * 0.78, wy - s * 0.45, s * 0.16);
  WLINE(wx - s * 0.78, wy - s * 0.45, wx - s * 0.62, wy, s * 0.11);
  WBOX(wx - s * 0.70, wy - s * 0.06, wx - s * 0.52, wy);   // hind paw
  WLINE(wx - s * 0.35, by + s * 0.25, wx - s * 0.52, wy - s * 0.42, s * 0.13);
  WLINE(wx - s * 0.52, wy - s * 0.42, wx - s * 0.40, wy, s * 0.10);
  WBOX(wx - s * 0.48, wy - s * 0.06, wx - s * 0.30, wy);
  // Tail: a bushy brush hanging low and back, tip flicking out — thick at
  // the root, tapering, with a fur notch so it reads as hair not a stick.
  double tail_sw = sin(M.t * 0.7) * s * 0.06;
  WLINE(wx - s * 0.90, by + s * 0.02, wx - s * 1.30, by + s * 0.42 + tail_sw, s * 0.30);
  WLINE(wx - s * 1.30, by + s * 0.42 + tail_sw, wx - s * 1.55, by + s * 0.72 + tail_sw, s * 0.24);
  WLINE(wx - s * 1.55, by + s * 0.72 + tail_sw, wx - s * 1.72, by + s * 0.92 + tail_sw * 1.5, s * 0.14);
  WTRI(wx - s * 1.30, by + s * 0.30 + tail_sw, wx - s * 1.50, by + s * 0.55 + tail_sw,
       wx - s * 1.22, by + s * 0.55 + tail_sw);
  // Neck: a short thick column from the chest — a wolf's head sits close
  // above the shoulders, not on a long stalk. The howl lifts the head a
  // little; wide enough that skull and chest read as one animal.
  double lift = howl * s * 0.22;
  double nx = wx + s * 0.72, ny = by - s * 0.38 - lift;
  WTRI(wx + s * 0.10, by - s * 0.20, wx + s * 0.85, by + s * 0.30,
       nx + s * 0.20, ny + s * 0.30);
  WTRI(wx + s * 0.10, by - s * 0.20, nx + s * 0.20, ny + s * 0.30,
       nx - s * 0.25, ny + s * 0.10);
  WLINE(wx + s * 0.55, by - s * 0.10, nx, ny, s * 0.42);
  // Head: small skull, long muzzle pointing up through the howl. The muzzle
  // angle rotates from level (-0.15) to skyward (-1.1) with the howl.
  double hx = nx + s * 0.14, hy = ny - s * 0.14;
  filledEllipseRGBA(M.s, (int)hx, (int)hy, (int)(s * 0.26), (int)(s * 0.22), wr, wg, wb, wa);
  double ma2 = -0.15 - howl * 0.95;              // muzzle angle (radians-ish slope)
  double ml = s * 0.50;                          // muzzle length
  double mx2 = hx + ml * 0.9, my2 = hy + ma2 * ml;
  WTRI(hx + s * 0.02, hy - s * 0.16, mx2, my2, hx + s * 0.18, hy + s * 0.16);
  // Lower jaw, slightly open during the howl.
  double jaw = howl * s * 0.08;
  WTRI(hx + s * 0.08, hy + s * 0.10, mx2 - s * 0.08, my2 + s * 0.10 + jaw,
       hx + s * 0.20, hy + s * 0.20);
  // Ears: one pricked triangle back on the skull, swept back in the howl.
  WTRI(hx - s * 0.18, hy - s * 0.08, hx - s * 0.10 - howl * s * 0.08, hy - s * 0.40,
       hx + s * 0.06, hy - s * 0.12);
  // Chest ruff: a few fur points breaking the smooth chest line.
  WTRI(wx + s * 0.85, by + s * 0.05, wx + s * 1.02, by + s * 0.22,
       wx + s * 0.78, by + s * 0.28);
  WTRI(wx + s * 0.80, by + s * 0.30, wx + s * 0.95, by + s * 0.48,
       wx + s * 0.70, by + s * 0.48);
  #undef WTRI
  #undef WBOX
  #undef WLINE
  // Drifting snow.
  for (int i = 0; i < 60; i++) {
    double sx = fmod(mrnd(i, 93) * M.s->w + sin(M.t * 0.5 + i) * 8.0 * M.u +
                     M.t * 4.0 * M.u, (double)M.s->w);
    double sy = fmod(mrnd(i, 94) * M.s->h + M.t * (8.0 + mrnd(i, 95) * 10.0) * M.u,
                     (double)M.s->h);
    pixelRGBA(M.s, (int)sx, (int)sy, 225, 230, 240, ma(0.25 + mrnd(i, 96) * 0.3));
  }
}

// Kind 7: the lunar eclipse — the real event. A lunar eclipse happens AT
// FULL MOON (the moon passes through Earth's shadow opposite the sun), so
// the disc is full throughout: penumbral dimming, the umbra's curved bite
// creeping across, copper-red totality (Rayleigh-scattered light through
// Earth's atmosphere), then the light returns. Nothing snaps: the shadow
// moves continuously and is fully clear of the disc at both loop ends.
// (The phase CYCLE is kind 1's job; an eclipse is not a phase change.)
static void moon_eclipse(void) {
  night(3, 5, 14, 8, 12, 28, 0.97);
  double mx = M.s->w * 0.5, my = M.s->h * 0.32, r = 60.0 * M.u;
  double t150 = fmod(M.t, 150.0);
  // Earth's shadow crosses left to right over the middle 90 s, fully clear
  // of the disc before and after — the wrap is full-moon to full-moon.
  double cross = smooth_step(30.0, 120.0, t150);
  double sr = r * 2.6;                 // Earth's umbra ~2.6 moon radii
  double travel = r + sr + 4.0 * M.u;
  double sx = mx + (cross * 2.0 - 1.0) * travel;
  double dx = sx - mx;
  double overlap = 1.0 - smooth_step(sr - r, sr + r, fabs(dx));
  double totality = 1.0 - smooth_step((sr - r) * 0.70, sr - r, fabs(dx));
  // Penumbral dimming precedes the umbra: a wider, subtler shadow.
  double pen = 1.0 - smooth_step(sr * 1.5 - r, sr * 1.5 + r, fabs(dx));
  stars(170, 0.75, mx, my, r * 3.0, 0.35 + overlap * 0.55);
  ridge(M.s->h * 0.84, 16.0 * M.u, 6, 10, 18, 0.96, 6);
  // The full moon, dimmed by the penumbra, copper at totality.
  moon(mx, my, r, 0.5, totality * 0.6, 0.95 * (1.0 - pen * 0.25) * (1.0 - totality * 0.85));
  // The umbra: a dark disc with a soft penumbral rim, clipped to the moon.
  // Per-pixel coverage from the umbra's signed distance, so the curved edge
  // advances smoothly — no row-wide boxes popping in as one hard jump.
  if (overlap > 0.01) {
    for (int dy = -(int)r; dy <= (int)r; dy++) {
      double sy = my + dy;
      double mhalf = sqrt(fmax(0.0, r * r - (double)dy * dy));
      for (int ddx = -(int)mhalf; ddx <= (int)mhalf; ddx++) {
        double px2 = mx + ddx;
        double dist = sqrt((px2 - sx) * (px2 - sx) + (sy - my) * (sy - my));
        // 1 inside the umbra core, feathered over ~3 px at the edge.
        double cover = 1.0 - smooth_step(sr - 3.0 * M.u, sr, dist);
        if (cover <= 0.01) continue;
        // Copper at totality, near-black at the bite's edge.
        Uint8 ur = (Uint8)(14 + totality * 96), ug = (Uint8)(10 + totality * 34),
              ub = (Uint8)(12 + totality * 18);
        pixelRGBA(M.s, (int)px2, (int)sy, ur, ug, ub, ma(0.88 * cover));
      }
    }
    // A faint turquoise fringe at the umbra edge (ozone absorption).
    if (totality < 0.9 && overlap > 0.1) {
      for (int dy = -(int)(r * 0.8); dy <= (int)(r * 0.8); dy++) {
        double ddy = dy;
        double shalf = sqrt(fmax(0.0, sr * sr - ddy * ddy));
        double ex = sx - (dx > 0 ? shalf : -shalf);
        if (fabs(ex - mx) < r * 0.95)
          pixelRGBA(M.s, (int)ex, (int)(my + dy), 90, 160, 170, ma(0.25 * overlap));
      }
    }
  }
}

// Kind 8: the moonrise time-lapse. A whole night in 100 s: the moon climbs
// from behind the far ridge to high silver, warming amber at the horizon
// and cooling as it rises, its path stretching across the sea below.
static void moon_rise(void) {
  double p = fmod(M.t / 100.0, 1.0);
  double alt = smooth_step(0.05, 0.9, p);            // 0 at the horizon, 1 high
  // Sky brightens faintly as the moon climbs.
  night(3 + alt * 4, 6 + alt * 5, 16 + alt * 10, 12 + alt * 8, 20 + alt * 8,
        38 + alt * 12, 0.97);
  double mx = M.s->w * (0.30 + p * 0.35);
  double my = M.s->h * (0.74 - alt * 0.52);
  double r = (60.0 - alt * 14.0) * M.u;              // horizon moon looks bigger
  double warm = 1.0 - alt;
  stars(140, 0.65, mx, my, r * 3.5, 0.5 + alt * 0.3);
  double top = M.s->h * 0.76;
  sea(top, 12, 22, 40, mx, 0.30 + alt * 0.25, 0.95);
  ridge(top - 2.0 * M.u, 14.0 * M.u, 7, 12, 22, 0.96, 1);
  moon(mx, my, r, 0.5, warm * 0.8, 0.95);
  // Horizon haze while it is low.
  if (warm > 0.2)
    boxRGBA(M.s, 0, (int)(top - 30.0 * M.u), M.s->w - 1, (int)top,
            110, 70, 40, ma(0.08 * warm));
}

// Kind 9: the tidal moon. A low gibbous moon over a mudflat estuary; the
// tide answers it on a 60 s clock — the water line climbs and falls, the
// moon path stretches and shrinks, and a moored boat rises and settles.
static void moon_tide(void) {
  night(4, 8, 20, 12, 20, 40, 0.97);
  double mx = M.s->w * 0.58, my = M.s->h * 0.24, r = 48.0 * M.u;
  stars(120, 0.6, mx, my, r * 4.0, 0.75);
  moon(mx, my, r, 0.68, 0.05, 0.95);
  double tide = 0.5 + 0.5 * sin(SCENE_TAU * M.t / 60.0);
  double top = M.s->h * (0.80 - tide * 0.14);
  ridge(M.s->h * 0.60, 10.0 * M.u, 8, 13, 22, 0.95, 11);
  // Mudflat: dark ribbed sediment under the water line.
  boxRGBA(M.s, 0, (int)(M.s->h * 0.62), M.s->w - 1, M.s->h - 1, 18, 16, 14, ma(0.96));
  for (int i = 0; i < 12; i++) {
    double y = M.s->h * 0.64 + i * 8.0 * M.u;
    boxRGBA(M.s, 0, (int)y, M.s->w - 1, (int)(y + 1), 30, 26, 22, ma(0.4));
  }
  sea(top, 16, 30, 50, mx, 0.6, 0.9);
  // The tide's edge: a faint wet line where the water stands.
  boxRGBA(M.s, 0, (int)top, M.s->w - 1, (int)(top + 1), 90, 110, 140, ma(0.3));
  // The moored boat: rises with the tide, tips a degree or two.
  double bx = M.s->w * 0.24, by = top - 2.0 * M.u;
  double tip = sin(M.t * 0.6) * 0.04;
  double cp = cos(tip), sp = sin(tip);
  #define BP(ox, oy) (bx + (ox) * cp - (oy) * sp), (by + (ox) * sp + (oy) * cp)
  filledTrigonRGBA(M.s, (int)BP(-26.0 * M.u, 0), (int)BP(26.0 * M.u, 0),
                   (int)BP(16.0 * M.u, 9.0 * M.u), 12, 14, 20, ma(0.97));
  filledTrigonRGBA(M.s, (int)BP(-26.0 * M.u, 0), (int)BP(16.0 * M.u, 9.0 * M.u),
                   (int)BP(-18.0 * M.u, 9.0 * M.u), 12, 14, 20, ma(0.97));
  lineRGBA(M.s, (int)BP(0, 0), (int)BP(0, -22.0 * M.u), 14, 16, 22, ma(0.97));
  #undef BP
  // Mooring line to a post on the flat.
  lineRGBA(M.s, (int)(bx + 20.0 * M.u), (int)by, (int)(bx + 60.0 * M.u),
           (int)(M.s->h * 0.84), 20, 22, 28, ma(0.6));
}

// Kind 10: the bats' moon. A big low moon behind a ruined abbey's window
// arch; bats cross the disc in loose streams on their own clocks, wings
// scalloping, and ivy stirs on the stone.
static void moon_bats(void) {
  night(5, 7, 18, 14, 18, 34, 0.97);
  double mx = M.s->w * 0.5, my = M.s->h * 0.38, r = 78.0 * M.u;
  stars(100, 0.5, mx, my, r * 3.0, 0.6);
  moon(mx, my, r, 0.5, 0.15, 0.95);
  // Bats: each on its own crossing clock, entering and leaving off-edge.
  for (int i = 0; i < 11; i++) {
    double period = 9.0 + mrnd(i, 101) * 8.0;
    double f = fmod(M.t / period + mrnd(i, 102), 1.0);
    double dir = mrnd(i, 103) > 0.5 ? 1.0 : -1.0;
    double bx = M.s->w * (dir > 0 ? -0.1 + f * 1.2 : 1.1 - f * 1.2);
    double by = M.s->h * (0.2 + mrnd(i, 104) * 0.35) +
                sin(M.t * (1.0 + mrnd(i, 105)) + i) * 12.0 * M.u;
    double span = (5.0 + mrnd(i, 106) * 5.0) * M.u;
    bat(bx, by, span, M.t * (7.0 + mrnd(i, 107) * 3.0) + i, 0.9);
  }
  // The abbey ruin: two piers and a broken pointed arch framing the moon.
  // Piers are gradient stone — moonlit inner edge (the moon sits between
  // them), dark outer face — not flat boxes.
  double base = M.s->h * 0.92;
  double pl = M.s->w * 0.18, pr = M.s->w * 0.82, pw = 34.0 * M.u;
  for (int side = 0; side < 2; side++) {
    double px = side == 0 ? pl : pr;
    double ptop = M.s->h * (side == 0 ? 0.18 : 0.24);
    SDL_Vertex v[4];
    v[0].position = {(float)(px - pw / 2), (float)ptop};
    v[1].position = {(float)(px + pw / 2), (float)ptop};
    v[2].position = {(float)(px + pw / 2), (float)base};
    v[3].position = {(float)(px - pw / 2), (float)base};
    // Inner edge lit: left pier's right side, right pier's left side.
    float lit[3] = {26 / 255.0f, 32 / 255.0f, 46 / 255.0f};
    float dark[3] = {6 / 255.0f, 8 / 255.0f, 12 / 255.0f};
    for (int i = 0; i < 4; i++) {
      int inner = side == 0 ? (i == 1 || i == 2) : (i == 0 || i == 3);
      float *c = inner ? lit : dark;
      v[i].color = {c[0], c[1], c[2], (float)(ma(0.97) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
  }
  // Pointed arch: two leaning limbs meeting above the moon, one broken
  // short. Dark mass first, then a moonlit inner rim along each limb.
  thickLineRGBA(M.s, (int)pl, (int)(M.s->h * 0.18), (int)(M.s->w * 0.44),
                (int)(M.s->h * 0.06), (int)(14.0 * M.u), 10, 12, 18, ma(0.97));
  thickLineRGBA(M.s, (int)pr, (int)(M.s->h * 0.24), (int)(M.s->w * 0.60),
                (int)(M.s->h * 0.10), (int)(14.0 * M.u), 10, 12, 18, ma(0.97));
  thickLineRGBA(M.s, (int)(pl + 5.0 * M.u), (int)(M.s->h * 0.18 + 4.0 * M.u),
                (int)(M.s->w * 0.44 + 3.0 * M.u), (int)(M.s->h * 0.06 + 5.0 * M.u),
                (int)(2.0 * M.u), 30, 38, 54, ma(0.5));
  thickLineRGBA(M.s, (int)(pr - 5.0 * M.u), (int)(M.s->h * 0.24 + 4.0 * M.u),
                (int)(M.s->w * 0.60 - 3.0 * M.u), (int)(M.s->h * 0.10 + 5.0 * M.u),
                (int)(2.0 * M.u), 30, 38, 54, ma(0.5));
  // Masonry: seams as dark mortar with a lit stone lip above, staggered
  // vertical joints — relief, not ruled lines.
  for (int i = 0; i < 9; i++) {
    double y = M.s->h * 0.22 + i * (base - M.s->h * 0.22) / 9.0;
    lineRGBA(M.s, (int)(pl - pw / 2), (int)y, (int)(pl + pw / 2), (int)y,
             4, 5, 8, ma(0.7));
    lineRGBA(M.s, (int)(pl - pw / 2), (int)(y - 1.5 * M.u), (int)(pl + pw / 2),
             (int)(y - 1.5 * M.u), 24, 30, 42, ma(0.35));
    double jx = pl + (i % 2 == 0 ? -pw * 0.15 : pw * 0.18);
    lineRGBA(M.s, (int)jx, (int)y, (int)jx,
             (int)(y + (base - M.s->h * 0.22) / 9.0), 4, 5, 8, ma(0.5));
  }
  for (int i = 0; i < 12; i++) {
    double iy = M.s->h * (0.3 + mrnd(i, 108) * 0.55);
    double ix = pl + pw * 0.4 + sin(M.t * 0.7 + i) * 2.0 * M.u;
    filledCircleRGBA(M.s, (int)ix, (int)iy, (int)(2.5 * M.u), 16, 30, 20, ma(0.8));
  }
  boxRGBA(M.s, 0, (int)base, M.s->w - 1, M.s->h - 1, 6, 9, 14, ma(0.97));
}

// Kind 11: the cold moon walk. A high small moon crossing a frozen lake;
// ice cracks catch its light in long seams, a fox's track line crosses the
// foreground, and mist creeps along the far shore. The moon drifts, slowly.
static void moon_ice(void) {
  night(3, 7, 18, 10, 18, 36, 0.97);
  double drift = fmod(M.t / 140.0, 1.0);
  double mx = M.s->w * (0.2 + drift * 0.6), my = M.s->h * 0.18, r = 34.0 * M.u;
  stars(160, 0.55, mx, my, r * 5.0, 0.85);
  moon(mx, my, r, 0.5, 0.0, 0.95);
  double top = M.s->h * 0.62;
  // The frozen lake: one gradient quad, pale blue-grey at the far shore
  // sinking darker toward the viewer — no bands.
  {
    SDL_Vertex v[4];
    v[0].position = {0.0f, (float)top};
    v[1].position = {(float)M.s->w, (float)top};
    v[2].position = {(float)M.s->w, (float)M.s->h};
    v[3].position = {0.0f, (float)M.s->h};
    for (int i = 0; i < 4; i++) {
      double f = i >= 2 ? 1.0 : 0.0;
      v[i].color = {(float)((34 - f * 16) / 255.0), (float)((44 - f * 20) / 255.0),
                    (float)((60 - f * 24) / 255.0), (float)(ma(0.96) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
  }
  // Ice cracks: long bright seams radiating from hashed points, catching
  // the moon where they cross its column.
  for (int i = 0; i < 9; i++) {
    double cx = mrnd(i, 111) * M.s->w;
    double cy = top + mrnd(i, 112) * (M.s->h - top);
    double ang = mrnd(i, 113) * SCENE_TAU;
    double len = (60.0 + mrnd(i, 114) * 160.0) * M.u;
    double ex = cx + cos(ang) * len, ey = cy + sin(ang) * len * 0.3;
    double lit = 1.0 - smooth_step(40.0 * M.u, 200.0 * M.u, fabs(cx - mx));
    lineRGBA(M.s, (int)cx, (int)cy, (int)ex, (int)ey,
             (Uint8)(90 + lit * 120), (Uint8)(110 + lit * 110),
             (Uint8)(140 + lit * 90), ma(0.25 + lit * 0.4));
    // A short branch off each seam.
    double bx = cx + cos(ang) * len * 0.5, by = cy + sin(ang) * len * 0.15;
    lineRGBA(M.s, (int)bx, (int)by, (int)(bx + cos(ang + 0.9) * len * 0.3),
             (int)(by + sin(ang + 0.9) * len * 0.1), 80, 100, 130, ma(0.2 + lit * 0.3));
  }
  // The moon's reflection: a smeared disc on the ice with a short path.
  filledEllipseRGBA(M.s, (int)mx, (int)(top + (M.s->h - top) * 0.3),
                    (int)(r * 0.9), (int)(r * 0.3), 170, 180, 200, ma(0.2));
  for (int i = 0; i < 24; i++) {
    double f = mrnd(i, 116);
    double gy = top + f * (M.s->h - top);
    double gx = mx + (mrnd(i, 117) - 0.5) * (10.0 + f * 40.0) * M.u;
    double gw = (2.0 + f * 8.0) * M.u;
    boxRGBA(M.s, (int)(gx - gw), (int)gy, (int)(gx + gw), (int)(gy + 1),
            200, 210, 225, ma(0.25 * (1.0 - f * 0.6)));
  }
  // Fox tracks: paired prints crossing the foreground in a gentle curve.
  for (int i = 0; i < 16; i++) {
    double f = i / 16.0;
    double tx = M.s->w * (0.05 + f * 0.9);
    double ty = M.s->h * (0.90 - 0.05 * sin(f * SCENE_PI));
    double off = (i % 2 ? 3.0 : -3.0) * M.u;
    filledEllipseRGBA(M.s, (int)tx, (int)(ty + off), (int)(2.0 * M.u), (int)(1.4 * M.u),
                      16, 22, 32, ma(0.7));
  }
  // Far shore: black treeline and creeping mist.
  ridge(top - 4.0 * M.u, 10.0 * M.u, 6, 10, 16, 0.96, 13);
  for (int i = 0; i < 5; i++) {
    double mistx = fmod(mrnd(i, 115) * M.s->w + M.t * (3.0 + i) * M.u,
                        M.s->w * 1.4) - M.s->w * 0.2;
    filledEllipseRGBA(M.s, (int)mistx, (int)(top - 2.0 * M.u),
                      (int)(70.0 * M.u), (int)(6.0 * M.u), 60, 74, 96, ma(0.12));
  }
}

// Length of one moon kind in milliseconds. The phase cycle and the eclipse
// run long so the whole event plays out; the rest keep the family default.
Uint32 moon_kind_duration_ms(int kind) {
  if (kind == 1 || kind == 7) return 150000;
  return 60000;
}

// Photographic post-grade over every kind: a night lens vignettes softly at
// the corners, the atmosphere cools toward the horizon, and a fine static
// film grain breaks up digital flatness — one camera, one night.
static void moon_photo_grade(void) {
  // Atmospheric cooling toward the ground (night air scatters blue).
  {
    SDL_Vertex v[4];
    v[0].position = {0.0f, 0.0f};
    v[1].position = {(float)M.s->w, 0.0f};
    v[2].position = {(float)M.s->w, (float)M.s->h};
    v[3].position = {0.0f, (float)M.s->h};
    for (int i = 0; i < 4; i++) {
      v[i].color = {4 / 255.0f, 6 / 255.0f, 14 / 255.0f,
                    (float)(ma(i >= 2 ? 0.10 : 0.0) / 255.0)};
      v[i].tex_coord = {0, 0};
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(M.s->renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(M.s->renderer, NULL, v, 4, idx, 6);
  }
  // Lens vignette: soft dark radial fans in the four corners.
  double vr = M.s->w * 0.42;
  for (int corner = 0; corner < 4; corner++) {
    double cx = corner % 2 == 0 ? 0 : M.s->w;
    double cy = corner < 2 ? 0 : M.s->h;
    halo(cx, cy, vr, 0, 0, 2, corner < 2 ? 0.30 : 0.38);
  }
  // Film grain: static per-seed luminance speckle, very low alpha.
  int grains = M.s->w * M.s->h / 900;
  for (int i = 0; i < grains; i++) {
    int gx = (int)(mrnd(i, 777) * M.s->w);
    int gy = (int)(mrnd(i, 778) * M.s->h);
    Uint8 c = mrnd(i, 779) > 0.5 ? 255 : 0;
    pixelRGBA(M.s, gx, gy, c, c, c, ma(0.05));
  }
}

void render_moon_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                         Uint32 seed) {
  if (kind < 0 || kind >= MOON_GALLERY_KIND_COUNT) return;
  M.s = surface;
  M.u = scale / 768.0;
  if (M.u < 0.4) M.u = 0.4;
  M.fade = fade;
  M.t = phase / 1000.0;
  M.seed = seed;
  switch (kind) {
    case 0: moon_full_sea(); break;
    case 1: moon_phases(); break;
    case 2: moon_harvest(); break;
    case 3: moon_clouds(); break;
    case 4: moon_earthshine(); break;
    case 5: moon_supermoon(); break;
    case 6: moon_wolf(); break;
    case 7: moon_eclipse(); break;
    case 8: moon_rise(); break;
    case 9: moon_tide(); break;
    case 10: moon_bats(); break;
    case 11: moon_ice(); break;
    default: break;
  }
  // The photographic grade goes over every scene — one camera, one night.
  moon_photo_grade();
}