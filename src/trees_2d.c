#include "trees_internal.h"

/*
 * Trees gallery, 2D scenes (trees kinds 0-4). Every scene is a pure function of
 * (index, phase, scale, fade, seed) and repaints the whole surface. Shared helpers draw
 * with sub-pixel float geometry: tapered limbs, soft glow blobs, leaf kites and
 * vertex-coloured gradients. Mirroring (for reflections) is handled inside the helpers.
 */

typedef struct {
  double r, g, b;
} Rgb;

typedef struct {
  RenderTarget *s;
  int w, h;
  double u;  // scale / 768, the unit all sizes are expressed in
  double fade;
  Uint32 seed;
  double t;           // seconds since the scene started
  SDL_Texture *soft;  // gaussian glow
  SDL_Texture *disc;  // soft-edged disc
  int mirror;
  double mirror_y;
  double amul;
} Ctx;

static Ctx C;
static int dry_run;  // 1: geometry helpers draw nothing (used to measure trees)

static inline Rgb rgb(double r, double g, double b) {
  Rgb c = {r, g, b};
  return c;
}

static inline Rgb mixc(Rgb a, Rgb b, double t) {
  return rgb(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t);
}

static inline Rgb scalec(Rgb a, double k) { return rgb(a.r * k, a.g * k, a.b * k); }

static inline double clamp01(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

static inline double mixd(double a, double b, double t) { return a + (b - a) * t; }

static inline Uint8 u8(double v) { return (Uint8)(v < 0.0 ? 0.0 : (v > 255.0 ? 255.0 : v + 0.5)); }

static inline Uint8 al(double a) { return u8(a * 255.0 * C.fade * C.amul); }

static inline double rnd(int i, int salt) { return hash_noise(i, salt, C.seed); }

static inline double my(double y) { return C.mirror ? 2.0 * C.mirror_y - y : y; }

static inline double wrapd(double v, double period) {
  double r = fmod(v, period);
  return r < 0.0 ? r + period : r;
}

static inline double fbm(double x, int salt) {
  Uint32 s = C.seed + (Uint32)salt * 7919u;
  return smooth_noise(x, salt * 3.7, s) * 0.55 +
         smooth_noise(x * 2.3 + 11.0, salt * 1.9, s + 1) * 0.3 +
         smooth_noise(x * 5.1 + 29.0, salt * 5.3, s + 2) * 0.15;
}

static SDL_FColor fcol(Rgb c, double a) {
  SDL_FColor f = {(float)(u8(c.r) / 255.0), (float)(u8(c.g) / 255.0), (float)(u8(c.b) / 255.0),
                  (float)(al(a) / 255.0)};
  return f;
}

// Polygon of 3 or 4 vertices with per-vertex colour and alpha (alpha 0..1, fade applied here).
static void poly(int n, const double *x, const double *y, const Rgb *c, const double *a,
                 SDL_BlendMode mode) {
  if (dry_run) return;
  SDL_Vertex v[4];
  int opaque = mode == SDL_BLENDMODE_BLEND;
  for (int i = 0; i < n; i++) {
    v[i].position.x = (float)x[i];
    v[i].position.y = (float)my(y[i]);
    v[i].color = fcol(c[i], a[i]);
    v[i].tex_coord.x = 0;
    v[i].tex_coord.y = 0;
    if (v[i].color.a < 0.999f) opaque = 0;
  }
  if (opaque) mode = SDL_BLENDMODE_NONE;
  static const int idx[6] = {0, 1, 2, 0, 2, 3};
  SDL_SetRenderDrawBlendMode(C.s->renderer, mode);
  SDL_RenderGeometry(C.s->renderer, NULL, v, n, idx, n == 4 ? 6 : 3);
}

static void quad_flat(double x0, double y0, double x1, double y1, double x2, double y2, double x3,
                      double y3, Rgb c, double a) {
  double x[4] = {x0, x1, x2, x3}, y[4] = {y0, y1, y2, y3};
  Rgb cc[4] = {c, c, c, c};
  double aa[4] = {a, a, a, a};
  poly(4, x, y, cc, aa, SDL_BLENDMODE_BLEND);
}

static void tri_flat(double x0, double y0, double x1, double y1, double x2, double y2, Rgb c,
                     double a) {
  double x[3] = {x0, x1, x2}, y[3] = {y0, y1, y2};
  Rgb cc[3] = {c, c, c};
  double aa[3] = {a, a, a};
  poly(3, x, y, cc, aa, SDL_BLENDMODE_BLEND);
}

// Axis-aligned vertical gradient band from y0 (colour ct, alpha at) to y1 (cb, ab), drawn as
// thin flat rects (much cheaper than a vertex-coloured gradient in the software renderer).
static void vgrad(double y0, double y1, Rgb ct, Rgb cb, double at, double ab, SDL_BlendMode mode) {
  if (y1 < y0) return;
  int step = (int)(3.0 * (C.u > 1.0 ? C.u : 1.0));
  int iy0 = (int)floor(y0 + 0.5), iy1 = (int)floor(y1 + 0.5);
  int n = (iy1 - iy0) / step + 1;
  SDL_Renderer *rr = C.s->renderer;
  for (int i = 0; i < n; i++) {
    int ya = iy0 + i * step, yb = ya + step;
    if (yb > iy1) yb = iy1;
    if (yb <= ya) break;
    double k = (i + 0.5) / n;
    Rgb c = mixc(ct, cb, k);
    Uint8 a8 = al(mixd(at, ab, k));
    SDL_SetRenderDrawColor(rr, u8(c.r), u8(c.g), u8(c.b), a8);
    SDL_SetRenderDrawBlendMode(
        rr, a8 == 255 && mode == SDL_BLENDMODE_BLEND ? SDL_BLENDMODE_NONE : mode);
    SDL_FRect fr = {0.0f, (float)ya, (float)C.w, (float)(yb - ya)};
    SDL_RenderFillRect(rr, &fr);
  }
}

// Tapered limb between two points with a width at each end.
static void limb(double x0, double y0, double w0, double x1, double y1, double w1, Rgb c,
                 double a) {
  double dx = x1 - x0, dy = y1 - y0;
  double len = sqrt(dx * dx + dy * dy);
  if (len < 0.01) return;
  double nx = -dy / len, ny = dx / len;
  quad_flat(x0 + nx * w0 * 0.5, y0 + ny * w0 * 0.5, x0 - nx * w0 * 0.5, y0 - ny * w0 * 0.5,
            x1 - nx * w1 * 0.5, y1 - ny * w1 * 0.5, x1 + nx * w1 * 0.5, y1 + ny * w1 * 0.5, c, a);
}

// Textured, tinted blob (glow or disc); `mode` is BLEND or ADD.
static void blob_tex(SDL_Texture *tx, double cx, double cy, double rx, double ry, Rgb c, double a,
                     SDL_BlendMode mode, double rot) {
  if (dry_run || !tx || rx < 0.3 || ry < 0.3) return;
  cy = my(cy);
  double m = rx > ry ? rx : ry;
  if (cx + m < 0 || cx - m > C.w || cy + m < 0 || cy - m > C.h) return;
  Uint8 al8 = al(a);
  if (al8 == 0) return;
  SDL_SetTextureColorMod(tx, u8(c.r), u8(c.g), u8(c.b));
  SDL_SetTextureAlphaMod(tx, al8);
  SDL_SetTextureBlendMode(tx, mode);
  SDL_FRect d = {(float)(cx - rx), (float)(cy - ry), (float)(rx * 2), (float)(ry * 2)};
  if (rot != 0.0)
    SDL_RenderTextureRotated(C.s->renderer, tx, NULL, &d, rot, NULL, SDL_FLIP_NONE);
  else
    SDL_RenderTexture(C.s->renderer, tx, NULL, &d);
}

static void glow(double cx, double cy, double r, Rgb c, double a) {
  blob_tex(C.soft, cx, cy, r, r, c, a, SDL_BLENDMODE_ADD, 0);
}

static void glow_blend(double cx, double cy, double rx, double ry, Rgb c, double a) {
  blob_tex(C.soft, cx, cy, rx, ry, c, a, SDL_BLENDMODE_BLEND, 0);
}

static void puff(double cx, double cy, double rx, double ry, Rgb c, double a) {
  blob_tex(C.disc, cx, cy, rx, ry, c, a, SDL_BLENDMODE_BLEND, 0);
}

// Lumpy flat-shaded blob (a cheap, crisp alternative to puff for foliage masses).
static void lump_mode(double cx, double cy, double rx, double ry, Rgb c, double a, int key,
                      SDL_BlendMode mode) {
  static constexpr int N = 11;
  if (dry_run || rx < 0.5 || ry < 0.5) return;
  cy = my(cy);
  double m = rx > ry ? rx : ry;
  if (cx + m < 0 || cx - m > C.w || cy + m < 0 || cy - m > C.h) return;
  SDL_Vertex v[N + 1];
  int idx[N * 3];
  SDL_FColor col = fcol(c, a);
  int opaque = col.a > 0.999f;
  v[0].position.x = (float)cx;
  v[0].position.y = (float)cy;
  v[0].color = col;
  v[0].tex_coord.x = v[0].tex_coord.y = 0;
  for (int i = 0; i < N; i++) {
    double ang = (i + 0.35 * (rnd(key, 70 + i) - 0.5)) * SCENE_TAU / N;
    double k = 0.82 + 0.3 * rnd(key, 90 + i);
    v[i + 1].position.x = (float)(cx + cos(ang) * rx * k);
    v[i + 1].position.y = (float)(cy + sin(ang) * ry * k);
    v[i + 1].color = col;
    v[i + 1].tex_coord.x = v[i + 1].tex_coord.y = 0;
    idx[i * 3] = 0;
    idx[i * 3 + 1] = i + 1;
    idx[i * 3 + 2] = (i + 1) % N + 1;
  }
  SDL_SetRenderDrawBlendMode(C.s->renderer,
                             (opaque && mode == SDL_BLENDMODE_BLEND) ? SDL_BLENDMODE_NONE : mode);
  SDL_RenderGeometry(C.s->renderer, NULL, v, N + 1, idx, N * 3);
}

static void lump(double cx, double cy, double rx, double ry, Rgb c, double a, int key) {
  lump_mode(cx, cy, rx, ry, c, a, key, SDL_BLENDMODE_BLEND);
}

// Leaf / petal kite centred on (x, y) pointing along `ang` radians.
static void leaf(double x, double y, double len, double wid, double ang, Rgb c, double a) {
  double ca = cos(ang), sa = sin(ang);
  double hl = len * 0.5, hw = wid * 0.5;
  double px[4] = {x + ca * hl, x + ca * len * 0.1 - sa * hw, x - ca * hl,
                  x + ca * len * 0.1 + sa * hw};
  double py[4] = {y + sa * hl, y + sa * len * 0.1 + ca * hw, y - sa * hl,
                  y + sa * len * 0.1 - ca * hw};
  Rgb cc[4] = {c, c, c, c};
  double aa[4] = {a, a, a, a};
  poly(4, px, py, cc, aa, SDL_BLENDMODE_BLEND);
}

static void dot(double x, double y, double r, Rgb c, double a) {
  quad_flat(x - r, y - r, x + r, y - r, x + r, y + r, x - r, y + r, c, a);
}

static void star_field(int count, double ymax, double bright, int salt) {
  for (int i = 0; i < count; i++) {
    double x = rnd(i, salt) * C.w;
    double y = rnd(i, salt + 1) * ymax;
    double mag = rnd(i, salt + 2);
    double tw = 0.65 + 0.35 * sin(C.t * (0.8 + mag * 2.2) + i * 1.7);
    double a = (0.25 + 0.55 * mag * mag) * tw * bright * clamp01(1.0 - y / ymax * 0.6);
    Rgb col = mixc(rgb(190, 205, 255), rgb(255, 235, 205), rnd(i, salt + 3));
    double r = (mag > 0.93 ? 1.6 : 0.8) * (C.u > 1.2 ? C.u * 0.8 : 1.0);
    dot(x, y, r, col, a);
    if (mag > 0.965) glow(x, y, 7 * C.u + 2, col, 0.18 * tw * bright);
  }
}

// A ridge line: ridge_y gives the height of the horizon silhouette at x.
typedef struct {
  double base, amp, freq, xoff;
  int salt;
} Ridge;

static double ridge_y(const Ridge *r, double x) {
  return r->base - r->amp * (fbm(x * r->freq + r->xoff, r->salt) - 0.4) * 2.0;
}

// Strip hugging the ridge from y = ridge to y = ridge + thick, colour top -> bot.
static void ridge_strip(const Ridge *r, double thick, Rgb top, Rgb bot, double alpha,
                        double clip_y) {
  enum { MAXC = 400 };
  SDL_Vertex v[MAXC * 2];
  int idx[MAXC * 6];
  int step = (int)(C.w / 300.0) + 1;
  if (step < 3) step = 3;
  int n = C.w / step + 2;
  if (n > MAXC) n = MAXC;
  for (int i = 0; i < n; i++) {
    double x = i * step;
    double y0 = ridge_y(r, x), y1 = y0 + thick;
    if (y1 > clip_y) y1 = clip_y;
    v[i * 2].position.x = v[i * 2 + 1].position.x = (float)x;
    v[i * 2].position.y = (float)my(y0);
    v[i * 2 + 1].position.y = (float)my(y1);
    v[i * 2].color = fcol(top, alpha);
    v[i * 2 + 1].color = fcol(bot, alpha);
    v[i * 2].tex_coord.x = v[i * 2].tex_coord.y = 0;
    v[i * 2 + 1].tex_coord.x = v[i * 2 + 1].tex_coord.y = 0;
  }
  int ni = 0;
  for (int i = 0; i + 1 < n; i++) {
    idx[ni++] = i * 2;
    idx[ni++] = i * 2 + 1;
    idx[ni++] = i * 2 + 2;
    idx[ni++] = i * 2 + 1;
    idx[ni++] = i * 2 + 3;
    idx[ni++] = i * 2 + 2;
  }
  SDL_SetRenderDrawBlendMode(
      C.s->renderer, alpha * C.fade * C.amul >= 0.999 ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
  SDL_RenderGeometry(C.s->renderer, NULL, v, n * 2, idx, ni);
}

// Opaque fill below the ridge: flat `bot` colour underneath, a gradient strip along the top.
static void ridge_fill(const Ridge *r, Rgb top, Rgb bot, double bottom_y) {
  ridge_strip(r, bottom_y + 100000.0, bot, bot, 1.0, bottom_y);
  ridge_strip(r, C.h * 0.06, top, bot, 1.0, bottom_y);
}

// ---------------------------------------------------------------------------------------
// Procedural tree

#define MAX_TIPS 1400

typedef struct {
  double x, y, r;
  double ang;
  int lvl;
  Uint32 id;
  double dist;  // path length from the root, in px
} Tip;

typedef struct {
  int depth;
  double len_ratio, taper, spread, droop, up, curl;
  double wind, wspeed, wphase;
  double fork3;
  int fill_levels;  // how many of the last levels leave foliage anchors
  Rgb bark, rim;
  double rim_a, rim_side;
  int vein;  // 1: glowing veins along the limbs (the pulse travels up from the roots)
  Rgb vein_col;
  double vein_a, vein_dir;
  double min_w;
  int max_tips;  // grow_tree_best penalises candidates with more foliage anchors than this
} TreeP;

static Tip tips[MAX_TIPS];
static int ntips;

static double wrap_pi(double a) {
  while (a > SCENE_PI) a -= SCENE_TAU;
  while (a < -SCENE_PI) a += SCENE_TAU;
  return a;
}

static void grow(const TreeP *p, double x, double y, double ang, double len, double wid, int lvl,
                 Uint32 id, double dist) {
  int ii = (int)(id & 0x7fffffff);
  double gust = 0.7 + 0.3 * sin(C.t * 0.31 + p->wphase);
  double sway = p->wind * gust * sin(C.t * p->wspeed + p->wphase + x * 0.004 + lvl * 0.55) *
                (0.002 + 0.0035 * lvl);
  ang += sway;
  double bend = (rnd(ii, 3) - 0.5) * p->curl + p->droop * sin(ang);
  double a1 = ang + bend * 0.3, a2 = ang + bend;
  double mx = x + sin(a1) * len * 0.5, my_ = y - cos(a1) * len * 0.5;
  double ex = mx + sin(a2) * len * 0.5, ey = my_ - cos(a2) * len * 0.5;
  if (wid < p->min_w) wid = p->min_w;
  double w1 = wid * p->taper;
  if (w1 < p->min_w) w1 = p->min_w;
  double wm = (wid + w1) * 0.5;

  limb(x, y, wid, mx, my_, wm, p->bark, 1.0);
  limb(mx, my_, wm, ex, ey, w1, p->bark, 1.0);
  if (w1 > 4.0 * C.u) puff(ex, ey, w1 * 0.62, w1 * 0.62, p->bark, 1.0);
  if (wid > 2.4 * C.u && p->rim_a > 0) {
    double s = cos(a1) * p->rim_side >= 0 ? 1.0 : -1.0;
    limb(x + cos(a1) * s * wid * 0.27, y + sin(a1) * s * wid * 0.27, wid * 0.3,
         ex + cos(a2) * s * w1 * 0.27, ey + sin(a2) * s * w1 * 0.27, w1 * 0.3, p->rim, p->rim_a);
  }
  double nd = dist + len;
  if (p->vein && wid > 1.6 * C.u) {
    double ph = p->vein_dir * nd / (320.0 * C.u) - C.t / 7.0;
    double pulse = pow(0.5 + 0.5 * sin(ph * SCENE_TAU), 3.0);
    double vw = wid * 0.16 + 0.6;
    double va = p->vein_a * (0.45 + 0.9 * pulse);
    limb(x, y, vw, mx, my_, vw * 0.9, p->vein_col, va);
    limb(mx, my_, vw * 0.9, ex, ey, vw * 0.75, p->vein_col, va);
    if (wid > 5.0 * C.u)
      glow((x + ex) * 0.5, (y + ey) * 0.5, wid * 1.4 + 6 * C.u, p->vein_col, 0.08 + 0.2 * pulse);
  }

  if (lvl >= p->depth - p->fill_levels && ntips < MAX_TIPS) {
    Tip *t = &tips[ntips++];
    t->x = ex;
    t->y = ey;
    t->r = len;
    t->ang = a2;
    t->lvl = lvl;
    t->id = id;
    t->dist = nd;
  }
  if (lvl >= p->depth) return;

  int n = rnd(ii, 5) < p->fork3 ? 3 : 2;
  for (int k = 0; k < n; k++) {
    double h = rnd(ii, 10 + k);
    double da;
    if (n == 2)
      da = (k == 0 ? -1.0 : 1.0) * p->spread * (0.55 + 0.9 * h);
    else
      da = (k - 1) * p->spread * (0.7 + 0.6 * h) + (h - 0.5) * 0.15;
    double ca = wrap_pi(a2 + da);
    ca -= ca * p->up;
    double cl = len * p->len_ratio * (0.82 + 0.3 * rnd(ii, 20 + k));
    grow(p, ex, ey, ca, cl, w1, lvl + 1, id * 3u + (Uint32)k + 1u, nd);
  }
}

static void grow_tree(const TreeP *p, double x, double y, double ang, double len, double wid,
                      Uint32 id) {
  ntips = 0;
  grow(p, x, y, ang, len, wid, 0, id, 0);
}

// Grows the candidate (id0 .. id0+tries-1) whose crown is best centred over target_x and fits the
// screen, so every seed gives a balanced tree. Measured without wind so it never jumps.
static void grow_tree_best(const TreeP *p, double x, double y, double ang, double len, double wid,
                           Uint32 id0, int tries, double margin, double target_x) {
  // The pick only depends on the arguments, so remember it between frames (tiny table).
  enum { CACHE = 8 };
  static Uint32 cache_key[CACHE];
  static Uint32 cache_val[CACHE];
  static int cache_used[CACHE];
  Uint32 key = fx_hash((unsigned)(x * 4.0), (unsigned)(y * 4.0));
  key = fx_hash(key, (unsigned)(len * 4.0) ^ ((unsigned)(wid * 4.0) << 13));
  key = fx_hash(key, id0 ^ (unsigned)(ang * 1000.0) ^ ((unsigned)(target_x * 4.0) << 7));
  key = fx_hash(key, (unsigned)p->depth * 31u + (unsigned)(p->spread * 1000.0) +
                         (unsigned)(p->up * 1000.0) * 7u + (unsigned)(p->fork3 * 1000.0) * 13u +
                         (unsigned)(p->droop * 1000.0) * 17u + (unsigned)(p->curl * 1000.0) * 19u +
                         (unsigned)(p->len_ratio * 1000.0) * 23u);
  for (int c = 0; c < CACHE; c++) {
    if (cache_used[c] && cache_key[c] == key) {
      grow_tree(p, x, y, ang, len, wid, cache_val[c]);
      return;
    }
  }
  Uint32 best = id0;
  double best_score = 1e30;
  TreeP q = *p;
  q.wind = 0;
  q.vein = 0;
  q.rim_a = 0;
  dry_run = 1;
  for (int k = 0; k < tries; k++) {
    grow_tree(&q, x, y, ang, len, wid, id0 + (Uint32)k * 977u);
    double sx = 0, lo = 1e9, hi = -1e9, top = 1e9;
    for (int i = 0; i < ntips; i++) {
      sx += tips[i].x;
      if (tips[i].x < lo) lo = tips[i].x;
      if (tips[i].x > hi) hi = tips[i].x;
      if (tips[i].y < top) top = tips[i].y;
    }
    double score =
        ntips ? fabs(sx / ntips - target_x) + 0.5 * fabs((target_x - lo) - (hi - target_x)) : 1e9;
    if (lo < margin) score += (margin - lo) * 4;
    if (hi > C.w - margin) score += (hi - (C.w - margin)) * 4;
    if (top < C.h * 0.06) score += (C.h * 0.06 - top) * 4;
    score -= (y - top) * 0.2;
    if (p->max_tips > 0 && ntips > p->max_tips) score += (ntips - p->max_tips) * 6.0;
    if (score < best_score) {
      best_score = score;
      best = id0 + (Uint32)k * 977u;
    }
  }
  dry_run = 0;
  static int next_slot;
  cache_key[next_slot] = key;
  cache_val[next_slot] = best;
  cache_used[next_slot] = 1;
  next_slot = (next_slot + 1) % CACHE;
  grow_tree(p, x, y, ang, len, wid, best);
}

static TreeP tree_defaults(void) {
  TreeP p;
  memset(&p, 0, sizeof p);
  p.depth = 8;
  p.len_ratio = 0.76;
  p.taper = 0.7;
  p.spread = 0.5;
  p.up = 0.05;
  p.curl = 0.2;
  p.wind = 1.0;
  p.wspeed = 1.3;
  p.fork3 = 0.12;
  p.bark = rgb(10, 14, 20);
  p.rim = rgb(90, 110, 140);
  p.rim_side = -1;
  p.min_w = 1.0;
  p.vein_col = rgb(80, 240, 220);
  p.vein_a = 0.8;
  p.vein_dir = 1.0;
  return p;
}

// SCENES_BEGIN

// Stepped edge darkening (flat rect frames are far cheaper than gradients).
static void vignette(double strength) {
  static constexpr int STEPS = 16;
  double bw = C.w * 0.2, bh = C.h * 0.2;
  SDL_Renderer *rr = C.s->renderer;
  for (int i = 0; i < STEPS; i++) {
    double k = 1.0 - (i + 0.5) / STEPS;
    Uint8 a8 = al(strength * k * k * 0.55);
    if (a8 == 0) continue;
    SDL_SetRenderDrawColor(rr, 0, 0, 4, a8);
    SDL_SetRenderDrawBlendMode(rr, SDL_BLENDMODE_BLEND);
    int x0 = (int)(bw * i / STEPS), x1 = (int)(bw * (i + 1) / STEPS);
    int y0 = (int)(bh * i / STEPS), y1 = (int)(bh * (i + 1) / STEPS);
    SDL_FRect r1[4] = {{(float)x0, (float)y0, (float)(x1 - x0), (float)(C.h - 2 * y0)},
                       {(float)(C.w - x1), (float)y0, (float)(x1 - x0), (float)(C.h - 2 * y0)},
                       {(float)x1, (float)y0, (float)(C.w - 2 * x1), (float)(y1 - y0)},
                       {(float)x1, (float)(C.h - y1), (float)(C.w - 2 * x1), (float)(y1 - y0)}};
    SDL_RenderFillRects(rr, r1, 4);
  }
}

// Horizontal haze band peaking at yc, drawn as thin alpha rows.
static void mist_band(double yc, double half_h, Rgb c, double a) {
  int step = (int)(4.0 * (C.u > 1.0 ? C.u : 1.0));
  int y0 = (int)(yc - half_h), y1 = (int)(yc + half_h);
  SDL_Renderer *rr = C.s->renderer;
  for (int y = y0; y < y1; y += step) {
    double f = 1.0 - fabs((y + step * 0.5 - yc) / half_h);
    Uint8 a8 = al(a * f);
    if (a8 == 0) continue;
    SDL_SetRenderDrawColor(rr, u8(c.r), u8(c.g), u8(c.b), a8);
    SDL_SetRenderDrawBlendMode(rr, SDL_BLENDMODE_BLEND);
    SDL_FRect fr = {0.0f, (float)(my(y + step) < my(y) ? my(y + step) : my(y)), (float)C.w,
                    (float)step};
    SDL_RenderFillRect(rr, &fr);
  }
}

static void grass_blades(const Ridge *r, int count, double hmin, double hmax, Rgb col, double a,
                         int salt, double ymargin) {
  for (int i = 0; i < count; i++) {
    double x = rnd(i, salt) * (C.w + 20) - 10;
    double hgt = (hmin + (hmax - hmin) * rnd(i, salt + 1)) * C.u;
    double y = ridge_y(r, x) + ymargin * C.u;
    double lean = sin(C.t * 1.4 + x * 0.02 + i) * hgt * 0.28 + hgt * (rnd(i, salt + 2) - 0.5) * 0.5;
    double bw = (1.0 + 1.6 * rnd(i, salt + 3)) * C.u;
    tri_flat(x - bw, y, x + bw, y, x + lean, y - hgt, col, a);
  }
}

// Scene 0: "Moonlit Oak" - a lacy fractal oak swaying under a huge moon, leaves drifting down.
static void scene_moon_oak(void) {
  double W = C.w, H = C.h, u = C.u;
  double hz = H * 0.80;
  vgrad(0, hz * 0.6, rgb(3, 6, 20), rgb(13, 22, 52), 1, 1, SDL_BLENDMODE_BLEND);
  vgrad(hz * 0.6, H, rgb(13, 22, 52), rgb(52, 74, 108), 1, 1, SDL_BLENDMODE_BLEND);
  star_field((int)(W * H / 3500.0) + 20, hz * 0.7, 1.0, 100);

  double mr = 58 * u;
  double mx = W * (0.17 + 0.1 * rnd(1, 900)) + (C.t - 30.0) * 0.8 * u;
  double mvy = H * 0.24 - sin(C.t / 60.0 * SCENE_PI) * 10 * u;
  glow(mx, mvy, mr * 3.4, rgb(70, 96, 150), 0.4);
  glow(mx, mvy, mr * 2.1, rgb(120, 150, 190), 0.28);
  glow(mx, mvy, mr * 1.4, rgb(190, 210, 225), 0.22);
  filledCircleRGBA(C.s, (int)mx, (int)mvy, (int)mr, 214, 222, 226, al(1.0));
  for (int i = 0; i < 9; i++) {
    double a = rnd(i, 910) * SCENE_TAU, d = sqrt(rnd(i, 911)) * mr * 0.78;
    double cr = (0.06 + 0.13 * rnd(i, 912)) * mr;
    puff(mx + cos(a) * d, mvy + sin(a) * d, cr, cr, rgb(165, 178, 192), 0.2);
  }
  puff(mx - mr * 0.22, mvy - mr * 0.25, mr * 0.9, mr * 0.9, rgb(245, 248, 240), 0.10);

  // thin cloud banks drifting across the moon
  for (int c = 0; c < 3; c++) {
    double cy = H * (0.07 + 0.16 * c + 0.1 * (c > 0)) + rnd(c, 920) * 20 * u;
    double speed = (5 + 4 * rnd(c, 921)) * u;
    double cx0 = wrapd(rnd(c, 922) * (W + 600 * u) + C.t * speed, W + 600 * u) - 300 * u;
    for (int k = 0; k < 5; k++) {
      double ox = (k - 2) * 80 * u * (0.8 + 0.4 * rnd(c * 10 + k, 923));
      double oy = (rnd(c * 10 + k, 924) - 0.5) * 12 * u;
      double rw = (110 + 80 * rnd(c * 10 + k, 925)) * u;
      glow_blend(cx0 + ox, cy + oy, rw, rw * 0.1, rgb(40, 54, 90), 0.24);
    }
  }

  Ridge far1 = {H * 0.70, H * 0.12, 1.0 / (260.0 * u), 3.0, 30};
  Ridge far2 = {H * 0.76, H * 0.09, 1.0 / (200.0 * u), 17.0, 31};
  ridge_fill(&far1, rgb(34, 52, 86), rgb(22, 36, 66), H);
  mist_band(H * 0.77, H * 0.07, rgb(88, 112, 150), 0.22);
  ridge_fill(&far2, rgb(18, 30, 52), rgb(12, 20, 38), H);
  mist_band(H * 0.83, H * 0.05, rgb(70, 94, 130), 0.2);

  Ridge near = {H * 0.88, H * 0.04, 1.0 / (340.0 * u), 41.0, 32};
  Ridge rim = near;
  rim.base -= 2.2 * u;
  ridge_strip(&rim, 5 * u, rgb(54, 74, 104), rgb(54, 74, 104), 0.8, H);
  ridge_fill(&near, rgb(7, 11, 20), rgb(2, 4, 9), H);

  double tx = W * (0.66 + 0.06 * rnd(2, 900));
  double ty = ridge_y(&near, tx) + 6 * u;
  double crown_x = tx, crown_y = ty - 330 * u;
  double lx = mx - crown_x, ly = mvy - crown_y;
  double ll = sqrt(lx * lx + ly * ly) + 1.0;
  lx /= ll;
  ly /= ll;

  TreeP p = tree_defaults();
  p.depth = 7;
  p.fill_levels = 1;
  p.max_tips = 260;
  p.len_ratio = 0.77;
  p.taper = 0.68;
  p.spread = 0.6;
  p.up = 0.26;
  p.curl = 0.22;
  p.fork3 = 0.18;
  p.wind = 1.0;
  p.wphase = rnd(3, 900) * 6.0;
  p.bark = rgb(6, 9, 15);
  p.rim = rgb(120, 146, 178);
  p.rim_a = 0.32;
  p.rim_side = lx < 0 ? -1 : 1;
  tri_flat(tx - 40 * u, ty + 6 * u, tx - 12 * u, ty - 60 * u, tx, ty + 6 * u, p.bark, 1.0);
  tri_flat(tx + 40 * u, ty + 6 * u, tx + 12 * u, ty - 60 * u, tx, ty + 6 * u, p.bark, 1.0);
  grow_tree_best(&p, tx, ty, 0.0, 150 * u, 44 * u, 7u + (Uint32)(C.seed & 0xff), 10, W * 0.06, tx);

  // foliage: dark mass, mid-tone, then moon-lit highlights on the side facing the moon
  for (int pass = 0; pass < 3; pass++) {
    for (int i = 0; i < ntips; i++) {
      const Tip *t = &tips[i];
      double dx = t->x - crown_x, dy = t->y - crown_y;
      double dl = sqrt(dx * dx + dy * dy) + 1.0;
      double lit = clamp01(0.5 + 0.5 * (dx / dl * lx + dy / dl * ly));
      double rr = t->r * 0.85 + 6 * u;
      int key = (int)(t->id % 100000u) * 5;
      double ox = (rnd(key, 940) - 0.5) * rr, oy = (rnd(key, 941) - 0.5) * rr * 0.8;
      double r2 = rr * (0.8 + 0.4 * rnd(key, 942));
      if (pass == 0)
        lump(t->x + ox, t->y + oy, r2, r2 * 0.8, mixc(rgb(7, 22, 32), rgb(14, 40, 50), lit), 1.0,
             key);
      else if (pass == 1)
        lump(t->x + ox - lx * rr * 0.18, t->y + oy - ly * rr * 0.18, r2 * 0.7, r2 * 0.55,
             mixc(rgb(12, 36, 46), rgb(40, 90, 98), lit * lit), 0.9, key + 1);
      else if (lit > 0.4)
        puff(t->x + ox - lx * rr * 0.3, t->y + oy - ly * rr * 0.3, r2 * 0.38, r2 * 0.3,
             mixc(rgb(58, 108, 112), rgb(150, 190, 190), (lit - 0.4) * 1.7), 0.5 * (lit - 0.3));
    }
  }
  // sparkling moonlit leaves
  for (int i = 0; i < ntips; i++) {
    const Tip *t = &tips[i];
    double dx = t->x - crown_x, dy = t->y - crown_y;
    double dl = sqrt(dx * dx + dy * dy) + 1.0;
    double lit = clamp01(0.5 + 0.5 * (dx / dl * lx + dy / dl * ly));
    if (lit < 0.62 || t->lvl < p.depth - 1) continue;
    for (int k = 0; k < 3; k++) {
      int key = i * 7 + k;
      double a = rnd(key, 950) * SCENE_TAU, d = rnd(key, 951) * t->r * 1.1;
      leaf(t->x + cos(a) * d, t->y + sin(a) * d * 0.8, 6 * u, 3 * u, rnd(key, 952) * SCENE_PI,
           rgb(150, 190, 195), 0.55 * lit);
    }
  }

  // falling leaves
  for (int i = 0; i < 34; i++) {
    double sp = (22 + 26 * rnd(i, 960)) * u;
    double span = H + 60 * u;
    double yy = wrapd(rnd(i, 961) * span + C.t * sp, span) - 30 * u;
    double xx = wrapd(tx + (rnd(i, 962) - 0.4) * 520 * u + C.t * 16 * u * (0.5 + rnd(i, 963)) +
                          sin(C.t * 1.1 + i * 2.3) * 22 * u,
                      W + 80 * u) -
                40 * u;
    double ang = C.t * (0.8 + rnd(i, 964)) + i;
    double flip = 0.35 + 0.65 * fabs(cos(C.t * (0.9 + rnd(i, 965) * 1.4) + i));
    double ly2 = yy / H;
    leaf(xx, yy, 9 * u, 9 * u * flip * 0.55, ang, rgb(110, 150, 150), 0.7 * (0.5 + 0.5 * ly2));
  }

  grass_blades(&near, (int)(W / 5), 8, 26, rgb(2, 4, 9), 1.0, 970, 1.0);
  for (int i = 0; i < 14; i++) {
    double fx = W * (0.04 + 0.92 * rnd(i, 980));
    double fy = ridge_y(&near, fx) - (4 + 16 * rnd(i, 981)) * u;
    double ph = C.t * (0.6 + rnd(i, 982)) + i * 1.9;
    double tw = pow(0.5 + 0.5 * sin(ph), 2.0);
    double px = fx + sin(C.t * 0.4 + i) * 18 * u, py = fy + cos(C.t * 0.5 + i * 1.3) * 9 * u;
    glow(px, py, 12 * u, rgb(190, 230, 120), 0.5 * tw);
    dot(px, py, 1.3 * u + 0.4, rgb(235, 255, 170), 0.9 * tw);
  }
  vignette(0.45);
}


// Scene 1: "Sakura Pond" - a cherry tree leaning over a still twilight pond, petals on the wind.
static void scene_sakura_pond(void) {
  double W = C.w, H = C.h, u = C.u;
  double hy = H * 0.60;
  vgrad(0, hy * 0.5, rgb(22, 16, 52), rgb(70, 40, 96), 1, 1, SDL_BLENDMODE_BLEND);
  vgrad(hy * 0.5, hy, rgb(70, 40, 96), rgb(188, 108, 128), 1, 1, SDL_BLENDMODE_BLEND);
  star_field((int)(W * H / 9000.0) + 10, hy * 0.5, 0.7, 200);

  double mr = 46 * u;
  double mx = W * 0.74 + (rnd(1, 990) - 0.5) * 60 * u, mvy = H * 0.27 + sin(C.t * 0.05) * 3 * u;
  glow(mx, mvy, mr * 4.0, rgb(200, 90, 140), 0.30);
  glow(mx, mvy, mr * 1.9, rgb(250, 170, 190), 0.25);
  filledCircleRGBA(C.s, (int)mx, (int)mvy, (int)mr, 240, 214, 218, al(1.0));
  puff(mx + mr * 0.25, mvy + mr * 0.2, mr * 0.55, mr * 0.55, rgb(214, 170, 184), 0.25);
  puff(mx - mr * 0.35, mvy - mr * 0.3, mr * 0.2, mr * 0.17, rgb(205, 160, 178), 0.25);

  Ridge mtn = {hy - 6 * u, H * 0.09, 1.0 / (220.0 * u), 5.0, 50};
  ridge_fill(&mtn, rgb(112, 66, 120), rgb(150, 90, 128), hy);
  mist_band(hy - 6 * u, H * 0.05, rgb(238, 150, 160), 0.35);
  Ridge hills = {hy, H * 0.025, 1.0 / (90.0 * u), 9.0, 51};
  ridge_fill(&hills, rgb(52, 32, 72), rgb(68, 40, 84), hy + 3 * u);

  // water: mirrored sky gradient
  vgrad(hy, H * 0.78, rgb(150, 86, 118), rgb(70, 40, 88), 1, 1, SDL_BLENDMODE_BLEND);
  vgrad(H * 0.78, H, rgb(70, 40, 88), rgb(22, 16, 46), 1, 1, SDL_BLENDMODE_BLEND);

  // moon reflection: horizontal slices that shimmer
  double rmy = 2 * hy - mvy;
  for (int j = -(int)mr; j < (int)mr; j += 3) {
    double hw = sqrt(mr * mr - (double)j * j);
    double wob = 1.0 + 0.14 * sin(C.t * 1.7 + j * 0.45) + 0.06 * sin(C.t * 3.1 + j * 0.9);
    double sh = 0.4 + 0.6 * fabs(sin(C.t * 0.9 + j * 0.31));
    double yy = rmy + j * 0.62;
    glow_blend(mx + sin(C.t * 1.1 + j * 0.2) * 3 * u, yy, hw * wob + 2 * u, 1.5 * u + 0.5,
               rgb(250, 200, 212), 0.55 * sh);
  }
  glow(mx, rmy, mr * 2.6, rgb(200, 90, 140), 0.16);

  double bank_y = H * 0.672;
  double tx = W * (0.2 + 0.04 * rnd(2, 990));
  TreeP p = tree_defaults();
  p.depth = 7;
  p.fill_levels = 2;
  p.max_tips = 300;
  p.len_ratio = 0.78;
  p.taper = 0.7;
  p.spread = 0.72;
  p.droop = 0.05;
  p.up = 0.16;
  p.curl = 0.3;
  p.fork3 = 0.2;
  p.wind = 0.9;
  p.wphase = rnd(3, 990) * 6.0;
  p.bark = rgb(34, 20, 40);
  p.rim = rgb(214, 150, 176);
  p.rim_a = 0.4;
  p.rim_side = 1;
  Uint32 tid = 11u + (Uint32)(C.seed & 0xff);
  double tlen = 118 * u, twid = 34 * u, tlean = 0.16;

  // reflection of the tree
  C.mirror = 1;
  C.mirror_y = bank_y - 4 * u;
  C.amul = 0.32;
  grow_tree_best(&p, tx, bank_y, tlean, tlen, twid, tid, 16, W * 0.1, tx + W * 0.15);
  for (int i = 0; i < ntips; i += 3) {
    const Tip *t = &tips[i];
    double rr = (t->r * 0.85 + 6 * u) * 1.3;
    puff(t->x, t->y, rr, rr * 0.8, rgb(226, 130, 176), 0.5);
  }
  C.mirror = 0;
  C.amul = 1.0;

  // ripples cutting the reflection
  for (int j = 0; j < 46; j++) {
    double k = (j + 0.5) / 46.0;
    double yy = bank_y + (H - bank_y) * pow(k, 1.3);
    double x0 = wrapd(rnd(j, 1000) * W + C.t * (3 + 5 * rnd(j, 1001)) * u, W + 300 * u) - 150 * u;
    double ln = (40 + 140 * rnd(j, 1002)) * u * (0.4 + k);
    Rgb wc = j & 1 ? rgb(40, 22, 64) : rgb(255, 190, 205);
    glow_blend(x0, yy, ln, 1.6 * u * (0.6 + k), wc, j & 1 ? 0.28 : 0.10);
  }

  // bank
  puff(W * 0.12, bank_y + 24 * u, W * 0.4, 40 * u, rgb(10, 6, 20), 0.9);
  filledEllipseRGBA(C.s, (int)(W * 0.12), (int)(bank_y + 22 * u), (int)(W * 0.37), (int)(27 * u),
                    18, 10, 30, al(1.0));
  puff(W * 0.12, bank_y - 2 * u, W * 0.3, 8 * u, rgb(70, 40, 70), 0.5);
  for (int i = 0; i < 90; i++) {
    double x = rnd(i, 1010) * W * 0.46;
    double e = 1.0 - pow(fabs(x - W * 0.12) / (W * 0.37), 2.0);
    if (e < 0.05) continue;
    double y = bank_y + 12 * u - 34 * u * sqrt(e) * 0.28 + 14 * u * (1.0 - sqrt(e));
    double hgt = (10 + 22 * rnd(i, 1011)) * u;
    double lean = sin(C.t * 1.3 + i) * hgt * 0.25 + (rnd(i, 1012) - 0.3) * hgt * 0.4;
    double bw = (1 + 1.4 * rnd(i, 1013)) * u;
    tri_flat(x - bw, y, x + bw, y, x + lean, y - hgt, rgb(14, 8, 24), 1.0);
  }

  // the tree
  grow_tree_best(&p, tx, bank_y, tlean, tlen, twid, tid, 16, W * 0.1, tx + W * 0.15);
  tri_flat(tx - 40 * u, bank_y + 8 * u, tx - 12 * u, bank_y - 50 * u, tx, bank_y + 8 * u, p.bark,
           1.0);
  tri_flat(tx + 40 * u, bank_y + 8 * u, tx + 12 * u, bank_y - 50 * u, tx, bank_y + 8 * u, p.bark,
           1.0);
  double ccx = tx + 120 * u, ccy = bank_y - 260 * u;
  for (int pass = 0; pass < 3; pass++) {
    for (int i = 0; i < ntips; i++) {
      const Tip *t = &tips[i];
      double rr = t->r * 0.85 + 6 * u;
      int key = (int)(t->id % 100000u) * 5;
      double ox = (rnd(key, 1020) - 0.5) * rr, oy = (rnd(key, 1021) - 0.5) * rr * 0.8;
      double r2 = rr * (0.8 + 0.4 * rnd(key, 1022));
      double dx = t->x - ccx, dy = t->y - ccy;
      double lit = clamp01(0.5 + 0.5 * dx / (200 * u) - 0.25 * dy / (200 * u));
      if (pass == 0)
        lump(t->x + ox, t->y + oy, r2, r2 * 0.8, rgb(168, 72, 124), 1.0, key);
      else if (pass == 1)
        lump(t->x + ox, t->y + oy - rr * 0.1, r2 * 0.75, r2 * 0.6,
             mixc(rgb(228, 118, 168), rgb(248, 164, 200), lit), 0.9, key + 1);
      else
        puff(t->x + ox + rr * 0.15, t->y + oy - rr * 0.25, r2 * 0.4, r2 * 0.32, rgb(255, 214, 230),
             0.25 + 0.35 * lit);
    }
  }
  // individual blossoms
  for (int i = 0; i < ntips; i += 3) {
    const Tip *t = &tips[i];
    for (int k = 0; k < 4; k++) {
      int key = i * 11 + k;
      double a = rnd(key, 1030) * SCENE_TAU, d = rnd(key, 1031) * t->r * 1.1;
      puff(t->x + cos(a) * d, t->y + sin(a) * d * 0.8, (1.5 + 1.3 * rnd(key, 1032)) * u,
           (1.5 + 1.3 * rnd(key, 1032)) * u, rgb(255, 236, 242), 0.8);
    }
  }

  // petals in the air and on the water
  for (int i = 0; i < 46; i++) {
    double sp = (14 + 18 * rnd(i, 1040)) * u;
    double span = bank_y + 40 * u - H * 0.12;
    double yy = H * 0.12 + wrapd(rnd(i, 1041) * span + C.t * sp, span);
    double xx = wrapd(tx + 40 * u + rnd(i, 1042) * 520 * u + (yy - H * 0.12) * 0.55 +
                          C.t * 9 * u * (0.5 + rnd(i, 1043)) + sin(C.t * 0.9 + i * 1.7) * 26 * u,
                      W + 60 * u) -
                30 * u;
    double flip = 0.3 + 0.7 * fabs(cos(C.t * (0.8 + rnd(i, 1044)) + i));
    leaf(xx, yy, 8 * u, 6 * u * flip, C.t * 0.9 + i, rgb(255, 196, 218), 0.85);
  }
  for (int i = 0; i < 40; i++) {
    double k = pow(rnd(i, 1050), 1.4);
    double yy = bank_y + 14 * u + (H - bank_y - 20 * u) * k;
    double xx = wrapd(rnd(i, 1051) * W + C.t * (4 + 3 * rnd(i, 1052)) * u, W + 40 * u) - 20 * u;
    if (xx < W * 0.4 && yy < bank_y + 40 * u) continue;
    double sc = 0.5 + k;
    leaf(xx, yy, 8 * u * sc, 3.4 * u * sc, 0.05 * sin(C.t + i), rgb(250, 186, 210), 0.8);
  }
  for (int i = 0; i < 7; i++) {
    double per = 7.0;
    double ph = wrapd(C.t / per + rnd(i, 1060), 1.0);
    double cx = W * (0.25 + 0.7 * rnd(i, 1061)),
           cy = bank_y + 20 * u + (H - bank_y - 40 * u) * rnd(i, 1062);
    double rx = ph * 38 * u * (0.7 + rnd(i, 1063));
    double ry = rx * 0.28;
    ellipseRGBA(C.s, (int)cx, (int)cy, (int)rx, (int)ry, 255, 205, 225,
                al(0.35 * (1.0 - ph) * (1.0 - ph)));
  }

  // paper lanterns drifting up
  for (int i = 0; i < 6; i++) {
    double span = H * 0.9;
    double yy = H * 0.85 - wrapd(rnd(i, 1070) * span + C.t * (6 + 3 * rnd(i, 1071)) * u, span);
    double xx = W * (0.35 + 0.6 * rnd(i, 1072)) + sin(C.t * 0.4 + i * 2.0) * 14 * u;
    double flick = 0.85 + 0.15 * sin(C.t * 7 + i * 3);
    glow(xx, yy, 26 * u, rgb(255, 150, 70), 0.55 * flick);
    quad_flat(xx - 4 * u, yy - 5 * u, xx + 4 * u, yy - 5 * u, xx + 3 * u, yy + 5 * u, xx - 3 * u,
              yy + 5 * u, rgb(255, 190, 110), 0.95);
  }
  vignette(0.42);
}

static Rgb dusk_tint(Rgb c, double k) {
  return scalec(mixc(c, rgb(34, 26, 74), k * 0.72), 1.0 - 0.3 * k);
}

// Three-keyframe colour ramp over k in 0..1.
static Rgb ramp3(double k, Rgb a, Rgb b, Rgb c) {
  return k < 0.5 ? mixc(a, b, smooth_step(0.0, 0.5, k)) : mixc(b, c, smooth_step(0.5, 1.0, k));
}

// Scene 2: "Autumn Day to Dusk" - a maple turns and sheds its leaves as the day slides to night.
static void scene_autumn_maple(void) {
  double W = C.w, H = C.h, u = C.u;
  double k = clamp01(C.t / 60.0);
  double hz = H * 0.70;
  Rgb sky_top = ramp3(k, rgb(58, 94, 142), rgb(78, 54, 114), rgb(10, 12, 40));
  Rgb sky_mid = ramp3(k, rgb(120, 150, 170), rgb(190, 90, 110), rgb(34, 28, 80));
  Rgb sky_bot = ramp3(k, rgb(238, 184, 118), rgb(244, 122, 80), rgb(110, 62, 100));
  vgrad(0, hz * 0.55, sky_top, sky_mid, 1, 1, SDL_BLENDMODE_BLEND);
  vgrad(hz * 0.55, H, sky_mid, sky_bot, 1, 1, SDL_BLENDMODE_BLEND);
  star_field((int)(W * H / 5000.0) + 10, hz * 0.8, smooth_step(0.55, 0.95, k), 300);

  double sx = W * (0.80 + 0.08 * rnd(1, 1100));
  double sy = mixd(H * 0.46, H * 0.74, smooth_step(0.0, 1.0, k));
  Rgb sun = ramp3(k, rgb(255, 224, 160), rgb(255, 160, 90), rgb(255, 110, 70));
  double sun_a = 1.0 - smooth_step(0.8, 0.98, k);
  glow(sx, sy, 260 * u, sun, 0.38 * sun_a);
  glow(sx, sy, 90 * u, rgb(255, 210, 150), 0.4 * sun_a);
  if (sun_a > 0.0) {
    Rgb sd = mixc(sun, rgb(255, 244, 220), 0.45);
    filledCircleRGBA(C.s, (int)sx, (int)sy, (int)(32 * u), u8(sd.r), u8(sd.g), u8(sd.b),
                     al(0.97 * sun_a));
  }

  // a flock crossing the sky early on
  double fx = -0.1 * W + C.t * W / 42.0;
  for (int i = 0; i < 9; i++) {
    double bx = fx - fabs(i - 4) * 22 * u + (rnd(i, 1110) - 0.5) * 8 * u;
    double by =
        H * 0.24 + fabs(i - 4) * 9 * u + sin(C.t * 0.3) * 8 * u + (rnd(i, 1111) - 0.5) * 6 * u;
    double fl = sin(C.t * 6.5 + i * 1.3) * 5 * u;
    Rgb bc = dusk_tint(rgb(60, 36, 44), k);
    limb(bx - 9 * u, by - fl, 1.8 * u, bx, by, 2.2 * u, bc, 0.9);
    limb(bx, by, 2.2 * u, bx + 9 * u, by - fl, 1.8 * u, bc, 0.9);
  }

  Ridge far = {H * 0.64, H * 0.08, 1.0 / (300.0 * u), 70.0, 60};
  ridge_fill(&far, dusk_tint(rgb(160, 120, 118), k), dusk_tint(rgb(188, 140, 110), k), hz + 20 * u);
  mist_band(H * 0.70, H * 0.05, ramp3(k, rgb(250, 210, 160), rgb(250, 150, 110), rgb(120, 76, 120)),
            0.35);
  Ridge mid = {H * 0.73, H * 0.05, 1.0 / (240.0 * u), 12.0, 61};
  ridge_fill(&mid, dusk_tint(rgb(142, 96, 56), k), dusk_tint(rgb(110, 70, 44), k), H);
  Ridge near = {H * 0.84, H * 0.035, 1.0 / (320.0 * u), 33.0, 62};
  ridge_fill(&near, dusk_tint(rgb(104, 70, 38), k), dusk_tint(rgb(60, 38, 28), k), H);
  for (int i = 0; i < 16; i++) {
    double x = W * (rnd(i, 1160) * 1.1 - 0.05);
    if (fabs(x - W * 0.3) < 40 * u) continue;
    double on_far = i & 1;
    double y = on_far ? ridge_y(&far, x) + 3 * u : ridge_y(&mid, x) + 3 * u;
    double sz = (on_far ? 12 : 22) * u * (0.7 + 0.6 * rnd(i, 1161));
    Rgb tc = on_far ? dusk_tint(rgb(118, 82, 92), k) : dusk_tint(rgb(96, 52, 34), k);
    limb(x, y, 2 * u, x, y - sz * 0.5, 1.4 * u, tc, 1.0);
    lump(x, y - sz * 0.9, sz * 0.62, sz * 0.5, tc, 1.0, i + 7);
  }
  // sunset rim on the near hill
  glow_blend(sx, H * 0.86, W * 0.4, H * 0.05, sun, 0.12 * sun_a);

  double tx = W * (0.31 + 0.05 * rnd(2, 1100));
  double ty = ridge_y(&near, tx) + 12 * u;
  Rgb bark = dusk_tint(rgb(46, 28, 24), k);
  TreeP p = tree_defaults();
  p.depth = 7;
  p.fill_levels = 2;
  p.max_tips = 260;
  p.len_ratio = 0.79;
  p.taper = 0.7;
  p.spread = 0.6;
  p.up = 0.14;
  p.curl = 0.2;
  p.wind = 0.8;
  p.wphase = rnd(3, 1100) * 6.0;
  p.bark = bark;
  p.rim = dusk_tint(rgb(246, 170, 100), k);
  p.rim_a = 0.35 * (1.0 - k * 0.6);
  p.rim_side = sx > tx ? 1 : -1;
  grow_tree_best(&p, tx, ty, 0.0, 122 * u, 34 * u, 21u + (Uint32)(C.seed & 0xff), 14, W * 0.1, tx);
  tri_flat(tx - 42 * u, ty + 6 * u, tx - 12 * u, ty - 56 * u, tx, ty + 6 * u, bark, 1.0);
  tri_flat(tx + 42 * u, ty + 6 * u, tx + 12 * u, ty - 56 * u, tx, ty + 6 * u, bark, 1.0);

  double sdx = sx > tx ? 1.0 : -1.0;
  double carpet = 0.0;
  // leaves lying on the ground first, under the standing foliage
  for (int i = 0; i < ntips; i++) {
    const Tip *t = &tips[i];
    int key = (int)(t->id % 100000u);
    double td = 7.0 + 49.0 * pow(rnd(key, 1120), 0.9);
    double s = C.t - td;
    if (s > 0) carpet += 1.0;
    for (int m = 0; m < 3; m++) {
      int lk = key * 3 + m;
      double fall = 4.5 + 5.0 * rnd(lk, 1121);
      double land_x = t->x + sdx * 0 + (rnd(lk, 1122) - 0.35) * 150 * u;
      double land_y = ty + (4 + 54 * rnd(lk, 1123)) * u;
      double s2 = s - rnd(lk, 1124) * 3.0;
      if (s2 < 0) continue;
      Rgb lc = mixc(rgb(188, 52, 28), rgb(232, 150, 44), rnd(lk, 1125));
      lc = dusk_tint(lc, k);
      if (s2 >= fall) {
        leaf(land_x, land_y, 9 * u, 4.4 * u, (rnd(lk, 1126) - 0.5) * 1.2, lc, 0.95);
        continue;
      }
      double f = s2 / fall;
      double xx = mixd(t->x, land_x, f) + sin(s2 * 2.3 + lk) * 20 * u * (1.0 - f * 0.5);
      double yy = mixd(t->y, land_y, f * f * 0.35 + f * 0.65);
      double flip = 0.25 + 0.75 * fabs(cos(s2 * 3.1 + lk));
      leaf(xx, yy, 10 * u, 10 * u * flip * 0.6, s2 * 2.0 + lk, lc, 0.95);
    }
  }
  puff(tx, ty + 30 * u, 190 * u, 30 * u, dusk_tint(rgb(176, 78, 30), k),
       0.4 * clamp01(carpet / (ntips * 0.8 + 1)));

  // standing foliage with colours that turn, then drop one cluster at a time
  for (int pass = 0; pass < 3; pass++) {
    for (int i = 0; i < ntips; i++) {
      const Tip *t = &tips[i];
      int key = (int)(t->id % 100000u);
      double td = 7.0 + 49.0 * pow(rnd(key, 1120), 0.9);
      double hold = 1.0 - smooth_step(td, td + 2.5, C.t);
      if (hold <= 0.0) continue;
      double rr = (t->r * 0.85 + 6 * u) * (0.6 + 0.4 * hold);
      double ox = (rnd(key, 1130) - 0.5) * rr, oy = (rnd(key, 1131) - 0.5) * rr * 0.8;
      double r2 = rr * (0.8 + 0.4 * rnd(key, 1132));
      double turn = smooth_step(rnd(key, 1133) * 16.0, rnd(key, 1133) * 16.0 + 10.0, C.t);
      double hgt = clamp01((ty - t->y) / (330 * u));
      Rgb ripe = mixc(rgb(192, 40, 26), rgb(236, 110, 28),
                      clamp01(rnd(key, 1134) * 0.9 + hgt * 0.3 - 0.1));
      ripe =
          mixc(ripe, rgb(244, 178, 52), clamp01((rnd(key, 1135) - 0.6) * 1.6 + (hgt - 0.55) * 0.8));
      Rgb base = mixc(rgb(88, 112, 36), ripe, turn);
      double lit =
          clamp01(0.5 + sdx * (t->x - tx) / (260 * u) - (t->y - (ty - 250 * u)) / (500 * u));
      if (pass == 0)
        lump(t->x + ox, t->y + oy, r2, r2 * 0.8, dusk_tint(scalec(base, 0.55), k), 1.0, key);
      else if (pass == 1)
        lump(t->x + ox - sdx * rr * 0.1, t->y + oy - rr * 0.1, r2 * 0.72, r2 * 0.58,
             dusk_tint(scalec(base, 0.8 + 0.25 * lit), k), 0.95, key + 1);
      else
        puff(t->x + ox + sdx * rr * 0.2, t->y + oy - rr * 0.22, r2 * 0.42, r2 * 0.32,
             dusk_tint(mixc(base, rgb(255, 196, 110), 0.3), k),
             (0.12 + 0.3 * lit) * (1.0 - k * 0.5));
    }
  }

  grass_blades(&near, (int)(W / 4), 8, 24, dusk_tint(rgb(76, 50, 24), k), 1.0, 1140, 14);
  grass_blades(&near, (int)(W / 8), 14, 34, dusk_tint(rgb(52, 34, 20), k), 1.0, 1170, 60);
  // sun-lit dust motes
  for (int i = 0; i < 24; i++) {
    double xx = wrapd(rnd(i, 1150) * W + C.t * (5 + 6 * rnd(i, 1151)) * u, W);
    double yy = H * (0.3 + 0.6 * rnd(i, 1152)) + sin(C.t * 0.7 + i) * 8 * u;
    glow(xx, yy, 6 * u, rgb(255, 214, 140), 0.25 * (1.0 - k) * (0.5 + 0.5 * sin(C.t + i * 3)));
  }
  vignette(0.35 + 0.15 * k);
}

// One snow-laden pine: stacked drooping tiers, a lit snow cap on each, and a gentle sway.
static void pine(double x, double base, double h, double wid, Rgb body, Rgb snow, double snow_a,
                 double sway) {
  int n = 5 + (int)(h / (60 * C.u));
  if (n > 8) n = 8;
  double top = base - h;
  double tier_h = h / (n + 1) * 1.9;
  quad_flat(x - wid * 0.04, base - 4 * C.u, x + wid * 0.04, base - 4 * C.u, x + wid * 0.05,
            base + 3 * C.u, x - wid * 0.05, base + 3 * C.u, body, 1.0);
  for (int j = 0; j < n; j++) {
    double f = (double)(j + 1) / n;
    double ay = top + j * (h * 0.8 / n) - 0.0;
    double by = ay + tier_h;
    if (by > base - 2 * C.u) by = base - 2 * C.u;
    double hw = wid * 0.5 * (0.3 + 0.7 * f);
    double sh = sway * (1.0 - (double)j / n * 0.6) * (0.4 + 0.6 * f);
    double ax = x + sh * 0.6, bx = x + sh * 0.2;
    double notch = by - tier_h * 0.2;
    tri_flat(ax, ay, bx - hw, by, bx, notch, body, 1.0);
    tri_flat(ax, ay, bx, notch, bx + hw, by, body, 1.0);
    if (snow_a > 0) {
      double fr = 0.62;
      double lx = bx - hw * fr + (ax - bx) * (1 - fr), rx = bx + hw * fr + (ax - bx) * (1 - fr);
      double sy = ay + tier_h * fr;
      tri_flat(ax, ay, lx, sy, ax + (rx - lx) * 0.02, sy - tier_h * 0.1, snow, snow_a);
      tri_flat(ax, ay, ax + (rx - lx) * 0.02, sy - tier_h * 0.1, rx, sy, snow, snow_a);
    }
  }
}

// Scene 3: "Aurora Pine Forest" - snowy pines in parallax under an aurora, a cabin window glowing.
static void scene_pine_aurora(void) {
  double W = C.w, H = C.h, u = C.u;
  double hz = H * 0.62;
  vgrad(0, hz * 0.55, rgb(3, 6, 22), rgb(10, 24, 50), 1, 1, SDL_BLENDMODE_BLEND);
  vgrad(hz * 0.55, H, rgb(10, 24, 50), rgb(40, 70, 100), 1, 1, SDL_BLENDMODE_BLEND);
  star_field((int)(W * H / 3000.0) + 20, hz * 0.85, 1.0, 400);

  // aurora curtains, evaluated on a coarse grid and stretched with smooth filtering
  {
    static constexpr int AW = 256, AH = 72;
    static Uint8 px[AW * AH * 4];
    double hue = rnd(1, 1200);
    Rgb low = mixc(rgb(60, 255, 150), rgb(50, 215, 255), hue);
    Rgb high = mixc(rgb(140, 60, 235), rgb(255, 70, 200), rnd(2, 1200));
    double ay0 = H * 0.02, ay1 = H * 0.58;
    double acc[AW * AH * 3];
    memset(acc, 0, sizeof acc);
    for (int band = 0; band < 3; band++) {
      double ph = band * 2.7 + rnd(band, 1201) * 6.0;
      double bright = band == 2 ? 0.45 : (band ? 0.75 : 1.0);
      for (int ix = 0; ix < AW; ix++) {
        double x = (ix + 0.5) / AW * W;
        double xu = x / u;
        double base = H * (0.27 + 0.11 * band) + sin(xu * 0.0034 + C.t * 0.13 + ph) * H * 0.05 +
                      sin(xu * 0.011 - C.t * 0.27 + ph * 1.7) * H * 0.016;
        double hgt = H * (0.2 + 0.08 * sin(xu * 0.006 + C.t * 0.19 + ph * 0.6) + 0.03 * band);
        double inten = 0.3 + 0.7 * pow(0.5 + 0.5 * sin(xu * 0.0045 + C.t * 0.22 + ph), 2.0);
        double ray = 0.45 + 0.55 * smooth_noise(xu * 0.09, C.t * 0.25 + band * 9.0, C.seed + 1200u);
        double amp = inten * ray * bright;
        for (int iy = 0; iy < AH; iy++) {
          double y = ay0 + (iy + 0.5) / AH * (ay1 - ay0);
          double d = (base - y) / hgt;
          if (d < -0.2 || d > 1.0) continue;
          double pr = d < 0 ? exp(d * 12.0) : pow(1.0 - d, 1.4);
          Rgb c = mixc(low, high, clamp01(d * 1.1));
          double a2 = pr * amp * 0.55;
          double *o = acc + (iy * AW + ix) * 3;
          o[0] += c.r * a2;
          o[1] += c.g * a2;
          o[2] += c.b * a2;
        }
      }
    }
    for (int i = 0; i < AW * AH; i++) {
      px[i * 4] = u8(acc[i * 3]);
      px[i * 4 + 1] = u8(acc[i * 3 + 1]);
      px[i * 4 + 2] = u8(acc[i * 3 + 2]);
      px[i * 4 + 3] = 255;
    }
    SDL_Texture *at =
        SDL_CreateTexture(C.s->renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, AW, AH);
    if (at) {
      SDL_UpdateTexture(at, NULL, px, AW * 4);
      SDL_SetTextureScaleMode(at, SDL_SCALEMODE_LINEAR);
      SDL_SetTextureBlendMode(at, SDL_BLENDMODE_ADD);
      SDL_SetTextureAlphaMod(at, al(1.0));
      SDL_FRect dst = {0.0f, (float)ay0, (float)W, (float)(ay1 - ay0)};
      SDL_RenderTexture(C.s->renderer, at, NULL, &dst);
      SDL_DestroyTexture(at);
    }
  }

  // an occasional shooting star
  double ss = wrapd(C.t, 19.0);
  if (ss < 0.9) {
    double f = ss / 0.9;
    double x0 = W * (0.15 + 0.5 * rnd((int)(C.t / 19.0), 1210)), y0 = H * 0.08;
    double hx = x0 + f * 220 * u, hy2 = y0 + f * 90 * u;
    limb(hx - 80 * u, hy2 - 33 * u, 0.5, hx, hy2, 2 * u, rgb(220, 235, 255), 0.5 * (1.0 - f));
    glow(hx, hy2, 8 * u, rgb(200, 225, 255), 0.5 * (1.0 - f));
  }

  Ridge mtn = {hz - 30 * u, H * 0.07, 1.0 / (170.0 * u), 3.0, 70};
  Ridge rim = mtn;
  rim.base -= 1.6 * u;
  ridge_strip(&rim, 5 * u, rgb(120, 156, 200), rgb(120, 156, 200), 0.55, H);
  ridge_fill(&mtn, rgb(34, 52, 86), rgb(24, 40, 70), H);

  // forest layers, far to near, each drifting at its own speed
  static const double lay_base[4] = {0.64, 0.69, 0.76, 0.84};
  static const double lay_h[4] = {0.13, 0.2, 0.3, 0.42};
  static const double lay_speed[4] = {0.4, 0.9, 1.7, 3.0};
  static const int lay_count[4] = {26, 15, 9, 5};
  Rgb lay_col[4] = {rgb(26, 44, 74), rgb(18, 34, 58), rgb(10, 22, 40), rgb(5, 12, 24)};
  Rgb lay_snow[4] = {rgb(86, 120, 164), rgb(96, 134, 178), rgb(112, 150, 192), rgb(100, 140, 180)};
  double cabin_x = 0, cabin_y = 0;
  for (int L = 0; L < 4; L++) {
    double base = H * lay_base[L];
    double hgt = H * lay_h[L];
    double span = W + 160 * u;
    // ground for this layer
    Ridge gr = {base + 8 * u, 6 * u, 1.0 / (120.0 * u), 31.0 * L, 80 + L};
    Rgb gt = mixc(rgb(110, 150, 190), rgb(70, 100, 140), L / 3.0);
    ridge_fill(&gr, gt, mixc(lay_col[L], rgb(24, 40, 72), 0.4), H);
    for (int i = 0; i < lay_count[L]; i++) {
      double x =
          wrapd((i + rnd(i, 1220 + L) * 0.8) * span / lay_count[L] - C.t * lay_speed[L] * u, span) -
          80 * u;
      double hh = hgt * (0.7 + 0.5 * rnd(i, 1230 + L));
      double ww = hh * (0.42 + 0.12 * rnd(i, 1240 + L));
      double by = base + (rnd(i, 1250 + L) - 0.3) * 10 * u;
      double sw = sin(C.t * 0.9 + i * 1.3 + L) * (L + 1) * 1.2 * u;
      pine(x, by, hh, ww, lay_col[L], lay_snow[L], L >= 1 ? 0.28 + 0.1 * L : 0.0, sw);
    }
    if (L == 2) {
      cabin_x = wrapd(W * 0.74 - C.t * lay_speed[L] * u + 80 * u, span) - 80 * u;
      cabin_y = base + 12 * u;
      // cabin
      double cw = 70 * u, ch = 38 * u;
      Rgb wall = rgb(26, 18, 30);
      quad_flat(cabin_x - cw / 2, cabin_y - ch, cabin_x + cw / 2, cabin_y - ch, cabin_x + cw / 2,
                cabin_y, cabin_x - cw / 2, cabin_y, wall, 1.0);
      for (int r = 1; r < 5; r++)
        limb(cabin_x - cw / 2, cabin_y - ch * r / 5.0, 1.0, cabin_x + cw / 2,
             cabin_y - ch * r / 5.0, 1.0, rgb(40, 28, 40), 0.7);
      quad_flat(cabin_x + cw * 0.22, cabin_y - ch - 26 * u, cabin_x + cw * 0.36,
                cabin_y - ch - 26 * u, cabin_x + cw * 0.36, cabin_y - ch, cabin_x + cw * 0.22,
                cabin_y - ch, rgb(30, 22, 34), 1.0);
      tri_flat(cabin_x - cw * 0.62, cabin_y - ch + 3 * u, cabin_x, cabin_y - ch - 34 * u,
               cabin_x + cw * 0.62, cabin_y - ch + 3 * u, rgb(18, 12, 24), 1.0);
      // snow on the roof
      tri_flat(cabin_x - cw * 0.6, cabin_y - ch + 2 * u, cabin_x, cabin_y - ch - 34 * u,
               cabin_x + cw * 0.6, cabin_y - ch + 2 * u, rgb(138, 170, 210), 0.55);
      tri_flat(cabin_x - cw * 0.5, cabin_y - ch + 2 * u, cabin_x, cabin_y - ch - 34 * u,
               cabin_x + cw * 0.5, cabin_y - ch + 2 * u, rgb(18, 12, 24), 1.0);
      double flick = 0.88 + 0.12 * sin(C.t * 9.0) * sin(C.t * 5.3);
      glow(cabin_x - cw * 0.18, cabin_y - ch * 0.5, 90 * u, rgb(255, 150, 60), 0.5 * flick);
      quad_flat(cabin_x - cw * 0.3, cabin_y - ch * 0.78, cabin_x - cw * 0.06, cabin_y - ch * 0.78,
                cabin_x - cw * 0.06, cabin_y - ch * 0.38, cabin_x - cw * 0.3, cabin_y - ch * 0.38,
                rgb(255, 200, 100), 0.95 * flick);
      limb(cabin_x - cw * 0.18, cabin_y - ch * 0.78, 1.2 * u, cabin_x - cw * 0.18,
           cabin_y - ch * 0.38, 1.2 * u, rgb(90, 50, 30), 0.8);
      quad_flat(cabin_x + cw * 0.05, cabin_y - ch * 0.7, cabin_x + cw * 0.2, cabin_y - ch * 0.7,
                cabin_x + cw * 0.2, cabin_y, cabin_x + cw * 0.05, cabin_y, rgb(12, 8, 18), 1.0);
      glow_blend(cabin_x - cw * 0.1, cabin_y + 6 * u, 60 * u, 9 * u, rgb(255, 170, 80),
                 0.35 * flick);
      // chimney smoke
      for (int m = 0; m < 9; m++) {
        double f = wrapd(C.t / 9.0 + m / 9.0, 1.0);
        double px = cabin_x + cw * 0.29 + f * 36 * u + sin(C.t * 0.8 + m) * 5 * u;
        double py = cabin_y - ch - 28 * u - f * 70 * u;
        double a = 0.34 * sin(f * SCENE_PI);
        puff(px, py, (5 + 16 * f) * u, (5 + 14 * f) * u, rgb(120, 140, 170), a);
      }
    }
    mist_band(base + 4 * u, H * 0.05, rgb(70, 110, 140), 0.12 + 0.03 * L);
  }

  // framing pines in the foreground
  for (int i = 0; i < 3; i++) {
    double fx = i == 0 ? W * 0.02 : (i == 1 ? W * 1.0 : W * 0.94);
    double hh = H * (i == 2 ? 0.45 : 0.78);
    pine(fx, H * 1.02, hh, hh * 0.5, rgb(3, 8, 16), rgb(90, 126, 170), 0.2,
         sin(C.t * 0.7 + i) * 3 * u);
  }

  // snowfall: three depths
  for (int L = 0; L < 3; L++) {
    int cnt = 80 - L * 22;
    double sp = (22 + 26 * L) * u;
    for (int i = 0; i < cnt; i++) {
      double span = H + 20 * u;
      double yy =
          wrapd(rnd(i, 1260 + L) * span + C.t * sp * (0.8 + 0.4 * rnd(i, 1261 + L)), span) - 10 * u;
      double xx = wrapd(
          rnd(i, 1262 + L) * W + sin(C.t * 0.6 + i * 1.7 + L) * 14 * u * (L + 1) - C.t * 6 * u, W);
      double r = (0.7 + 0.8 * L) * u + 0.3;
      Rgb fc = rgb(205, 222, 245);
      if (L == 2)
        puff(xx, yy, r * 1.8, r * 1.8, fc, 0.55);
      else
        dot(xx, yy, r, fc, 0.55 + 0.15 * L);
    }
  }
  vignette(0.45);
}

// Scene 4: "Spirit Tree" - an ancient bioluminescent tree whose roots pulse with light, fireflies
// about.
static void scene_spirit_tree(void) {
  double W = C.w, H = C.h, u = C.u;
  double hz = H * 0.78;
  vgrad(0, hz * 0.7, rgb(2, 4, 16), rgb(6, 16, 34), 1, 1, SDL_BLENDMODE_BLEND);
  vgrad(hz * 0.7, H, rgb(6, 16, 34), rgb(4, 30, 40), 1, 1, SDL_BLENDMODE_BLEND);
  Rgb teal = rgb(40, 230, 210), violet = rgb(150, 80, 240), pink = rgb(240, 90, 200);
  // drifting nebula
  glow(W * 0.2 + sin(C.t * 0.05) * 30 * u, H * 0.25, 115 * u, violet, 0.2);
  glow(W * 0.88, H * 0.4 + cos(C.t * 0.04) * 20 * u, 105 * u, teal, 0.16);
  star_field((int)(W * H / 6000.0) + 10, hz * 0.7, 0.8, 500);

  // distant glowing giants
  Ridge far = {H * 0.70, H * 0.08, 1.0 / (260.0 * u), 8.0, 90};
  ridge_fill(&far, rgb(10, 30, 46), rgb(6, 22, 34), H);
  for (int i = 0; i < 6; i++) {
    double x = W * (0.06 + 0.88 * rnd(i, 1300));
    double y = ridge_y(&far, x) + 4 * u;
    double sz = (34 + 40 * rnd(i, 1301)) * u;
    Rgb gc = i & 1 ? teal : violet;
    limb(x, y, 4 * u, x, y - sz, 2 * u, rgb(5, 14, 24), 1.0);
    lump(x, y - sz, sz * 0.5, sz * 0.38, rgb(5, 14, 24), 1.0, 300 + i);
    glow(x, y - sz, sz * 0.9, gc, 0.18 + 0.06 * sin(C.t * 0.8 + i));
  }
  mist_band(H * 0.76, H * 0.07, rgb(20, 120, 130), 0.16);
  Ridge mid = {H * 0.82, H * 0.04, 1.0 / (300.0 * u), 44.0, 91};
  ridge_fill(&mid, rgb(7, 20, 30), rgb(3, 10, 18), H);
  Ridge near = {H * 0.88, H * 0.025, 1.0 / (380.0 * u), 61.0, 92};
  ridge_fill(&near, rgb(4, 12, 18), rgb(2, 6, 10), H);

  double tx = W * (0.66 + 0.05 * rnd(2, 1300));
  double ty = ridge_y(&near, tx) + 8 * u;
  glow(tx, ty - 40 * u, 120 * u, teal, 0.2);

  TreeP rootp = tree_defaults();
  rootp.depth = 4;
  rootp.len_ratio = 0.7;
  rootp.taper = 0.66;
  rootp.spread = 0.42;
  rootp.droop = 0.12;
  rootp.up = 0.0;
  rootp.curl = 0.3;
  rootp.wind = 0;
  rootp.bark = rgb(6, 8, 16);
  rootp.vein = 1;
  rootp.vein_dir = -1.0;
  rootp.vein_col = mixc(teal, violet, 0.2);
  rootp.vein_a = 0.9;
  rootp.fork3 = 0.2;
  static const double root_ang[4] = {-1.45, -1.12, 1.12, 1.45};
  for (int r = 0; r < 4; r++)
    grow_tree(&rootp, tx + (r < 2 ? -10 : 10) * u, ty - 6 * u, root_ang[r], (r & 1 ? 70 : 100) * u,
              20 * u, 700u + (Uint32)r * 31u + (C.seed & 0xf));

  TreeP p = tree_defaults();
  p.depth = 7;
  p.fill_levels = 1;
  p.max_tips = 220;
  p.len_ratio = 0.78;
  p.taper = 0.7;
  p.spread = 0.66;
  p.up = 0.12;
  p.curl = 0.4;
  p.fork3 = 0.1;
  p.wind = 0.6;
  p.wphase = rnd(3, 1300) * 6.0;
  p.bark = rgb(7, 9, 18);
  p.rim = rgb(60, 140, 170);
  p.rim_a = 0.3;
  p.vein = 1;
  p.vein_col = teal;
  p.vein_a = 0.85;
  p.vein_dir = 1.0;
  grow_tree_best(&p, tx, ty, 0.0, 130 * u, 40 * u, 31u + (Uint32)(C.seed & 0xff), 16, W * 0.12, tx);
  tri_flat(tx - 55 * u, ty + 8 * u, tx - 16 * u, ty - 70 * u, tx, ty + 8 * u, p.bark, 1.0);
  tri_flat(tx + 55 * u, ty + 8 * u, tx + 16 * u, ty - 70 * u, tx, ty + 8 * u, p.bark, 1.0);

  for (int i = 0; i < 26; i++) {
    double x = rnd(i, 1350) * W;
    double y = ridge_y(&near, x) + (10 + 60 * rnd(i, 1351)) * u;
    Rgb c = i % 3 == 0 ? violet : teal;
    double tw = 0.6 + 0.4 * sin(C.t * 0.8 + i * 1.7);
    glow_blend(x, y, (14 + 22 * rnd(i, 1352)) * u, (3 + 3 * rnd(i, 1352)) * u, c, 0.22 * tw);
    dot(x, y, 1.0 * u + 0.3, mixc(c, rgb(255, 255, 255), 0.5), 0.5 * tw);
  }
  // luminous canopy
  for (int i = 0; i < ntips; i++) {
    const Tip *t = &tips[i];
    int key = (int)(t->id % 100000u);
    double rr = (t->r * 0.95 + 7 * u);
    Rgb c = mixc(teal, violet, clamp01(rnd(key, 1310) * 0.7 + (t->x - tx) / (700 * u) + 0.15));
    if (rnd(key, 1311) > 0.88) c = pink;
    double pulse = 0.65 + 0.35 * sin(C.t * 0.9 + rnd(key, 1312) * 6.0);
    lump(t->x, t->y, rr, rr * 0.8, scalec(c, 0.8), 0.2 * pulse, key);
    if (t->lvl >= p.depth)
      lump(t->x + 2 * u, t->y - 2 * u, rr * 0.5, rr * 0.4, mixc(c, rgb(255, 255, 255), 0.12),
           0.2 * pulse, key + 1);
    if (i % 6 == 0) glow(t->x, t->y, rr * 1.2, c, 0.18 * pulse);
    if (rnd(key, 1313) > 0.5) {
      double tw = pow(0.5 + 0.5 * sin(C.t * 1.7 + rnd(key, 1314) * 20.0), 2.0);
      glow(t->x + (rnd(key, 1315) - 0.5) * rr, t->y + (rnd(key, 1316) - 0.5) * rr, 9 * u,
           mixc(c, rgb(255, 255, 255), 0.4), 0.55 * tw);
    }
  }
  // hanging glow-vines
  for (int v = 0; v < 16 && ntips > 0; v++) {
    const Tip *t = &tips[(int)(rnd(v, 1320) * ntips) % ntips];
    double len = (30 + 70 * rnd(v, 1321)) * u;
    Rgb c = v % 3 == 0 ? pink : (v & 1 ? teal : violet);
    int beads = 6;
    double px = t->x, py = t->y;
    for (int b = 1; b <= beads; b++) {
      double f = (double)b / beads;
      double nx = t->x + sin(C.t * 0.9 + v * 1.9 + f * 2.0) * 10 * u * f;
      double ny = t->y + len * f;
      limb(px, py, 1.1 * u, nx, ny, 1.0 * u, scalec(c, 0.5), 0.6);
      glow(nx, ny, (5 + 4 * (b == beads)) * u, c, 0.4 + 0.3 * sin(C.t * 2.0 + v + b));
      px = nx;
      py = ny;
    }
  }

  // glowing mushrooms
  for (int m = 0; m < 9; m++) {
    double x = tx + (rnd(m, 1330) - 0.5) * W * 0.8;
    if (x < 0 || x > W) continue;
    double y = ridge_y(&near, x) + (6 + 30 * rnd(m, 1331)) * u;
    double sz = (8 + 12 * rnd(m, 1332)) * u;
    Rgb c = m % 3 == 0 ? pink : (m & 1 ? teal : violet);
    double fl = 0.75 + 0.25 * sin(C.t * 1.3 + m * 2.2);
    glow(x, y - sz * 0.6, sz * 3.2, c, 0.28 * fl);
    limb(x, y, sz * 0.32, x + sz * 0.05, y - sz * 0.8, sz * 0.22, rgb(90, 110, 130), 0.9);
    lump(x, y - sz * 0.9, sz * 0.95, sz * 0.55, scalec(c, 0.8 * fl), 1.0, 400 + m);
    lump(x, y - sz * 1.0, sz * 0.6, sz * 0.3, mixc(c, rgb(255, 255, 255), 0.3), 0.5, 420 + m);
    for (int d = 0; d < 3; d++)
      dot(x + (d - 1) * sz * 0.4, y - sz * (0.9 + 0.1 * d), 0.8 * u + 0.3, rgb(255, 255, 255), 0.6);
  }

  // fireflies and spores
  for (int i = 0; i < 26; i++) {
    double cx = tx + (rnd(i, 1340) - 0.5) * W * 0.9, cy = H * (0.35 + 0.5 * rnd(i, 1341));
    double ph = C.t * (0.25 + 0.3 * rnd(i, 1342)) + i * 2.1;
    double x = cx + sin(ph) * 40 * u * (0.5 + rnd(i, 1343)),
           y = cy + sin(ph * 1.7 + 1.0) * 22 * u -
               wrapd(C.t * 3 * u + rnd(i, 1344) * 60 * u, 60 * u);
    double tw = pow(0.5 + 0.5 * sin(C.t * (1.0 + rnd(i, 1345)) + i), 1.5);
    Rgb c = i % 4 == 0 ? rgb(255, 200, 120) : mixc(teal, rgb(180, 255, 150), rnd(i, 1346));
    glow(x, y, 12 * u, c, 0.55 * tw);
    dot(x, y, 1.1 * u + 0.4, rgb(255, 255, 235), 0.9 * tw);
  }
  mist_band(H * 0.9, H * 0.06, rgb(20, 120, 130), 0.14);
  vignette(0.5);
}

// SCENES_END

static SDL_Texture *make_blob_texture(SDL_Renderer *rr, int kind) {
  static constexpr int N = 64;
  Uint8 px[N * N * 4];
  for (int j = 0; j < N; j++) {
    for (int i = 0; i < N; i++) {
      double dx = (i + 0.5 - N / 2.0) / (N / 2.0), dy = (j + 0.5 - N / 2.0) / (N / 2.0);
      double r = sqrt(dx * dx + dy * dy);
      double a;
      if (kind == 0)
        a = exp(-4.2 * r * r) * (1.0 - smooth_step(0.8, 1.0, r));
      else
        a = 1.0 - smooth_step(0.55, 1.0, r);
      Uint8 *o = px + (j * N + i) * 4;
      o[0] = o[1] = o[2] = 255;
      o[3] = u8(a * 255.0);
    }
  }
  SDL_Texture *tx = SDL_CreateTexture(rr, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, N, N);
  if (!tx) return NULL;
  SDL_UpdateTexture(tx, NULL, px, N * 4);
  SDL_SetTextureScaleMode(tx, SDL_SCALEMODE_LINEAR);
  SDL_SetTextureBlendMode(tx, SDL_BLENDMODE_BLEND);
  return tx;
}

void trees_2d_scene(RenderTarget *surface, int index, Uint32 phase, int scale, double fade,
                    Uint32 seed) {
  if (!surface || !surface->renderer || surface->w <= 0 || surface->h <= 0) return;
  if (fade <= 0.0) return;
  if (fade > 1.0) fade = 1.0;
  C.s = surface;
  C.w = surface->w;
  C.h = surface->h;
  C.u = (scale > 0 ? scale : (C.w < C.h ? C.w : C.h)) / 768.0;
  C.fade = fade;
  C.seed = seed;
  C.t = phase / 1000.0;
  C.mirror = 0;
  C.mirror_y = 0;
  C.amul = 1.0;
  C.soft = make_blob_texture(surface->renderer, 0);
  C.disc = make_blob_texture(surface->renderer, 1);
  switch (index) {
    case 0:
      scene_moon_oak();
      break;
    case 1:
      scene_sakura_pond();
      break;
    case 2:
      scene_autumn_maple();
      break;
    case 3:
      scene_pine_aurora();
      break;
    case 4:
      scene_spirit_tree();
      break;
    default:
      vgrad(0, C.h, rgb(20, 30, 50), rgb(20, 30, 50), 1, 1, SDL_BLENDMODE_BLEND);
      break;
  }
  if (C.soft) SDL_DestroyTexture(C.soft);
  if (C.disc) SDL_DestroyTexture(C.disc);
  C.soft = C.disc = NULL;
}
