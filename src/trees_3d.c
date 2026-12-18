#include "trees_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* A small software 3D pipeline: perspective camera, z-buffered shaded triangles, tapered
   cylinder branches, depth-sorted leaf/petal billboards, ground-plane ray casting and fog.
   Everything renders into a reduced-size RGBA buffer that is uploaded as one texture. */

typedef struct {
  double x, y, z;
} V3;

static inline V3 v3(double x, double y, double z) {
  V3 v = {x, y, z};
  return v;
}
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, double s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline double vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 vcross(V3 a, V3 b) {
  return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline double vlen(V3 a) { return sqrt(vdot(a, a)); }
static inline V3 vnorm(V3 a) {
  double l = vlen(a);
  return l > 1e-12 ? vmul(a, 1.0 / l) : v3(0, 1, 0);
}
static inline double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
static inline double sstep(double e0, double e1, double x) {
  double t = clampd((x - e0) / (e1 - e0), 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}
static inline int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline Uint8 to_u8(double v) { return (Uint8)clampi((int)(v + 0.5), 0, 255); }

static inline double rnd(Uint32 *s) {
  Uint32 x = *s;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *s = x;
  return (x >> 8) * (1.0 / 16777216.0);
}
static inline double rndr(Uint32 *s, double a, double b) { return a + (b - a) * rnd(s); }
static inline Uint32 rseed(Uint32 a, Uint32 b) { return fx_hash(a, b) | 1u; }

/* ---------- noise ---------- */

static float g_noise[256 * 256];
static int g_noise_ready;

static void noise_init(void) {
  if (g_noise_ready) return;
  for (int y = 0; y < 256; y++)
    for (int x = 0; x < 256; x++) g_noise[y * 256 + x] = (float)hash_noise(x, y, 0x51ed270bu);
  g_noise_ready = 1;
}

static float noise2(double x, double y) {
  double fx = floor(x), fy = floor(y);
  int xi = (int)fx, yi = (int)fy;
  float tx = (float)(x - fx), ty = (float)(y - fy);
  tx = tx * tx * (3.0f - 2.0f * tx);
  ty = ty * ty * (3.0f - 2.0f * ty);
  int x0 = xi & 255, x1 = (xi + 1) & 255, y0 = yi & 255, y1 = (yi + 1) & 255;
  float a = g_noise[y0 * 256 + x0], b = g_noise[y0 * 256 + x1];
  float c = g_noise[y1 * 256 + x0], d = g_noise[y1 * 256 + x1];
  return (a + (b - a) * tx) * (1.0f - ty) + (c + (d - c) * tx) * ty;
}

static inline float noise_nn(double x, double y) {
  return g_noise[((int)floor(y) & 255) * 256 + ((int)floor(x) & 255)];
}

static float fbm2(double x, double y) {
  return 0.55f * noise2(x, y) + 0.30f * noise2(x * 2.07 + 5.1, y * 2.07 + 1.7) +
         0.15f * noise2(x * 4.13 + 9.3, y * 4.13 + 3.1);
}

/* ---------- frame buffers ---------- */

typedef struct {
  int w, h;
  Uint8 *c;
  float *z;
} Fb;

static Fb g_main, g_refl;
static Fb *T;
static double G_focal, G_cx, G_cy;

static int fb_alloc(Fb *f, int w, int h) {
  if (f->c && f->w == w && f->h == h) return 1;
  free(f->c);
  free(f->z);
  f->c = (Uint8 *)malloc((size_t)w * h * 4);
  f->z = (float *)malloc((size_t)w * h * sizeof(float));
  f->w = w;
  f->h = h;
  if (!f->c || !f->z) {
    free(f->c);
    free(f->z);
    f->c = NULL;
    f->z = NULL;
    f->w = f->h = 0;
    return 0;
  }
  return 1;
}

static void fb_clear(Fb *f, int r, int g, int b, int a) {
  size_t n = (size_t)f->w * f->h;
  for (size_t i = 0; i < n; i++) {
    f->c[i * 4] = (Uint8)r;
    f->c[i * 4 + 1] = (Uint8)g;
    f->c[i * 4 + 2] = (Uint8)b;
    f->c[i * 4 + 3] = (Uint8)a;
    f->z[i] = 0.0f;
  }
}

static inline void px_blend(Uint8 *p, double r, double g, double b, double a) {
  p[0] = to_u8(p[0] + (r - p[0]) * a);
  p[1] = to_u8(p[1] + (g - p[1]) * a);
  p[2] = to_u8(p[2] + (b - p[2]) * a);
  p[3] = to_u8(p[3] + (255 - p[3]) * a);
}

static inline void px_add(Uint8 *p, double r, double g, double b) {
  int v = p[0] + (int)r;
  p[0] = (Uint8)(v > 255 ? 255 : v);
  v = p[1] + (int)g;
  p[1] = (Uint8)(v > 255 ? 255 : v);
  v = p[2] + (int)b;
  p[2] = (Uint8)(v > 255 ? 255 : v);
  v = p[0] > p[1] ? p[0] : p[1];
  if (p[2] > v) v = p[2];
  if (p[3] < v) p[3] = (Uint8)v;
}

/* ---------- camera and lighting ---------- */

typedef struct {
  V3 eye, r, u, f;
} Cam;

typedef struct {
  V3 L;  /* world direction towards the light */
  V3 Lc; /* same in camera space */
  double amb[3];
  double A[3], B[3]; /* ambient from below, extra ambient facing the sky */
  double col[3];
  double fogc[3];
  double fogd;
  double rim;
} Lit;

static Cam G_cam;
static Lit G_lit;
static int G_mirror; /* 1: geometry is reflected in the plane y = 0 (pond reflections) */

static void cam_look(V3 eye, V3 target) {
  G_cam.eye = eye;
  G_cam.f = vnorm(vsub(target, eye));
  V3 r = vcross(v3(0, 1, 0), G_cam.f);
  if (vlen(r) < 1e-6) r = v3(1, 0, 0);
  G_cam.r = vnorm(r);
  G_cam.u = vcross(G_cam.f, G_cam.r);
}

static inline int cam_proj(V3 p, double *sx, double *sy, double *z) {
  if (G_mirror) p.y = -p.y;
  V3 d = vsub(p, G_cam.eye);
  double zz = vdot(d, G_cam.f);
  if (zz < 0.15) return 0;
  double k = G_focal / zz;
  *sx = G_cx + vdot(d, G_cam.r) * k;
  *sy = G_cy - vdot(d, G_cam.u) * k;
  *z = zz;
  return 1;
}

static void lit_set(V3 L, const double amb[3], const double col[3], const double fogc[3],
                    double fogd, double rim) {
  G_lit.L = vnorm(L);
  G_lit.Lc = v3(vdot(G_lit.L, G_cam.r), vdot(G_lit.L, G_cam.u), vdot(G_lit.L, G_cam.f));
  for (int i = 0; i < 3; i++) {
    G_lit.amb[i] = amb[i];
    G_lit.A[i] = amb[i] * 0.55;
    G_lit.B[i] = amb[i] * 0.7;
    G_lit.col[i] = col[i];
    G_lit.fogc[i] = fogc[i];
  }
  G_lit.fogd = fogd;
  G_lit.rim = rim;
}

static inline double fog_amount(double z) { return 1.0 - exp(-G_lit.fogd * z); }

/* Warm point lights (lanterns, windows) that tint nearby foliage and bark. */
typedef struct {
  V3 p;
  double c[3], inv_r2;
} PLight;

#define MAX_PL 32
static PLight g_pl[MAX_PL];
static int g_npl;

static void plight_add(V3 p, const double c[3], double radius) {
  if (g_npl >= MAX_PL) return;
  g_pl[g_npl].p = p;
  for (int i = 0; i < 3; i++) g_pl[g_npl].c[i] = c[i];
  g_pl[g_npl].inv_r2 = 1.0 / (radius * radius);
  g_npl++;
}

static void plight_at(V3 p, double out[3]) {
  out[0] = out[1] = out[2] = 0.0;
  for (int i = 0; i < g_npl; i++) {
    V3 d = vsub(p, g_pl[i].p);
    double w = exp(-vdot(d, d) * g_pl[i].inv_r2);
    if (w < 0.01) continue;
    for (int k = 0; k < 3; k++) out[k] += g_pl[i].c[k] * w;
  }
}

/* ---------- triangle rasteriser (perspective-correct, z-buffered, shader callback) ---------- */

typedef struct {
  double x, y, iz, a, b, c, d;
} Vx;

typedef void (*ShadeFn)(const void *ctx, double a, double b, double c, double d, double iz,
                        double out[4]);

/* na (2..4) is how many of a, b, c, d are interpolated; out[3] is the coverage alpha. */
static void tri_fill(const Vx *v0, const Vx *v1, const Vx *v2, int na, ShadeFn fn,
                     const void *ctx) {
  double miny = fmin(v0->y, fmin(v1->y, v2->y)), maxy = fmax(v0->y, fmax(v1->y, v2->y));
  int ys = (int)ceil(miny - 0.5), ye = (int)floor(maxy - 0.5);
  if (ys < 0) ys = 0;
  if (ye > T->h - 1) ye = T->h - 1;
  if (ys > ye) return;
  double dx1 = v1->x - v0->x, dy1 = v1->y - v0->y, dx2 = v2->x - v0->x, dy2 = v2->y - v0->y;
  double det = dx1 * dy2 - dx2 * dy1;
  if (fabs(det) < 1e-9) return;
  double idet = 1.0 / det;
  int nf = na + 1;
  double f0[5], f1[5], f2[5], gx[5], gy[5];
  f0[0] = v0->iz;
  f1[0] = v1->iz;
  f2[0] = v2->iz;
  const double *a0 = &v0->a, *a1 = &v1->a, *a2 = &v2->a;
  for (int k = 1; k < nf; k++) {
    f0[k] = a0[k - 1] * v0->iz;
    f1[k] = a1[k - 1] * v1->iz;
    f2[k] = a2[k - 1] * v2->iz;
  }
  for (int k = 0; k < nf; k++) {
    gx[k] = ((f1[k] - f0[k]) * dy2 - (f2[k] - f0[k]) * dy1) * idet;
    gy[k] = ((f2[k] - f0[k]) * dx1 - (f1[k] - f0[k]) * dx2) * idet;
  }
  const Vx *v[3] = {v0, v1, v2};
  for (int y = ys; y <= ye; y++) {
    double yc = y + 0.5, xmin = 1e30, xmax = -1e30;
    for (int e = 0; e < 3; e++) {
      const Vx *p = v[e], *q = v[(e + 1) % 3];
      if ((p->y <= yc && q->y > yc) || (q->y <= yc && p->y > yc)) {
        double x = p->x + (yc - p->y) * (q->x - p->x) / (q->y - p->y);
        if (x < xmin) xmin = x;
        if (x > xmax) xmax = x;
      }
    }
    if (xmax < xmin) continue;
    int xs = (int)ceil(xmin - 0.5), xe = (int)floor(xmax - 0.5);
    if (xs < 0) xs = 0;
    if (xe > T->w - 1) xe = T->w - 1;
    for (int x = xs; x <= xe; x++) {
      double dxp = x + 0.5 - v0->x, dyp = yc - v0->y;
      double iz = f0[0] + gx[0] * dxp + gy[0] * dyp;
      if (iz <= 0.0) continue;
      size_t idx = (size_t)y * T->w + x;
      if (iz <= T->z[idx]) continue;
      double inv = 1.0 / iz, at[4] = {0, 0, 0, 0};
      for (int k = 1; k < nf; k++) at[k - 1] = (f0[k] + gx[k] * dxp + gy[k] * dyp) * inv;
      double out[4];
      fn(ctx, at[0], at[1], at[2], at[3], iz, out);
      if (out[3] <= 0.0) continue;
      Uint8 *p = T->c + idx * 4;
      if (out[3] >= 0.995) {
        p[0] = to_u8(out[0]);
        p[1] = to_u8(out[1]);
        p[2] = to_u8(out[2]);
        p[3] = 255;
      } else {
        px_blend(p, out[0], out[1], out[2], out[3]);
        if (p[3] < 255) p[3] = (Uint8)clampd(p[3] + out[3] * 255.0, 0, 255);
      }
      if (out[3] >= 0.5) T->z[idx] = (float)iz;
    }
  }
}

/* ---------- cylinders (tapered branches) ---------- */

typedef struct {
  double base[3];
  double px, py, qx, qy, qz;
  double wpx, thin, fog, texscale, texseed;
  double add[3];
  int tex;
} SegCtx;

static void seg_shade(const void *vc, double u, double t, double c3, double c4, double iz,
                      double out[4]) {
  (void)iz;
  (void)c3;
  (void)c4;
  const SegCtx *c = (const SegCtx *)vc;
  double at = fabs(t);
  if (at > 1.0) at = 1.0;
  double alpha = clampd((1.0 - at) * c->wpx * 1.2, 0.0, 1.0) * c->thin;
  double nz = sqrt(1.0 - at * at);
  double nx = c->px * t + c->qx * nz, ny = c->py * t + c->qy * nz, nzz = c->qz * nz;
  double lam = nx * G_lit.Lc.x + ny * G_lit.Lc.y + nzz * G_lit.Lc.z;
  if (lam < 0) lam = 0;
  double tex = 1.0;
  if (c->tex) tex = 0.5 + 0.9 * noise2(t * 2.4 + c->texseed, u * c->texscale);
  double edge = 1.0 - nz;
  double rim = G_lit.rim * edge * edge * edge * clampd(nx * G_lit.Lc.x + ny * G_lit.Lc.y, 0, 1);
  for (int i = 0; i < 3; i++) {
    double col = c->base[i] * (G_lit.A[i] + G_lit.B[i] * (0.5 + 0.5 * ny) + G_lit.col[i] * lam) * tex +
                 G_lit.col[i] * 255.0 * rim * 0.2;
    out[i] = col + (G_lit.fogc[i] - col) * c->fog + c->add[i];
  }
  out[3] = alpha;
}

static void draw_cyl(V3 a, V3 b, double ra, double rb, const double base[3], int tex,
                     double texseed) {
  V3 axis = vsub(b, a);
  double wlen = vlen(axis);
  if (wlen < 1e-9) return;
  /* ends overlap their neighbours so bends and forks show no gaps */
  a = vsub(a, vmul(axis, 0.6 * ra / wlen));
  b = vadd(b, vmul(axis, 0.6 * rb / wlen));
  double xa, ya, za, xb, yb, zb;
  if (!cam_proj(a, &xa, &ya, &za) || !cam_proj(b, &xb, &yb, &zb)) return;
  double pa = ra * G_focal / za, pb = rb * G_focal / zb;
  double dx = xb - xa, dy = yb - ya, len = sqrt(dx * dx + dy * dy);
  if (G_mirror) axis.y = -axis.y;
  V3 ac = vnorm(v3(vdot(axis, G_cam.r), vdot(axis, G_cam.u), vdot(axis, G_cam.f)));
  double pn = sqrt(ac.x * ac.x + ac.y * ac.y);
  if (len < 0.05 || pn < 1e-4) return;
  SegCtx c;
  c.px = ac.y / pn;
  c.py = -ac.x / pn;
  V3 p = v3(c.px, c.py, 0), q = vcross(p, ac);
  if (q.z > 0) q = vmul(q, -1.0);
  c.qx = q.x;
  c.qy = q.y;
  c.qz = q.z;
  double avg = 0.5 * (pa + pb);
  c.wpx = fmax(avg, 0.5) + 0.8;
  c.thin = clampd(avg / 0.55, 0.3, 1.0);
  c.fog = fog_amount(0.5 * (za + zb));
  c.tex = tex;
  c.texseed = texseed;
  c.texscale = wlen * 2.2;
  for (int i = 0; i < 3; i++) c.base[i] = base[i];
  c.add[0] = c.add[1] = c.add[2] = 0.0;
  if (g_npl) {
    plight_at(vmul(vadd(a, b), 0.5), c.add);
    for (int i = 0; i < 3; i++) c.add[i] = clampd(c.add[i], 0.0, 1.0) * 24.0;
  }
  double wa = fmax(pa, 0.5) + 0.8, wb = fmax(pb, 0.5) + 0.8;
  double sx = -dy / len, sy = dx / len;
  Vx A1 = {xa + sx * wa, ya + sy * wa, 1.0 / za, 0, 1};
  Vx A2 = {xa - sx * wa, ya - sy * wa, 1.0 / za, 0, -1};
  Vx B1 = {xb + sx * wb, yb + sy * wb, 1.0 / zb, 1, 1};
  Vx B2 = {xb - sx * wb, yb - sy * wb, 1.0 / zb, 1, -1};
  tri_fill(&A1, &A2, &B2, 2, seg_shade, &c);
  tri_fill(&A1, &B2, &B1, 2, seg_shade, &c);
}

/* ---------- billboards, glows ---------- */

enum { SPR_LEAF, SPR_PETAL, SPR_GLOW, SPR_DOT };

/* Foliage sprites share a few pre-shaded templates (alpha + normals of a small clump of bumps)
   so each leaf cluster is lit per pixel with only a handful of multiplies. */
#define TPL_N 48
#define N_TPL 6

typedef struct {
  float a[TPL_N * TPL_N], nx[TPL_N * TPL_N], ny[TPL_N * TPL_N], nz[TPL_N * TPL_N],
      e2[TPL_N * TPL_N], ao[TPL_N * TPL_N];
} Tpl;

static Tpl g_tpl[N_TPL];
static int g_tpl_ready;

static void tpl_make(Tpl *t, Uint32 seed, int bumps, double bumpR, double zspread) {
  Uint32 rs = seed | 1u;
  double bx[16], by[16], bz[16], br[16], tx[16], ty[16];
  for (int j = 0; j < bumps; j++) {
    double ang = rnd(&rs) * SCENE_TAU, rad = sqrt(rnd(&rs)) * (1.0 - bumpR);
    bx[j] = bumps == 1 ? 0.0 : cos(ang) * rad;
    by[j] = bumps == 1 ? 0.0 : sin(ang) * rad;
    bz[j] = rndr(&rs, -1.0, 1.0) * zspread;
    br[j] = bumpR * (0.75 + 0.45 * rnd(&rs));
    tx[j] = rndr(&rs, -0.4, 0.4);
    ty[j] = rndr(&rs, -0.4, 0.4);
  }
  for (int y = 0; y < TPL_N; y++)
    for (int x = 0; x < TPL_N; x++) {
      double px = ((x + 0.5) / TPL_N) * 2.0 - 1.0, py = ((y + 0.5) / TPL_N) * 2.0 - 1.0;
      double best = -9.0, alpha = 0.0, sn[3] = {0, 0, -1};
      for (int j = 0; j < bumps; j++) {
        double dx = px - bx[j], dy = py - by[j], d2 = dx * dx + dy * dy;
        double cov = clampd((br[j] - sqrt(d2)) * TPL_N * 0.5, 0.0, 1.0);
        if (cov <= 0.0) continue;
        double h = sqrt(fmax(0.0, 1.0 - d2 / (br[j] * br[j])));
        double zs = bz[j] + h * br[j];
        if (zs > best) {
          best = zs;
          sn[0] = dx / br[j] + tx[j];
          sn[1] = -dy / br[j] + ty[j];
          sn[2] = -h;
        }
        if (cov > alpha) alpha = cov;
      }
      double bd2 = clampd(px * px + py * py, 0.0, 1.0), bh = sqrt(1.0 - bd2);
      double nxv = 0.7 * sn[0] + 0.3 * px, nyv = 0.7 * sn[1] - 0.3 * py, nzv = 0.7 * sn[2] - 0.3 * bh;
      double nl = sqrt(nxv * nxv + nyv * nyv + nzv * nzv);
      if (nl < 1e-6) nl = 1.0;
      int i = y * TPL_N + x;
      t->a[i] = (float)alpha;
      t->ao[i] = (float)clampd(0.55 + 0.45 * (best + 0.3) / 1.0, 0.35, 1.1);
      t->nx[i] = (float)(nxv / nl);
      t->ny[i] = (float)(nyv / nl);
      t->nz[i] = (float)(nzv / nl);
      double e = 1.0 + nzv / nl;
      t->e2[i] = (float)(e * e);
    }
}

static void tpl_init(void) {
  if (g_tpl_ready) return;
  tpl_make(&g_tpl[0], 11, 14, 0.30, 0.45);
  tpl_make(&g_tpl[1], 23, 12, 0.33, 0.45);
  tpl_make(&g_tpl[2], 37, 15, 0.28, 0.5);
  tpl_make(&g_tpl[3], 41, 1, 1.00, 0.0);
  tpl_make(&g_tpl[4], 53, 6, 0.46, 0.4);
  tpl_make(&g_tpl[5], 67, 16, 0.25, 0.5);
  g_tpl_ready = 1;
}

typedef struct {
  float key, x, y, r, iz, p1, p2;
  float m[3], f[3];
  Uint8 kind, tpl, col[3], alpha, h8;
} Spr;

#define MAX_SPR 9000
static Spr g_spr[MAX_SPR];
static int g_nspr;

/* LEAF: p1 = brightness factor, p2 = template index. PETAL: p1 = angle, p2 = aspect.
   GLOW: p1 > 0 adds a hot core. */
static void spr_push(int kind, V3 pos, double radius_world, const double col[3], double alpha,
                     double p1, double p2) {
  if (g_nspr >= MAX_SPR) return;
  double sx, sy, z;
  if (!cam_proj(pos, &sx, &sy, &z)) return;
  double r = radius_world * G_focal / z;
  if (r < 0.4) return;
  if (sx + r < 0 || sx - r > T->w || sy + r < 0 || sy - r > T->h) return;
  if (kind == SPR_LEAF && (z < 3.0 || r > 80.0)) return;
  if (kind == SPR_LEAF && r > 26.0) {
    double o = radius_world * 0.5;
    static const int sg[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (int q = 0; q < 4; q++) {
      V3 pp = vadd(pos, vadd(vmul(G_cam.r, sg[q][0] * o), vmul(G_cam.u, sg[q][1] * o)));
      spr_push(kind, pp, radius_world * 0.56, col, alpha, p1, p2 + q + 1);
    }
    return;
  }
  Spr *s = &g_spr[g_nspr++];
  s->key = (float)z;
  s->x = (float)sx;
  s->y = (float)sy;
  s->r = (float)r;
  s->iz = (float)(1.0 / z);
  s->p1 = (float)p1;
  s->p2 = (float)p2;
  s->kind = (Uint8)kind;
  s->tpl = (Uint8)(((int)p2 % 5) + ((int)p2 % 5 >= 3 ? 1 : 0));
  s->alpha = to_u8(alpha * 255.0);
  s->h8 = (Uint8)(fx_hash((Uint32)(int)(pos.x * 97.0), fx_hash((Uint32)(int)(pos.y * 89.0), (Uint32)(int)(pos.z * 83.0))) >> 24);
  double fog = (kind == SPR_LEAF || kind == SPR_PETAL) ? fog_amount(z) : 0.0;
  for (int i = 0; i < 3; i++) {
    s->col[i] = to_u8(col[i]);
    s->m[i] = (float)(col[i] * (kind == SPR_LEAF ? p1 : 1.0) * (1.0 - fog));
    s->f[i] = (float)(G_lit.fogc[i] * fog);
  }
  if (g_npl && (kind == SPR_LEAF || kind == SPR_PETAL)) {
    double w[3];
    plight_at(pos, w);
    for (int i = 0; i < 3; i++) s->f[i] += (float)(clampd(w[i], 0.0, 1.0) * 38.0 * (1.0 - fog));
  }
}

static int spr_cmp(const void *a, const void *b) {
  float ka = ((const Spr *)a)->key, kb = ((const Spr *)b)->key;
  return ka < kb ? 1 : (ka > kb ? -1 : 0);
}

static inline void blend_i(Uint8 *p, float r, float g, float b, int a256) {
  int ir = (int)r, ig = (int)g, ib = (int)b;
  ir = ir < 0 ? 0 : (ir > 255 ? 255 : ir);
  ig = ig < 0 ? 0 : (ig > 255 ? 255 : ig);
  ib = ib < 0 ? 0 : (ib > 255 ? 255 : ib);
  p[0] = (Uint8)(p[0] + (((ir - p[0]) * a256) >> 8));
  p[1] = (Uint8)(p[1] + (((ig - p[1]) * a256) >> 8));
  p[2] = (Uint8)(p[2] + (((ib - p[2]) * a256) >> 8));
  p[3] = (Uint8)(p[3] + (((255 - p[3]) * a256) >> 8));
}

static int g_tx[4200];

static void spr_draw_leaf(const Spr *s) {
  const Tpl *t = &g_tpl[s->tpl];
  int x0 = clampi((int)floor(s->x - s->r), 0, T->w - 1), x1 = clampi((int)ceil(s->x + s->r), 0, T->w - 1);
  int y0 = clampi((int)floor(s->y - s->r), 0, T->h - 1), y1 = clampi((int)ceil(s->y + s->r), 0, T->h - 1);
  float k = 0.5f * TPL_N / s->r, zt = s->iz * 1.03f;
  for (int x = x0; x <= x1; x++)
    g_tx[x - x0] = clampi((int)((x + 0.5f - s->x) * k + TPL_N * 0.5f), 0, TPL_N - 1);
  float Lx = (float)G_lit.Lc.x, Ly = (float)G_lit.Lc.y, Lz = (float)G_lit.Lc.z;
  float A[3], B[3], C[3], R[3];
  for (int i = 0; i < 3; i++) {
    A[i] = (float)G_lit.A[i];
    B[i] = (float)G_lit.B[i];
    C[i] = (float)G_lit.col[i] * 1.15f;
    R[i] = (float)(G_lit.col[i] * G_lit.rim * 70.0);
  }
  float sa = s->alpha * (256.0f / 255.0f);
  for (int y = y0; y <= y1; y++) {
    int ty = clampi((int)((y + 0.5f - s->y) * k + TPL_N * 0.5f), 0, TPL_N - 1) * TPL_N;
    size_t row = (size_t)y * T->w;
    for (int x = x0; x <= x1; x++) {
      int ti = ty + g_tx[x - x0];
      float a = t->a[ti];
      if (a <= 0.03f) continue;
      size_t idx = row + x;
      if (T->z[idx] > zt) continue;
      float nx = t->nx[ti], ny = t->ny[ti];
      float lam = nx * Lx + ny * Ly + t->nz[ti] * Lz;
      float wrap = 0.5f + 0.5f * lam;
      wrap = wrap < 0 ? 0 : (wrap > 1 ? 1 : wrap);
      wrap *= wrap;
      float hemi = 0.5f + 0.5f * ny;
      float rim = t->e2[ti] * (nx * Lx + ny * Ly);
      if (rim < 0) rim = 0;
      float ao = t->ao[ti];
      blend_i(T->c + idx * 4,
              s->m[0] * (A[0] + B[0] * hemi + C[0] * wrap) * ao + R[0] * rim + s->f[0],
              s->m[1] * (A[1] + B[1] * hemi + C[1] * wrap) * ao + R[1] * rim + s->f[1],
              s->m[2] * (A[2] + B[2] * hemi + C[2] * wrap) * ao + R[2] * rim + s->f[2], (int)(a * sa));
    }
  }
}

static void spr_draw_other(const Spr *s) {
  int x0 = clampi((int)floor(s->x - s->r - 1), 0, T->w - 1), x1 = clampi((int)ceil(s->x + s->r + 1), 0, T->w - 1);
  int y0 = clampi((int)floor(s->y - s->r - 1), 0, T->h - 1), y1 = clampi((int)ceil(s->y + s->r + 1), 0, T->h - 1);
  double inv_r = 1.0 / s->r, al = s->alpha / 255.0;
  float zt = s->iz * 1.03f;
  double ca = 1, sa = 0, asp = 1;
  if (s->kind == SPR_PETAL) {
    ca = cos(s->p1);
    sa = sin(s->p1);
    asp = s->p2;
  }
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      size_t idx = (size_t)y * T->w + x;
      if (T->z[idx] > zt) continue;
      double dx = (x + 0.5 - s->x) * inv_r, dy = (y + 0.5 - s->y) * inv_r;
      Uint8 *p = T->c + idx * 4;
      if (s->kind == SPR_PETAL) {
        double u = dx * ca + dy * sa, v = (-dx * sa + dy * ca) / asp;
        double d2 = u * u + v * v;
        if (d2 >= 1.0) continue;
        double a = clampd((1.0 - sqrt(d2)) * s->r * 0.9, 0.0, 1.0) * al;
        double sh = 0.75 + 0.3 * (0.5 - u * 0.5);
        blend_i(p, (float)(s->m[0] * sh * (0.5 + G_lit.col[0] * 0.9) + s->f[0]),
                (float)(s->m[1] * sh * (0.5 + G_lit.col[1] * 0.9) + s->f[1]),
                (float)(s->m[2] * sh * (0.5 + G_lit.col[2] * 0.9) + s->f[2]), (int)(a * 256));
      } else if (s->kind == SPR_GLOW) {
        double d2 = dx * dx + dy * dy;
        if (d2 >= 1.0) continue;
        double f = 1.0 - d2;
        f = f * f * al;
        if (s->p1 > 0 && d2 < 0.04) f += (1.0 - d2 * 25.0) * 0.8 * al;
        px_add(p, s->col[0] * f, s->col[1] * f, s->col[2] * f);
      } else {
        double d2 = dx * dx + dy * dy;
        if (d2 >= 1.0) continue;
        double a = clampd((1.0 - sqrt(d2)) * s->r * 1.1, 0.0, 1.0) * al;
        blend_i(p, s->col[0], s->col[1], s->col[2], (int)(a * 256));
      }
    }
  }
}

/* Foliage beyond a fixed overdraw budget is thinned out (stably, by position hash). */
static void spr_flush(void) {
  qsort(g_spr, (size_t)g_nspr, sizeof(Spr), spr_cmp);
  double area = 0.0;
  for (int i = 0; i < g_nspr; i++)
    if (g_spr[i].kind == SPR_LEAF) area += SCENE_PI * g_spr[i].r * g_spr[i].r;
  double budget = 3.2 * T->w * T->h, keep = area > budget ? budget / area : 1.0;
  int keep8 = (int)(keep * 256.0);
  for (int i = 0; i < g_nspr; i++) {
    if (g_spr[i].kind == SPR_LEAF) {
      if (g_spr[i].h8 < keep8) spr_draw_leaf(&g_spr[i]);
    } else {
      spr_draw_other(&g_spr[i]);
    }
  }
  g_nspr = 0;
}

static void glow_add_screen(double x, double y, double r, const double col[3], double k) {
  int y0 = clampi((int)(y - r), 0, T->h - 1), y1 = clampi((int)(y + r), 0, T->h - 1);
  double inv = 1.0 / (r * r);
  for (int py = y0; py <= y1; py++) {
    double dy = py + 0.5 - y, rem = r * r - dy * dy;
    if (rem <= 0) continue;
    double half = sqrt(rem);
    int x0 = clampi((int)(x - half), 0, T->w - 1), x1 = clampi((int)(x + half), 0, T->w - 1);
    Uint8 *p = T->c + ((size_t)py * T->w + x0) * 4;
    for (int pxl = x0; pxl <= x1; pxl++, p += 4) {
      double dx = pxl + 0.5 - x;
      double f = 1.0 - (dx * dx + dy * dy) * inv;
      if (f <= 0) continue;
      f = f * f * f * k;
      px_add(p, col[0] * f, col[1] * f, col[2] * f);
    }
  }
}

/* ---------- sky, stars, moon, ground ---------- */

static double G_sky[3][3], G_skymid;

static void sky_color_at(double sinE, double rgb[3]) {
  double e = clampd(sinE, 0.0, 1.0);
  double t1 = sqrt(clampd(e / G_skymid, 0.0, 1.0));
  double t2 = clampd((e - G_skymid) / (1.0 - G_skymid), 0.0, 1.0);
  for (int i = 0; i < 3; i++) {
    double c = G_sky[2][i] + (G_sky[1][i] - G_sky[2][i]) * t1;
    rgb[i] = c + (G_sky[0][i] - c) * t2 * t2 * (3 - 2 * t2);
  }
}

static void sky_fill(const double zen[3], const double mid[3], const double hor[3], double midh) {
  Uint32 lcg = 12345u;
  for (int i = 0; i < 3; i++) {
    G_sky[0][i] = zen[i];
    G_sky[1][i] = mid[i];
    G_sky[2][i] = hor[i];
  }
  G_skymid = midh;
  for (int y = 0; y < T->h; y++) {
    double yy = (y + 0.5 - G_cy) / G_focal;
    double dyv = G_cam.f.y - G_cam.u.y * yy;
    double sinE = dyv / sqrt(1.0 + yy * yy);
    double e = clampd(sinE, 0.0, 1.0);
    int rgb[3];
    for (int i = 0; i < 3; i++) {
      double t1 = sqrt(clampd(e / midh, 0.0, 1.0));
      double t2 = clampd((e - midh) / (1.0 - midh), 0.0, 1.0);
      double c = hor[i] + (mid[i] - hor[i]) * t1;
      rgb[i] = (int)((c + (zen[i] - c) * t2 * t2 * (3 - 2 * t2)) * 256.0);
    }
    Uint8 *p = T->c + (size_t)y * T->w * 4;
    for (int x = 0; x < T->w; x++, p += 4) {
      lcg = lcg * 1664525u + 1013904223u;
      int d = (int)(lcg >> 24);
      int v0 = (rgb[0] + d) >> 8, v1 = (rgb[1] + d) >> 8, v2 = (rgb[2] + d) >> 8;
      p[0] = (Uint8)(v0 > 255 ? 255 : v0);
      p[1] = (Uint8)(v1 > 255 ? 255 : v1);
      p[2] = (Uint8)(v2 > 255 ? 255 : v2);
      p[3] = 255;
    }
    memset(T->z + (size_t)y * T->w, 0, sizeof(float) * (size_t)T->w);
  }
}

static int dir_proj(V3 dir, double *sx, double *sy) {
  double z;
  return cam_proj(vadd(G_cam.eye, vmul(dir, 500.0)), sx, sy, &z);
}

static void draw_stars(Uint32 seed, int count, double bright, Uint32 phase) {
  Uint32 rs = rseed(seed, 0x57a5u);
  for (int i = 0; i < count; i++) {
    double az = rnd(&rs) * SCENE_TAU, el = asin(rndr(&rs, 0.04, 1.0));
    double mag = rnd(&rs), tw = rnd(&rs) * SCENE_TAU, hue = rnd(&rs);
    V3 d = v3(cos(el) * sin(az), sin(el), cos(el) * cos(az));
    double sx, sy;
    if (!dir_proj(d, &sx, &sy)) continue;
    int x = (int)sx, y = (int)sy;
    if (x < 1 || y < 1 || x >= T->w - 1 || y >= T->h - 1) continue;
    double k = bright * (0.25 + 0.75 * mag * mag) * (0.8 + 0.2 * sin(phase * 0.0013 + tw));
    double col[3] = {200 + 40 * hue, 210 + 20 * hue, 255 - 40 * hue};
    Uint8 *p = T->c + ((size_t)y * T->w + x) * 4;
    px_add(p, col[0] * k * 0.8, col[1] * k * 0.8, col[2] * k * 0.8);
    if (mag > 0.8) {
      px_add(p - 4, col[0] * k * 0.25, col[1] * k * 0.25, col[2] * k * 0.25);
      px_add(p + 4, col[0] * k * 0.25, col[1] * k * 0.25, col[2] * k * 0.25);
      px_add(p - 4 * T->w, col[0] * k * 0.25, col[1] * k * 0.25, col[2] * k * 0.25);
      px_add(p + 4 * T->w, col[0] * k * 0.25, col[1] * k * 0.25, col[2] * k * 0.25);
    }
  }
}

static void draw_moon(V3 dir, double ang_radius, const double col[3], const double halo[3],
                      double crater) {
  double sx, sy;
  if (!dir_proj(dir, &sx, &sy)) return;
  double r = ang_radius * G_focal;
  glow_add_screen(sx, sy, r * 7.0, halo, 0.28);
  glow_add_screen(sx, sy, r * 2.6, halo, 0.35);
  int x0 = clampi((int)(sx - r - 2), 0, T->w - 1), x1 = clampi((int)(sx + r + 2), 0, T->w - 1);
  int y0 = clampi((int)(sy - r - 2), 0, T->h - 1), y1 = clampi((int)(sy + r + 2), 0, T->h - 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      double dx = (x + 0.5 - sx) / r, dy = (y + 0.5 - sy) / r, d2 = dx * dx + dy * dy;
      if (d2 >= 1.0) continue;
      double a = clampd((1.0 - sqrt(d2)) * r, 0.0, 1.0);
      double m = 1.0 - crater * 0.22 * (1.0 - fbm2(dx * 3.1 + 7.0, dy * 3.1 + 2.0));
      double lim = 1.0 - 0.28 * d2 * d2;
      Uint8 *p = T->c + ((size_t)y * T->w + x) * 4;
      px_blend(p, col[0] * m * lim, col[1] * m * lim, col[2] * m * lim, a);
    }
}

static int horizon_row(void) {
  if (G_cam.u.y < 0.02) return G_cam.f.y > 0 ? -1 : T->h;
  return (int)floor(G_cy + G_focal * G_cam.f.y / G_cam.u.y);
}

/* Distant ridge silhouettes, a function of world azimuth so they slide with camera yaw. */
static void draw_ridge(double dist, double base_h, double amp, double freq, double seedv,
                       const double col[3], const double fogc[3], double fogk) {
  double c[3];
  for (int i = 0; i < 3; i++) c[i] = col[i] + (fogc[i] - col[i]) * fogk;
  float zr = (float)(1.0 / dist);
  int yend = clampi(horizon_row() + 3, 0, T->h - 1);
  for (int x = 0; x < T->w; x++) {
    double xx = (x + 0.5 - G_cx) / G_focal;
    V3 d = vadd(G_cam.f, vmul(G_cam.r, xx));
    double az = atan2(d.x, d.z);
    double h = base_h + amp * (fbm2(az * freq + seedv, 3.7) - 0.4) * 2.0;
    double sx, sy, z;
    V3 P = v3(G_cam.eye.x + sin(az) * dist, h, G_cam.eye.z + cos(az) * dist);
    if (!cam_proj(P, &sx, &sy, &z)) continue;
    int ytop = clampi((int)sy, 0, T->h - 1);
    for (int y = ytop; y <= yend; y++) {
      size_t idx = (size_t)y * T->w + x;
      if (T->z[idx] > zr) break;
      double k = clampd((y - sy) * 0.9, 0.0, 1.0);
      double shade = 1.0 + 0.5 * (1.0 - sstep(0, 40, y - sy));
      px_blend(T->c + idx * 4, c[0] * shade, c[1] * shade, c[2] * shade, k);
      if (k >= 0.5) T->z[idx] = zr;
    }
  }
}

typedef void (*GroundFn)(void *ctx, double wx, double wz, double dist, double out[3]);

static int G_ga = 255; /* alpha a ground shader wants stored with its pixel (water mask) */

/* Ray-casts the plane y = gy. The shader runs on every second pixel of every second row. */
static void draw_ground(double gy, double maxd, GroundFn fn, void *ctx, const double far_col[3]) {
  int prev_drawn = 0;
  for (int y = 0; y < T->h; y++) {
    double yy = (y + 0.5 - G_cy) / G_focal;
    double dyv = G_cam.f.y - G_cam.u.y * yy;
    double t = dyv < -1e-4 ? (gy - G_cam.eye.y) / dyv : -1.0;
    if (t <= 0) {
      prev_drawn = 0;
      continue;
    }
    float iz = (float)(1.0 / t);
    Uint8 *p = T->c + (size_t)y * T->w * 4;
    float *zp = T->z + (size_t)y * T->w;
    if ((y & 1) && prev_drawn) {
      memcpy(p, p - (size_t)T->w * 4, (size_t)T->w * 4);
      for (int x = 0; x < T->w; x++) zp[x] = iz;
      continue;
    }
    prev_drawn = 1;
    double bx = G_cam.f.x - G_cam.u.x * yy, bz = G_cam.f.z - G_cam.u.z * yy;
    Uint8 rgb[3] = {0, 0, 0};
    Uint8 ga = 255;
    for (int x = 0; x < T->w; x++, p += 4) {
      if ((x & 1) == 0) {
        double xx = (x + 1.0 - G_cx) / G_focal;
        double out[3];
        G_ga = 255;
        if (t > maxd) {
          out[0] = far_col[0];
          out[1] = far_col[1];
          out[2] = far_col[2];
        } else {
          fn(ctx, G_cam.eye.x + t * (bx + G_cam.r.x * xx), G_cam.eye.z + t * (bz + G_cam.r.z * xx), t,
             out);
        }
        rgb[0] = to_u8(out[0]);
        rgb[1] = to_u8(out[1]);
        rgb[2] = to_u8(out[2]);
        ga = (Uint8)G_ga;
      }
      p[0] = rgb[0];
      p[1] = rgb[1];
      p[2] = rgb[2];
      p[3] = ga;
      zp[x] = iz;
    }
  }
}

/* A soft, flat blob lying on the plane y = gy (tree shadows, light pools). */
static void ground_blob(double wx, double wz, double gy, double rad, const double col[3],
                        double alpha, int additive) {
  double sx, sy, z;
  if (!cam_proj(v3(wx, gy, wz), &sx, &sy, &z)) return;
  double rx = rad * G_focal / z;
  double dist = sqrt((wx - G_cam.eye.x) * (wx - G_cam.eye.x) + (wz - G_cam.eye.z) * (wz - G_cam.eye.z));
  double ry = rx * clampd(fabs(G_cam.eye.y - gy) / fmax(dist, 0.1), 0.03, 1.0);
  if (rx < 1 || ry < 0.5) return;
  int x0 = clampi((int)(sx - rx), 0, T->w - 1), x1 = clampi((int)(sx + rx), 0, T->w - 1);
  int y0 = clampi((int)(sy - ry), 0, T->h - 1), y1 = clampi((int)(sy + ry), 0, T->h - 1);
  float zt = (float)(1.0 / z);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      size_t idx = (size_t)y * T->w + x;
      if (T->z[idx] > zt * 1.08f || T->z[idx] <= 0.0f) continue;
      double dx = (x + 0.5 - sx) / rx, dy = (y + 0.5 - sy) / ry, d2 = dx * dx + dy * dy;
      if (d2 >= 1.0) continue;
      double f = 1.0 - d2;
      f = f * f * alpha;
      Uint8 *p = T->c + idx * 4;
      if (additive)
        px_add(p, col[0] * f, col[1] * f, col[2] * f);
      else
        px_blend(p, col[0], col[1], col[2], f);
    }
}

static void post_vignette(double strength) {
  static float fx[4200];
  for (int x = 0; x < T->w; x++) {
    double dx = ((x + 0.5) / T->w - 0.5) * 2.0;
    fx[x] = (float)(1.0 - strength * clampd(dx * dx * 0.6 - 0.05, 0.0, 1.0));
  }
  for (int y = 0; y < T->h; y++) {
    double dy = ((y + 0.5) / T->h - 0.5) * 2.0;
    float fy = (float)(1.0 - strength * clampd(dy * dy * 0.7 - 0.05, 0.0, 1.0));
    Uint8 *p = T->c + (size_t)y * T->w * 4;
    for (int x = 0; x < T->w; x++, p += 4) {
      float k = fx[x] * fy;
      p[0] = (Uint8)(p[0] * k);
      p[1] = (Uint8)(p[1] * k);
      p[2] = (Uint8)(p[2] * k);
      p[3] = 255;
    }
  }
}

/* ---------- tree skeletons ---------- */

#define MAX_SEG 5000

typedef struct {
  int parent, gen;
  V3 dir;
  float len, r0, r1, birth, dur, seedv;
  V3 a, b;
  double pr0, pr1, g;
} TSeg;

typedef struct {
  double trunkLen, trunkR, lenDecay, spread, cont, tropism, third;
  int maxGen, trunkKids;
  double trunkSpread;
} TreeP;

static TSeg g_ts[MAX_SEG];
static int g_nts;

static V3 rot_dir(V3 dir, double ang, double ph) {
  V3 e1 = vnorm(vcross(dir, fabs(dir.y) < 0.9 ? v3(0, 1, 0) : v3(1, 0, 0)));
  V3 e2 = vcross(dir, e1);
  V3 side = vadd(vmul(e1, cos(ph)), vmul(e2, sin(ph)));
  return vadd(vmul(dir, cos(ang)), vmul(side, sin(ang)));
}

static void tree_add(const TreeP *P, Uint32 *rs, int parent, V3 dir, double len, int gen) {
  if (g_nts >= MAX_SEG) return;
  int id = g_nts++;
  TSeg *s = &g_ts[id];
  memset(s, 0, sizeof(*s));
  s->parent = parent;
  s->gen = gen;
  s->dir = dir;
  s->len = (float)len;
  s->seedv = (float)(rnd(rs) * 50.0);
  if (gen >= P->maxGen) return;
  int nk = 2 + (rnd(rs) < P->third ? 1 : 0);
  if (gen == 0) nk = P->trunkKids;
  double ph0 = rnd(rs) * SCENE_TAU;
  for (int k = 0; k < nk; k++) {
    double ang = (k == 0 && gen > 0)
                     ? P->cont * (0.4 + rnd(rs))
                     : P->spread * (0.75 + 0.5 * rnd(rs)) * (gen == 0 ? P->trunkSpread : 1.0);
    double ph = ph0 + k * SCENE_TAU / nk + (rnd(rs) - 0.5) * 0.9;
    V3 d = rot_dir(dir, ang, ph);
    d.y += P->tropism * (0.6 + 0.8 * rnd(rs));
    d = vnorm(d);
    tree_add(P, rs, id, d, len * P->lenDecay * (0.8 + 0.4 * rnd(rs)), gen + 1);
  }
}

/* Pipe-model radii and growth timing; birth/dur are normalised to 0..1 over the whole tree. */
static void tree_finish(const TreeP *P) {
  static double acc[MAX_SEG];
  static char kid[MAX_SEG];
  for (int i = 0; i < g_nts; i++) {
    acc[i] = 0;
    kid[i] = 0;
  }
  for (int i = g_nts - 1; i >= 0; i--) {
    TSeg *s = &g_ts[i];
    double r1 = kid[i] ? sqrt(acc[i]) : 1.0;
    s->r1 = (float)r1;
    s->r0 = (float)(r1 * 1.12);
    if (s->parent >= 0) {
      acc[s->parent] += (double)s->r0 * s->r0;
      kid[s->parent] = 1;
    }
  }
  double k = P->trunkR / g_ts[0].r0;
  double maxend = 0;
  for (int i = 0; i < g_nts; i++) {
    TSeg *s = &g_ts[i];
    s->r0 = (float)(s->r0 * k);
    s->r1 = (float)(s->r1 * k);
    s->dur = (float)(0.5 + 0.1 * (P->maxGen - s->gen));
    s->birth = s->parent >= 0 ? g_ts[s->parent].birth + g_ts[s->parent].dur : 0.0f;
    if (s->birth + s->dur > maxend) maxend = s->birth + s->dur;
  }
  for (int i = 0; i < g_nts; i++) {
    g_ts[i].birth = (float)(g_ts[i].birth / maxend);
    g_ts[i].dur = (float)(g_ts[i].dur / maxend);
  }
}

static V3 g_lean; /* sideways lean added to the trunk direction of the next tree */

static void tree_build(const TreeP *P, Uint32 seed) {
  Uint32 rs = rseed(seed, 0x7ee5u);
  g_nts = 0;
  V3 d0 = v3(rndr(&rs, -0.08, 0.08) + g_lean.x, 1, rndr(&rs, -0.08, 0.08) + g_lean.z);
  tree_add(P, &rs, -1, vnorm(d0), P->trunkLen, 0);
  tree_finish(P);
}

/* grow < 0 means fully grown. thick scales all radii; sway is a wind amplitude. */
static void tree_pose(V3 root, double grow, double thick, double sway, double time) {
  for (int i = 0; i < g_nts; i++) {
    TSeg *s = &g_ts[i];
    double g = grow < 0 ? 1.0 : clampd((grow - s->birth) / s->dur, 0.0, 1.0);
    double ge = g * g * (3.0 - 2.0 * g);
    V3 d = s->dir;
    if (sway > 0) {
      double w = sway * s->gen * 0.35;
      d.x += w * sin(time * 1.1 + s->seedv);
      d.z += w * cos(time * 0.9 + s->seedv * 1.7);
      d = vnorm(d);
    }
    s->g = g;
    s->a = s->parent < 0 ? root : g_ts[s->parent].b;
    s->b = vadd(s->a, vmul(d, s->len * ge));
    s->pr0 = s->r0 * thick;
    s->pr1 = (g < 1.0 ? s->r0 * 0.15 + (s->r1 - s->r0 * 0.15) * ge * ge * ge : s->r1) * thick;
  }
}

/* Branches are drawn as three short cylinders along a gently bowed path. */
static void tree_draw_segs(const double bark[3], double tipmix, const double tip[3]) {
  for (int i = 0; i < g_nts; i++) {
    TSeg *s = &g_ts[i];
    if (s->g <= 0.0) continue;
    double col[3], m = clampd(tipmix * (double)s->gen / 9.0, 0, 1);
    for (int k = 0; k < 3; k++) col[k] = bark[k] + (tip[k] - bark[k]) * m;
    int tex = s->pr0 * G_focal / 8.0 > 1.0;
    V3 d = vsub(s->b, s->a);
    double len = vlen(d);
    if (s->gen < 1 || len < 0.2) {
      draw_cyl(s->a, s->b, s->pr0, s->pr1, col, tex, s->seedv);
      continue;
    }
    V3 side = vnorm(vcross(d, v3(sin(s->seedv * 3.1), 0.4, cos(s->seedv * 2.3))));
    double amt = len * 0.07 * sin(s->seedv * 7.7);
    V3 bulge = vadd(vmul(side, amt), v3(0, -len * 0.03 * s->gen * 0.3, 0));
    V3 prev = s->a;
    double rprev = s->pr0;
    for (int k = 1; k <= 3; k++) {
      double t = k / 3.0;
      V3 pt = vadd(vadd(s->a, vmul(d, t)), vmul(bulge, sin(t * SCENE_PI)));
      double r = s->pr0 + (s->pr1 - s->pr0) * t;
      draw_cyl(prev, pt, rprev, r, col, tex, s->seedv + k * 7.3);
      prev = pt;
      rprev = r;
    }
  }
}

/* ---------- presenting ---------- */

static void present(RenderTarget *surface, double fade) {
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STREAMING, g_main.w, g_main.h);
  if (!tex) return;
  SDL_UpdateTexture(tex, NULL, g_main.c, g_main.w * 4);
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_SetTextureAlphaMod(tex, (Uint8)clampd(255.0 * fade, 0.0, 255.0));
  SDL_FRect dst = {0, 0, (float)surface->w, (float)surface->h};
  SDL_RenderTexture(surface->renderer, tex, NULL, &dst);
  SDL_DestroyTexture(tex);
}


/* ---------- scene 0: moonlit oak, orbiting camera ---------- */

typedef struct {
  double hill[3], hill2[3];
} OakGround;

static void oak_ground_fn(void *vc, double wx, double wz, double dist, double out[3]) {
  OakGround *g = (OakGround *)vc;
  double n1 = noise2(wx * 0.35, wz * 0.35);
  double detail = clampd(1.0 - dist / 30.0, 0.0, 1.0);
  double mix = clampd(n1 * 1.3 - 0.15, 0, 1);
  double k = 0.8;
  if (detail > 0.0)
    k += (0.5 * (noise2(wx * 3.1, wz * 3.1) - 0.5) + 0.25 * (noise2(wx * 11.0, wz * 11.0) - 0.5)) * detail;
  double lam = 0.55 + 0.45 * clampd(G_lit.L.y * 1.2, 0, 1);
  double glow = exp(-(wx * wx + wz * wz) / 40.0);
  double f = fog_amount(dist);
  for (int i = 0; i < 3; i++) {
    double c = (g->hill[i] + (g->hill2[i] - g->hill[i]) * mix) * k * lam * (0.85 + 0.4 * glow);
    out[i] = c + (G_lit.fogc[i] - c) * f;
  }
}

/* Moonlit oak: the camera orbits a lone broad-leaved tree on a meadow, fireflies drifting. */
static void scene_oak(Uint32 phase, Uint32 seed) {
  double t = phase / 60000.0;
  Uint32 rs = rseed(seed, 11);
  double hueShift = rnd(&rs);
  double dir = rnd(&rs) < 0.5 ? -1.0 : 1.0;
  double yaw0 = -dir * 0.85;
  double yaw = yaw0 + dir * t * 1.5;

  TreeP P = {3.3, 0.62, 0.74, 0.62, 0.25, 0.10, 0.45, 7, 3, 1.5};
  tree_build(&P, seed);
  tree_pose(v3(0, 0, 0), -1.0, 1.0, 0.010, phase * 0.001);

  double R = 22.0 - 3.0 * sin(t * SCENE_PI), eyeh = 2.2 + 2.2 * sin(t * SCENE_PI);
  cam_look(v3(sin(yaw) * R, eyeh, -cos(yaw) * R), v3(0, 5.2, 0));

  /* a camera at yaw looks along azimuth -yaw; the moon sits to one side of the orbit's middle */
  double maz = -(yaw0 + dir * 0.75) + dir * 0.45, mel = 0.45;
  V3 moonDir = vnorm(v3(sin(maz) * cos(mel), sin(mel), cos(maz) * cos(mel)));
  double amb[3] = {0.34 + 0.05 * hueShift, 0.46, 0.70};
  double lcol[3] = {1.0, 1.15, 1.35};
  double fogc[3] = {24, 40, 68};
  lit_set(moonDir, amb, lcol, fogc, 0.016, 1.0);

  double zen[3] = {6, 10, 30}, mid[3] = {16, 32, 66}, hor[3] = {46, 70, 108};
  sky_fill(zen, mid, hor, 0.55);
  draw_stars(seed, 260, 0.85, phase);
  double mc[3] = {232, 234, 218}, halo[3] = {60, 82, 132};
  draw_moon(moonDir, 0.05, mc, halo, 1.0);

  double ridge1[3] = {18, 34, 58}, ridge2[3] = {13, 27, 46};
  draw_ridge(160, 7, 9, 1.3, seed * 0.01, ridge1, fogc, 0.6);
  draw_ridge(95, 3.5, 6, 2.1, seed * 0.01 + 4.0, ridge2, fogc, 0.4);

  OakGround og = {{60, 100, 76}, {92, 118, 74}};
  double far_col[3] = {fogc[0] * 1.15, fogc[1] * 1.15, fogc[2] * 1.15};
  draw_ground(0.0, 120.0, oak_ground_fn, &og, far_col);

  double sh[3] = {3, 7, 16};
  Uint32 ss = rseed(seed, 99);
  for (int i = 0; i < g_nts; i += 7) {
    TSeg *s = &g_ts[i];
    if (s->gen < 4) continue;
    double k = s->b.y / fmax(moonDir.y, 0.2);
    ground_blob(s->b.x - moonDir.x * k, s->b.z - moonDir.z * k, 0.0, 1.9 + rnd(&ss), sh, 0.28, 0);
  }
  for (int i = 0; i < 6; i++) {
    double k = 0.7 * i / fmax(moonDir.y, 0.2);
    ground_blob(-moonDir.x * k, -moonDir.z * k, 0.0, 0.8, sh, 0.5, 0);
  }

  double bark[3] = {112, 84, 64}, tip[3] = {122, 102, 82};
  tree_draw_segs(bark, 0.6, tip);
  /* buttress roots sink into the turf */
  for (int i = 0; i < 6; i++) {
    double a = i * SCENE_TAU / 6 + hueShift * 2.0, len = 1.3 + 0.7 * hash_noise(i, 3, seed);
    V3 o = v3(cos(a) * 0.35, 0.7, sin(a) * 0.35), e = v3(cos(a) * len, -0.25, sin(a) * len);
    draw_cyl(o, vadd(o, vmul(vsub(e, o), 0.5)), 0.30, 0.2, bark, 1, i * 3.7);
    draw_cyl(vadd(o, vmul(vsub(e, o), 0.5)), e, 0.2, 0.08, bark, 1, i * 5.3);
  }

  Uint32 ls = rseed(seed, 5);
  V3 cc = v3(0, 6.6, 0);
  for (int i = 0; i < g_nts; i++) {
    TSeg *s = &g_ts[i];
    if (s->gen < 5 || (s->gen == 5 && (i & 1))) continue;
    for (int k = 0; k < 1; k++) {
      V3 pos = vadd(vadd(s->a, vmul(vsub(s->b, s->a), rnd(&ls))),
                    v3(rndr(&ls, -1, 1) * 0.8, rndr(&ls, -1, 1) * 0.6, rndr(&ls, -1, 1) * 0.8));
      double h = rnd(&ls);
      double dd = vlen(vsub(pos, cc)) / 5.0;
      double ao = 0.55 + 0.45 * sstep(0.2, 1.0, dd);
      double col[3] = {lerpd(42, 84, h) + 50 * hueShift * h * h, lerpd(96, 140, h), lerpd(70, 74, h)};
      spr_push(SPR_LEAF, pos, rndr(&ls, 0.7, 1.05), col, 0.97, ao + 0.2 * (pos.y - 5) / 5,
               (int)(rnd(&ls) * 3));
    }
  }

  Uint32 bs = rseed(seed, 71);
  for (int i = 0; i < 36; i++) {
    double a = rnd(&bs) * SCENE_TAU, rr = rndr(&bs, 1.0, 14.0);
    double col[3] = {110, 150, 255};
    spr_push(SPR_GLOW, v3(cos(a) * rr, 0.08, sin(a) * rr), rndr(&bs, 0.12, 0.2), col,
             0.45 + 0.25 * sin(phase * 0.002 + i), 1.0, 0);
  }
  Uint32 fs = rseed(seed, 33);
  for (int i = 0; i < 40; i++) {
    double a0 = rnd(&fs) * SCENE_TAU, rr = rndr(&fs, 2.0, 12.0), hh = rndr(&fs, 0.4, 5.5);
    double sp = rndr(&fs, 0.15, 0.5), ph = rnd(&fs) * SCENE_TAU;
    double tt = phase * 0.001;
    V3 pos = v3(cos(a0 + tt * sp * 0.3) * rr + sin(tt * sp * 2.0 + ph) * 0.6,
                hh + sin(tt * sp * 1.7 + ph) * 0.5,
                sin(a0 + tt * sp * 0.3) * rr + cos(tt * sp * 1.6 + ph) * 0.6);
    double blink = 0.55 + 0.45 * sin(tt * 1.7 * sp * 4.0 + ph * 3.0);
    double col[3] = {255, 222, 120};
    spr_push(SPR_GLOW, pos, 0.30 * (0.5 + 0.5 * blink), col, 0.5 + 0.5 * blink, 1.0, 0);
  }
  spr_flush();
  post_vignette(0.45);
}

/* ---------- shared sky/atmosphere helpers ---------- */

/* Planar cloud deck at height planeH; moonDir (optional) brightens clouds near the moon. */
static void draw_clouds(double planeH, double scale, double cover, const double col[3],
                        double strength, double drift, const V3 *moonDir) {
  if (planeH <= G_cam.eye.y + 0.1) return;
  for (int y = 0; y < T->h; y += 2) {
    double yy = (y + 1.0 - G_cy) / G_focal;
    double dyv = G_cam.f.y - G_cam.u.y * yy;
    if (dyv < 0.03) continue;
    double t = (planeH - G_cam.eye.y) / dyv;
    double bx = G_cam.f.x - G_cam.u.x * yy, bz = G_cam.f.z - G_cam.u.z * yy;
    double horizonFade = sstep(0.03, 0.22, dyv);
    for (int x = 0; x < T->w; x += 2) {
      double xx = (x + 1.0 - G_cx) / G_focal;
      double dxv = bx + G_cam.r.x * xx, dzv = bz + G_cam.r.z * xx;
      double wx = (G_cam.eye.x + t * dxv) * scale + drift, wz = (G_cam.eye.z + t * dzv) * scale;
      double n = 0.65 * noise2(wx, wz) + 0.35 * noise2(wx * 2.3 + 4.0, wz * 2.3 + 9.0);
      double d = sstep(cover, cover + 0.3, n) * horizonFade * strength;
      if (d <= 0.01) continue;
      double glow = 1.0;
      if (moonDir) {
        double inv = 1.0 / sqrt(dxv * dxv + dyv * dyv + dzv * dzv);
        double c = (dxv * moonDir->x + dyv * moonDir->y + dzv * moonDir->z) * inv;
        c = clampd(c, 0.0, 1.0);
        double c2 = c * c, c4 = c2 * c2, c8 = c4 * c4;
        glow = 1.0 + 2.2 * c8 * c8 * c2;
      }
      double r = clampd(col[0] * glow, 0, 255), g = clampd(col[1] * glow, 0, 255),
             b = clampd(col[2] * glow, 0, 255);
      for (int ky = 0; ky < 2 && y + ky < T->h; ky++)
        for (int kx = 0; kx < 2 && x + kx < T->w; kx++)
          px_blend(T->c + ((size_t)(y + ky) * T->w + x + kx) * 4, r, g, b, d);
    }
  }
}

/* Light shafts radiating from a screen point; brighter where the scene behind them is far away. */
static void rays_add(double sx, double sy, const double col[3], double strength, int nrays,
                     Uint32 seed, double phase_s, double zk) {
  Uint32 rs = rseed(seed, 0x2a75u);
  double reach = sqrt((double)T->w * T->w + (double)T->h * T->h) * 1.2;
  for (int r = 0; r < nrays; r++) {
    double mid = rndr(&rs, 0.25, SCENE_PI - 0.25), half = rndr(&rs, 0.04, 0.1);
    double a1 = mid - half, a2 = mid + half;
    double k = strength * rndr(&rs, 0.5, 1.0) * (0.7 + 0.3 * sin(phase_s * 0.5 + r * 1.9));
    double c1 = cos(a1) / sin(a1), c2 = cos(a2) / sin(a2), sm = sin(mid);
    int ys = clampi((int)sy, 0, T->h - 1), ye = clampi((int)(sy + reach * sm), 0, T->h - 1);
    for (int y = ys; y <= ye; y++) {
      double dy = y + 0.5 - sy;
      if (dy < 0) continue;
      double xa = sx + dy * c2, xb = sx + dy * c1, along = 1.0 - clampd(dy / (reach * sm), 0.0, 1.0);
      if (xb - xa < 1.0) continue;
      int xs = clampi((int)xa, 0, T->w - 1), xe = clampi((int)xb, 0, T->w - 1);
      for (int x = xs; x <= xe; x++) {
        double u = (x + 0.5 - xa) / (xb - xa);
        double prof = sin(u * SCENE_PI);
        size_t idx = (size_t)y * T->w + x;
        double zd = T->z[idx] > 1e-4f ? 1.0 / T->z[idx] : 400.0;
        double f = k * prof * prof * (0.25 + 0.75 * along) * (1.0 - exp(-zk * zd));
        px_add(T->c + idx * 4, col[0] * f, col[1] * f, col[2] * f);
      }
    }
  }
}

/* ---------- scene 1: moonbeam pine forest, fly-through ---------- */

typedef struct {
  double base[3], snowc[3];
  double snow, fog, seedv, lam, ny;
} ConeCtx;

static void cone_shade(const void *vc, double a, double b, double c3, double c4, double iz,
                       double out[4]) {
  (void)iz;
  (void)c3;
  (void)c4;
  const ConeCtx *c = (const ConeCtx *)vc;
  double needle = 0.55f * noise_nn(a * 3.1 + c->seedv, b * 9.0) + 0.45f * noise_nn(a * 11.3 + c->seedv, b * 31.0);
  double tex = 0.74 + 0.5 * needle;
  double hemi = 0.5 + 0.5 * c->ny;
  double snowAmt = c->snow * sstep(0.1, 0.85, b) * sstep(0.0, 0.5, c->ny + 0.5 * (needle - 0.5));
  for (int i = 0; i < 3; i++) {
    double lightv = G_lit.A[i] + G_lit.B[i] * hemi + G_lit.col[i] * c->lam;
    double col = c->base[i] * lightv * tex;
    double sn = c->snowc[i] * lightv;
    col += (sn - col) * snowAmt;
    out[i] = col + (G_lit.fogc[i] - col) * c->fog;
  }
  out[3] = 1.0;
}

static void draw_pine(V3 root, double H, double Rmax, Uint32 sd) {
  double sx, sy, z0;
  if (!cam_proj(vadd(root, v3(0, H * 0.5, 0)), &sx, &sy, &z0)) return;
  if (z0 > 70.0) return;
  double side = fabs(sx - G_cx) - (Rmax * 1.3 + 1.0) * G_focal / z0;
  if (side > G_cx) return;
  Uint32 rs = rseed(sd, 77);
  double trunk[3] = {70, 52, 44};
  draw_cyl(root, vadd(root, v3(0, H * 0.45, 0)), H * 0.035, H * 0.02, trunk, 1, sd * 0.01);
  static constexpr int NT = 9, NR = 14;
  double tilt = rnd(&rs) * SCENE_TAU;
  ConeCtx cc;
  cc.seedv = (sd & 255) * 0.37;
  cc.snow = rndr(&rs, 0.35, 0.8);
  cc.snowc[0] = 205;
  cc.snowc[1] = 218;
  cc.snowc[2] = 245;
  double green = rndr(&rs, 0.85, 1.15);
  cc.base[0] = 30 * green;
  cc.base[1] = 66 * green;
  cc.base[2] = 58 * green;
  cc.fog = fog_amount(z0);
  for (int i = 0; i < NT; i++) {
    double f = (double)i / (NT - 1);
    double yr = H * (0.17 + 0.6 * f), rr = Rmax * (1.0 - 0.86 * f) * rndr(&rs, 0.92, 1.08);
    double ya = yr + H * 0.27 * (1.0 - 0.35 * f);
    V3 apex = v3(root.x, root.y + ya, root.z);
    V3 rim[NR + 1];
    double rot = tilt + i * 0.7;
    for (int k = 0; k < NR; k++) {
      double ang = rot + (k + rndr(&rs, -0.15, 0.15)) * SCENE_TAU / NR;
      int even = (k & 1) == 0;
      double r = rr * (even ? 1.0 : 0.66) * rndr(&rs, 0.9, 1.1);
      double y = yr - rr * (even ? 0.2 : 0.05);
      rim[k] = v3(root.x + cos(ang) * r, root.y + y, root.z + sin(ang) * r);
    }
    rim[NR] = rim[0];
    double ax, ay, az;
    if (!cam_proj(apex, &ax, &ay, &az)) continue;
    for (int k = 0; k < NR; k++) {
      double bx, by, bz, cx, cy, cz;
      if (!cam_proj(rim[k], &bx, &by, &bz) || !cam_proj(rim[k + 1], &cx, &cy, &cz)) continue;
      V3 e1 = vsub(rim[k], apex), e2 = vsub(rim[k + 1], apex);
      V3 n = vnorm(vcross(e1, e2));
      V3 mid = vmul(vadd(rim[k], rim[k + 1]), 0.5);
      V3 out = vsub(mid, v3(root.x, mid.y, root.z));
      if (vdot(n, out) < 0) n = vmul(n, -1.0);
      int inside = vdot(n, vsub(G_cam.eye, mid)) < 0;
      cc.ny = inside ? -0.6 : n.y;
      double lam = inside ? 0.0 : fmax(0.0, vdot(n, G_lit.L));
      cc.lam = lam;
      double dark = inside ? 0.45 : 1.0;
      ConeCtx c2 = cc;
      for (int q = 0; q < 3; q++) c2.base[q] *= dark;
      Vx va = {ax, ay, 1.0 / az, k + 0.5, 0.0};
      Vx vb = {bx, by, 1.0 / bz, (double)k, 1.0};
      Vx vc = {cx, cy, 1.0 / cz, (double)k + 1.0, 1.0};
      tri_fill(&va, &vb, &vc, 2, cone_shade, &c2);
    }
  }
}

static double pine_path_x(double z) { return 2.6 * sin(z * 0.045) + 1.2 * sin(z * 0.11 + 1.0); }

static void pine_ground_fn(void *vc, double wx, double wz, double dist, double out[3]) {
  (void)vc;
  double n1 = noise2(wx * 0.5, wz * 0.5);
  double k = 0.85 + 0.3 * n1;
  if (dist < 26.0) k += 0.18 * (noise2(wx * 4.0, wz * 4.0) - 0.5) * (1.0 - dist / 26.0);
  double px = wx - pine_path_x(wz);
  double path = 1.0 - sstep(1.1, 1.9, fabs(px));
  double rut = 0.0;
  if (dist < 40.0) {
    double r1 = fabs(fabs(px) - 0.42);
    rut = (1.0 - sstep(0.04, 0.16, r1)) * (1.0 - dist / 40.0);
  }
  double lam = 0.42 + 0.7 * clampd(G_lit.L.y, 0, 1);
  double base[3] = {150, 178, 214};
  double f = fog_amount(dist);
  for (int i = 0; i < 3; i++) {
    double c = base[i] * k * lam;
    c *= 1.0 - 0.14 * path - 0.2 * rut;
    out[i] = c + (G_lit.fogc[i] - c) * f;
  }
}

/* Moonbeam pine forest: gliding along a snowy track between conifers, shafts of moonlight. */
static void scene_pines(Uint32 phase, Uint32 seed) {
  double tsec = phase * 0.001;
  Uint32 rs = rseed(seed, 21);
  double dir = rnd(&rs) < 0.5 ? -1.0 : 1.0, zoff = rnd(&rs) * 500.0;
  double cz = zoff + tsec * 1.7;
  double px = pine_path_x(cz), pxn = pine_path_x(cz + 3.0);
  double yaw = atan2(pxn - px, 3.0) * 0.8 + 0.08 * sin(tsec * 0.21);
  double pitch = 0.11 + 0.03 * sin(tsec * 0.31);
  V3 eye = v3(px + 0.3 * sin(tsec * 0.4), 1.75 + 0.06 * sin(tsec * 1.3), cz);
  cam_look(eye, vadd(eye, v3(sin(yaw) * cos(pitch), sin(pitch), cos(yaw) * cos(pitch))));

  double maz = dir * 0.2 + yaw + 0.12 * sin(tsec * 0.07), mel = 0.52;
  V3 moonDir = vnorm(v3(sin(maz) * cos(mel), sin(mel), cos(maz) * cos(mel)));
  double amb[3] = {0.26, 0.36, 0.56};
  double lcol[3] = {0.8, 0.95, 1.15};
  double fogc[3] = {40, 66, 98};
  lit_set(moonDir, amb, lcol, fogc, 0.042, 0.8);

  double zen[3] = {6, 12, 34}, mid[3] = {20, 40, 80}, hor[3] = {58, 92, 130};
  sky_fill(zen, mid, hor, 0.5);
  draw_stars(seed, 220, 0.7, phase);
  double mc[3] = {236, 238, 224}, halo[3] = {70, 96, 150};
  draw_moon(moonDir, 0.045, mc, halo, 1.0);
  double cloudc[3] = {60, 84, 126};
  draw_clouds(60.0, 0.02, 0.45, cloudc, 0.55, tsec * 0.02, &moonDir);

  double ridge1[3] = {22, 40, 66};
  draw_ridge(170, 14, 12, 1.5, seed * 0.01, ridge1, fogc, 0.55);
  double far_col[3] = {fogc[0] * 1.1, fogc[1] * 1.1, fogc[2] * 1.1};
  draw_ground(0.0, 90.0, pine_ground_fn, NULL, far_col);

  /* trees on a jittered grid, drawn near to far so the z-test rejects hidden fragments early */
  const double cell = 5.0;
  int j0 = (int)floor((cz - 3.0) / cell), j1 = (int)floor((cz + 64.0) / cell);
  double sh[3] = {10, 18, 40};
  for (int j = j0; j <= j1; j++) {
    for (int i = -7; i <= 7; i++) {
      Uint32 h = fx_hash((Uint32)(i + 100), (Uint32)(j + 100000)) ^ (seed * 2654435761u);
      Uint32 r2 = h | 1u;
      if (rnd(&r2) > 0.85) continue;
      double x = (i + rnd(&r2)) * cell, z = (j + rnd(&r2)) * cell;
      if (fabs(x - pine_path_x(z)) < 4.2) continue;
      double H = rndr(&r2, 8.0, 15.0);
      double Rm = H * rndr(&r2, 0.17, 0.24);
      if (z - cz < 38.0) {
        double sl = 1.3 / fmax(moonDir.y, 0.25);
        for (int q = 0; q < 3; q++)
          ground_blob(x - moonDir.x * sl * (0.5 + q * 1.6), z - moonDir.z * sl * (0.5 + q * 1.6), 0.0,
                      Rm * (0.9 - 0.1 * q), sh, 0.22, 0);
      }
      draw_pine(v3(x, 0, z), H, Rm, h);
    }
  }

  double rc[3] = {150, 190, 255};
  V3 mp = moonDir;
  double msx, msy;
  if (dir_proj(mp, &msx, &msy)) rays_add(msx, msy, rc, 0.16, 12, seed, tsec, 0.045);

  Uint32 ss = rseed(seed, 5);
  for (int i = 0; i < 170; i++) {
    double x0 = rndr(&ss, -10, 10), y0 = rndr(&ss, 0, 8), z0 = rndr(&ss, 0, 24), sp = rndr(&ss, 0.3, 0.8);
    double x = eye.x + fmod(x0 - eye.x + 100.0, 20.0) - 10.0;
    double z = eye.z + fmod(z0 - eye.z + 1000.0, 24.0);
    double y = fmod(y0 - tsec * sp + 800.0, 8.0);
    double col[3] = {205, 220, 245};
    spr_push(SPR_DOT, v3(x + 0.3 * sin(tsec * 0.7 + i), y, z), 0.035, col, 0.75, 0, 0);
  }
  spr_flush();
  post_vignette(0.5);
}

/* ---------- scene 2: the ancient hollow tree, rising camera ---------- */

static float noise2w(double x, double y, int px, int py) {
  double fx = floor(x), fy = floor(y);
  int xi = (int)fx, yi = (int)fy;
  float tx = (float)(x - fx), ty = (float)(y - fy);
  tx = tx * tx * (3.0f - 2.0f * tx);
  ty = ty * ty * (3.0f - 2.0f * ty);
  int x0 = ((xi % px) + px) % px, x1 = (x0 + 1) % px, y0 = ((yi % py) + py) % py, y1 = (y0 + 1) % py;
  float a = g_noise[(y0 & 255) * 256 + (x0 & 255)], b = g_noise[(y0 & 255) * 256 + (x1 & 255)];
  float c = g_noise[(y1 & 255) * 256 + (x0 & 255)], d = g_noise[(y1 & 255) * 256 + (x1 & 255)];
  return (a + (b - a) * tx) * (1.0f - ty) + (c + (d - c) * tx) * ty;
}

typedef struct {
  float v, m;
} BarkTexel;

static BarkTexel g_bark[256 * 256];
static int g_bark_ready;

/* Tileable bark: furrows around the trunk (u) and along it (v). */
static void bark_init(void) {
  if (g_bark_ready) return;
  for (int vi = 0; vi < 256; vi++)
    for (int ui = 0; ui < 256; ui++) {
      double x = ui / 256.0, y = vi / 256.0;
      double n1 = noise2w(x * 26, y * 5, 26, 5), n2 = noise2w(x * 64, y * 16, 64, 16);
      double n3 = noise2w(x * 128, y * 48, 128, 48);
      double ridge = 1.0 - fabs(2.0 * n1 - 1.0);
      double v = 0.28 + 0.5 * (0.55 * ridge + 0.45 * n2) + 0.2 * (n3 - 0.5);
      g_bark[vi * 256 + ui].v = (float)clampd(v, 0.1, 1.2);
      g_bark[vi * 256 + ui].m = noise2w(x * 6, y * 3, 6, 3) * 0.7f + 0.3f * noise2w(x * 20, y * 9, 20, 9);
    }
  g_bark_ready = 1;
}

static BarkTexel bark_sample(double u, double v) {
  double fu = (u - floor(u)) * 256.0, fv = (v - floor(v)) * 256.0;
  int x0 = (int)fu & 255, y0 = (int)fv & 255, x1 = (x0 + 1) & 255, y1 = (y0 + 1) & 255;
  float tx = (float)(fu - floor(fu)), ty = (float)(fv - floor(fv));
  const BarkTexel *a = &g_bark[y0 * 256 + x0], *b = &g_bark[y0 * 256 + x1];
  const BarkTexel *c = &g_bark[y1 * 256 + x0], *d = &g_bark[y1 * 256 + x1];
  BarkTexel o;
  o.v = (a->v + (b->v - a->v) * tx) * (1 - ty) + (c->v + (d->v - c->v) * tx) * ty;
  o.m = (a->m + (b->m - a->m) * tx) * (1 - ty) + (c->m + (d->m - c->m) * tx) * ty;
  return o;
}

typedef struct {
  double fog, hollowTh, flick, hollowR;
} TrunkCtx;

#define AN_NA 88
#define AN_NH 38
#define AN_TOP 9.5

static double an_radius(double th, double h) {
  double base = 2.7 * (1.0 - 0.26 * clampd(h / AN_TOP, 0, 1));
  double lobe = 0.5 + 0.5 * cos(5.0 * th + 0.8);
  lobe = lobe * lobe;
  double flare = 1.0 + (0.35 + 1.0 * lobe) * exp(-h / 1.9);
  double bump = 0.07 * (noise2w(th / SCENE_TAU * 12.0, h * 0.35, 12, 256) - 0.5);
  return base * flare * (1.0 + bump);
}

static void trunk_shade(const void *vc, double th, double h, double lam, double warm, double iz,
                        double out[4]) {
  (void)iz;
  const TrunkCtx *c = (const TrunkCtx *)vc;
  BarkTexel bt = bark_sample(th / SCENE_TAU, h / 16.0);
  double mossAmt = sstep(0.5, 0.72, bt.m + 0.12 * (1.0 - clampd(h / 9.0, 0, 1)));
  double col[3];
  double bark = 0.2 + 1.6 * bt.v * bt.v;
  col[0] = (74 + (40 - 74) * mossAmt) * bark;
  col[1] = (58 + (86 - 58) * mossAmt) * bark;
  col[2] = (48 + (50 - 48) * mossAmt) * bark;
  double dth = th - c->hollowTh;
  dth -= SCENE_TAU * floor((dth + SCENE_PI) / SCENE_TAU);
  double hollow = 0.0, rimGlow = 0.0, dsdf = -9.0;
  if (fabs(dth) < 0.7 && h < 5.5) {
    double u = dth * c->hollowR, hw = 1.0, cy = 2.1, hh = 1.9;
    dsdf = h < cy ? hw - fabs(u) : (1.0 - sqrt((u / hw) * (u / hw) + ((h - cy) / hh) * ((h - cy) / hh))) * hw;
    dsdf = fmin(dsdf, h - 0.02);
    hollow = sstep(-0.03, 0.05, dsdf);
    rimGlow = exp(-fmax(0.0, -dsdf) * 3.2);
  }
  double wl = warm;
  for (int i = 0; i < 3; i++) {
    double lv = G_lit.A[i] + G_lit.B[i] * 0.5 + G_lit.col[i] * lam;
    static const double warmc[3] = {1.0, 0.62, 0.3};
    double v = col[i] * (lv + warmc[i] * (wl * 1.7 + rimGlow * 0.9 * c->flick));
    out[i] = v;
  }
  if (hollow > 0.0) {
    double t = clampd(dsdf / 1.0, 0.0, 1.0);
    double vv = (1.0 - 0.3 * clampd((h - 2.1) / 1.9, 0, 1)) * c->flick;
    double inner[3] = {255 * (0.55 + 0.45 * sqrt(t)) * vv, 170 * (0.5 + 0.5 * sqrt(t)) * vv,
                       80 * (0.45 + 0.4 * t) * vv};
    double frame = sstep(0.1, 0.2, dsdf);
    for (int i = 0; i < 3; i++) {
      double v = inner[i] * (0.55 + 0.45 * frame);
      out[i] += (v - out[i]) * hollow;
    }
  }
  for (int i = 0; i < 3; i++) out[i] += (G_lit.fogc[i] - out[i]) * c->fog;
  out[3] = 1.0;
}

typedef struct {
  V3 p, n;
  double lam, warm, sx, sy, z;
  int ok;
} TV;

static TV g_tv[(AN_NA + 1) * (AN_NH + 1)];

static void draw_ancient_trunk(double hollowTh, double flick, V3 lightPos) {
  for (int j = 0; j <= AN_NH; j++) {
    double h = -0.6 + (AN_TOP + 0.6) * pow((double)j / AN_NH, 1.3);
    for (int i = 0; i <= AN_NA; i++) {
      double th = i * SCENE_TAU / AN_NA;
      double r = an_radius(th, h);
      TV *v = &g_tv[j * (AN_NA + 1) + i];
      v->p = v3(r * sin(th), h, r * cos(th));
    }
  }
  for (int j = 0; j <= AN_NH; j++)
    for (int i = 0; i <= AN_NA; i++) {
      int ia = (i + AN_NA - 1) % AN_NA, ib = (i + 1) % AN_NA;
      int ja = j > 0 ? j - 1 : 0, jb = j < AN_NH ? j + 1 : AN_NH;
      TV *v = &g_tv[j * (AN_NA + 1) + i];
      V3 tth = vsub(g_tv[j * (AN_NA + 1) + ib].p, g_tv[j * (AN_NA + 1) + ia].p);
      V3 th_ = vsub(g_tv[jb * (AN_NA + 1) + i].p, g_tv[ja * (AN_NA + 1) + i].p);
      V3 n = vnorm(vcross(th_, tth));
      if (n.x * v->p.x + n.z * v->p.z < 0) n = vmul(n, -1.0);
      v->n = n;
      v->lam = fmax(0.0, vdot(n, G_lit.L));
      V3 d = vsub(lightPos, v->p);
      double dist = vlen(d);
      double wl = exp(-dist * dist / 60.0) * fmax(0.0, vdot(n, vmul(d, 1.0 / fmax(dist, 1e-6))) * 0.8 + 0.2);
      v->warm = wl * flick;
      v->ok = cam_proj(v->p, &v->sx, &v->sy, &v->z);
    }
  TrunkCtx ctx;
  ctx.hollowTh = hollowTh;
  ctx.flick = flick;
  ctx.hollowR = an_radius(hollowTh, 1.5);
  for (int j = 0; j < AN_NH; j++)
    for (int i = 0; i < AN_NA; i++) {
      TV *q[4] = {&g_tv[j * (AN_NA + 1) + i], &g_tv[j * (AN_NA + 1) + i + 1],
                  &g_tv[(j + 1) * (AN_NA + 1) + i + 1], &g_tv[(j + 1) * (AN_NA + 1) + i]};
      if (!q[0]->ok || !q[1]->ok || !q[2]->ok || !q[3]->ok) continue;
      int facing = 0;
      for (int k = 0; k < 4; k++)
        if (vdot(q[k]->n, vsub(G_cam.eye, q[k]->p)) > -0.05) facing = 1;
      if (!facing) continue;
      double h0 = q[0]->p.y, h1 = q[3]->p.y, th0 = i * SCENE_TAU / AN_NA, th1 = (i + 1) * SCENE_TAU / AN_NA;
      ctx.fog = fog_amount(0.25 * (q[0]->z + q[1]->z + q[2]->z + q[3]->z));
      Vx v[4];
      double ths[4] = {th0, th1, th1, th0}, hs[4] = {h0, h0, h1, h1};
      for (int k = 0; k < 4; k++) {
        v[k].x = q[k]->sx;
        v[k].y = q[k]->sy;
        v[k].iz = 1.0 / q[k]->z;
        v[k].a = ths[k];
        v[k].b = hs[k];
        v[k].c = q[k]->lam;
        v[k].d = q[k]->warm;
      }
      tri_fill(&v[0], &v[1], &v[2], 4, trunk_shade, &ctx);
      tri_fill(&v[0], &v[2], &v[3], 4, trunk_shade, &ctx);
    }
}

typedef struct {
  double lx, lz, flick;
} AncientGround;

static void ancient_ground_fn(void *vc, double wx, double wz, double dist, double out[3]) {
  const AncientGround *g = (const AncientGround *)vc;
  double n = noise2(wx * 0.6, wz * 0.6), d = 0.0;
  double k = 0.7 + 0.6 * n;
  if (dist < 24.0) k += 0.4 * (noise2(wx * 3.7, wz * 3.7) - 0.5) * (1.0 - dist / 24.0);
  double dx = wx - g->lx, dz = wz - g->lz;
  d = exp(-(dx * dx + dz * dz) / 14.0) * g->flick;
  double f = fog_amount(dist);
  double base[3] = {34, 50, 38}, warm[3] = {255, 150, 70};
  for (int i = 0; i < 3; i++) {
    double c = base[i] * k * (G_lit.A[i] * 1.3 + G_lit.col[i] * 0.35) + warm[i] * d * 0.55;
    out[i] = c + (G_lit.fogc[i] - c) * f;
  }
}

/* The ancient hollow: a giant tree with a lantern-lit doorway; the camera climbs into its crown. */
static void scene_ancient(Uint32 phase, Uint32 seed) {
  bark_init();
  double tsec = phase * 0.001, t = clampd(phase / 60000.0, 0.0, 1.0);
  Uint32 rs = rseed(seed, 31);
  double dir = rnd(&rs) < 0.5 ? -1.0 : 1.0;
  double hollowTh = 0.47 + (rnd(&rs) - 0.5) * 0.2;
  double e = t * t * (3.0 - 2.0 * t);
  double R = 13.0 - 2.5 * e, eyeh = 1.5 + 12.5 * e;
  double az = hollowTh - dir * (0.4 + 0.9 * t);
  V3 eye = v3(R * sin(az), eyeh, R * cos(az));
  V3 toc = vnorm(v3(-eye.x, 0, -eye.z));
  V3 rightv = vcross(v3(0, 1, 0), toc);
  V3 target = vadd(v3(0, eyeh + 2.6 + 3.0 * e, 0), vmul(rightv, -dir * 6.0 * (1.0 - e)));
  cam_look(eye, target);

  double moonDir_az = az + 2.4 * dir;
  V3 moonDir = vnorm(v3(sin(moonDir_az) * 0.8, 0.6, cos(moonDir_az) * 0.8));
  double amb[3] = {0.26, 0.40, 0.46};
  double lcol[3] = {0.7, 0.92, 1.15};
  double fogc[3] = {12, 30, 38};
  lit_set(moonDir, amb, lcol, fogc, 0.026, 1.0);

  double flick = 0.9 + 0.1 * sin(tsec * 7.0) * sin(tsec * 2.3 + 1.0) + 0.05 * sin(tsec * 13.0);
  double zen[3] = {3, 7, 22}, mid[3] = {10, 24, 44}, hor[3] = {26, 52, 62};
  sky_fill(zen, mid, hor, 0.5);
  draw_stars(seed, 180, 0.7, phase);
  double mc[3] = {210, 225, 220}, halo[3] = {40, 80, 110};
  draw_moon(moonDir, 0.04, mc, halo, 1.0);

  double Rh = an_radius(hollowTh, 1.5);
  V3 doorPos = v3((Rh + 0.6) * sin(hollowTh), 1.7, (Rh + 0.6) * cos(hollowTh));
  AncientGround ag = {(Rh + 2.0) * sin(hollowTh), (Rh + 2.0) * cos(hollowTh), flick};
  double far_col[3] = {fogc[0] * 1.2, fogc[1] * 1.2, fogc[2] * 1.2};
  draw_ground(0.0, 90.0, ancient_ground_fn, &ag, far_col);

  /* neighbouring giants fade into the mist behind */
  Uint32 ts = rseed(seed, 59);
  double dark[3] = {34, 46, 40};
  for (int i = 0; i < 16; i++) {
    double a = (i + rnd(&ts) * 0.8) * SCENE_TAU / 16, rr = rndr(&ts, 22.0, 46.0), tr = rndr(&ts, 1.4, 3.0);
    V3 base = v3(sin(a) * rr, -1.0, cos(a) * rr);
    draw_cyl(base, vadd(base, v3(0, 80.0, 0)), tr * 1.2, tr * 0.9, dark, 1, i * 3.3);
  }

  draw_ancient_trunk(hollowTh, flick, doorPos);

  TreeP P = {2.4, 1.95, 0.9, 0.95, 0.35, 0.03, 0.6, 5, 4, 1.1};
  tree_build(&P, seed);
  tree_pose(v3(0, AN_TOP - 0.6, 0), -1.0, 1.0, 0.004, tsec);
  /* lanterns hang on vines from the limbs and light the foliage around them */
  Uint32 vs = rseed(seed, 91);
  V3 lanTop[16], lanBot[16];
  int nl = 0;
  g_npl = 0;
  double lw[3] = {1.0, 0.55, 0.22};
  for (int i = 0; i < g_nts && nl < 16; i++) {
    TSeg *s = &g_ts[i];
    if (s->gen < 2 || s->gen > 4 || rnd(&vs) > 0.3) continue;
    lanTop[nl] = vadd(s->a, vmul(vsub(s->b, s->a), rndr(&vs, 0.3, 0.9)));
    lanBot[nl] = vadd(lanTop[nl], v3(0.15 * sin(i), -rndr(&vs, 1.2, 3.2), 0.15 * cos(i)));
    plight_add(lanBot[nl], lw, 3.2);
    nl++;
  }
  plight_add(doorPos, lw, 6.0);
  double bark[3] = {70, 66, 54}, tip[3] = {50, 72, 52};
  tree_draw_segs(bark, 0.8, tip);
  double vine[3] = {40, 70, 44};
  for (int i = 0; i < nl; i++) {
    draw_cyl(lanTop[i], lanBot[i], 0.03, 0.025, vine, 0, 0);
    double col[3] = {255, 160, 70}, bl = 0.75 + 0.25 * sin(tsec * 2.1 + i * 1.7);
    spr_push(SPR_GLOW, lanBot[i], 0.8, col, 0.8 * bl, 1.0, 0);
  }

  Uint32 ls = rseed(seed, 8);
  for (int i = 0; i < g_nts; i++) {
    TSeg *s = &g_ts[i];
    if (s->gen < 3) continue;
    int n = s->gen >= 5 ? 2 : 1;
    for (int k = 0; k < n; k++) {
      V3 pos = vadd(vadd(s->a, vmul(vsub(s->b, s->a), rnd(&ls))),
                    v3(rndr(&ls, -1, 1) * 1.1, rndr(&ls, -1, 0.6) * 0.8, rndr(&ls, -1, 1) * 1.1));
      double h = rnd(&ls);
      double col[3] = {lerpd(24, 56, h), lerpd(70, 118, h), lerpd(58, 62, h)};
      spr_push(SPR_LEAF, pos, rndr(&ls, 1.2, 1.8), col, 0.97, 0.7 + 0.5 * h, (int)(rnd(&ls) * 3));
    }
  }

  Uint32 ms = rseed(seed, 17);
  for (int i = 0; i < 26; i++) {
    double a = rnd(&ms) * SCENE_TAU, rr = rndr(&ms, 3.4, 12.0);
    double col[3] = {90, 255, 210};
    spr_push(SPR_GLOW, v3(sin(a) * rr, 0.15, cos(a) * rr), rndr(&ms, 0.22, 0.4), col,
             0.55 + 0.3 * sin(tsec * 1.3 + i), 1.0, 0);
  }
  for (int i = 0; i < 150; i++) {
    double a = rnd(&ms) * SCENE_TAU, rr = rndr(&ms, 3.5, 16.0), hh = rndr(&ms, 0.3, 30.0);
    double sp = rndr(&ms, 0.1, 0.4), ph = rnd(&ms) * SCENE_TAU;
    V3 pos = v3(sin(a) * rr + sin(tsec * sp + ph) * 0.8, hh + sin(tsec * sp * 1.3 + ph) * 0.6,
                cos(a) * rr + cos(tsec * sp + ph) * 0.8);
    double col[3] = {150, 255, 190}, bl = 0.5 + 0.5 * sin(tsec * sp * 3.0 + ph);
    spr_push(SPR_GLOW, pos, 0.07 + 0.05 * bl, col, 0.7 * bl + 0.2, 1.0, 0);
  }
  double wcol[3] = {255, 150, 70};
  spr_push(SPR_GLOW, doorPos, 3.2, wcol, 0.5 * flick, 0.0, 0);
  for (int i = 0; i < 22; i++) {
    double life = fmod(tsec * rndr(&ms, 0.05, 0.12) + rnd(&ms), 1.0), ph = rnd(&ms) * SCENE_TAU;
    V3 pos = vadd(doorPos, v3(sin(hollowTh) * 0.8 * life + 0.5 * sin(ph + life * 5.0), 0.2 + life * 6.0,
                              cos(hollowTh) * 0.8 * life + 0.5 * cos(ph + life * 4.0)));
    double col[3] = {255, 190, 100};
    spr_push(SPR_GLOW, pos, 0.07, col, 0.9 * (1.0 - life), 1.0, 0);
  }
  spr_flush();
  post_vignette(0.5);
}

/* ---------- scene 3: cherry-blossom pond ---------- */

static double pond_r(double wx, double wz) {
  double u = wx / 10.0, v = (wz - 3.0) / 7.5;
  return sqrt(u * u + v * v) * (1.0 + 0.18 * (noise2(wx * 0.22 + 3.0, wz * 0.22) - 0.5));
}

typedef struct {
  V3 moon;
  double tt;
} PondGround;

static void pond_ground_fn(void *vc, double wx, double wz, double dist, double out[3]) {
  const PondGround *g = (const PondGround *)vc;
  double r = pond_r(wx, wz);
  double wcov = 1.0 - sstep(0.97, 1.0, r);
  double f = fog_amount(dist);
  double col[3];
  int ga = 255;
  if (wcov > 0.0) {
    V3 d = v3(wx - G_cam.eye.x, -G_cam.eye.y, wz - G_cam.eye.z);
    double len = vlen(d), sinE = G_cam.eye.y / len;
    double ripx = noise2(wx * 1.6 + g->tt * 0.4, wz * 2.4) - 0.5;
    double ripz = noise2(wx * 2.2 - g->tt * 0.3, wz * 1.5 + 4.0) - 0.5;
    V3 rd = vnorm(v3(d.x / len + ripx * 0.05, sinE, d.z / len + ripz * 0.05));
    double sky[3];
    sky_color_at(sinE * 1.4, sky);
    double om = 1.0 - sinE, om2 = om * om;
    double F = 0.28 + 0.68 * om2 * om2;
    double md = fmax(0.0, vdot(rd, g->moon)), glint = 0.0;
    if (md > 0.9) {
      double m2 = md * md, m4 = m2 * m2, m8 = m4 * m4, m16 = m8 * m8, m32 = m16 * m16;
      double m64 = m32 * m32, m128 = m64 * m64, m256 = m128 * m128;
      glint = m256 * 0.9 + m16 * m8 * 0.14;
    }
    double deep[3] = {10, 20, 38}, gc[3] = {235, 215, 200};
    for (int i = 0; i < 3; i++) {
      double w = deep[i] * (1.0 - F) + sky[i] * F * 0.95 + gc[i] * glint * F;
      col[i] = w;
    }
    ga = (int)(F * wcov * 100.0);
    double bank = 1.0 - wcov;
    (void)bank;
  } else {
    ga = 0;
  }
  if (wcov < 1.0) {
    double n = noise2(wx * 0.5, wz * 0.5), k = 0.75 + 0.5 * n;
    if (dist < 30.0) k += 0.3 * (noise2(wx * 3.5, wz * 3.5) - 0.5) * (1.0 - dist / 30.0);
    double lam = 0.4 + 0.6 * clampd(G_lit.L.y * 1.3, 0, 1);
    double grass[3] = {40, 70, 66};
    double petal = 0.0;
    if (dist < 26.0) petal = sstep(0.84, 0.88, noise2(wx * 13.0, wz * 13.0)) * (1.0 - dist / 26.0);
    double wet = sstep(0.97, 1.12, r) * (1.0 - sstep(1.12, 1.3, r));
    for (int i = 0; i < 3; i++) {
      static const double pk[3] = {255, 170, 205};
      double c = grass[i] * k * lam * (1.0 - 0.35 * wet) * (0.6 + 0.9 * G_lit.A[i] * 2.0);
      c += (pk[i] * 0.7 * lam - c) * petal * 0.7;
      if (wcov <= 0.0)
        col[i] = c;
      else
        col[i] += (c - col[i]) * (1.0 - wcov);
    }
  }
  for (int i = 0; i < 3; i++) out[i] = col[i] + (G_lit.fogc[i] - col[i]) * f * (wcov > 0.5 ? 0.7 : 1.0);
  G_ga = ga;
}

static void ground_ring(double wx, double wz, double rad, double width, const double col[3],
                        double alpha) {
  double sx, sy, z;
  if (!cam_proj(v3(wx, 0.0, wz), &sx, &sy, &z)) return;
  double rx = rad * G_focal / z;
  double dist = sqrt((wx - G_cam.eye.x) * (wx - G_cam.eye.x) + (wz - G_cam.eye.z) * (wz - G_cam.eye.z));
  double ry = rx * clampd(G_cam.eye.y / fmax(dist, 0.1), 0.03, 1.0);
  double wpx = width * G_focal / z;
  if (rx < 2 || ry < 0.5) return;
  int x0 = clampi((int)(sx - rx - 3), 0, T->w - 1), x1 = clampi((int)(sx + rx + 3), 0, T->w - 1);
  int y0 = clampi((int)(sy - ry - 3), 0, T->h - 1), y1 = clampi((int)(sy + ry + 3), 0, T->h - 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      double dx = (x + 0.5 - sx) / rx, dy = (y + 0.5 - sy) / ry, d = sqrt(dx * dx + dy * dy);
      double e = (d - 1.0) * rx / fmax(wpx, 0.8);
      double f = exp(-e * e) * alpha;
      if (f < 0.02) continue;
      px_add(T->c + ((size_t)y * T->w + x) * 4, col[0] * f, col[1] * f, col[2] * f);
    }
}

#define CH_TREES 6

/* Trees, lanterns and falling blossom for one pass (reflect = 1 renders the mirror image). */
static void cherry_objects(Uint32 seed, double tsec, double flip, int reflect, const V3 lamps[],
                           int nl) {
  /* x, z, scale, lean x, lean z */
  static const double spots[CH_TREES][5] = {{-9.0, 12.0, 1.0, 0.2, -0.4},  {-2.5, 14.5, 1.15, 0.0, -0.5},
                                            {5.0, 12.5, 0.95, -0.2, -0.4}, {11.5, 8.0, 0.9, -0.6, -0.1},
                                            {-13.5, 6.5, 0.95, 0.6, 0.0},  {-14.5, -4.5, 0.8, 0.5, 0.35}};
  double bark[3] = {58, 40, 50}, tip[3] = {88, 62, 74};
  Uint32 ls = rseed(seed, 304);
  for (int i = 0; i < CH_TREES; i++) {
    double sc = spots[i][2];
    g_lean = v3(spots[i][3] * flip, 0.0, spots[i][4]);
    TreeP P = {1.35 * sc, 0.3 * sc, 0.8, 0.9, 0.5, 0.03, 0.5, 6, 3, 1.2};
    tree_build(&P, seed * 31u + (Uint32)i * 977u);
    g_lean = v3(0, 0, 0);
    tree_pose(v3(spots[i][0] * flip, 0, spots[i][1]), -1.0, 1.0, 0.012, tsec * 0.8 + i);
    tree_draw_segs(bark, 0.7, tip);
    for (int k = 0; k < g_nts; k++) {
      TSeg *s = &g_ts[k];
      if (s->gen < 4 || (s->gen == 4 && k % 3 != 0) || (reflect && (k & 1))) continue;
      int n = s->gen == 5 ? 2 : 1;
      for (int q = 0; q < n; q++) {
        V3 pos = vadd(vadd(s->a, vmul(vsub(s->b, s->a), rnd(&ls))),
                      v3(rndr(&ls, -1, 1) * 0.5, rndr(&ls, -1, 1) * 0.4, rndr(&ls, -1, 1) * 0.5));
        double h = rnd(&ls);
        double col[3] = {255, lerpd(160, 205, h), lerpd(196, 226, h)};
        spr_push(SPR_LEAF, pos, rndr(&ls, 0.5, 0.75) * sc, col, 0.96, 1.0 + 0.3 * h, (int)(rnd(&ls) * 3));
      }
    }
  }
  /* strings of paper lanterns glow warmly between the trees */
  double cord[3] = {40, 30, 36}, lc[3] = {255, 150, 80};
  for (int i = 0; i + 1 < nl; i++) {
    if (i % 4 != 3) draw_cyl(lamps[i], lamps[i + 1], 0.012, 0.012, cord, 0, 0);
  }
  for (int i = 0; i < nl; i++) {
    double fl = 0.8 + 0.2 * sin(tsec * 2.3 + i * 1.9);
    spr_push(SPR_GLOW, lamps[i], 0.85, lc, 0.9 * fl, 1.0, 0);
  }
}

/* Cherry blossom pond: a grove ringing a mirror pond, petals drifting on the night air. */
static void scene_cherry(Uint32 phase, Uint32 seed) {
  double tsec = phase * 0.001, t = clampd(phase / 60000.0, 0.0, 1.0);
  Uint32 rs = rseed(seed, 41);
  double flip = rnd(&rs) < 0.5 ? -1.0 : 1.0;
  double e = t * t * (3.0 - 2.0 * t);
  double phi = flip * (-0.55 + 0.7 * e);
  double R = 18.0 - 2.0 * e;
  V3 eye = v3(R * sin(phi), 3.9 + 0.8 * sin(t * SCENE_PI), -R * cos(phi) + 2.0);
  cam_look(eye, v3(0, 2.2, 4.0));

  double maz = flip * 0.35, mel = 0.34;
  V3 moonDir = vnorm(v3(sin(maz) * cos(mel), sin(mel), cos(maz) * cos(mel)));
  double amb[3] = {0.6, 0.48, 0.66};
  double lcol[3] = {1.0, 0.9, 1.1};
  double fogc[3] = {52, 44, 88};
  double zen[3] = {8, 10, 36}, mid[3] = {38, 32, 86}, hor[3] = {120, 80, 130};

  /* lantern string positions, shared by both passes */
  V3 lamps[8];
  int nl = 8;
  for (int i = 0; i < nl; i++) {
    double u = i / (double)(nl - 1);
    double x = flip * lerpd(-9.5, 9.5, u), z = 9.0 + 1.2 * sin(u * 5.0);
    lamps[i] = v3(x, 2.1 - 0.5 * sin(u * SCENE_PI * 3.0) * 0.5, z);
  }

  double lampc[3] = {0.5, 0.3, 0.12};
  /* reflection pass: the same objects mirrored in the water plane */
  T = &g_refl;
  fb_clear(&g_refl, 0, 0, 0, 0);
  g_npl = 0;
  G_mirror = 1;
  lit_set(v3(moonDir.x, -moonDir.y, moonDir.z), amb, lcol, fogc, 0.014, 0.9);
  for (int i = 0; i < nl; i += 2) plight_add(lamps[i], lampc, 3.5);
  cherry_objects(seed, tsec, flip, 1, lamps, nl);
  spr_flush();
  G_mirror = 0;

  T = &g_main;
  g_npl = 0;
  lit_set(moonDir, amb, lcol, fogc, 0.014, 0.9);
  for (int i = 0; i < nl; i += 2) plight_add(lamps[i], lampc, 3.5);
  sky_fill(zen, mid, hor, 0.45);
  draw_stars(seed, 200, 0.8, phase);
  double mc[3] = {238, 232, 222}, halo[3] = {96, 86, 150};
  draw_moon(moonDir, 0.05, mc, halo, 1.0);
  double cloudc[3] = {110, 80, 130};
  draw_clouds(70.0, 0.018, 0.5, cloudc, 0.5, tsec * 0.01, &moonDir);
  double ridge1[3] = {34, 28, 66};
  draw_ridge(150, 9, 9, 1.4, seed * 0.01, ridge1, fogc, 0.5);

  PondGround pg = {moonDir, tsec};
  double far_col[3] = {fogc[0] * 1.15, fogc[1] * 1.15, fogc[2] * 1.15};
  draw_ground(0.0, 110.0, pond_ground_fn, &pg, far_col);

  /* composite the rippling reflection over the water pixels */
  int yh = horizon_row();
  for (int y = 0; y < T->h; y++) {
    double near = clampd((double)(y - yh) / fmax(1.0, T->h - yh), 0.0, 1.0);
    for (int x = 0; x < T->w; x++) {
      size_t idx = (size_t)y * T->w + x;
      Uint8 *p = T->c + idx * 4;
      if (p[3] > 100) continue;
      double w = p[3] / 100.0;
      if (w <= 0.0) continue;
      double off = sin(y * 0.55 + tsec * 1.7 + x * 0.013) * (0.4 + 3.0 * near) +
                   sin(y * 1.3 - tsec * 2.4) * 0.8 * near;
      int sx = clampi((int)(x + off), 0, T->w - 1);
      const Uint8 *rp = g_refl.c + ((size_t)y * g_refl.w + sx) * 4;
      double ra = rp[3] / 255.0;
      if (ra <= 0.0) continue;
      double k = w * 1.05;
      p[0] = to_u8(p[0] * (1.0 - ra * k) + rp[0] * k);
      p[1] = to_u8(p[1] * (1.0 - ra * k) + rp[1] * k);
      p[2] = to_u8(p[2] * (1.0 - ra * k) + rp[2] * k);
    }
  }
  for (size_t i = 0; i < (size_t)T->w * T->h; i++) T->c[i * 4 + 3] = 255;

  double rc[3] = {150, 150, 200};
  for (int i = 0; i < 4; i++) {
    double life = fmod(tsec / 5.5 + i * 0.27 + 0.1 * (seed & 7), 1.0);
    double a = hash_noise(i, 9, seed) * SCENE_TAU, rr = hash_noise(i, 10, seed) * 5.5;
    ground_ring(cos(a) * rr * 1.3, 1.0 + sin(a) * rr * 0.9, 0.3 + 1.6 * life, 0.09, rc,
                0.5 * (1.0 - life));
  }

  cherry_objects(seed, tsec, flip, 0, lamps, nl);

  /* petals: some float on the pond, the rest whirl through the air */
  Uint32 ps = rseed(seed, 55);
  for (int i = 0; i < 70; i++) {
    double a = rnd(&ps) * SCENE_TAU, rr = sqrt(rnd(&ps)) * 0.9;
    double wx = cos(a) * rr * 10.0 + 0.4 * sin(tsec * 0.2 + i), wz = 1.0 + sin(a) * rr * 7.2 + 0.4 * cos(tsec * 0.17 + i);
    double dist = sqrt((wx - eye.x) * (wx - eye.x) + (wz - eye.z) * (wz - eye.z));
    double col[3] = {255, 176, 208};
    spr_push(SPR_PETAL, v3(wx, 0.02, wz), 0.09, col, 0.85, 0.0, clampd(eye.y / dist * 1.2, 0.1, 1.0));
  }
  for (int i = 0; i < 150; i++) {
    double x0 = rndr(&ps, -16, 16), z0 = rndr(&ps, -4, 24), h0 = rndr(&ps, 0, 9), fall = rndr(&ps, 0.3, 0.7);
    double sp = rndr(&ps, 0.6, 1.6), ph = rnd(&ps) * SCENE_TAU;
    double y = fmod(h0 - tsec * fall + 900.0, 9.0);
    V3 pos = v3(x0 + sin(tsec * 0.35 + ph) * 1.2 + tsec * 0.3 * (flip > 0 ? 1 : -1) * 0.0,
                y + 0.2, z0 + cos(tsec * 0.3 + ph) * 1.2);
    double col[3] = {255, rndr(&ps, 170, 205), rndr(&ps, 200, 225)};
    spr_push(SPR_PETAL, pos, 0.085, col, 0.9, tsec * sp + ph, 0.4 + 0.3 * sin(tsec * sp * 2.0 + ph));
  }
  spr_flush();
  post_vignette(0.5);
}

/* ---------- scene 4: time-lapse growth under aurora and sunrise ---------- */

/* Stars rotating about the vertical axis leave short trails (time-lapse sky). */
static void draw_star_trails(Uint32 seed, int count, double bright, double rot, double trail) {
  Uint32 rs = rseed(seed, 0x57a7u);
  for (int i = 0; i < count; i++) {
    double az = rnd(&rs) * SCENE_TAU, el = asin(rndr(&rs, 0.04, 1.0));
    double mag = rnd(&rs), hue = rnd(&rs);
    double k = bright * (0.3 + 0.7 * mag * mag);
    for (int q = 0; q < 7; q++) {
      double a = az + rot + trail * q / 6.0;
      V3 d = v3(cos(el) * sin(a), sin(el), cos(el) * cos(a));
      double sx, sy;
      if (!dir_proj(d, &sx, &sy)) break;
      int x = (int)sx, y = (int)sy;
      if (x < 0 || y < 0 || x >= T->w || y >= T->h) continue;
      double f = k * (0.35 + 0.65 * q / 6.0) * 0.8;
      px_add(T->c + ((size_t)y * T->w + x) * 4, (205 + 40 * hue) * f, (215 + 20 * hue) * f,
             (255 - 40 * hue) * f);
    }
  }
}

/* Curtains of aurora: vertical streaks on distant planes, so they converge towards the horizon. */
static void draw_aurora(double strength, double tt, Uint32 seed) {
  if (strength <= 0.01) return;
  for (int layer = 0; layer < 2; layer++) {
    double off = (seed & 255) * 0.37 + layer * 17.0, planeH = layer ? 170.0 : 90.0;
    double sc = layer ? 0.007 : 0.012, k0 = layer ? 0.5 : 0.62;
    double lo[3] = {layer ? 90.0 : 50.0, 255, layer ? 210.0 : 160.0}, hi[3] = {170, 70, 230};
    for (int y = 0; y < T->h; y += 2) {
      double yy = (y + 1.0 - G_cy) / G_focal;
      double dyv = G_cam.f.y - G_cam.u.y * yy;
      if (dyv < 0.02) continue;
      double t = planeH / dyv;
      double bx = G_cam.f.x - G_cam.u.x * yy, bz = G_cam.f.z - G_cam.u.z * yy;
      double e = dyv / sqrt(1.0 + yy * yy);
      double prof = layer ? sstep(0.06, 0.2, e) * (1.0 - sstep(0.3, 0.7, e))
                          : sstep(0.03, 0.12, e) * (1.0 - sstep(0.16, 0.45, e));
      if (prof <= 0.0) continue;
      double mixc = sstep(0.06, 0.45, e);
      for (int x = 0; x < T->w; x += 2) {
        double xx = (x + 1.0 - G_cx) / G_focal;
        double wx = (G_cam.eye.x + t * (bx + G_cam.r.x * xx)) * sc + off;
        double wz = (G_cam.eye.z + t * (bz + G_cam.r.z * xx)) * sc;
        double band = noise2(wx * 1.5 + tt * 0.02, wz * 1.5 + 3.0);
        double drift = noise2(wx * 4.0 - tt * 0.05, wz * 4.0);
        double curtain = sstep(k0 - 0.1, k0 + 0.25, band) * (0.5 + 0.7 * drift);
        double streak = 0.35 + 0.65 * noise2(wx * 46.0 + wz * 6.0, tt * 0.25);
        double f = curtain * streak * prof * strength * (layer ? 0.55 : 1.0);
        if (f <= 0.01) continue;
        double r = (lo[0] + (hi[0] - lo[0]) * mixc) * f * 0.6, g = (lo[1] + (hi[1] - lo[1]) * mixc) * f * 0.6,
               b = (lo[2] + (hi[2] - lo[2]) * mixc) * f * 0.6;
        for (int ky = 0; ky < 2 && y + ky < T->h; ky++)
          for (int kx = 0; kx < 2 && x + kx < T->w; kx++)
            px_add(T->c + ((size_t)(y + ky) * T->w + x + kx) * 4, r, g, b);
      }
    }
  }
}

typedef struct {
  double night[3], dawn[3], dawnk;
} GrowGround;

static void grow_ground_fn(void *vc, double wx, double wz, double dist, double out[3]) {
  const GrowGround *g = (const GrowGround *)vc;
  double n = noise2(wx * 0.3, wz * 0.3), k = 0.75 + 0.5 * n;
  if (dist < 30.0) k += 0.45 * (noise2(wx * 4.0, wz * 4.0) - 0.5) * (1.0 - dist / 30.0);
  double f = fog_amount(dist);
  double glow = exp(-(wx * wx + wz * wz) / 12.0);
  for (int i = 0; i < 3; i++) {
    double base = g->night[i] + (g->dawn[i] - g->night[i]) * g->dawnk;
    double c = base * k * (G_lit.A[i] * 2.2 + G_lit.col[i] * 0.5 * clampd(G_lit.L.y * 2.0 + 0.3, 0.2, 1.0));
    c *= 1.0 - 0.45 * glow;
    out[i] = c + (G_lit.fogc[i] - c) * f;
  }
}

/* Time-lapse: a sapling grows into a full tree under aurora that gives way to sunrise. */
static void scene_growth(Uint32 phase, Uint32 seed) {
  double tsec = phase * 0.001, t = clampd(phase / 60000.0, 0.0, 1.0);
  Uint32 rs = rseed(seed, 51);
  double flip = rnd(&rs) < 0.5 ? -1.0 : 1.0, hueShift = rnd(&rs);
  double dawn = sstep(0.4, 0.88, t);
  double grow = clampd((t - 0.02) / 0.76, 0.0, 1.0);
  double gh = pow(grow, 0.75);

  TreeP P = {3.2, 0.5, 0.76, 0.62, 0.25, 0.12, 0.45, 7, 3, 1.5};
  tree_build(&P, seed);
  tree_pose(v3(0, 0, 0), grow, 0.35 + 0.65 * pow(grow, 0.8), 0.008 * grow, tsec);

  double sunAz = flip * 0.9, sunEl = lerpd(-0.16, 0.22, dawn);
  double viewAz = sunAz - flip * (0.6 - 0.4 * t);
  double R = 6.5 + 15.0 * gh, eyeh = 1.3 + 2.2 * gh;
  /* camera at azimuth viewAz+pi looks along viewAz; tree at the origin */
  V3 eye = v3(-sin(viewAz) * R, eyeh, -cos(viewAz) * R);
  cam_look(eye, v3(0, 0.8 + 4.2 * gh, 0));

  V3 sunDir = vnorm(v3(sin(sunAz) * cos(sunEl), sin(sunEl), cos(sunAz) * cos(sunEl)));
  V3 moonDir = vnorm(v3(sin(sunAz + flip * 1.6) * 0.8, 0.55, cos(sunAz + flip * 1.6) * 0.8));
  V3 L = vnorm(vadd(vmul(moonDir, (1.0 - dawn) * 0.9), vmul(sunDir, dawn * 1.2 + 0.001)));
  double amb[3] = {lerpd(0.22, 0.52, dawn), lerpd(0.30, 0.42, dawn), lerpd(0.48, 0.46, dawn)};
  double lcol[3] = {lerpd(0.55, 1.25, dawn), lerpd(0.7, 0.95, dawn), lerpd(1.0, 0.7, dawn)};
  double fogc[3] = {lerpd(22, 232, dawn * dawn), lerpd(42, 150, dawn * dawn), lerpd(66, 130, dawn * dawn)};
  lit_set(L, amb, lcol, fogc, lerpd(0.014, 0.02, dawn), 0.8);

  double zen[3] = {lerpd(4, 44, dawn), lerpd(8, 62, dawn), lerpd(28, 130, dawn)};
  double mid[3] = {lerpd(10, 160, dawn), lerpd(24, 110, dawn), lerpd(58, 150, dawn)};
  double hor[3] = {lerpd(28, 255, dawn), lerpd(52, 170, dawn), lerpd(84, 112, dawn)};
  sky_fill(zen, mid, hor, 0.45);
  draw_star_trails(seed, 260, 0.8 * (1.0 - dawn), tsec * 0.012, 0.03);
  draw_aurora(1.0 - dawn, tsec, seed);

  double sc[3] = {255, 214, 150}, sh[3] = {255, 140, 70};
  double ssx = 0, ssy = 0;
  if (sunEl > -0.2 && dir_proj(sunDir, &ssx, &ssy)) {
    glow_add_screen(ssx, ssy, G_focal * 0.9, sh, 0.5 * dawn);
    if (dawn > 0.05) draw_moon(sunDir, 0.04, sc, sh, 0.0);
  }
  double cloudc[3] = {lerpd(40, 250, dawn), lerpd(60, 160, dawn), lerpd(90, 150, dawn)};
  draw_clouds(60.0, 0.02, 0.5, cloudc, 0.5, tsec * 0.05, &sunDir);

  double ridge1[3] = {lerpd(16, 90, dawn), lerpd(30, 80, dawn), lerpd(54, 110, dawn)};
  draw_ridge(150, 8, 10, 1.3, seed * 0.01, ridge1, fogc, 0.45);
  draw_ridge(80, 3.0, 5, 2.0, seed * 0.01 + 5.0, ridge1, fogc, 0.25);

  GrowGround gg = {{52, 86, 70}, {96, 130, 62}, dawn};
  double far_col[3] = {fogc[0] * 1.1, fogc[1] * 1.1, fogc[2] * 1.1};
  draw_ground(0.0, 120.0, grow_ground_fn, &gg, far_col);

  double shc[3] = {6, 10, 20};
  ground_blob(0.0, 0.0, 0.0, 0.5 + 1.2 * gh, shc, 0.45, 0);
  for (int i = 0; i < g_nts; i += 5) {
    TSeg *s = &g_ts[i];
    if (s->gen < 3 || s->g <= 0.0) continue;
    double k = s->b.y / fmax(L.y, 0.2);
    if (k > 8.0) k = 8.0;
    ground_blob(s->b.x - L.x * k, s->b.z - L.z * k, 0.0, 1.0 + 1.0 * gh, shc, 0.1, 0);
  }

  double bark[3] = {104, 76, 56}, tip[3] = {120, 100, 72};
  tree_draw_segs(bark, 0.6, tip);

  Uint32 ls = rseed(seed, 6);
  for (int i = 0; i < g_nts; i++) {
    TSeg *s = &g_ts[i];
    if (s->gen == 0 && s->g > 0.02 && s->g < 0.95) {
      double col[3] = {120, 210, 100}, sz = 0.35 * sstep(0.02, 0.12, s->g) * (1.0 - sstep(0.6, 0.95, s->g));
      spr_push(SPR_LEAF, vadd(s->b, v3(0.12, -0.1, 0.0)), sz, col, 0.97, 1.0, 1);
      spr_push(SPR_LEAF, vadd(s->b, v3(-0.12, -0.05, 0.05)), sz, col, 0.97, 1.0, 2);
    }
    if (s->gen < 1) continue;
    double unfold = sstep(0.5, 1.0, s->g);
    int n = s->gen >= 5 ? 2 : 1;
    for (int k = 0; k < n; k++) {
      V3 pos = vadd(vadd(s->a, vmul(vsub(s->b, s->a), rnd(&ls))),
                    v3(rndr(&ls, -1, 1) * 0.5, rndr(&ls, -1, 1) * 0.4, rndr(&ls, -1, 1) * 0.5));
      double h = rnd(&ls), blossom = rnd(&ls);
      if (unfold <= 0.01) continue;
      double col[3] = {lerpd(70, 150, h) + 40 * hueShift * h, lerpd(150, 210, h), lerpd(70, 90, h)};
      if (blossom > 0.93) {
        col[0] = 255;
        col[1] = 200;
        col[2] = 215;
      }
      spr_push(SPR_LEAF, pos, rndr(&ls, 0.5, 0.8) * (0.25 + 0.75 * unfold), col, 0.97,
               0.85 + 0.35 * h, (int)(rnd(&ls) * 3));
    }
  }

  double rc[3] = {255, 190, 120};
  if (dawn > 0.2 && dir_proj(sunDir, &ssx, &ssy)) rays_add(ssx, ssy, rc, 0.1 * dawn, 9, seed, tsec, 0.03);

  Uint32 fs = rseed(seed, 34);
  for (int i = 0; i < 26; i++) {
    double a0 = rnd(&fs) * SCENE_TAU, rr = rndr(&fs, 1.5, 9.0), hh = rndr(&fs, 0.3, 4.0);
    double sp = rndr(&fs, 0.15, 0.5), ph = rnd(&fs) * SCENE_TAU;
    V3 pos = v3(cos(a0 + tsec * sp * 0.2) * rr, hh + sin(tsec * sp * 1.7 + ph) * 0.5,
                sin(a0 + tsec * sp * 0.2) * rr);
    double col[3] = {200, 255, 190}, a = (1.0 - dawn) * (0.45 + 0.4 * sin(tsec * sp * 4.0 + ph)) + 0.04;
    spr_push(SPR_GLOW, pos, 0.14, col, a, 1.0, 0);
  }
  spr_flush();
  post_vignette(0.4);
}

/* ---------- entry point ---------- */

void trees_3d_scene(RenderTarget *surface, int index, Uint32 phase, int scale, double fade,
                    Uint32 seed) {
  (void)scale;
  if (!surface || surface->w < 2 || surface->h < 2 || fade <= 0.0) return;
  int maxdim = surface->w > surface->h ? surface->w : surface->h;
  double s = maxdim > 720 ? 720.0 / maxdim : 1.0;
  int fw = clampi((int)(surface->w * s), 32, 4096), fh = clampi((int)(surface->h * s), 32, 4096);
  if (!fb_alloc(&g_main, fw, fh) || !fb_alloc(&g_refl, fw, fh)) return;
  noise_init();
  tpl_init();
  T = &g_main;
  G_focal = 0.9 * (fw < fh ? fw : fh);
  G_cx = fw * 0.5;
  G_cy = fh * 0.5;
  g_nspr = 0;
  switch (index) {
    case 1: scene_pines(phase, seed); break;
    case 2: scene_ancient(phase, seed); break;
    case 3: scene_cherry(phase, seed); break;
    case 4: scene_growth(phase, seed); break;
    default: scene_oak(phase, seed); break;
  }
  present(surface, fade > 1.0 ? 1.0 : fade);
}
