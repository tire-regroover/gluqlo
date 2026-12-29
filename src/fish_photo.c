#include "scene_gallery.h"

/*
 * Reference-driven procedural materials for the fish scenes. Everything is
 * evaluated in C++: no photographic textures, sprites or video frames are used
 * as scene assets. The geometry is an implicit, antialiased surface shaded per
 * pixel rather than a collection of polygons.
 *
 * Motion/anatomy references studied during implementation:
 * NOAA Fisheries, B-Roll: Atlantic Salmon (public-domain B-roll):
 * https://videos.fisheries.noaa.gov/detail/video/5531008936001/
 * Caribbean reef squid, Sepioteuthis sepioidea, Wikimedia Commons CC-BY-3.0:
 * https://commons.wikimedia.org/wiki/File:Caribbean_reef_squid_(Sepioteuthis_sepioidea).webm
 */

typedef struct {
  Uint8 *px;
  int pitch, w, h;
  double u, t;
  Uint32 seed;
} PhotoCtx;

// The launch seed folds into every material hash, so -seed changes the
// cobbles, spots, grain and flora of every scene while staying deterministic.
static Uint32 photo_seed_salt = 0;

static Uint32 phash(int x, int y, int salt) {
  Uint32 h = (Uint32)x * 0x8da6b343u ^ (Uint32)y * 0xd8163841u ^
             ((Uint32)salt + photo_seed_salt) * 0xcb1ab31fu;
  h ^= h >> 15; h *= 0x2c1b3c6du;
  h ^= h >> 12; h *= 0x297a2d39u;
  h ^= h >> 15;
  return h;
}

static double rnd(int x, int y, int salt) {
  return (phash(x, y, salt) & 0x00ffffffu) / 16777215.0;
}

static double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static double smooth(double a, double b, double x) {
  double q = clamp01((x - a) / (b - a + 1e-12));
  return q * q * (3 - 2 * q);
}

// Integer-exponent powers: the hot loops raise sin/cos results to fixed
// small powers; pow(x, 18.0) costs a libm call per pixel, repeated squaring
// is a handful of multiplies and bit-identical for these magnitudes.
static inline double pow8(double x) {
  double x2 = x * x, x4 = x2 * x2;
  return x4 * x4;
}
static inline double pow18(double x) {
  double x2 = x * x, x4 = x2 * x2, x8 = x4 * x4, x16 = x8 * x8;
  return x16 * x2;
}

static double noise(double x, double y, int salt) {
  int ix = (int)floor(x), iy = (int)floor(y);
  double fx = x - ix, fy = y - iy;
  // Quintic fade: zero 2nd derivative at the lattice points kills the
  // plus-sign creases the cubic fade left in the broad water noise.
  fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
  fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
  double a = rnd(ix, iy, salt), b = rnd(ix + 1, iy, salt);
  double c = rnd(ix, iy + 1, salt), d = rnd(ix + 1, iy + 1, salt);
  return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}

static void blend(PhotoCtx *p, int x, int y, double r, double g, double b, double a) {
  if (x < 0 || y < 0 || x >= p->w || y >= p->h || a <= 0) return;
  a = clamp01(a);
  Uint8 *d = p->px + y * p->pitch + x * 4;
  double ia = 1.0 - a;
  d[0] = (Uint8)fmin(255.0, r * a + d[0] * ia);
  d[1] = (Uint8)fmin(255.0, g * a + d[1] * ia);
  d[2] = (Uint8)fmin(255.0, b * a + d[2] * ia);
  d[3] = 255;
}

// The water column and the cobble bed, split into a STATIC base and cheap
// animated light. The base (broad water noise, Worley cobbles, grain) does
// not depend on time, so it is rasterized once per (size, seed, unit, reef)
// and cached; each frame only copies it and adds the moving god rays and
// caustics. Same pixels, a fraction of the per-frame cost.
typedef struct {
  int w, h, reef;
  double u;
  Uint32 seed;
  Uint8 *px;   // w*h*4, tightly packed: the static water+bed colour
  // Per-pixel caustic gain: base cobble colour * 0.16 * (1-haze) * edge,
  // zero on the dark gap lines. The animated pass multiplies it by the
  // caustic value to reproduce the original single-pass lighting exactly.
  float *cob;  // w*h*3
} BedBase;
static BedBase bed_cache[2];
static int bed_cache_next = 0;

static void bed_base_free(BedBase *b) {
  free(b->px);
  free(b->cob);
  b->px = NULL;
  b->cob = NULL;
}

static void water_and_bed_base(PhotoCtx *p, bool reef, Uint8 *out,
                               float *cob) {
  double horizon = p->h * (reef ? 0.56 : 0.61);
  // Coarse grid for the broad water noise (cell ~24 raster px).
  enum { GRID = 24 };
  int gw = p->w / GRID + 3, gh = p->h / GRID + 3;
  static double grid[256 * 256];
  if (gw > 256) gw = 256;
  if (gh > 256) gh = 256;
  for (int gy = 0; gy < gh; gy++)
    for (int gx = 0; gx < gw; gx++)
      grid[gy * 256 + gx] = noise(gx * GRID / (170.0 * p->u),
                                  gy * GRID / (130.0 * p->u), 41) - 0.5;
  for (int y = 0; y < p->h; y++) {
    double depth = y / (double)p->h;
    double fy = y / (double)GRID;
    int gy = (int)fy;
    double ty = fy - gy;
    const double *g0 = grid + gy * 256, *g1 = g0 + 256;
    double base_r = reef ? 24 + depth * 7 : 43 - depth * 17;
    double base_g = reef ? 91 - depth * 27 : 76 - depth * 31;
    double base_b = reef ? 126 - depth * 34 : 57 - depth * 24;
    double amp_r = reef ? 9 : 10, amp_g = reef ? 13 : 14, amp_b = reef ? 15 : 11;
    bool bed_row = y > horizon - 12.0 * p->u;
    double z = bed_row ? clamp01((y - horizon) / (p->h - horizon)) : 0;
    double haze = (1.0 - z) * 0.25;
    double edge = bed_row ? smooth(horizon - 12.0 * p->u, horizon + 24.0 * p->u, y) : 0;
    double cell = reef ? 10.0 : 14.0;
    double inv_cx = 1.0 / (cell * p->u), inv_cy = 1.0 / (cell * p->u * 0.72);
    double vy = (y - horizon) * inv_cy;
    int iy = (int)floor(vy);
    // Pre-hash the three cell rows' feature points and ids for this row.
    double px_row[3][512], py_row[3][512], id_row[3][512];
    int cx0 = 0, cxn = 0;
    if (bed_row) {
      cx0 = (int)floor(-inv_cx) - 1;
      cxn = (int)floor(p->w * inv_cx) + 2;
      if (cxn - cx0 > 510) cxn = cx0 + 510;
      for (int yy = 0; yy < 3; yy++) {
        int cy = iy + yy - 1;
        for (int cx = cx0; cx <= cxn; cx++) {
          int k = cx - cx0;
          px_row[yy][k] = cx + 0.16 + rnd(cx, cy, 51) * 0.68;
          py_row[yy][k] = cy + 0.16 + rnd(cx, cy, 52) * 0.68;
          id_row[yy][k] = rnd(cx, cy, 53);
        }
      }
    }
    double inv_grain = 1.0 / (2.3 * p->u);
    Uint8 *d = out + (size_t)y * p->w * 4;
    for (int x = 0; x < p->w; x++, d += 4) {
      double fx = x / (double)GRID;
      int gx = (int)fx;
      double tx = fx - gx;
      double b00 = g0[gx], b10 = g0[gx + 1], b01 = g1[gx], b11 = g1[gx + 1];
      double broad = (b00 + (b10 - b00) * tx) +
                     ((b01 + (b11 - b01) * tx) - (b00 + (b10 - b00) * tx)) * ty;
      double r = base_r + broad * amp_r;
      double g = base_g + broad * amp_g;
      double b = base_b + broad * amp_b;
      if (bed_row) {
        double water_r = r, water_g = g, water_b = b;
        double vx = x * inv_cx;
        int ix = (int)floor(vx);
        double best = 1e9, second = 1e9, by = 0, id = 0;
        int kx = ix - cx0;
        for (int yy = 0; yy < 3; yy++) {
          for (int xx = -1; xx <= 1; xx++) {
            int k = kx + xx;
            if (k < 0 || k > cxn - cx0) continue;
            double dx = vx - px_row[yy][k], dy = (vy - py_row[yy][k]) * 1.18;
            double dd = dx * dx + dy * dy;
            if (dd < best) {
              second = best; best = dd; by = dy;
              id = id_row[yy][k];
            } else if (dd < second) second = dd;
          }
        }
        best = sqrt(best); second = sqrt(second);
        double gap = second - best;
        double grain = noise(x * inv_grain, y * inv_grain, 57) - 0.5;
        // The caustic sat inside `lit`, multiplying the BASE cobble colour
        // (at lit=1) channel by channel, then haze and edge applied. Store
        // that gain per pixel so the animated pass just scales it by the
        // caustic value. On the dark gap lines the original added NO
        // caustic (it was inside the else branch), so the gain is zero.
        size_t idx = (size_t)y * p->w + x;
        double gain = gap < 0.035 ? 0.0 : 0.16 * (1.0 - haze) * edge;
        if (gap < 0.035) {
          r = reef ? 19 : 27; g = reef ? 49 : 43; b = reef ? 48 : 29;
          cob[idx * 3] = 0; cob[idx * 3 + 1] = 0; cob[idx * 3 + 2] = 0;
        } else {
          double nz = sqrt(fmax(0.0, 1.0 - best * best * 1.35));
          double lit = 0.60 + nz * 0.31 - by * 0.14 + grain * 0.15;
          double br, bg, bb;
          if (reef) {
            br = 55 + id * 65; bg = 91 + id * 59; bb = 91 + id * 51;
          } else {
            br = 68 + id * 61; bg = 65 + id * 55; bb = 40 + id * 39;
          }
          cob[idx * 3] = (float)(br * gain);
          cob[idx * 3 + 1] = (float)(bg * gain);
          cob[idx * 3 + 2] = (float)(bb * gain);
          r = br * lit; g = bg * lit; b = bb * lit;
        }
        r = r * (1.0 - haze) + (reef ? 28 : 40) * haze;
        g = g * (1.0 - haze) + (reef ? 79 : 63) * haze;
        b = b * (1.0 - haze) + (reef ? 91 : 43) * haze;
        r = water_r + (r - water_r) * edge;
        g = water_g + (g - water_g) * edge;
        b = water_b + (b - water_b) * edge;
      }
      d[0] = (Uint8)fmax(0.0, fmin(255.0, r));
      d[1] = (Uint8)fmax(0.0, fmin(255.0, g));
      d[2] = (Uint8)fmax(0.0, fmin(255.0, b));
      d[3] = 255;
    }
  }
}

static void water_and_bed(PhotoCtx *p, bool reef) {
  // Find or build the static base for this exact raster.
  BedBase *b = NULL;
  for (int i = 0; i < 2; i++) {
    BedBase *c = &bed_cache[i];
    if (c->px && c->w == p->w && c->h == p->h && c->reef == (int)reef &&
        c->u == p->u && c->seed == p->seed) { b = c; break; }
  }
  if (!b) {
    b = &bed_cache[bed_cache_next];
    bed_cache_next = (bed_cache_next + 1) % 2;
    bed_base_free(b);
    size_t n = (size_t)p->w * p->h;
    b->px = (Uint8 *)malloc(n * 4);
    b->cob = (float *)malloc(n * 3 * sizeof(float));
    if (!b->px || !b->cob) { bed_base_free(b); return; }
    b->w = p->w; b->h = p->h; b->reef = reef; b->u = p->u; b->seed = p->seed;
    water_and_bed_base(p, reef, b->px, b->cob);
  }
  double horizon = p->h * (reef ? 0.56 : 0.61);
  // The diagonal god rays vary per run seed: slant, spacing and drift phase
  // are seeded (salts 1900-1902), so the beams are not the same fixed fan in
  // every scene/run. A slow amplitude modulation along the beam direction
  // (salt 1903) makes shafts brighten and fade irregularly instead of an
  // endless identical comb. Added per-frame OUTSIDE the cached bed base,
  // so seeding them does not invalidate the cache.
  double ray_slant = 0.22 + rnd(0, 0, 1900) * 0.20;      // 0.22..0.42
  double ray_space = 70.0 + rnd(1, 0, 1901) * 30.0;      // 70..100 px
  double ray_phase = p->t * 0.06 + rnd(2, 0, 1902) * 6.0;
  double inv_ray = 1.0 / (ray_space * p->u);
  double mod_k = 1.0 / (ray_space * p->u * (2.3 + rnd(3, 0, 1903) * 2.4));
  double mod_ph = rnd(4, 0, 1904) * 6.0;
  double ray_r = reef ? 5 : 8, ray_g = reef ? 10 : 12, ray_b = reef ? 13 : 10;
  double inv_caustic_x = 1.0 / (27.0 * p->u);
  // The original added the god rays to the WATER colour first, then mixed
  // the bed over it by `edge` — so on bed rows the ray contribution is
  // (1-edge) of the full ray, and the caustic (inside the bed's `lit`)
  // carries edge*(1-haze). Reproduce that ordering exactly.
  for (int y = 0; y < p->h; y++) {
    double ray_y = y * ray_slant * inv_ray + ray_phase;
    double mod_y = y * ray_slant * mod_k + p->t * 0.05 + mod_ph;
    bool bed_row = y > horizon - 12.0 * p->u;
    double edge = bed_row ? smooth(horizon - 12.0 * p->u, horizon + 24.0 * p->u, y) : 0;
    double ray_scale = 1.0 - edge;
    double caustic_y = sin(y / (31.0 * p->u) - p->t * 0.23);
    double caustic_inner = sin(y / (19.0 * p->u) + p->t * 0.4);
    const Uint8 *s = b->px + (size_t)y * p->w * 4;
    const float *cob = b->cob + (size_t)y * p->w * 3;
    Uint8 *d = p->px + y * p->pitch;
    for (int x = 0; x < p->w; x++, s += 4, d += 4, cob += 3) {
      double ray_s = sin(x * inv_ray + ray_y);
      double ray = ray_s > 0 ? pow18(ray_s) : 0;
      // Irregular shaft strength: a slow second wave gates the comb, so
      // some beams are strong, some faint, and the pattern drifts.
      double mod = 0.35 + 0.65 * fmax(0.0, sin(x * mod_k + mod_y));
      ray *= mod;
      double rr = ray * ray_r * ray_scale;
      double gg = ray * ray_g * ray_scale;
      double bb = ray * ray_b * ray_scale;
      if (bed_row) {
        double cs = sin(x * inv_caustic_x + caustic_inner) * caustic_y;
        double caustic = cs > 0 ? pow8(cs) : 0;
        // cob holds the base cobble colour * 0.16 * (1-haze) * edge — the
        // exact caustic gain the single-pass original applied inside lit.
        rr += cob[0] * caustic; gg += cob[1] * caustic; bb += cob[2] * caustic;
      }
      d[0] = (Uint8)fmin(255.0, s[0] + rr);
      d[1] = (Uint8)fmin(255.0, s[1] + gg);
      d[2] = (Uint8)fmin(255.0, s[2] + bb);
      d[3] = 255;
    }
  }
}

static double species_profile(int species, double f) {
  static const double shapes[8][13] = {
    {0.12, 0.38, 0.61, 0.78, 0.90, 0.97, 1.00, 0.98, 0.89, 0.75, 0.57, 0.38, 0.20},
    {0.08, 0.32, 0.55, 0.72, 0.85, 0.93, 0.98, 1.00, 0.90, 0.72, 0.48, 0.28, 0.16},
    {0.04, 0.17, 0.34, 0.50, 0.62, 0.71, 0.76, 0.77, 0.72, 0.60, 0.43, 0.26, 0.13},
    {0.15, 0.48, 0.75, 0.93, 1.04, 1.08, 1.02, 0.88, 0.66, 0.42, 0.25, 0.16, 0.10},
    // 4: the blue shark — slender, long-snouted, built for open water.
    {0.03, 0.16, 0.36, 0.58, 0.76, 0.88, 0.94, 0.92, 0.80, 0.62, 0.44, 0.28, 0.14},
    {0.20, 0.55, 0.85, 1.05, 1.10, 1.02, 0.88, 0.70, 0.52, 0.34, 0.22, 0.15, 0.10},
    // 6: the great white — conical snout, heavy chest, torpedo taper.
    {0.09, 0.34, 0.62, 0.85, 0.98, 1.02, 0.98, 0.88, 0.74, 0.58, 0.42, 0.28, 0.16},
    // 7: the tiger shark — blunt head, long body, low tapering tail.
    {0.12, 0.36, 0.60, 0.80, 0.92, 0.98, 0.98, 0.94, 0.86, 0.74, 0.60, 0.44, 0.28}
  };
  double q = fmax(0.0, fmin(12.0, f * 12.0));
  int i = (int)q;
  if (i > 11) i = 11;
  const double *v = shapes[species >= 0 && species < 8 ? species : 0];
  return v[i] + (v[i + 1] - v[i]) * (q - i);
}

static int is_shark(int species) { return species == 4 || species == 6 || species == 7; }

static void species_colour(int species, double shade, double *r, double *g, double *b) {
  double rr = 132, gg = 142, bb = 139;
  if (species == 1) { rr = 112; gg = 145; bb = 164; }
  else if (species == 2) { rr = 117; gg = 135; bb = 137; }
  else if (species == 3) { rr = 68; gg = 99; bb = 139; }
  else if (species == 4) { rr = 58; gg = 92; bb = 148; }   // blue shark: indigo blue
  else if (species == 5) { rr = 142; gg = 116; bb = 87; }
  else if (species == 6) { rr = 96; gg = 104; bb = 110; }  // great white: steel grey
  else if (species == 7) { rr = 104; gg = 100; bb = 88; }  // tiger: grey-brown
  *r = rr * shade; *g = gg * shade; *b = bb * shade;
}

typedef struct Salmon {
  double x, y, len, dir, pitch, beat, shade, alpha;
  int id;
  // 0 salmonid, 1 silver shoaler, 2 barracuda, 3 tuna, 4 blue shark,
  // 5 reef fish, 6 great white, 7 tiger shark
  int species = 0;
} Salmon;

static void draw_salmon(PhotoCtx *p, const Salmon *s) {
  double cp = cos(s->pitch), sp = sin(s->pitch);
  double body_ratio = s->species == 1 ? 0.075 : s->species == 2 ? 0.067 :
                      s->species == 3 ? 0.108 : s->species == 4 ? 0.088 :
                      s->species == 5 ? 0.138 : s->species == 6 ? 0.118 :
                      s->species == 7 ? 0.104 : 0.095;
  int x0 = (int)(s->x - s->len * 0.68), x1 = (int)(s->x + s->len * 0.68);
  int y0 = (int)(s->y - s->len * 0.27), y1 = (int)(s->y + s->len * 0.27);
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      double dx = x - s->x, dy = y - s->y;
      double ox = s->dir * dx * cp + dy * sp, oy = -s->dir * dx * sp + dy * cp;
      double f = (s->len * 0.44 - ox) / (s->len * 0.80);
      double spine = sin(s->beat - f * 3.4) * s->len * 0.020 * pow(fmax(0.0, f), 2.4);
      double fr = 0, fg = 0, fb = 0, cover = 0;
      // The caudal root begins inside the rear body, not at a zero-width
      // endpoint behind it. Follow the body wave through that overlap, then
      // hand off continuously to the lagged foil angle beyond the peduncle.
      double tail_length = is_shark(s->species) ? (s->species == 4 ? 0.32 : s->species == 7 ? 0.34 : 0.30) : 0.25;
      double u = -ox - s->len * 0.29;
      if (u > 0 && u < s->len * tail_length) {
        double q = u / (s->len * tail_length);
        double ta = sin(s->beat - 4.0) * 0.34;
        double extension = fmax(0.0, -ox - s->len * 0.36);
        double end_spine = sin(s->beat - 3.4) * s->len * 0.020;
        double centre = f <= 1.0 ? spine : end_spine - tan(ta) * extension;
        double root_span = s->len * body_ratio * species_profile(s->species, 0.9125) * 1.04;
        double peduncle = root_span * (1.0 - smooth(0.18, 0.58, q));
        double fan_size = s->species == 3 ? 0.067 : s->species == 5 ? 0.043 :
                          s->species == 6 ? 0.125 : is_shark(s->species) ? 0.070 : 0.055;
        double fan = s->len * fan_size * pow(smooth(0.16, 0.92, q), 0.72);
        if (is_shark(s->species)) centre -= fan * (s->species == 7 ? 0.10 : 0.20);
        double upper = peduncle + fan * (is_shark(s->species) ? (s->species == 6 ? 1.45 : s->species == 7 ? 1.25 : 1.55) : 1.0);
        double lower = peduncle + fan * (is_shark(s->species) ? (s->species == 7 ? 0.85 : 0.68) : 1.0);
        if (is_shark(s->species)) {
          // The great white's tail is a crescent: the upper lobe sweeps up
          // and back to a pointed tip, the lower lobe is a strong triangle.
          // A subterminal notch bites the upper trailing edge near the tip.
          if (s->species == 6) {
            upper = peduncle + (upper - peduncle) * (0.30 + 0.70 * smooth(0.08, 0.80, q));
            upper *= 1.0 - smooth(0.95, 1.0, q) * 0.90;
            lower = peduncle + (lower - peduncle) * (1.0 - smooth(0.55, 0.85, q));
          } else {
            upper = peduncle + (upper - peduncle) * (1.0 - smooth(0.94, 1.0, q));
            lower = peduncle + (lower - peduncle) * (1.0 - smooth(0.55, 0.80, q));
          }
        }
        double signed_y = oy - centre;
        double ay = fabs(signed_y);
        double span = signed_y < 0 ? upper : lower;
        double notch_size = s->species == 3 ? 0.034 : s->species == 5 || is_shark(s->species) ? 0.0 : 0.023;
        double notch = q > 0.72 ? s->len * notch_size * smooth(0.72, 1.0, q) : 0;
        // The white's subterminal notch: a bite out of the upper lobe's
        // trailing edge just before the tip.
        bool in_notch = false;
        if (s->species == 6 && signed_y < 0 && q > 0.80 && q < 0.94) {
          double bite = s->len * 0.024 * sin((q - 0.80) / 0.14 * SCENE_PI);
          in_notch = ay > span - bite;
        }
        if (ay < span + 1.0 && !in_notch && (ay > notch || q < 0.80)) {
          double root = 1.0 - smooth(0.20, 0.43, q);
          cover = (1.0 - smooth(span - 0.65, span + 0.8, ay)) * (0.58 + root * 0.39);
          double nz = sqrt(fmax(0.0, 1.0 - pow(ay / (span + 0.8), 2.0)));
          double rays = 0.88 + 0.12 * sin(atan2(signed_y, u + 0.2) * 28.0);
          double rr, gg, bb;
          species_colour(s->species, 1.0, &rr, &gg, &bb);
          double membrane = smooth(0.22, 0.48, q);
          fr = (rr * (0.72 + nz * 0.25) * (1.0 - membrane) + rr * 0.80 * rays * membrane) * s->shade;
          fg = (gg * (0.72 + nz * 0.25) * (1.0 - membrane) + gg * 0.80 * rays * membrane) * s->shade;
          fb = (bb * (0.72 + nz * 0.25) * (1.0 - membrane) + bb * 0.80 * rays * membrane) * s->shade;
        }
      }
      if (f > 0 && f < 1) {
        double d = s->len * body_ratio * species_profile(s->species, f);
        double base = spine - d;
        double belly = spine + d;
        double start = s->species == 6 ? 0.30 : s->species == 7 ? 0.34 : s->species == 4 ? 0.34 : s->species == 3 ? 0.30 :
                       s->species == 2 ? 0.40 : s->species == 5 ? 0.24 : 0.36;
        double end = s->species == 6 ? 0.52 : s->species == 7 ? 0.56 : s->species == 4 ? 0.54 : s->species == 3 ? 0.52 :
                     s->species == 2 ? 0.52 : s->species == 5 ? 0.82 : 0.62;
        if (f > start && f < end) {
          double q = (f - start) / (end - start);
          double triangle = q < 0.43 ? q / 0.43 : (1.0 - q) / 0.57;
          // The great white's dorsal: near-vertical leading edge, apex at
          // ~40%, then a long concave sweep back to a free rear tip.
          double white_dorsal = q < 0.38 ? pow(q / 0.38, 0.62) :
                                pow(fmax(0.0, (1.0 - q) / 0.62), 1.35);
          double shape = s->species == 6 ? white_dorsal :
                         is_shark(s->species) || s->species == 3 || s->species == 2 ?
                         fmax(0.0, triangle) : pow(sin(q * SCENE_PI), 0.70);
          double height_ratio = s->species == 6 ? 0.150 : s->species == 7 ? 0.090 : s->species == 4 ? 0.110 : s->species == 3 ? 0.080 :
                                s->species == 2 ? 0.052 : s->species == 5 ? 0.048 : 0.034;
          double height = s->len * height_ratio * shape * (1.05 - q * 0.28);
          if (oy < base && oy > base - height) {
            cover = is_shark(s->species) ? 0.88 : 0.58;
            species_colour(s->species, s->shade * 0.79, &fr, &fg, &fb);
          }
        }
        double second_start = is_shark(s->species) ? 0.69 : s->species == 3 || s->species == 2 ? 0.70 : 0.76;
        double second_end = second_start + (s->species == 5 ? 0.0 : 0.12);
        if (f > second_start && f < second_end) {
          double q = (f - second_start) / (second_end - second_start);
          double height = s->len * (is_shark(s->species) ? 0.047 : 0.034) *
                          (q < 0.45 ? q / 0.45 : (1.0 - q) / 0.55);
          if (oy < base && oy > base - height) {
            cover = 0.66;
            species_colour(s->species, s->shade * (s->species == 3 ? 1.25 : 0.82), &fr, &fg, &fb);
            if (s->species == 3) { fr = 151 * s->shade; fg = 142 * s->shade; fb = 72 * s->shade; }
          }
        }
        if (s->species == 3 && f > 0.79 && f < 0.96) {
          double cell = fmod((f - 0.79) / 0.17 * 5.0, 1.0);
          double height = s->len * 0.021 * (1.0 - cell);
          if ((oy < base && oy > base - height) || (oy > belly && oy < belly + height)) {
            cover = 0.82; fr = 166 * s->shade; fg = 151 * s->shade; fb = 69 * s->shade;
          }
        }
        if (!is_shark(s->species) && s->species != 3 && f > 0.69 && f < 0.84) {
          double q = (f - 0.69) / 0.15;
          double height = s->len * 0.030 * sin(q * SCENE_PI);
          if (oy > belly && oy < belly + height) {
            cover = 0.52;
            species_colour(s->species, s->shade * 0.80, &fr, &fg, &fb);
          }
        }
      }
      if (cover > 0) blend(p, x, y, fr, fg, fb, cover * s->alpha);
      if (f <= 0 || f >= 1) continue;
      double depth = s->len * body_ratio * species_profile(s->species, f);
      double ny = (oy - spine) / depth;
      double body = 1.0 - smooth(0.965, 1.025, fabs(ny));
      if (body <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double diffuse = 0.66 + nz * 0.27 - ny * 0.13;
      double r, g, b;
      species_colour(s->species, s->shade, &r, &g, &b);
      if (ny < -0.35) {
        double dorsal = s->species == 3 || is_shark(s->species) ? 0.56 : 0.70;
        r *= dorsal; g *= s->species == 3 || is_shark(s->species) ? 0.68 : 0.77; b *= 0.79;
      }
      if (ny > 0.40) {
        double belly = s->species == 6 ? 62 : is_shark(s->species) ? 48 : s->species == 3 ? 28 : 18;
        r += belly; g += belly; b += belly * 0.72;
      }
      // The great white's countershading: a clean wavy boundary between the
      // steel-grey back and the white belly, running just below the midline.
      if (s->species == 6) {
        double boundary = 0.18 + 0.05 * sin(f * 19.0 + s->id);
        double white_side = smooth(boundary - 0.06, boundary + 0.06, ny);
        double grey_r = r, grey_g = g, grey_b = b;
        double wr2 = 208 * s->shade * (0.82 + nz * 0.18), wg2 = 212 * s->shade * (0.82 + nz * 0.18),
               wb2 = 210 * s->shade * (0.82 + nz * 0.18);
        r = grey_r + (wr2 - grey_r) * white_side;
        g = grey_g + (wg2 - grey_g) * white_side;
        b = grey_b + (wb2 - grey_b) * white_side;
      }
      double spec = pow(fmax(0.0, nz * 0.94 - ny * 0.30), 22.0) *
                    exp(-pow((f - 0.34) / 0.26, 2.0)) * 48.0;
      double grain = (rnd(x, y, 100 + s->id) - 0.5) * 5.0;
      r = r * diffuse + spec + grain; g = g * diffuse + spec + grain; b = b * diffuse + spec + grain;
      // Irregular upper-flank spots in a hashed scale-space grid.
      double sx = f * 35.0, sy = ny * 8.0;
      int ix = (int)floor(sx), iy = (int)floor(sy);
      double spot = rnd(ix, iy, 111 + s->id);
      if ((s->species == 0 || s->species == 5) && ny < 0.35 && spot > 0.78) {
        double px = ix + 0.25 + rnd(ix, iy, 112) * 0.5;
        double py = iy + 0.25 + rnd(ix, iy, 113) * 0.5;
        double ds = (sx - px) * (sx - px) + (sy - py) * (sy - py);
        double sr = 0.025 + rnd(ix, iy, 114) * 0.055;
        double mark = (1.0 - smooth(sr * 0.55, sr, ds)) * 0.55;
        r *= 1.0 - mark * 0.55; g *= 1.0 - mark * 0.52; b *= 1.0 - mark * 0.50;
      }
      if (s->species == 2) {
        double bars = pow(0.5 + 0.5 * sin(f * 92.0 + ny * 0.8), 12.0) * smooth(0.28, 0.42, f);
        r *= 1.0 - bars * 0.25; g *= 1.0 - bars * 0.23; b *= 1.0 - bars * 0.22;
      } else if (s->species == 7) {
        // Tiger shark: dark vertical bars and saddle blotches, strongest on
        // the upper flank, fading toward the belly (they fade with age too).
        double bars = pow(0.5 + 0.5 * sin(f * 46.0 + ny * 1.6), 6.0) *
                      (1.0 - smooth(0.1, 0.75, ny)) * smooth(0.10, 0.22, f);
        double saddle = pow(0.5 + 0.5 * sin(f * 23.0 + 1.7), 8.0) *
                        (1.0 - smooth(-0.6, 0.1, ny)) * 0.5;
        double mark = fmin(0.55, bars * 0.34 + saddle * 0.22);
        r *= 1.0 - mark; g *= 1.0 - mark * 0.97; b *= 1.0 - mark * 0.92;
      } else if (s->species == 5) {
        double markings = pow(0.5 + 0.5 * sin(f * (31.0 + s->id % 5 * 4.0) + ny * 2.0), 10.0);
        r += markings * 13; g += markings * 9; b += markings * 5;
      }
      // Fine cycloid scale edges, subordinate to the volume lighting.
      double scales = is_shark(s->species) ? 0 :
                      sin(f * 420.0 + floor(ny * 14.0) * 0.7) * sin(ny * 88.0);
      r += scales * 2.2; g += scales * 2.4; b += scales * 2.3;
      // Operculum and closed mouth.
      double gill = exp(-pow((f - (0.205 + ny * ny * 0.012)) / 0.0045, 2.0)) *
                    (1.0 - smooth(0.68, 0.85, fabs(ny))) * 0.34;
      if (is_shark(s->species)) {
        gill = 0;
        for (int slit = 0; slit < 5; slit++)
          gill += exp(-pow((f - (0.19 + slit * 0.018 + ny * ny * 0.006)) / 0.0035, 2.0)) *
                  (1.0 - smooth(0.62, 0.82, fabs(ny))) * 0.28;
      }
      r *= 1.0 - gill; g *= 1.0 - gill; b *= 1.0 - gill;
      if (s->species == 2 && f < 0.19) {
        double jaw_line = 0.08 + (0.19 - f) * 0.60;
        double mouth = exp(-pow((ny - jaw_line) / 0.030, 2.0)) * smooth(0.19, 0.025, f) * 0.66;
        r *= 1.0 - mouth; g *= 1.0 - mouth; b *= 1.0 - mouth;
      } else if (is_shark(s->species) && f > 0.055 && f < 0.17 && ny > 0.20) {
        double mouth = exp(-pow((ny - (0.43 + sin((f - 0.055) / 0.115 * SCENE_PI) * 0.16)) / 0.035, 2.0)) * 0.54;
        r *= 1.0 - mouth; g *= 1.0 - mouth; b *= 1.0 - mouth;
      } else if (s->species != 2 && s->species != 4 && f < 0.085) {
        double mouth = exp(-pow((ny - 0.10) / 0.035, 2.0)) * smooth(0.085, 0.03, f) * 0.42;
        r *= 1.0 - mouth; g *= 1.0 - mouth; b *= 1.0 - mouth;
      }
      blend(p, x, y, r, g, b, body * s->alpha);
      // Species-specific eye placement follows the snout and cranium.
      double eye_f = s->species == 2 ? 0.072 : s->species == 6 ? 0.100 : is_shark(s->species) ? 0.115 : 0.105;
      double eye_depth = s->len * body_ratio * species_profile(s->species, eye_f);
      double ex = s->len * (0.44 - 0.80 * eye_f);
      double ey = sin(s->beat - eye_f * 3.4) * s->len * 0.020 * pow(eye_f, 2.4) - eye_depth * 0.43;
      double eye_radius = s->species == 6 ? 0.011 : is_shark(s->species) || s->species == 2 ? 0.014 : 0.017;
      double ed = sqrt((ox - ex) * (ox - ex) + (oy - ey) * (oy - ey)) / s->len;
      if (ed < eye_radius) {
        double pupil = 1.0 - smooth(eye_radius * 0.47, eye_radius * 0.60, ed);
        double iris = 1.0 - smooth(eye_radius * 0.76, eye_radius * 0.94, ed);
        blend(p, x, y, 115, 121, 96, iris * body * s->alpha);
        blend(p, x, y, 7, 12, 13, pupil * body * s->alpha);
        double glint = 1.0 - smooth(0.001, 0.003,
                         sqrt((ox - ex + s->len * 0.004) * (ox - ex + s->len * 0.004) +
                              (oy - ey + s->len * 0.004) * (oy - ey + s->len * 0.004)) / s->len);
        blend(p, x, y, 218, 230, 215, glint * body * s->alpha * 0.78);
      }
      // Broad swept shark pectorals; smaller flexible fins on bony fish.
      double pox = s->len * (is_shark(s->species) ? 0.19 : 0.208), poy = spine + depth * 0.25;
      double fin_length = s->species == 6 ? 0.24 : s->species == 4 ? 0.26 : s->species == 7 ? 0.22 : s->species == 2 ? 0.10 : 0.13;
      double q = (pox - ox) / (s->len * fin_length);
      if (q > 0 && q < 1) {
        double centre = poy + q * s->len * (is_shark(s->species) ? 0.115 : 0.055) +
                        sin(s->beat * 0.48 + s->id) * s->len * 0.005;
        double width = s->len * (s->species == 6 ? 0.046 * (1.0 - q) * sqrt(sin(q * SCENE_PI)) : s->species == 4 ? 0.030 * (1.0 - q) * sqrt(sin(q * SCENE_PI)) : s->species == 7 ? 0.042 * (1.0 - q) * sqrt(sin(q * SCENE_PI)) :
                                   0.015 * sin(q * SCENE_PI));
        double fin = (1.0 - smooth(width * 0.8, width + 0.8, fabs(oy - centre))) *
                     (is_shark(s->species) ? 0.76 : 0.44);
        double fr, fg, fb;
        species_colour(s->species, s->shade * 0.84, &fr, &fg, &fb);
        blend(p, x, y, fr, fg, fb, fin * s->alpha);
      }
    }
  }
}

static double jet(double t, int id, double *distance) {
  double period = 2.4 + rnd(id, 0, 241) * 1.2;
  double clock = t / period + rnd(id, 0, 242);
  double ph = clock - floor(clock);
  double squeeze = smooth(0.10, 0.22, ph) * (1.0 - smooth(0.22, 0.34, ph));
  double e = 0;
  if (ph > 0.10) {
    double q = fmin(1.0, (ph - 0.10) / 0.12);
    e += 0.12 * (q * q * q - q * q * q * q * 0.5);
  }
  if (ph > 0.22) {
    double q = fmin(1.0, (ph - 0.22) / 0.12);
    e += 0.12 * (q - (q * q * q - q * q * q * q * 0.5));
  }
  *distance = 0.13 * period * (floor(clock) * 0.67 + ph * 0.55 + e);
  return squeeze;
}

typedef struct { double x, y; } Point;

static void draw_limb(PhotoCtx *p, double x, double y, double size, double dir, double pitch,
                      double jetv, double flash, double alpha, int id, int arm, bool tentacle) {
  double cp = cos(pitch), sp = sin(pitch);
  double lane = tentacle ? (arm ? 0.42 : -0.42) : (arm - 3.5) / 3.5;
  double phase = p->t * (tentacle ? 1.25 : 1.7) + id * 0.7 + arm * 0.83;
  double gather = 1.0 - jetv * (tentacle ? 0.80 : 0.72);
  double length = tentacle ? 0.72 : 0.42 + 0.07 * sin(arm * 1.9 + 0.4);
  double rx = -size * 0.18, ry = lane * size * (tentacle ? 0.022 : 0.030);
  double ex = -size * (length + jetv * 0.07);
  double ey = lane * size * (tentacle ? 0.13 : 0.19) * gather * (1.0 + flash * 0.55) +
              sin(phase) * size * (tentacle ? 0.025 : 0.020) * (1.0 - jetv * 0.75);
  double c1x = -size * (tentacle ? 0.35 : 0.28);
  double c1y = ry + lane * size * 0.055 * gather + sin(phase - 0.8) * size * 0.018;
  double c2x = -size * length * 0.78;
  double c2y = ey * 0.62 - sin(phase - 1.5) * size * 0.025 * (1.0 - jetv * 0.65);
  Point pt[17];
  double minx = 1e9, maxx = -1e9, miny = 1e9, maxy = -1e9;
  for (int i = 0; i <= 16; i++) {
    double f = i / 16.0, q = 1 - f;
    double ox = q*q*q*rx + 3*q*q*f*c1x + 3*q*f*f*c2x + f*f*f*ex;
    double oy = q*q*q*ry + 3*q*q*f*c1y + 3*q*f*f*c2y + f*f*f*ey;
    pt[i] = {x + dir * ox * cp - oy * sp, y + dir * ox * sp + oy * cp};
    minx = fmin(minx, pt[i].x); maxx = fmax(maxx, pt[i].x);
    miny = fmin(miny, pt[i].y); maxy = fmax(maxy, pt[i].y);
  }
  double pad = size * 0.025 + 2;
  for (int py = (int)(miny - pad); py <= (int)(maxy + pad); py++) {
    for (int px = (int)(minx - pad); px <= (int)(maxx + pad); px++) {
      double best = 1e9; int seg = 0;
      for (int i = 0; i < 16; i++) {
        double vx = pt[i + 1].x - pt[i].x, vy = pt[i + 1].y - pt[i].y;
        double q = clamp01(((px - pt[i].x) * vx + (py - pt[i].y) * vy) / (vx * vx + vy * vy + 1e-9));
        double dx = px - (pt[i].x + vx * q), dy = py - (pt[i].y + vy * q);
        double d = dx * dx + dy * dy;
        if (d < best) { best = d; seg = i; }
      }
      double f = seg / 16.0;
      double width = size * (tentacle ? 0.0055 : 0.0125) * (1.0 - f * 0.88);
      if (tentacle) width += size * 0.010 * exp(-pow((f - 0.84) / 0.11, 2.0));
      double cover = 1.0 - smooth(width * 0.75, width + 0.8, sqrt(best));
      if (cover <= 0) continue;
      double light = 0.77 + 0.23 * (1.0 - f);
      double sucker = (!tentacle && arm % 3 == 1 && seg % 2 == 0) ? 0.14 : 0;
      blend(p, px, py, (139 + flash * 65 + sucker * 80) * light,
            (102 + flash * 70 + sucker * 55) * light,
            (98 + flash * 67 + sucker * 45) * light, cover * alpha * 0.95);
    }
  }
}

static void draw_squid(PhotoCtx *p, double x, double y, double size, double dir, double pitch,
                       double jetv, double flash, double alpha, int id) {
  for (int arm = 0; arm < 8; arm++)
    draw_limb(p, x, y, size, dir, pitch, jetv, flash, alpha, id, arm, false);
  for (int arm = 0; arm < 2; arm++)
    draw_limb(p, x, y, size, dir, pitch, jetv, flash, alpha * 0.88, id, arm, true);
  double cp = cos(pitch), sp = sin(pitch);
  int x0 = (int)(x - size * 0.32), x1 = (int)(x + size * 0.60);
  int y0 = (int)(y - size * 0.25), y1 = (int)(y + size * 0.25);
  for (int py = y0; py <= y1; py++) {
    for (int px = x0; px <= x1; px++) {
      double dx = px - x, dy = py - y;
      double ox = dir * dx * cp + dy * sp, oy = -dir * dx * sp + dy * cp;
      double f = (ox / size + 0.095) / 0.575;
      // Broad, undulating lateral fins fold during the jet.
      if (f > 0.13 && f < 1.0) {
        double q = clamp01((f - 0.13) / 0.87), envelope = pow(sin(q * SCENE_PI), 0.72);
        for (int side = -1; side <= 1; side += 2) {
          double base = side * size * (0.022 + envelope * 0.042) * (1.0 - jetv * 0.12);
          double wave = sin(p->t * 3.5 - q * 5.4 + id * 1.3) * size * 0.017 * (1.0 - jetv * 0.72);
          double outer = base + side * size * 0.072 * envelope * (1.0 - jetv * 0.58) + wave * envelope;
          double lo = fmin(base, outer), hi = fmax(base, outer);
          if (oy > lo && oy < hi) {
            double edge = fmin(fabs(oy - lo), fabs(oy - hi));
            blend(p, px, py, 135 + flash * 60, 94 + flash * 70, 99 + flash * 62,
                  smooth(0, 1.2, edge) * alpha * 0.58);
          }
        }
      }
      if (f < 0 || f > 1) continue;
      double profile = pow(sin(f * SCENE_PI), 0.58) * (1.08 - f * 0.38);
      double radius = size * 0.098 * profile * (1.0 - jetv * 0.16);
      double ny = oy / (radius + 1e-9);
      double body = 1.0 - smooth(0.96, 1.025, fabs(ny));
      if (body <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double diffuse = 0.67 + nz * 0.28 - ny * 0.11;
      double sheen = pow(fmax(0.0, nz * 0.95 - ny * 0.25), 18.0) * 24.0;
      double r = (125 + flash * 85) * diffuse + sheen;
      double g = (105 + flash * 70) * diffuse + sheen * 0.85;
      double b = (99 + flash * 73) * diffuse + sheen * 0.88;
      double cells = noise(f * 58.0, ny * 10.0, 260 + id);
      double chroma = smooth(0.56, 0.78, cells) * 0.30;
      r *= 1.0 - chroma * 0.43; g *= 1.0 - chroma * 0.68; b *= 1.0 - chroma * 0.65;
      blend(p, px, py, r, g, b, body * alpha * 0.98);
    }
  }
  // Rounded head, horizontal-pupilled eyes and the siphon.
  int hx0 = (int)(x - size * 0.30), hx1 = (int)(x + size * 0.02);
  int hy0 = (int)(y - size * 0.14), hy1 = (int)(y + size * 0.14);
  for (int py = hy0; py <= hy1; py++) {
    for (int px = hx0; px <= hx1; px++) {
      double dx = px - x, dy = py - y;
      double ox = dir * dx * cp + dy * sp, oy = -dir * dx * sp + dy * cp;
      double nx = (ox + size * 0.135) / (size * 0.088), ny = oy / (size * 0.074);
      double d = nx * nx + ny * ny;
      double head = 1.0 - smooth(0.90, 1.03, d);
      if (head > 0) {
        double nz = sqrt(fmax(0.0, 1.0 - d));
        blend(p, px, py, (140 + flash * 65) * (0.72 + nz * 0.25),
              (101 + flash * 72) * (0.72 + nz * 0.25),
              (99 + flash * 67) * (0.72 + nz * 0.25), head * alpha);
      }
      double ex = -size * 0.165, ey = -size * 0.018;
      double ed = sqrt((ox - ex) * (ox - ex) + pow((oy - ey) * 1.08, 2.0)) / size;
      if (ed < 0.036) {
        blend(p, px, py, 79 + flash * 50, 66 + flash * 50, 62 + flash * 50,
              (1.0 - smooth(0.030, 0.036, ed)) * alpha);
        blend(p, px, py, 116 + flash * 55, 113 + flash * 50, 88 + flash * 55,
              (1.0 - smooth(0.022, 0.027, ed)) * alpha);
        double pupil = sqrt(pow((ox - ex) / 0.019, 2.0) + pow((oy - ey) / 0.009, 2.0)) / size;
        blend(p, px, py, 7, 11, 13, (1.0 - smooth(0.85, 1.05, pupil)) * alpha);
        double glint = sqrt((ox - ex - size * 0.012) * (ox - ex - size * 0.012) +
                            (oy - ey + size * 0.012) * (oy - ey + size * 0.012)) / size;
        blend(p, px, py, 220, 231, 218, (1.0 - smooth(0.003, 0.006, glint)) * alpha * 0.8);
      }
    }
  }
}

static void particles(PhotoCtx *p, bool reef);

static void open_water(PhotoCtx *p, int palette) {
  // Seeded diagonal rays (salts 1910-1914): slant, spacing and phase vary
  // per run so the open-water scenes don't all share one fixed beam fan.
  // A slow amplitude wave gates the comb so shafts are irregular, not even.
  double slant = 0.18 + rnd(0, 0, 1910) * 0.20;       // 0.18..0.38
  double space = 80.0 + rnd(1, 0, 1911) * 34.0;       // 80..114 px
  double phase = p->t * 0.04 + rnd(2, 0, 1912) * 6.0;
  double inv_space = 1.0 / (space * p->u);
  double mod_k = 1.0 / (space * p->u * (2.3 + rnd(3, 0, 1913) * 2.4));
  double mod_ph = rnd(4, 0, 1914) * 6.0;
  for (int y = 0; y < p->h; y++) {
    double d = y / (double)p->h;
    double ray_y = y * slant * inv_space + phase;
    double mod_y = y * slant * mod_k + p->t * 0.05 + mod_ph;
    for (int x = 0; x < p->w; x++) {
      double n = noise(x / (150.0 * p->u), y / (120.0 * p->u), 700 + palette) - 0.5;
      double ray = pow(fmax(0.0, sin(x * inv_space + ray_y)), 20.0);
      ray *= 0.35 + 0.65 * fmax(0.0, sin(x * mod_k + mod_y));
      double r, g, b;
      if (palette == 1) { r = 17 + n * 8; g = 55 - d * 20 + n * 12; b = 83 - d * 24 + n * 16; }
      else if (palette == 2) { r = 4 + n * 4; g = 10 - d * 5 + n * 6; b = 18 - d * 7 + n * 8; }
      else { r = 16 - d * 8 + n * 7; g = 54 - d * 27 + n * 12; b = 57 - d * 25 + n * 14; }
      Uint8 *q = p->px + y * p->pitch + x * 4;
      q[0] = (Uint8)fmax(0, fmin(255, r + ray * 3));
      q[1] = (Uint8)fmax(0, fmin(255, g + ray * 7));
      q[2] = (Uint8)fmax(0, fmin(255, b + ray * 9)); q[3] = 255;
    }
  }
}

static void shade_water(PhotoCtx *p, double factor) {
  for (int y = 0; y < p->h; y++) {
    Uint8 *q = p->px + y * p->pitch;
    for (int x = 0; x < p->w; x++) {
      q[0] = (Uint8)(q[0] * factor); q[1] = (Uint8)(q[1] * factor);
      q[2] = (Uint8)(q[2] * factor); q += 4;
    }
  }
}

static void stroke(PhotoCtx *p, double x0, double y0, double x1, double y1, double width,
                   double r, double g, double b, double a) {
  double vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy + 1e-9;
  int minx = (int)(fmin(x0, x1) - width - 1), maxx = (int)(fmax(x0, x1) + width + 1);
  int miny = (int)(fmin(y0, y1) - width - 1), maxy = (int)(fmax(y0, y1) + width + 1);
  for (int y = miny; y <= maxy; y++) {
    for (int x = minx; x <= maxx; x++) {
      double q = clamp01(((x - x0) * vx + (y - y0) * vy) / len2);
      double dx = x - (x0 + vx * q), dy = y - (y0 + vy * q);
      double d = sqrt(dx * dx + dy * dy);
      double cover = 1.0 - smooth(width * 0.72, width + 0.8, d);
      if (cover > 0) blend(p, x, y, r, g, b, cover * a);
    }
  }
}

static void ellipse_material(PhotoCtx *p, double cx, double cy, double rx, double ry,
                             double r, double g, double b, double a, int salt) {
  for (int y = (int)(cy - ry - 1); y <= (int)(cy + ry + 1); y++) {
    for (int x = (int)(cx - rx - 1); x <= (int)(cx + rx + 1); x++) {
      double nx = (x - cx) / rx, ny = (y - cy) / ry, d = nx * nx + ny * ny;
      double cover = 1.0 - smooth(0.91, 1.04, d);
      if (cover <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - d));
      double grain = (noise(x / (3.0 * p->u), y / (3.0 * p->u), salt) - 0.5) * 0.18;
      double light = 0.66 + nz * 0.26 - ny * 0.10 + grain;
      blend(p, x, y, r * light, g * light, b * light, cover * a);
    }
  }
}

// Broad, flexible blades for the kelp-forest scene. Each blade is rasterized
// as one surface so overlapping segment coverage cannot leave dark seams.
static void fish_kelp_blade(PhotoCtx *p, double ax, double ay, double len, double side,
                            double rise, double phase, int id, int blade, double alpha) {
  constexpr int N = 20;
  double xs[N + 1], ys[N + 1], left[N + 1], right[N + 1];
  double minx = 1e9, maxx = -1e9, miny = 1e9, maxy = -1e9, pad = 0;
  double half_max = len * (0.052 + rnd(blade, id, 726) * 0.022);
  double turns = 5.0 + rnd(blade, id, 727) * 4.0;
  for (int i = 0; i <= N; i++) {
    double s = i / (double)N;
    double wave = sin(s * 6.4 + phase - p->t * 0.58);
    double ripple = sin(s * 14.2 + phase * 1.7 - p->t * 0.81);
    xs[i] = ax + side * len * (0.82 * s + 0.10 * sin(s * SCENE_PI)) +
            wave * len * 0.105 * s + ripple * len * 0.028 * s;
    ys[i] = ay - len * (rise * s + 0.07 * sin(s * SCENE_PI)) +
            sin(s * 7.2 + phase - p->t * 0.66) * len * 0.048 * s;
    double taper = pow(fmax(0.0, sin(s * SCENE_PI)), 0.62) * (1.0 - s * 0.22);
    double twist = phase * 0.7 + s * turns - p->t * 0.38;
    double projected = 0.42 + 0.58 * fabs(cos(twist));
    double half = half_max * taper * projected;
    left[i] = half * (1.0 + 0.16 * sin(s * 24.0 + phase) + 0.07 * sin(s * 51.0 + id));
    right[i] = half * (1.0 + 0.15 * sin(s * 21.0 + phase + 1.8) + 0.08 * sin(s * 47.0 + blade));
    pad = fmax(pad, fmax(left[i], right[i]));
    minx = fmin(minx, xs[i]); maxx = fmax(maxx, xs[i]);
    miny = fmin(miny, ys[i]); maxy = fmax(maxy, ys[i]);
  }
  int x0 = (int)fmax(0.0, floor(minx - pad - 2.0));
  int x1 = (int)fmin(p->w - 1.0, ceil(maxx + pad + 2.0));
  int y0 = (int)fmax(0.0, floor(miny - pad - 2.0));
  int y1 = (int)fmin(p->h - 1.0, ceil(maxy + pad + 2.0));
  double variant = rnd(blade, id, 728);
  // Per-segment constants hoisted out of the pixel loop (the original
  // recomputed vx/vy/l2 and sqrt(l2) for every segment at every pixel).
  // Each segment's padded box lets a pixel skip segments that cannot be
  // its nearest; the box is padded by the FULL blade half-width plus the
  // soft edge, so a skipped segment could never have won anyway.
  double vx[N], vy[N], l2[N], slen[N];
  double bx0[N], bx1[N], by0[N], by1[N];
  double m = half_max * 2.0 + 2.0;
  for (int i = 0; i < N; i++) {
    vx[i] = xs[i + 1] - xs[i]; vy[i] = ys[i + 1] - ys[i];
    l2[i] = vx[i] * vx[i] + vy[i] * vy[i] + 1e-9;
    slen[i] = sqrt(l2[i]);
    bx0[i] = fmin(xs[i], xs[i + 1]) - m; bx1[i] = fmax(xs[i], xs[i + 1]) + m;
    by0[i] = fmin(ys[i], ys[i + 1]) - m; by1[i] = fmax(ys[i], ys[i + 1]) + m;
  }
  for (int y = y0; y <= y1; y++) {
    // Segments whose padded box spans this row.
    int act[N], nact = 0;
    for (int i = 0; i < N; i++)
      if (y >= by0[i] && y <= by1[i]) act[nact++] = i;
    if (!nact) continue;
    // Row span: only the columns some active segment can reach.
    int rxa = x1 + 1, rxb = x0 - 1;
    for (int a = 0; a < nact; a++) {
      int i = act[a];
      int ia = (int)fmax((double)x0, floor(bx0[i]));
      int ib = (int)fmin((double)x1, ceil(bx1[i]));
      if (ia < rxa) rxa = ia;
      if (ib > rxb) rxb = ib;
    }
    for (int x = rxa; x <= rxb; x++) {
      double best = 1e9, along = 0, signed_side = 0;
      int seg = 0;
      for (int a = 0; a < nact; a++) {
        int i = act[a];
        if (x < bx0[i] || x > bx1[i]) continue;
        double q = clamp01(((x - xs[i]) * vx[i] + (y - ys[i]) * vy[i]) / l2[i]);
        double dx = x - (xs[i] + vx[i] * q), dy = y - (ys[i] + vy[i] * q);
        double d2 = dx * dx + dy * dy;
        if (d2 < best) {
          best = d2; seg = i; along = q;
          signed_side = (dx * -vy[i] + dy * vx[i]) / slen[i];
        }
      }
      if (best >= 1e9) continue;
      double s = (seg + along) / N;
      double wl = left[seg] + (left[seg + 1] - left[seg]) * along;
      double wr = right[seg] + (right[seg + 1] - right[seg]) * along;
      double width = signed_side > 0 ? wl : wr;
      // Cheap reject before any transcendental: beyond the soft edge the
      // coverage is exactly zero.
      if (best > (width + 0.75) * (width + 0.75)) continue;
      double dist = sqrt(best);
      double cover = 1.0 - smooth(width - 0.65, width + 0.75, dist);
      if (cover <= 0) continue;
      double ny = clamp01(fabs(signed_side) / (width + 0.35)) * (signed_side < 0 ? -1 : 1);
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double twist = phase * 0.7 + s * turns - p->t * 0.38;
      double fold = 0.5 + 0.5 * cos(twist + ny * 1.8);
      double corrugation = sin(ny * 7.5 + twist * 0.65 + sin(s * 18.0) * 0.3);
      double light = 0.46 + nz * 0.30 + fold * 0.22 + corrugation * 0.09 - ny * 0.10;
      double edge = smooth(0.68, 1.0, fabs(ny));
      double rib = exp(-ny * ny / 0.035) * (1.0 - edge);
      double grain = (rnd(x, y, 729 + blade) - 0.5) * 3.0;
      double r = (88 + variant * 38) * light + edge * 20 - rib * 7 + grain;
      double g = (83 + variant * 30) * light + edge * 24 - rib * 5 + grain;
      double b = (29 + variant * 18) * light + edge * 10 - rib * 2 + grain * 0.5;
      blend(p, x, y, r, g, b, cover * alpha * 0.90 * (1.0 - edge * 0.48));
    }
  }
}

static void fish_kelp_plant(PhotoCtx *p, double x, double base, double height,
                            int id, double alpha) {
  constexpr int N = 24;
  double sx[N + 1], sy[N + 1];
  double lean = (rnd(id, 0, 731) - 0.5) * height * 0.18;
  for (int i = 0; i <= N; i++) {
    double f = i / (double)N;
    double sway = sin(p->t * 0.34 + id * 1.71 + f * 2.4) * pow(f, 1.65) * height * 0.11;
    double secondary = sin(p->t * 0.53 + id * 0.9 + f * 5.2) * f * f * height * 0.025;
    sx[i] = x + lean * f + sway + secondary;
    sy[i] = base - height * f + sin(f * SCENE_PI) * height * 0.018;
  }
  // The holdfast: kelp anchors to the bed, it doesn't float. A dark contact
  // shadow, a gnarled root knob straddling the sediment line, and short
  // haptera fingers gripping down into it.
  ellipse_material(p, x, base + 2.5 * p->u, 7.0 * p->u, 2.2 * p->u,
                   10, 12, 10, alpha * 0.5, 741 + id);
  for (int h = 0; h < 5; h++) {
    double ha = (h / 4.0 - 0.5) * 2.0;
    double hx = x + ha * 5.5 * p->u;
    double hy = base + (1.0 + rnd(h, id, 742) * 2.5) * p->u;
    stroke(p, x + ha * 1.5 * p->u, base - 1.0 * p->u, hx, hy,
           (0.9 + rnd(h, id, 743) * 0.5) * p->u, 52, 58, 30, alpha * 0.9);
  }
  ellipse_material(p, x, base - 0.5 * p->u, 3.4 * p->u, 2.4 * p->u,
                   58, 64, 32, alpha * 0.95, 744 + id);
  for (int i = 1; i <= N; i++) {
    double f = i / (double)N;
    // The stipe: a sturdy stalk sized from the plant HEIGHT (not the tiny
    // geometry unit), so it reads as a kelp stem ~half a blade wide at the
    // base, tapering toward the tip. Owner: "thicken the stalks".
    stroke(p, sx[i - 1], sy[i - 1], sx[i], sy[i],
           height * (0.005 + (1.0 - f) * 0.008),
           67 + id % 3 * 4, 77 + id % 3 * 5, 35, alpha * 0.92);
  }
  for (int j = 0; j < 9; j++) {
    double f = 0.16 + j * 0.083 + (rnd(j, id, 732) - 0.5) * 0.042;
    int node = (int)fmin(N - 1.0, fmax(0.0, floor(f * N)));
    double q = clamp01(f * N - node);
    double ax = sx[node] + (sx[node + 1] - sx[node]) * q;
    double ay = sy[node] + (sy[node + 1] - sy[node]) * q;
    double side = (j & 1) ? 1.0 : -1.0;
    if (rnd(j, id, 733) > 0.82) side = -side;
    double len = height * (0.28 + rnd(j, id, 734) * 0.22) * (1.08 - f * 0.30);
    double petiole = (3.0 + rnd(j, id, 735) * 3.0) * p->u;
    double bx = ax + side * petiole, by = ay - (1.0 + rnd(j, id, 736) * 2.0) * p->u;
    stroke(p, ax, ay, bx, by, 0.65 * p->u, 81, 86, 37, alpha * 0.90);
    fish_kelp_blade(p, bx, by, len, side, 0.10 + rnd(j, id, 737) * 0.50,
                    id * 1.37 + j * 2.17, id, j, alpha);
    double bladder = (1.25 + rnd(j, id, 738) * 0.45) * p->u;
    ellipse_material(p, bx, by, bladder, bladder * 1.65,
                     104, 101, 43, alpha * 0.96, 739 + j);
    ellipse_material(p, bx - bladder * 0.25, by - bladder * 0.50,
                     bladder * 0.30, bladder * 0.45, 164, 149, 75, alpha * 0.28, 740 + j);
  }
}

static void coral_dome(PhotoCtx *p, double x, double y, double radius, int id, double alpha) {
  ellipse_material(p, x, y, radius, radius * 0.62, 111, 103, 77, alpha, 730 + id);
  for (int groove = 0; groove < 9; groove++) {
    double gx = x + (groove - 4) * radius * 0.18;
    double gy = y - radius * 0.18 + sin(groove * 1.7) * radius * 0.12;
    stroke(p, gx, gy, gx + sin(groove) * radius * 0.10, gy + radius * 0.32,
           0.7 * p->u, 53, 59, 46, alpha * 0.42);
  }
}

static void moray(PhotoCtx *p, double x, double y, double len, double emerge, double strike) {
  constexpr int N = 24;
  double xs[N + 1], ys[N + 1], widths[N + 1];
  double head_x = x + len * (0.20 + emerge * 0.67);
  double head_y = y - len * 0.065 - strike * len * 0.10 + sin(p->t * 0.42) * len * 0.012 * emerge;
  for (int i = 0; i <= N; i++) {
    double f = i / (double)N;
    xs[i] = x + (head_x - x) * f;
    ys[i] = y + (head_y - y) * f +
            sin(f * 4.8 - p->t * 0.72) * len * 0.045 * sin(f * SCENE_PI) +
            sin(f * 9.0 - p->t * 0.35) * len * 0.012 * sin(f * SCENE_PI);
    widths[i] = len * (0.027 + 0.048 * pow(1.0 - f, 0.75));
  }
  for (int i = 1; i <= N; i++) {
    double mottling = rnd(i, 0, 740) * 12;
    stroke(p, xs[i - 1], ys[i - 1], xs[i], ys[i], widths[i],
           88 + emerge * 20 + mottling, 99 + emerge * 19 + mottling, 58 + mottling * 0.45, 0.97);
    stroke(p, xs[i - 1], ys[i - 1] - widths[i - 1] * 1.10,
           xs[i], ys[i] - widths[i] * 1.10, len * 0.009,
           91 + emerge * 15, 94 + emerge * 14, 55, 0.42);
    if ((i & 1) == 0 && i < N - 2) {
      ellipse_material(p, xs[i], ys[i] - widths[i] * 0.18,
                       widths[i] * 0.52, widths[i] * 0.30,
                       43, 52, 31, 0.24, 745 + i);
    }
  }
  // A moray's narrow cranium and elongated jaws, not a rounded puppet head.
  ellipse_material(p, head_x, head_y, len * 0.105, len * 0.059,
                   105 + strike * 17, 113 + strike * 16, 67, 0.98, 742);
  ellipse_material(p, head_x + len * 0.058, head_y + len * 0.003,
                   len * 0.058, len * 0.031, 96 + strike * 16, 101 + strike * 15, 58, 0.96, 743);
  stroke(p, head_x - len * 0.015, head_y + len * (0.018 + strike * 0.020),
         head_x + len * 0.105, head_y + len * (0.012 + strike * 0.032),
         len * 0.0035, 22, 25, 17, 0.80);
  stroke(p, head_x + len * 0.008, head_y + len * (0.029 + strike * 0.030),
         head_x + len * 0.094, head_y + len * (0.022 + strike * 0.039),
         len * 0.006, 78 + strike * 16, 84 + strike * 14, 48, 0.88);
  ellipse_material(p, head_x + len * 0.027, head_y - len * 0.020,
                   len * 0.0075, len * 0.0075, 151, 145, 86, 0.96, 744);
  ellipse_material(p, head_x + len * 0.029, head_y - len * 0.020,
                   len * 0.0038, len * 0.0045, 4, 7, 5, 1.0, 745);
  ellipse_material(p, head_x + len * 0.085, head_y - len * 0.006,
                   len * 0.0030, len * 0.0022, 25, 29, 19, 0.72, 746);
}

static void kelp_scene(PhotoCtx *p) {
  water_and_bed(p, false);
  for (int i = 0; i < 9; i++)
    fish_kelp_plant(p, p->w * (0.04 + i * 0.115), p->h * 0.92,
                    p->h * (0.45 + rnd(i, 0, 750) * 0.35), i, 0.48);
  double shadow = smooth(0.42, 0.48, fmod(p->t / 32.0, 1.0)) *
                  (1.0 - smooth(0.54, 0.62, fmod(p->t / 32.0, 1.0)));
  double mt = p->t - shadow * 0.18;
  for (int i = 0; i < 34; i++) {
    double lane = i % 2;
    Salmon fish = {p->w * (0.08 + rnd(i, 0, 751) * 0.84) + sin(mt * 0.35 + i) * 16 * p->u,
                   p->h * (lane ? 0.57 : 0.27) + sin(mt * 0.48 + i * 1.3) * 14 * p->u,
                   (13 + rnd(i, 0, 752) * 19) * p->u, (double)(i % 3 ? -1 : 1),
                   sin(mt * 0.3 + i) * 0.04, mt * 3.0 + i, lane ? 0.62 : 0.86,
                   lane ? 0.46 : 0.70, 750 + i, 1};
    draw_salmon(p, &fish);
  }
  Salmon bass = {p->w * 0.44 + sin(mt * 0.24) * 50 * p->u, p->h * 0.41,
                 132 * p->u, -1, sin(mt * 0.32) * 0.04, mt * 2.7, 0.86, 0.94, 760, 0};
  draw_salmon(p, &bass);
  for (int i = 0; i < 2; i++) {
    Salmon rock = {p->w * (0.23 + i * 0.52), p->h * (0.74 + i * 0.05), 63 * p->u,
                   (double)(i ? 1 : -1), 0, mt * 1.9 + i, 0.62, 0.74, 761 + i, 5};
    draw_salmon(p, &rock);
  }
  for (int i = 0; i < 6; i++)
    fish_kelp_plant(p, p->w * (0.02 + i * 0.19), p->h * 1.02,
                    p->h * (0.40 + rnd(i, 0, 762) * 0.28), 20 + i, 0.82);
  particles(p, false);
}

static void sardine_scene(PhotoCtx *p) {
  open_water(p, 1);
  double predator_phase = fmod(p->t / 30.0, 1.0);
  double tx = p->w * (-0.20 + predator_phase * 1.40), ty = p->h * 0.67;
  for (int i = 0; i < 170; i++) {
    double radius = 0.08 + rnd(i, 0, 770) * 0.25;
    double speed = 0.16 + (0.33 - radius) * 0.35;
    double angle = p->t * speed + i * 2.399963 + rnd(i, 0, 771);
    double fx = p->w * 0.49 + cos(angle) * p->w * radius * 1.35;
    double fy = p->h * 0.43 + sin(angle) * p->h * radius;
    double dx = fx - tx, dy = fy - ty, d = sqrt(dx * dx + dy * dy);
    double fear = 1.0 - smooth(35 * p->u, 120 * p->u, d);
    fx += dx / (d + 1) * fear * 48 * p->u; fy += dy / (d + 1) * fear * 35 * p->u;
    double vx = -sin(angle) * cos(angle) > 0 ? 1 : -1;
    Salmon fish = {fx, fy, (8 + rnd(i, 0, 772) * 10) * p->u, vx,
                   sin(angle) * 0.10, p->t * 4.2 + i, 0.72 + rnd(i, 0, 773) * 0.25,
                   0.70, 770 + i, 1};
    draw_salmon(p, &fish);
  }
  Salmon tuna = {tx, ty, 148 * p->u, 1, -0.025, p->t * 3.8, 0.95, 0.95, 780, 3};
  draw_salmon(p, &tuna);
  particles(p, true);
}

static void barracuda_scene(PhotoCtx *p) {
  water_and_bed(p, true);
  double phase = fmod(p->t / 18.0, 1.0);
  double attack = smooth(0.28, 0.42, phase) * (1.0 - smooth(0.56, 0.76, phase));
  double striker_x = p->w * (0.32 + attack * 0.43);
  for (int i = 0; i < 48; i++) {
    double fx = p->w * (0.58 + rnd(i, 0, 790) * 0.30) + sin(p->t * 0.7 + i) * 4 * p->u;
    double fy = p->h * (0.27 + rnd(i, 0, 791) * 0.28) + sin(p->t * 0.5 + i) * 5 * p->u;
    double dx = fx - striker_x, dy = fy - p->h * 0.42, d = sqrt(dx * dx + dy * dy);
    double fear = 1.0 - smooth(25 * p->u, 105 * p->u, d);
    fx += dx / (d + 1) * fear * 40 * p->u; fy += dy / (d + 1) * fear * 26 * p->u;
    Salmon fry = {fx, fy, (8 + rnd(i, 0, 792) * 8) * p->u, -1, 0,
                  p->t * 4.5 + i, 0.85, 0.67, 790 + i, 1};
    draw_salmon(p, &fry);
  }
  for (int i = 0; i < 4; i++) {
    Salmon cuda = {p->w * (0.18 + i * 0.17), p->h * (0.20 + (i % 2) * 0.12),
                   (83 + i * 8) * p->u, -1, -0.02, p->t * 2.4 + i,
                   0.72 + i * 0.05, 0.78, 800 + i, 2};
    draw_salmon(p, &cuda);
  }
  Salmon striker = {striker_x, p->h * (0.48 - attack * 0.10), 126 * p->u,
                    (double)(attack > 0.55 && phase < 0.68 ? 1 : -1), -attack * 0.08,
                    p->t * 3.2 + attack * 4.0, 0.96, 0.96, 810, 2};
  draw_salmon(p, &striker);
  particles(p, true);
}

// Kept for reference: kind 3 renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void reef_night_scene(PhotoCtx *p) {
  water_and_bed(p, true);
  shade_water(p, 0.48);
  for (int i = 0; i < 7; i++)
    coral_dome(p, p->w * (0.08 + i * 0.14), p->h * (0.76 + (i % 2) * 0.08),
               (22 + rnd(i, 0, 820) * 25) * p->u, i, 0.78);
  for (int i = 0; i < 12; i++) {
    double x = p->w * 0.79, y = p->h * 0.79;
    double ex = x + (rnd(i, 0, 821) - 0.5) * 90 * p->u;
    double ey = y - (25 + rnd(i, 0, 822) * 65) * p->u;
    stroke(p, x, y, ex, ey, 1.6 * p->u, 102, 91, 74, 0.72);
  }
  double phase = fmod(p->t / 36.0, 1.0);
  double emerge = smooth(0.10, 0.30, phase) * (1.0 - smooth(0.72, 0.92, phase));
  double strike = smooth(0.43, 0.47, phase) * (1.0 - smooth(0.50, 0.58, phase));
  moray(p, p->w * 0.15, p->h * 0.72, 145 * p->u, emerge, strike);
  for (int i = 0; i < 8; i++) {
    Salmon cardinal = {p->w * (0.50 + rnd(i, 0, 823) * 0.30) + strike * 22 * p->u,
                       p->h * (0.28 + rnd(i, 0, 824) * 0.26), (17 + rnd(i, 0, 825) * 9) * p->u,
                       -1, 0, p->t * 3.6 + i, 0.74, 0.65, 820 + i, 5};
    draw_salmon(p, &cardinal);
  }
  particles(p, true);
}

static void sand_flat(PhotoCtx *p, double horizon, bool tropical) {
  for (int y = 0; y < p->h; y++) {
    for (int x = 0; x < p->w; x++) {
      double d = y / (double)p->h;
      double n = noise(x / (120.0 * p->u), y / (100.0 * p->u), 840) - 0.5;
      double r = tropical ? 28 + n * 8 : 24 + n * 7;
      double g = tropical ? 111 - d * 35 + n * 12 : 67 - d * 24 + n * 10;
      double b = tropical ? 139 - d * 38 + n * 14 : 62 - d * 21 + n * 10;
      if (y > horizon) {
        double ripple = sin(x / (29.0 * p->u) + sin(y / (47.0 * p->u))) * 0.06;
        double grain = (noise(x / (2.0 * p->u), y / (2.0 * p->u), 841) - 0.5) * 0.16;
        double caustic = pow(fmax(0.0, sin(x / (33.0 * p->u) + p->t * 0.22) *
                                      sin(y / (29.0 * p->u) - p->t * 0.18)), 10.0) * 0.15;
        double light = 0.88 + ripple + grain + caustic;
        r = (tropical ? 178 : 105) * light; g = (tropical ? 174 : 104) * light;
        b = (tropical ? 139 : 77) * light;
      }
      Uint8 *q = p->px + y * p->pitch + x * 4;
      q[0] = (Uint8)fmax(0, fmin(255, r)); q[1] = (Uint8)fmax(0, fmin(255, g));
      q[2] = (Uint8)fmax(0, fmin(255, b)); q[3] = 255;
    }
  }
}

static void jellyfish(PhotoCtx *p, double x, double y, double size, double squeeze,
                      double alpha, int id) {
  double rx = size * (1.0 - squeeze * 0.18), ry = size * (0.55 + squeeze * 0.12);
  for (int yy = (int)(y - ry); yy <= (int)(y + ry * 0.35); yy++) {
    for (int xx = (int)(x - rx); xx <= (int)(x + rx); xx++) {
      double nx = (xx - x) / rx, ny = (yy - y) / ry;
      double d = nx * nx + ny * ny;
      if (d > 1.04 || ny > 0.32) continue;
      double rim = exp(-pow((d - 0.91) / 0.055, 2.0));
      double inner_rim = exp(-pow((d - 0.67) / 0.045, 2.0));
      double angle = atan2(ny + 0.92, nx);
      double canals = pow(fabs(cos(angle * 8.0)), 34.0) * smooth(0.04, 0.28, d) *
                      (1.0 - smooth(0.78, 0.98, d));
      double body = (1.0 - smooth(0.93, 1.04, d)) *
                    (0.18 + rim * 0.72 + inner_rim * 0.11 + canals * 0.10);
      double organs = 0;
      for (int k = 0; k < 4; k++) {
        double a = k * SCENE_PI * 0.5 + 0.4;
        double ox = cos(a) * 0.34, oy = sin(a) * 0.25 - 0.05;
        double radius = sqrt((nx - ox) * (nx - ox) + (ny - oy) * (ny - oy));
        organs += exp(-pow((radius - 0.14) / 0.040, 2.0)) * (0.72 + 0.28 * sin(angle * 3.0 + k));
      }
      double nz = sqrt(fmax(0.0, 1.0 - d));
      blend(p, xx, yy, 165 + organs * 40 + nz * 12, 184 + organs * 13 + nz * 14,
            213 + organs * 18 + nz * 18, (body + organs * 0.20) * alpha);
    }
  }
  // Four folded oral arms trail behind the bell, with frilled margins.
  for (int arm = 0; arm < 4; arm++) {
    double ax = x + (arm - 1.5) * rx * 0.20;
    double ay = y + ry * 0.19;
    double px = ax, py = ay;
    for (int j = 1; j <= 14; j++) {
      double f = j / 14.0;
      double wave = sin(f * 7.0 + p->t * 0.88 + arm * 1.7 + id * 0.1) * size * 0.055 * f;
      double nx = ax + wave + sin(f * 3.2 + arm) * size * 0.025 * f;
      double ny = ay + f * size * (0.55 + arm * 0.025);
      double width = size * 0.018 * (1.0 - f * 0.72);
      stroke(p, px, py, nx, ny, width, 172, 181, 207, alpha * 0.16);
      double frill = sin(f * 38.0 + arm) * width * 1.8;
      stroke(p, px - width, py, nx - width + frill, ny, width * 0.36,
             183, 189, 214, alpha * 0.16);
      stroke(p, px + width, py, nx + width - frill, ny, width * 0.36,
             145, 165, 199, alpha * 0.13);
      px = nx; py = ny;
    }
  }
  // Fine marginal tentacles originate around the bell rim, not in a straight row.
  for (int arm = 0; arm < 28; arm++) {
    double a = arm / 27.0 * SCENE_PI;
    double ax = x + cos(a) * rx * 0.95;
    double ay = y + ry * (0.16 + sin(a) * 0.14);
    double length = size * (0.18 + rnd(arm, id, 855) * 0.34);
    double px = ax, py = ay;
    for (int j = 1; j <= 4; j++) {
      double f = j / 4.0;
      double nx = ax + sin(f * 4.2 + arm * 1.3 + p->t * 0.72) * size * 0.025 * f;
      double ny = ay + length * f;
      stroke(p, px, py, nx, ny, size * 0.0028, 155, 178, 207,
             alpha * (0.25 - f * 0.09));
      px = nx; py = ny;
    }
  }
}

// Kept for reference: kind 4 renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void jelly_scene(PhotoCtx *p) {
  open_water(p, 2);
  for (int i = 0; i < 9; i++) {
    double cycle = fmod(p->t * (0.025 + rnd(i, 0, 850) * 0.015) + rnd(i, 0, 851), 1.0);
    double squeeze = pow(fmax(0.0, sin(p->t * 2.0 + i)), 3.0);
    jellyfish(p, p->w * (0.08 + rnd(i, 0, 852) * 0.84),
              p->h * (1.15 - cycle * 1.35), (20 + rnd(i, 0, 853) * 32) * p->u,
              squeeze, 0.38 + rnd(i, 0, 854) * 0.32, 850 + i);
  }
  double squeeze = pow(fmax(0.0, sin(p->t * 1.7)), 3.0);
  double jx = p->w * 0.46 + sin(p->t * 0.19) * 25 * p->u;
  double jy = p->h * 0.39 - sin(p->t * 0.85) * 12 * p->u;
  jellyfish(p, jx, jy, 93 * p->u, squeeze, 0.88, 870);
  for (int i = 0; i < 3; i++) {
    Salmon jack = {jx + (i - 1) * 23 * p->u + sin(p->t * 0.7 + i) * 4 * p->u,
                   jy + (55 + i * 8) * p->u, 19 * p->u, -1, 0,
                   p->t * 3.4 + i, 0.70, 0.60, 870 + i, 3};
    draw_salmon(p, &jack);
  }
  particles(p, true);
}

static void shark_scene(PhotoCtx *p) {
  open_water(p, 1);
  double phase = fmod(p->t / 38.0, 1.0);
  double x = p->w * (-0.20 + phase * 1.40), y = p->h * 0.38 + sin(p->t * 0.24) * 25 * p->u;
  // A blue shark crosses far below — slender, indigo, long-snouted.
  Salmon far = {p->w * (1.20 - fmod(p->t / 55.0, 1.0) * 1.40), p->h * 0.73,
                128 * p->u, -1, 0.025, p->t * 1.8, 0.46, 0.42, 880, 4};
  draw_salmon(p, &far);
  // A tiger shark patrols the middle distance on a long slow beat, its
  // barred flank catching what light reaches this depth.
  double tiger_phase = fmod(p->t / 71.0 + 0.35, 1.0);
  Salmon tiger = {p->w * (1.25 - tiger_phase * 1.50), p->h * 0.58 + sin(p->t * 0.17) * 14 * p->u,
                  156 * p->u, -1, 0.02, p->t * 1.5 + 2.0, 0.55, 0.55, 885, 7};
  draw_salmon(p, &tiger);
  for (int i = 0; i < 5; i++) {
    Salmon pilot = {x - (40 + i * 18) * p->u + sin(p->t * 0.5 + i) * 8 * p->u,
                    y + (i % 2 ? -36 : 35) * p->u, (13 + i * 2) * p->u, 1, 0,
                    p->t * 3.3 + i, 0.74, 0.62, 881 + i, 1};
    draw_salmon(p, &pilot);
  }
  // The star: a great white. Heavy chest, blunt conical snout, tall
  // triangular dorsal, broad swept pectorals, steel back to white belly.
  Salmon shark = {x, y, 280 * p->u, 1, sin(p->t * 0.24) * 0.035,
                  p->t * 1.7 + sin(p->t * 0.4) * 0.4, 0.98, 0.97, 890, 6};
  draw_salmon(p, &shark);
  double detach = smooth(0.36, 0.42, fmod(p->t / 24.0, 1.0)) *
                  (1.0 - smooth(0.60, 0.70, fmod(p->t / 24.0, 1.0)));
  Salmon remora = {x - 20 * p->u + detach * sin(p->t * 1.2) * 45 * p->u,
                   y + 24 * p->u + detach * 45 * p->u, 31 * p->u, 1, detach * 0.3,
                   p->t * 2.8, 0.58, 0.84, 891, 2};
  draw_salmon(p, &remora);
  particles(p, true);
}

static void anemone(PhotoCtx *p, double x, double y, double size, int id) {
  ellipse_material(p, x, y, size * 0.55, size * 0.24, 112, 91, 79, 0.88, 900 + id);
  for (int i = 0; i < 18; i++) {
    double a = i / 18.0 * SCENE_TAU;
    double sx = x + cos(a) * size * 0.30, sy = y + sin(a) * size * 0.12;
    double ex = x + cos(a) * size * (0.65 + 0.08 * sin(p->t + i));
    double ey = y + sin(a) * size * 0.40 - size * (0.22 + rnd(i, id, 901) * 0.28);
    stroke(p, sx, sy, ex, ey, size * 0.055, 154, 131, 108, 0.62);
  }
}

// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void tide_pool_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.58, true);
  for (int i = 0; i < 7; i++) {
    ellipse_material(p, p->w * (i < 3 ? 0.02 + i * 0.035 : 0.91 + (i - 3) * 0.035),
                     p->h * (0.52 + (i % 3) * 0.13), (31 + i * 5) * p->u,
                     (44 + i * 7) * p->u, 65, 72, 65, 0.94, 910 + i);
  }
  for (int i = 0; i < 10; i++)
    fish_kelp_plant(p, p->w * (0.09 + i * 0.085), p->h * 0.90,
                    (55 + rnd(i, 0, 911) * 70) * p->u, 50 + i, 0.68);
  for (int i = 0; i < 5; i++)
    anemone(p, p->w * (0.18 + i * 0.16), p->h * (0.76 + (i % 2) * 0.10),
            (10 + rnd(i, 0, 912) * 8) * p->u, i);
  double dart = pow(fmax(0.0, sin(p->t * 0.65)), 8.0);
  Salmon sculpin = {p->w * 0.47 + dart * 32 * p->u, p->h * 0.71 - dart * 8 * p->u,
                    68 * p->u, -1, -dart * 0.08, p->t * 2.2 + dart * 3,
                    0.80, 0.94, 920, 5};
  draw_salmon(p, &sculpin);
  for (int i = 0; i < 3; i++) {
    Salmon blenny = {p->w * (0.20 + i * 0.27), p->h * (0.48 + i * 0.05),
                     26 * p->u, i % 2 ? 1.0 : -1.0, 0, p->t * 2.8 + i,
                     0.64, 0.72, 921 + i, 5};
    draw_salmon(p, &blenny);
  }
  double surge = pow(fmax(0.0, sin(p->t / 24.0 * SCENE_TAU)), 6.0);
  for (int y = 0; y < p->h; y++)
    for (int x = 0; x < p->w; x++)
      blend(p, x, y, 170, 211, 211, surge * 0.055 * (1.0 - y / (double)p->h));
  particles(p, true);
}

static void light_shaft(PhotoCtx *p, double cx, double width, double strength) {
  for (int y = 0; y < p->h; y++) {
    double spread = width * (0.35 + y / (double)p->h);
    for (int x = (int)(cx - spread); x <= (int)(cx + spread); x++) {
      double q = fabs(x - cx) / (spread + 1);
      blend(p, x, y, 107, 133, 143, (1 - q * q) * strength * (1 - y / (double)p->h * 0.45));
    }
  }
}

static void simple_eel(PhotoCtx *p, double x, double y, double len, double phase,
                       double r, double g, double b, double alpha) {
  double px = x, py = y;
  for (int i = 1; i <= 20; i++) {
    double f = i / 20.0;
    double nx = x + len * f;
    double ny = y + sin(f * 4.5 - phase) * len * 0.09 * f;
    stroke(p, px, py, nx, ny, len * 0.038 * (1 - f * 0.72), r, g, b, alpha);
    px = nx; py = ny;
  }
  ellipse_material(p, px, py, len * 0.042, len * 0.028, r, g, b, alpha, 930);
}

// Kept for reference: kind 9 renders the painted vector scene by request —
// the owner liked the old line art, and the skeleton is re-rolled per run.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void whale_fall_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.68, false);
  shade_water(p, 0.29);
  light_shaft(p, p->w * 0.51, p->w * 0.18, 0.12);
  double base = p->h * 0.73;
  // Rostrum and cranium, half buried in bacterially stained sediment.
  ellipse_material(p, p->w * 0.29, base, 67 * p->u, 16 * p->u, 151, 150, 126, 0.83, 940);
  ellipse_material(p, p->w * 0.36, base - 4 * p->u, 29 * p->u, 20 * p->u, 139, 141, 119, 0.88, 941);
  ellipse_material(p, p->w * 0.356, base - 9 * p->u, 7.5 * p->u, 6.0 * p->u,
                   31, 39, 35, 0.82, 946);
  ellipse_material(p, p->w * 0.272, base - 4 * p->u, 19 * p->u, 3.2 * p->u,
                   52, 59, 48, 0.58, 947);
  stroke(p, p->w * 0.327, base - 13 * p->u, p->w * 0.347, base - 18 * p->u,
         1.5 * p->u, 174, 172, 143, 0.72);
  stroke(p, p->w * 0.347, base - 18 * p->u, p->w * 0.374, base - 13 * p->u,
         1.3 * p->u, 165, 164, 135, 0.68);
  stroke(p, p->w * 0.235, base + 12 * p->u, p->w * 0.343, base + 17 * p->u,
         1.8 * p->u, 126, 130, 106, 0.82);
  stroke(p, p->w * 0.343, base + 17 * p->u, p->w * 0.373, base + 7 * p->u,
         1.4 * p->u, 139, 140, 115, 0.78);
  stroke(p, p->w * 0.239, base + 7 * p->u, p->w * 0.337, base + 9 * p->u,
         0.8 * p->u, 48, 54, 43, 0.64);
  for (int i = 0; i < 17; i++) {
    double x = p->w * (0.40 + i * 0.019), y = base - sin(i / 16.0 * SCENE_PI) * 12 * p->u;
    ellipse_material(p, x, y, 6.5 * p->u, 5.0 * p->u, 157, 157, 133, 0.90, 942 + i);
    stroke(p, x, y - 3 * p->u, x + 1 * p->u, y - 10 * p->u,
           1.5 * p->u, 141, 144, 121, 0.76);
    if (i < 11) {
      double rib = (18 + sin(i / 10.0 * SCENE_PI) * 24) * p->u;
      stroke(p, x, y + 2 * p->u, x - 4 * p->u, y + rib * 0.65,
             1.5 * p->u, 139, 141, 118, 0.74);
      stroke(p, x - 4 * p->u, y + rib * 0.65, x + 5 * p->u, y + rib,
             1.1 * p->u, 127, 133, 110, 0.62);
    }
  }
  for (int i = 0; i < 100; i++) {
    double x = p->w * (0.25 + rnd(i, 0, 943) * 0.53);
    double y = base + (rnd(i, 0, 944) - 0.3) * 35 * p->u;
    blend(p, (int)x, (int)y, 104, 126, 91, 0.18 + rnd(i, 0, 945) * 0.24);
  }
  for (int i = 0; i < 3; i++)
    simple_eel(p, p->w * (0.42 + i * 0.12), base - 6 * p->u, 58 * p->u,
               p->t * 1.2 + i, 105, 84, 78, 0.80);
  for (int i = 0; i < 4; i++) {
    Salmon rattail = {p->w * (0.15 + rnd(i, 0, 946) * 0.70), p->h * (0.24 + i * 0.09),
                      (23 + i * 5) * p->u, -1, 0, p->t * 2.0 + i,
                      0.40, 0.38, 940 + i, 1};
    draw_salmon(p, &rattail);
  }
  particles(p, false);
}

static void octopus(PhotoCtx *p, double x, double y, double size, double reach,
                    double flush, double breathe) {
  // Eight muscular arms crawl over the rock, one reaching and recoiling.
  for (int arm = 0; arm < 8; arm++) {
    double side = arm < 4 ? -1 : 1;
    double lane = arm % 4;
    double root_x = x + side * size * (0.035 + lane * 0.015);
    double root_y = y + size * (0.035 + lane * 0.012);
    double ex = x + side * size * (0.32 + lane * 0.085) + (arm == 3 ? reach * size * 0.35 : 0);
    double ey = y + size * (0.15 + lane * 0.085) - (arm == 3 ? reach * size * 0.08 : 0);
    double px = root_x, py = root_y;
    for (int j = 1; j <= 12; j++) {
      double f = j / 12.0;
      double arc = sin(f * SCENE_PI);
      double nx = root_x + (ex - root_x) * f +
                  sin(f * SCENE_PI * 1.4 + arm * 0.7) * arc * size * 0.045;
      double ny = root_y + (ey - root_y) * f +
                  sin(f * SCENE_PI * 1.5 + arm * 0.8) * arc * size * (0.035 + lane * 0.012);
      stroke(p, px, py, nx, ny, size * 0.017 * (1 - f * 0.82),
             (124 + flush * 45) * (1 - f * 0.12), (79 + flush * 30) * (1 - f * 0.12),
             (62 + flush * 24) * (1 - f * 0.12), 0.88);
      px = nx; py = ny;
    }
  }
  ellipse_material(p, x, y - size * 0.055, size * 0.115 * breathe, size * 0.14 * breathe,
                   130 + flush * 50, 85 + flush * 35, 65 + flush * 28, 0.98, 960);
  ellipse_material(p, x + size * 0.055, y + size * 0.005, size * 0.080, size * 0.060,
                   119 + flush * 45, 78 + flush * 30, 60 + flush * 24, 0.97, 961);
  for (int side = -1; side <= 1; side += 2) {
    ellipse_material(p, x + side * size * 0.055, y - size * 0.008, size * 0.018, size * 0.015,
                     159 + flush * 40, 137 + flush * 35, 91, 0.90, 962);
    stroke(p, x + side * size * 0.055 - size * 0.011, y - size * 0.008,
           x + side * size * 0.055 + size * 0.011, y - size * 0.008,
           size * 0.004, 8, 10, 9, 0.96);
  }
}

// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void octopus_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.66, false);
  for (int i = 0; i < 7; i++)
    ellipse_material(p, p->w * (0.04 + i * 0.15), p->h * (0.75 + (i % 2) * 0.08),
                     (26 + rnd(i, 0, 963) * 28) * p->u, (23 + rnd(i, 0, 964) * 24) * p->u,
                     57, 62, 48, 0.95, 963 + i);
  double phase = fmod(p->t / 32.0, 1.0);
  double reach = smooth(0.20, 0.34, phase) * (1 - smooth(0.48, 0.62, phase));
  double flush = smooth(0.36, 0.44, phase) * (1 - smooth(0.66, 0.82, phase));
  double jet = smooth(0.60, 0.67, phase) * (1 - smooth(0.73, 0.88, phase));
  octopus(p, p->w * (0.38 + jet * 0.16), p->h * (0.61 - jet * 0.08),
          150 * p->u, reach, flush, 1 + sin(p->t * 1.2) * 0.025);
  particles(p, false);
}

static void tube_worm(PhotoCtx *p, double x, double y, double size, double retract, int id) {
  stroke(p, x, y, x + sin(id) * size * 0.10, y - size * (0.70 - retract * 0.55),
         size * 0.075, 179, 170, 135, 0.80);
  if (retract < 0.75)
    ellipse_material(p, x + sin(id) * size * 0.10, y - size * (0.70 - retract * 0.55),
                     size * 0.15, size * 0.09, 154, 55, 45, (1 - retract) * 0.85, 970 + id);
}

// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void vent_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.68, false);
  shade_water(p, 0.34);
  double gust = pow(fmax(0.0, sin(p->t / 18.0 * SCENE_TAU)), 5.0);
  for (int vent = 0; vent < 3; vent++) {
    double x = p->w * (0.20 + vent * 0.28), y = p->h * 0.79;
    double height = (95 + vent * 31) * p->u;
    stroke(p, x, y, x + (vent - 1) * 8 * p->u, y - height, 13 * p->u, 31, 34, 34, 0.98);
    ellipse_material(p, x + (vent - 1) * 8 * p->u, y - height, 16 * p->u, 6 * p->u,
                     45, 45, 42, 0.95, 980 + vent);
    for (int i = 0; i < 18; i++) {
      double f = fmod(p->t * (0.08 + gust * 0.08) + i / 18.0, 1.0);
      double px = x + sin(i * 2.1 + f * 5) * f * 24 * p->u;
      double py = y - height - f * 100 * p->u;
      ellipse_material(p, px, py, (3 + f * 11) * p->u, (4 + f * 13) * p->u,
                       55, 59, 60, (1 - f) * (0.11 + gust * 0.12), 981 + i);
    }
  }
  for (int i = 0; i < 34; i++)
    tube_worm(p, p->w * (0.08 + rnd(i, 0, 982) * 0.84),
              p->h * (0.79 + rnd(i, 0, 983) * 0.10),
              (11 + rnd(i, 0, 984) * 17) * p->u, gust, i);
  double cx = p->w * 0.64 + sin(p->t * 0.45) * 35 * p->u, cy = p->h * 0.82;
  ellipse_material(p, cx, cy, 17 * p->u, (8 - gust * 2) * p->u, 151, 142, 117, 0.94, 990);
  for (int leg = 0; leg < 8; leg++) {
    double side = leg < 4 ? -1 : 1, lane = leg % 4;
    stroke(p, cx + side * 10 * p->u, cy + lane * 2 * p->u,
           cx + side * (22 + lane * 3) * p->u, cy + (8 + lane * 2) * p->u,
           1.2 * p->u, 137, 130, 108, 0.85);
  }
  particles(p, false);
}

// Kept for reference: the sargasso rafts use the simple leaf strokes by
// request; this frond cluster is the heavier look the owner reverted.
[[maybe_unused, deprecated("kept for reference only — the sargasso uses simple leaf rafts by owner request; re-wiring needs an explicit owner decision")]]
static void sargasso_frond(PhotoCtx *p, double x, double y, double size, int id) {
  for (int branch = 0; branch < 5; branch++) {
    double angle = -SCENE_PI * 0.5 + (branch - 2) * 0.54 +
                   (rnd(branch, id, 1005) - 0.5) * 0.30;
    double length = size * (0.70 + rnd(branch, id, 1006) * 0.45);
    double px = x, py = y;
    for (int j = 1; j <= 9; j++) {
      double f = j / 9.0;
      double nx = x + cos(angle) * length * f +
                  sin(f * 5.0 + p->t * 0.46 + branch + id) * size * 0.065 * f;
      double ny = y + sin(angle) * length * f +
                  cos(f * 4.0 + p->t * 0.38 + branch) * size * 0.040 * f;
      stroke(p, px, py, nx, ny, (0.45 + (1.0 - f) * 0.45) * p->u,
             94, 86 + branch % 2 * 8, 39, 0.82);
      if (j > 1) {
        double side = (j & 1) ? 1 : -1;
        double leaf_angle = angle + side * (0.72 + rnd(j, branch, 1007) * 0.35);
        double leaf = size * (0.13 + rnd(j, branch, 1008) * 0.10) * (1.05 - f * 0.25);
        double lx = nx + cos(leaf_angle) * leaf, ly = ny + sin(leaf_angle) * leaf;
        stroke(p, nx, ny, lx, ly, (0.65 + (1.0 - f) * 0.55) * p->u,
               116, 105 + branch % 3 * 6, 47, 0.72);
        stroke(p, lx, ly, lx + cos(angle) * leaf * 0.25, ly + sin(angle) * leaf * 0.25,
               0.32 * p->u, 139, 119, 58, 0.58);
        if ((j + branch) % 3 == 0) {
          double bladder = (0.85 + rnd(j, branch, 1009) * 0.45) * p->u;
          ellipse_material(p, nx - side * 1.4 * p->u, ny + 1.2 * p->u,
                           bladder, bladder * 1.10, 151, 126, 62, 0.84, 1010 + j);
        }
      }
      px = nx; py = ny;
    }
  }
}

static void sargasso_scene(PhotoCtx *p) {
  open_water(p, 0);
  for (int raft = 0; raft < 9; raft++) {
    double x = p->w * (0.05 + rnd(raft, 0, 1000) * 0.90);
    double y = p->h * (0.18 + rnd(raft, 0, 1001) * 0.38) + sin(p->t * 0.35 + raft) * 7 * p->u;
    // Simple weed rafts: a row of small leaf strokes with berry bladders —
    // the owner preferred this light look over the big frond clusters.
    for (int j = 0; j < 8; j++) {
      double nx = x + (j - 4) * 10 * p->u + sin(p->t * 0.5 + j) * 4 * p->u;
      double ny = y + sin(j * 1.3 + p->t * 0.4) * 8 * p->u;
      stroke(p, nx - 8 * p->u, ny, nx + 8 * p->u, ny + 3 * p->u,
             1.4 * p->u, 103, 105, 51, 0.72);
      ellipse_material(p, nx, ny, 2.2 * p->u, 2.2 * p->u, 133, 119, 62, 0.74, 1002 + j);
    }
  }
  Salmon shark = {p->w * (1.20 - fmod(p->t / 44.0, 1.0) * 1.40), p->h * 0.70,
                  142 * p->u, -1, 0.02, p->t * 1.9, 0.48, 0.46, 1010, 4};
  draw_salmon(p, &shark);
  double fx = p->w * 0.53, fy = p->h * 0.43;
  Salmon frogfish = {fx, fy, 77 * p->u, -1, 0.05, p->t * 1.8, 0.75, 0.94, 1011, 5};
  draw_salmon(p, &frogfish);
  double snap = pow(fmax(0.0, sin(p->t * 0.42)), 12.0);
  stroke(p, fx - 20 * p->u, fy - 12 * p->u, fx - (38 + snap * 8) * p->u,
         fy - (31 + snap * 4) * p->u, 1.0 * p->u, 103, 98, 65, 0.76);
  ellipse_material(p, fx - (38 + snap * 8) * p->u, fy - (31 + snap * 4) * p->u,
                   2.5 * p->u, 2.5 * p->u, 173, 161, 93, 0.75, 1012);
  simple_eel(p, fx - 70 * p->u, fy - 25 * p->u, 13 * p->u, p->t * 2,
             160, 163, 131, 0.65);
  particles(p, true);
}

static void plankton_flash(PhotoCtx *p, double x, double y, double energy, int id) {
  if (energy <= 0) return;
  blend(p, (int)x, (int)y, 130, 222, 244, energy);
  int rays = 2 + id % 3;
  double base = rnd(id, 0, 1035) * SCENE_PI;
  double length = (0.8 + energy * 4.2) * p->u;
  for (int ray = 0; ray < rays; ray++) {
    double a = base + ray * SCENE_TAU / rays;
    double cx = cos(a), sy = sin(a);
    stroke(p, x, y, x + cx * length, y + sy * length, 0.20 * p->u,
           67, 187, 232, energy * 0.68);
    if ((id & 3) == 0)
      stroke(p, x + cx * length, y + sy * length,
             x + cx * length * 1.55 - sy * p->u * 0.35,
             y + sy * length * 1.55 + cx * p->u * 0.35,
             0.14 * p->u, 54, 145, 211, energy * 0.34);
  }
}

static void bloom_point(PhotoCtx *p, double t, double *x, double *y) {
  *x = p->w * (0.50 + sin(t * 0.31) * 0.30);
  *y = p->h * (0.43 + sin(t * 0.62) * 0.20);
}

static void plankton_scene(PhotoCtx *p) {
  open_water(p, 2);
  for (int y = (int)(p->h * 0.82); y < p->h; y++) {
    for (int x = 0; x < p->w; x++) {
      double ridge = p->h * (0.90 + (noise(x / (42.0 * p->u), 0, 1030) - 0.5) * 0.055 +
                             sin(x / (71.0 * p->u)) * 0.012);
      if (y > ridge) {
        double grain = noise(x / (5.0 * p->u), y / (4.0 * p->u), 1036) * 8;
        blend(p, x, y, 5 + grain, 15 + grain, 22 + grain, 0.96);
      }
    }
  }
  for (int i = 0; i < 16; i++) {
    double x = p->w * (0.025 + i * 0.063), base = p->h * 0.925;
    double height = (16 + rnd(i, 0, 1037) * 35) * p->u;
    double lean = (rnd(i, 0, 1038) - 0.5) * 13 * p->u;
    stroke(p, x, base, x + lean, base - height, 1.5 * p->u, 12, 29, 34, 0.88);
    for (int branch = 0; branch < 3; branch++) {
      double f = 0.40 + branch * 0.18, side = (branch & 1) ? 1 : -1;
      double bx = x + lean * f, by = base - height * f;
      stroke(p, bx, by, bx + side * (7 + branch * 3) * p->u,
             by - (8 + branch * 4) * p->u, 0.85 * p->u, 13, 34, 40, 0.76);
    }
  }
  for (int i = 0; i < 240; i++) {
    double x = rnd(i, 0, 1031) * p->w, y = rnd(i, 0, 1032) * p->h;
    double glow = 0.10 + 0.32 * pow(fmax(0.0, sin(p->t * 0.7 + i)), 8.0);
    plankton_flash(p, x, y, glow, i);
  }
  for (int i = 0; i < 90; i++) {
    double t = p->t - i * 0.075, x, y;
    bloom_point(p, t, &x, &y);
    for (int j = 0; j < 3; j++) {
      double ox = (rnd(i * 3 + j, 0, 1033) - 0.5) * 24 * p->u;
      double oy = (rnd(i * 3 + j, 0, 1034) - 0.5) * 18 * p->u;
      plankton_flash(p, x + ox, y + oy, (1 - i / 90.0) * 0.58, i * 3 + j);
    }
  }
  double x, y;
  bloom_point(p, p->t, &x, &y);
  Salmon fish = {x, y, 49 * p->u, cos(p->t * 0.31) >= 0 ? 1.0 : -1.0,
                 sin(p->t * 0.62) * 0.18, p->t * 3.2, 0.76, 0.86, 1040, 1};
  draw_salmon(p, &fish);
}

static void turtle(PhotoCtx *p, double x, double y, double size, double dir, double stroke_phase) {
  double sweep = sin(stroke_phase);
  // Front flippers provide two powerful sweeps followed by a glide.
  for (int side = -1; side <= 1; side += 2) {
    double root_x = x + dir * size * 0.18, root_y = y + side * size * 0.15;
    double tip_x = x - dir * size * (0.05 + sweep * 0.12);
    double tip_y = y + side * size * (0.48 - fabs(sweep) * 0.12);
    stroke(p, root_x, root_y, tip_x, tip_y, size * 0.055, 65, 75, 66, 0.93);
    stroke(p, x - dir * size * 0.27, y + side * size * 0.10,
           x - dir * size * 0.42, y + side * size * (0.23 + sweep * 0.04),
           size * 0.032, 62, 70, 62, 0.86);
  }
  ellipse_material(p, x, y, size * 0.37, size * 0.235, 67, 75, 62, 0.99, 1050);
  for (int keel = -2; keel <= 2; keel++)
    stroke(p, x - size * 0.28, y + keel * size * 0.055,
           x + size * 0.27, y + keel * size * 0.040,
           size * 0.006, 103, 107, 82, 0.46);
  for (int i = 0; i < 45; i++) {
    double ox = (rnd(i, 0, 1051) - 0.5) * size * 0.58;
    double oy = (rnd(i, 0, 1052) - 0.5) * size * 0.34;
    if ((ox * ox) / (size * size * 0.37 * 0.37) + (oy * oy) / (size * size * 0.235 * 0.235) < 0.8)
      ellipse_material(p, x + ox, y + oy, size * 0.007, size * 0.005,
                       137, 137, 107, 0.40, 1053 + i);
  }
  ellipse_material(p, x + dir * size * 0.42, y - size * 0.01,
                   size * 0.095, size * 0.070, 73, 81, 67, 0.98, 1054);
  ellipse_material(p, x + dir * size * 0.465, y - size * 0.035,
                   size * 0.009, size * 0.009, 8, 12, 11, 0.95, 1055);
}

// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void turtle_scene(PhotoCtx *p) {
  open_water(p, 1);
  double phase = fmod(p->t / 48.0, 1.0);
  double beat = p->t * 1.05;
  double surge = fmax(0.0, sin(beat));
  double x = p->w * (-0.20 + phase * 1.40 + surge * 0.006);
  double y = p->h * 0.40 + sin(p->t * 0.22) * 22 * p->u;
  for (int i = 0; i < 4; i++)
    jellyfish(p, p->w * (0.60 + rnd(i, 0, 1060) * 0.32),
              p->h * (0.20 + rnd(i, 0, 1061) * 0.45),
              (18 + rnd(i, 0, 1062) * 20) * p->u,
              pow(fmax(0.0, sin(p->t * 1.6 + i)), 3.0), 0.42, 1060 + i);
  turtle(p, x, y, 180 * p->u, 1, beat);
  Salmon remora = {x - 15 * p->u, y + 38 * p->u, 28 * p->u, 1, 0,
                   p->t * 2.4, 0.58, 0.76, 1070, 2};
  draw_salmon(p, &remora);
  particles(p, true);
}

static void garden_eel(PhotoCtx *p, double x, double base, double height, double duck, int id) {
  double px = x, py = base;
  double h = height * (1 - duck * 0.90);
  for (int j = 1; j <= 10; j++) {
    double f = j / 10.0;
    double nx = x + sin(p->t * 0.8 + id + f * 2.2) * f * 4 * p->u;
    double ny = base - h * f;
    stroke(p, px, py, nx, ny, (1.3 + (1 - f) * 1.1) * p->u,
           117 + id % 3 * 9, 112 + id % 3 * 7, 74, 0.86);
    px = nx; py = ny;
  }
  if (h > 4 * p->u)
    ellipse_material(p, px, py, 2.3 * p->u, 1.8 * p->u, 128, 120, 79, 0.86, 1080 + id);
}

// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void eel_garden_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.55, true);
  double shadow_x = p->w * (-0.20 + fmod(p->t / 22.0, 1.0) * 1.40);
  for (int i = 0; i < 60; i++) {
    double x = p->w * (0.04 + rnd(i, 0, 1081) * 0.92);
    double base = p->h * (0.70 + rnd(i, 0, 1082) * 0.22);
    double duck = 1.0 - smooth(25 * p->u, 115 * p->u, fabs(x - shadow_x));
    garden_eel(p, x, base, (22 + rnd(i, 0, 1083) * 46) * p->u, duck, i);
  }
  ellipse_material(p, shadow_x, p->h * 0.61, 105 * p->u, 15 * p->u,
                   20, 43, 45, 0.22, 1084);
  for (int i = 0; i < 4; i++) {
    Salmon wrasse = {p->w * (0.18 + rnd(i, 0, 1085) * 0.64), p->h * (0.27 + i * 0.09),
                     (29 + i * 5) * p->u, i % 2 ? 1.0 : -1.0, 0,
                     p->t * 3.1 + i, 0.82, 0.74, 1085 + i, 5};
    draw_salmon(p, &wrasse);
  }
  particles(p, true);
}

static void ice_ceiling(PhotoCtx *p) {
  for (int y = 0; y < p->h * 0.30; y++) {
    for (int x = 0; x < p->w; x++) {
      double ceil = (37 + 15 * sin(x / (67.0 * p->u)) + 8 * sin(x / (23.0 * p->u))) * p->u;
      if (y > ceil) continue;
      double lead = 0;
      for (int k = 0; k < 3; k++)
        lead += exp(-pow((x - p->w * (0.22 + k * 0.28)) / (18.0 * p->u), 2.0));
      double n = noise(x / (13.0 * p->u), y / (9.0 * p->u), 1090);
      blend(p, x, y, 132 + lead * 90 + n * 25, 175 + lead * 65 + n * 28,
            193 + lead * 54 + n * 30, 0.94);
    }
  }
}

static void seal(PhotoCtx *p, double x, double y, double size, double dir, double phase) {
  static const double profile[] = {0.42, 0.60, 0.76, 0.90, 1.00, 0.99,
                                   0.90, 0.76, 0.59, 0.41, 0.25, 0.13, 0.05};
  double wave = sin(phase);
  // Paired hind flippers spread behind the narrow pelvic end.
  for (int side = -1; side <= 1; side += 2) {
    double root_x = x - dir * size * 0.31, root_y = y + side * size * 0.025;
    double tip_x = x - dir * size * (0.42 + wave * 0.012);
    double tip_y = y + side * size * (0.055 + wave * 0.012);
    stroke(p, root_x, root_y, tip_x, tip_y, size * 0.021,
           73, 86, 91, 0.94);
    ellipse_material(p, tip_x, tip_y, size * 0.034, size * 0.020,
                     71, 83, 88, 0.94, 1094 + side);
  }
  for (int yy = (int)(y - size * 0.19); yy <= (int)(y + size * 0.20); yy++) {
    for (int xx = (int)(x - size * 0.52); xx <= (int)(x + size * 0.52); xx++) {
      double ox = (xx - x) * dir, oy = yy - y;
      double f = (size * 0.46 - ox) / (size * 0.88);
      if (f <= 0 || f >= 1) continue;
      double q = fmin(12.0, f * 12.0);
      int k = (int)q;
      if (k > 11) k = 11;
      double shape = profile[k] + (profile[k + 1] - profile[k]) * (q - k);
      double spine = sin(phase - f * 2.5) * size * 0.018 * f * f;
      double depth = size * 0.124 * shape;
      double ny = (oy - spine) / depth;
      double cover = 1.0 - smooth(0.94, 1.035, fabs(ny));
      if (cover <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double light = 0.67 + nz * 0.25 - ny * 0.13;
      double r = 96 * light, g = 108 * light, b = 111 * light;
      if (ny > 0.38) { r += 20; g += 19; b += 17; }
      if (f < 0.14) { r += 8; g += 7; b += 5; }
      double cell_x = f * 41.0, cell_y = ny * 7.0;
      int ix = (int)floor(cell_x), iy = (int)floor(cell_y);
      double spot = rnd(ix, iy, 1091);
      if (spot > 0.67 && f > 0.12 && f < 0.90) {
        double dx = cell_x - ix - 0.5, dy = cell_y - iy - 0.5;
        double mark = 1.0 - smooth(0.05, 0.22, dx * dx + dy * dy);
        r *= 1.0 - mark * 0.35; g *= 1.0 - mark * 0.33; b *= 1.0 - mark * 0.31;
      }
      blend(p, xx, yy, r, g, b, cover * 0.99);
      // Near-side eye and ear opening are integrated into the head silhouette.
      double eye_f = 0.115;
      double eye_x = size * (0.46 - 0.88 * eye_f);
      double eye_y = -size * 0.044 + sin(phase - eye_f * 2.5) * size * 0.002;
      double eye = sqrt(pow((ox - eye_x) / (size * 0.010), 2.0) +
                        pow((oy - eye_y) / (size * 0.009), 2.0));
      if (eye < 1.3) {
        blend(p, xx, yy, 5, 9, 11, (1.0 - smooth(0.75, 1.2, eye)) * cover);
        if (eye < 0.30 && ox > eye_x) blend(p, xx, yy, 211, 224, 220, cover * 0.75);
      }
      double ear = sqrt(pow((ox - size * 0.285) / (size * 0.007), 2.0) +
                        pow((oy + size * 0.024) / (size * 0.010), 2.0));
      if (ear < 1.0) blend(p, xx, yy, 42, 52, 55, (1.0 - ear) * cover * 0.72);
      if (f < 0.065) {
        double nostrils = exp(-pow((ny - 0.05) / 0.12, 2.0)) * smooth(0.065, 0.015, f);
        blend(p, xx, yy, 30, 38, 40, nostrils * cover * 0.45);
      }
    }
  }
  // A single near foreflipper sweeps back along the torso.
  double root_x = x + dir * size * 0.14, root_y = y + size * 0.075;
  double elbow_x = x - dir * size * (0.015 + wave * 0.025), elbow_y = y + size * 0.145;
  double tip_x = x - dir * size * (0.16 + wave * 0.035), tip_y = y + size * 0.16;
  stroke(p, root_x, root_y, elbow_x, elbow_y, size * 0.026, 75, 88, 93, 0.96);
  stroke(p, elbow_x, elbow_y, tip_x, tip_y, size * 0.014, 68, 81, 86, 0.94);
  double muzzle_x = x + dir * size * 0.425, muzzle_y = y + size * 0.005;
  for (int side = -1; side <= 1; side += 2)
    for (int w = 0; w < 3; w++)
      stroke(p, muzzle_x - dir * w * size * 0.006, muzzle_y + side * w * size * 0.005,
             muzzle_x + dir * size * (0.050 + w * 0.010),
             muzzle_y + side * size * (0.020 + w * 0.012),
             size * 0.0014, 169, 181, 180, 0.62);
}

// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void ice_scene(PhotoCtx *p) {
  open_water(p, 1);
  ice_ceiling(p);
  for (int i = 0; i < 12; i++) {
    Salmon icefish = {p->w * (0.10 + rnd(i, 0, 1094) * 0.80) + sin(p->t * 0.5 + i) * 6 * p->u,
                      p->h * (0.30 + rnd(i, 0, 1095) * 0.48), (17 + rnd(i, 0, 1096) * 17) * p->u,
                      -1, 0, p->t * 2.8 + i, 1.10, 0.65, 1094 + i, 1};
    draw_salmon(p, &icefish);
  }
  double phase = fmod(p->t / 36.0, 1.0);
  double pause = smooth(0.42, 0.48, phase) * (1 - smooth(0.55, 0.62, phase));
  double x = p->w * (-0.20 + (phase - pause * 0.08) * 1.40);
  seal(p, x, p->h * 0.36 - pause * 30 * p->u, 175 * p->u, 1, p->t * 2.2 - pause * 1.5);
  if (pause > 0.1)
    for (int i = 0; i < 12; i++) {
      double f = fmod(p->t * 0.7 + i / 12.0, 1.0);
      ellipse_material(p, x + 55 * p->u + sin(i) * 5 * p->u,
                       p->h * 0.30 - f * 80 * p->u, (1 + f * 2) * p->u,
                       (1 + f * 2) * p->u, 184, 214, 220, (1 - f) * pause * 0.35, 1100 + i);
    }
  particles(p, true);
}

// Kept for reference: kind 19 renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void trench_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.63, false);
  shade_water(p, 0.22);
  for (int i = 0; i < 45; i++)
    ellipse_material(p, rnd(i, 0, 1101) * p->w, p->h * (0.70 + rnd(i, 0, 1102) * 0.25),
                     (2 + rnd(i, 0, 1103) * 5) * p->u, (1.5 + rnd(i, 0, 1104) * 3) * p->u,
                     41, 43, 45, 0.70, 1105 + i);
  double peck = pow(fmax(0.0, sin(p->t * 0.37)), 10.0);
  Salmon snail = {p->w * (0.22 + 0.50 * (0.5 + 0.5 * sin(p->t * 0.16))),
                  p->h * 0.69 + sin(p->t * 0.31) * 12 * p->u + peck * 13 * p->u,
                  86 * p->u, cos(p->t * 0.16) >= 0 ? 1.0 : -1.0,
                  peck * 0.34, p->t * 2.1, 0.96, 0.76, 1110, 1};
  draw_salmon(p, &snail);
  Salmon far = {p->w * 0.70, p->h * 0.26, 49 * p->u, -1, 0,
                p->t * 1.7, 0.48, 0.38, 1111, 1};
  draw_salmon(p, &far);
  for (int i = 0; i < 55; i++) {
    double a = p->t * (0.5 + rnd(i, 0, 1112)) + i;
    double r = (4 + rnd(i, 0, 1113) * 22) * p->u;
    blend(p, (int)(p->w * 0.62 + cos(a) * r), (int)(p->h * 0.76 + sin(a * 1.3) * r * 0.5),
          142, 133, 113, 0.20 + rnd(i, 0, 1114) * 0.25);
  }
  particles(p, false);
}

static void particles(PhotoCtx *p, bool reef) {
  for (int i = 0; i < 75; i++) {
    double x = rnd(i, 0, 400) * p->w + sin(p->t * 0.23 + i) * 3.0 * p->u;
    double y = fmod(rnd(i, 0, 401) * p->h + p->t * (2.0 + rnd(i, 0, 402) * 5.0) * p->u, p->h);
    double a = 0.08 + rnd(i, 0, 403) * 0.20;
    blend(p, (int)x, (int)y, reef ? 180 : 190, reef ? 215 : 204, reef ? 218 : 161, a);
  }
}

static void salmon_scene(PhotoCtx *p) {
  water_and_bed(p, false);
  for (int i = 0; i < 6; i++) {
    Salmon s = {p->w * (0.12 + rnd(i, 0, 500) * 0.76) + sin(p->t * 0.31 + i) * 5 * p->u,
                p->h * (0.20 + rnd(i, 0, 501) * 0.46), (36 + rnd(i, 0, 502) * 28) * p->u,
                -1, sin(p->t * 0.4 + i) * 0.035, p->t * (2.3 + rnd(i, 0, 503)) + i,
                0.55 + rnd(i, 0, 504) * 0.20, 0.48, 500 + i};
    draw_salmon(p, &s);
  }
  for (int i = 0; i < 2; i++) {
    Salmon s = {p->w * (i ? 0.72 : 0.39) + sin(p->t * 0.37 + i * 2.0) * 5 * p->u,
                p->h * (i ? 0.53 : 0.34) + sin(p->t * 0.63 + i) * 2.5 * p->u,
                (i ? 160.0 : 260.0) * p->u, -1, -0.018 + sin(p->t * 0.4 + i) * 0.018,
                p->t * (2.6 + i * 0.3) + 0.45 * sin(p->t * 0.61 + i),
                i ? 0.82 : 1.04, i ? 0.88 : 0.98, 560 + i};
    draw_salmon(p, &s);
  }
  double floor_y = p->h * 0.73;
  Salmon female = {p->w * 0.63, floor_y, 95 * p->u, -1, -0.18 + sin(p->t * 1.4) * 0.025,
                   p->t * 2.8, 0.88, 0.93, 520};
  Salmon male = {p->w * 0.48, floor_y - 24 * p->u + sin(p->t * 0.7) * 3 * p->u,
                 105 * p->u, -1, -0.03, p->t * 2.5 + 1.2, 0.83, 0.90, 521};
  draw_salmon(p, &female); draw_salmon(p, &male);
  double lf = fmod(p->t * 0.045, 1.0), leap = clamp01((lf - 0.30) / 0.48);
  double pace = lf < 0.2 ? lf * 0.4 : lf < 0.3 ? 0.08 + (lf - 0.2) * 0.05 :
                0.085 + smooth(0.3, 0.78, lf) * 1.05;
  Salmon leaper = {p->w * (1.15 - pace * 1.25),
                   p->h * 0.34 - sin(leap * SCENE_PI) * p->h * 0.20,
                   110 * p->u, -1, cos(leap * SCENE_PI) * 0.48,
                   p->t * 3.1, 1.02, 0.95, 522};
  draw_salmon(p, &leaper);
  particles(p, false);
}

static void reef_scene(PhotoCtx *p) {
  water_and_bed(p, true);
  double sx[2] = {0, 0}, sy[2] = {0, 0}, jets[2] = {0, 0};
  for (int i = 0; i < 2; i++) {
    double dist;
    jets[i] = jet(p->t, 800 + i, &dist);
    double hold = dist - 0.13 * 0.67 * p->t;
    sx[i] = p->w * ((i ? 0.30 : 0.57) - hold);
    sy[i] = p->h * (i ? 0.57 : 0.38) + sin(p->t * 0.22 + i * 1.7) * 18 * p->u;
  }
  // Small reef fish hold a loose shoal and yield around the predators.
  for (int i = 0; i < 12; i++) {
    double fx = p->w * (0.56 + rnd(i, 0, 601) * 0.34) + sin(p->t * 0.7 + i) * 8 * p->u;
    double fy = p->h * (0.20 + rnd(i, 0, 602) * 0.35) + sin(p->t * 0.5 + i * 1.4) * 5 * p->u;
    for (int j = 0; j < 2; j++) {
      double dx = fx - sx[j], dy = fy - sy[j], d = sqrt(dx * dx + dy * dy);
      double fear = 1.0 - smooth(25 * p->u, 85 * p->u, d);
      fx += dx / (d + 1) * fear * 18 * p->u; fy += dy / (d + 1) * fear * 12 * p->u;
    }
    Salmon fish = {fx, fy, (12 + rnd(i, 0, 603) * 9) * p->u, -1, 0,
                   p->t * 4.0 + i, 0.72, 0.50, 700 + i};
    draw_salmon(p, &fish);
  }
  double ink_t = fmod(p->t * 0.05, 1.0);
  double startle = smooth(0.28, 0.31, ink_t) * (1.0 - smooth(0.34, 0.42, ink_t));
  for (int i = 0; i < 2; i++)
    draw_squid(p, sx[i], sy[i], (i ? 122.0 : 190.0) * p->u, 1,
               sin(p->t * 0.22 + i * 1.7) * 0.055, jets[i], i == 0 ? startle : 0,
               i ? 0.80 : 0.97, 800 + i);
  if (ink_t > 0.30) {
    double spread = (ink_t - 0.30) / 0.70;
    for (int i = 0; i < 9; i++) {
      double ix = sx[0] + (rnd(i, 0, 610) - 0.5) * spread * 65 * p->u + spread * 15 * p->u;
      double iy = sy[0] + (rnd(i, 0, 611) - 0.5) * spread * 45 * p->u;
      double rad = (5 + spread * 16) * p->u;
      for (int yy = (int)(iy - rad); yy <= (int)(iy + rad); yy++)
        for (int xx = (int)(ix - rad); xx <= (int)(ix + rad); xx++) {
          double d = sqrt((xx - ix) * (xx - ix) + (yy - iy) * (yy - iy)) / rad;
          blend(p, xx, yy, 8, 18, 24, (1.0 - smooth(0.2, 1.0, d)) * (1.0 - spread) * 0.42);
        }
    }
  }
  particles(p, true);
}

// Soft radial light pool: a true gradient falloff, never stacked discs.
static void glow_pool(PhotoCtx *p, double cx, double cy, double rad,
                      double r, double g, double b, double strength) {
  if (rad < 1 || strength <= 0) return;
  for (int y = (int)(cy - rad); y <= (int)(cy + rad); y++) {
    for (int x = (int)(cx - rad); x <= (int)(cx + rad); x++) {
      double dx = x - cx, dy = y - cy;
      double d = sqrt(dx * dx + dy * dy) / rad;
      if (d >= 1.0) continue;
      double fall = (1.0 - d) * (1.0 - d);
      blend(p, x, y, r, g, b, fall * strength);
    }
  }
}

// A filled triangle with antialiased edges (barycentric coverage).
static void tri_material(PhotoCtx *p, double x0, double y0, double x1, double y1,
                         double x2, double y2, double r, double g, double b, double a) {
  int minx = (int)fmin(x0, fmin(x1, x2)) - 1, maxx = (int)fmax(x0, fmax(x1, x2)) + 1;
  int miny = (int)fmin(y0, fmin(y1, y2)) - 1, maxy = (int)fmax(y0, fmax(y1, y2)) + 1;
  double d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);
  if (fabs(d) < 1e-9) return;
  for (int y = miny; y <= maxy; y++) {
    for (int x = minx; x <= maxx; x++) {
      double l0 = ((y1 - y2) * (x - x2) + (x2 - x1) * (y - y2)) / d;
      double l1 = ((y2 - y0) * (x - x2) + (x0 - x2) * (y - y2)) / d;
      double l2 = 1.0 - l0 - l1;
      double m = fmin(l0, fmin(l1, l2));
      double cover = smooth(-0.02, 0.035, m);
      if (cover > 0) blend(p, x, y, r, g, b, cover * a);
    }
  }
}

// Kind 5: the anglerfish. A female Melanocetus hovering over the abyssal
// plain, her illicium arcing forward with a glowing esca that lights her own
// face; a curious lanternfish approaches in stages and is taken. The 32 s
// hunt choreography matches the vector scene beat for beat.
static void angler_body(PhotoCtx *p, double bx, double by, double L, double cp, double sp,
                        double theta, double glow, double breathe, double tailw,
                        double alpha, int detail) {
  #define APX(ox, oy) (bx + (ox) * cp - (oy) * sp)
  #define APY(ox, oy) (by + (ox) * sp + (oy) * cp)
  double Hx = 0.06 * L, Hy = 0.16 * L;
  double jc = cos(theta), js = sin(theta);
  #define JPX(ox, oy) APX(Hx + ((ox) - Hx) * jc - ((oy) - Hy) * js, \
                          Hy + ((ox) - Hx) * js + ((oy) - Hy) * jc)
  #define JPY(ox, oy) APY(Hx + ((ox) - Hx) * jc - ((oy) - Hy) * js, \
                          Hy + ((ox) - Hx) * js + ((oy) - Hy) * jc)
  // Tail fan + peduncle, dorsal fin far back.
  double tw = tailw;
  stroke(p, APX(-0.24 * L, 0), APY(-0.24 * L, 0),
         APX(-0.40 * L, 0.02 * L + tw * 0.4), APY(-0.40 * L, 0.02 * L + tw * 0.4),
         0.038 * L, 26, 22, 24, alpha);
  tri_material(p, APX(-0.38 * L, tw * 0.4), APY(-0.38 * L, tw * 0.4),
               APX(-0.50 * L, -0.08 * L + tw), APY(-0.50 * L, -0.08 * L + tw),
               APX(-0.50 * L, 0.08 * L + tw), APY(-0.50 * L, 0.08 * L + tw),
               26, 22, 24, alpha * 0.95);
  ellipse_material(p, APX(-0.47 * L, tw), APY(-0.47 * L, tw), 0.06 * L, 0.055 * L,
                   28, 24, 26, alpha, 1200);
  tri_material(p, APX(-0.10 * L, -0.22 * L), APY(-0.10 * L, -0.22 * L),
               APX(-0.22 * L, -0.20 * L), APY(-0.22 * L, -0.20 * L),
               APX(-0.16 * L, -0.30 * L), APY(-0.16 * L, -0.30 * L),
               26, 22, 24, alpha * 0.92);
  // Body mass: shaded ellipsoids, belly a shade lighter, forehead bulge.
  ellipse_material(p, APX(0, 0), APY(0, 0), 0.30 * L, 0.24 * L * breathe,
                   30, 25, 27, alpha, 1201);
  ellipse_material(p, APX(0.18 * L, -0.04 * L), APY(0.18 * L, -0.04 * L),
                   0.20 * L, 0.16 * L, 31, 26, 28, alpha, 1202);
  ellipse_material(p, APX(0, 0.10 * L), APY(0, 0.10 * L), 0.24 * L, 0.14 * L * breathe,
                   42, 35, 37, alpha * 0.9, 1203);
  // Upper jaw wedge.
  tri_material(p, APX(0.30 * L, -0.14 * L), APY(0.30 * L, -0.14 * L),
               APX(0.44 * L, -0.02 * L), APY(0.44 * L, -0.02 * L),
               APX(0.30 * L, 0.06 * L), APY(0.30 * L, 0.06 * L), 29, 24, 26, alpha);
  if (detail) {
    // Warty skin: hashed bumps and short dashes over the flank.
    for (int i = 0; i < 26; i++) {
      double ox = (rnd(i, 0, 1204) - 0.5) * 0.5 * L;
      double oy = (rnd(i, 0, 1205) - 0.5) * 0.34 * L;
      double rr = (0.006 + rnd(i, 0, 1206) * 0.008) * L;
      ellipse_material(p, APX(ox, oy), APY(ox, oy), rr, rr * 0.8,
                       46, 39, 41, alpha * 0.5, 1207 + i);
    }
  }
  // Mouth interior when open, then the lower jaw.
  if (theta > 0.05)
    tri_material(p, APX(Hx, Hy), APY(Hx, Hy), APX(0.42 * L, 0.0), APY(0.42 * L, 0.0),
                 JPX(0.42 * L, 0.10 * L), JPY(0.42 * L, 0.10 * L), 8, 6, 8, alpha * 0.95);
  tri_material(p, APX(Hx, Hy), APY(Hx, Hy),
               JPX(0.42 * L, 0.10 * L), JPY(0.42 * L, 0.10 * L),
               JPX(0.10 * L, 0.20 * L), JPY(0.10 * L, 0.20 * L), 34, 28, 30, alpha);
  // Needle teeth, upper row fixed, lower row rotating with the jaw.
  for (int tooth = 0; tooth < 7; tooth++) {
    double tf = tooth / 6.0;
    double tx = 0.42 * L - tf * 0.30 * L, ty = tf * 0.12 * L;
    double tl = (tooth % 2 == 0 ? 0.05 : 0.035) * L;
    tri_material(p, APX(tx - 0.008 * L, ty), APY(tx - 0.008 * L, ty),
                 APX(tx + 0.008 * L, ty), APY(tx + 0.008 * L, ty),
                 APX(tx - 0.01 * L, ty + tl), APY(tx - 0.01 * L, ty + tl),
                 150, 165, 175, alpha * (0.5 + 0.3 * glow));
  }
  for (int tooth = 0; tooth < 6; tooth++) {
    double tf = (tooth + 0.5) / 6.0;
    double tx = 0.42 * L - tf * 0.32 * L, ty = 0.10 * L + tf * 0.06 * L;
    double tl = (tooth % 2 == 0 ? 0.045 : 0.03) * L;
    tri_material(p, JPX(tx - 0.008 * L, ty), JPY(tx - 0.008 * L, ty),
                 JPX(tx + 0.008 * L, ty), JPY(tx + 0.008 * L, ty),
                 JPX(tx - 0.01 * L, ty - tl), JPY(tx - 0.01 * L, ty - tl),
                 150, 165, 175, alpha * (0.5 + 0.3 * glow));
  }
  // Pectoral fin, limb-like, sculling.
  double scull = 0.3 * sin(p->t * 1.1);
  stroke(p, APX(0.02 * L, 0.14 * L), APY(0.02 * L, 0.14 * L),
         APX(-0.06 * L, 0.24 * L + scull * 0.05 * L), APY(-0.06 * L, 0.24 * L + scull * 0.05 * L),
         0.020 * L, 36, 30, 32, alpha);
  for (int ray = 0; ray < 3; ray++)
    stroke(p, APX(-0.06 * L, 0.24 * L + scull * 0.05 * L),
           APY(-0.06 * L, 0.24 * L + scull * 0.05 * L),
           APX(-0.12 * L + ray * 0.03 * L, 0.30 * L + scull * 0.08 * L),
           APY(-0.12 * L + ray * 0.03 * L, 0.30 * L + scull * 0.08 * L),
           0.006 * L, 36, 30, 32, alpha * 0.75);
  // Eye: small, high, glint tied to the glow.
  ellipse_material(p, APX(0.22 * L, -0.10 * L), APY(0.22 * L, -0.10 * L),
                   0.025 * L, 0.025 * L, 10, 10, 12, alpha, 1240);
  glow_pool(p, APX(0.23 * L, -0.11 * L), APY(0.23 * L, -0.11 * L),
            0.012 * L, 190, 210, 220, alpha * 0.8 * glow);
  // Constant faint rim from above so she reads even at glow minimum.
  stroke(p, APX(-0.20 * L, -0.20 * L), APY(-0.20 * L, -0.20 * L),
         APX(0.10 * L, -0.22 * L), APY(0.10 * L, -0.22 * L),
         0.006 * L, 44, 52, 64, alpha * 0.30);
  // Face rim light from her own lure.
  stroke(p, APX(0.10 * L, -0.20 * L), APY(0.10 * L, -0.20 * L),
         APX(0.30 * L, -0.14 * L), APY(0.30 * L, -0.14 * L),
         0.007 * L, 96, 116, 131, alpha * 0.55 * glow);
  stroke(p, APX(0.30 * L, -0.14 * L), APY(0.30 * L, -0.14 * L),
         APX(0.44 * L, -0.02 * L), APY(0.44 * L, -0.02 * L),
         0.007 * L, 96, 116, 131, alpha * 0.55 * glow);
  #undef JPX
  #undef JPY
  #undef APX
  #undef APY
}

static void abyss_scene(PhotoCtx *p) {
  open_water(p, 2);
  shade_water(p, 0.55);
  double t32 = fmod(p->t, 32.0);
  double floor_y = p->h * 0.86;
  // Abyssal plain: dark sediment with a gentle undulation and nodules.
  for (int y = (int)(floor_y - 14 * p->u); y < p->h; y++) {
    for (int x = 0; x < p->w; x++) {
      double crest = floor_y + sin(x / (90.0 * p->u) + 1.3) * 6 * p->u +
                     sin(x / (37.0 * p->u)) * 3 * p->u;
      double cover = smooth(crest - 3 * p->u, crest + 5 * p->u, y);
      if (cover <= 0) continue;
      double grain = (noise(x / (2.6 * p->u), y / (2.6 * p->u), 1300) - 0.5) * 0.2;
      double lit = 0.8 + grain - (y - crest) / (double)p->h * 0.5;
      blend(p, x, y, 16 * lit, 16 * lit, 21 * lit, cover * 0.96);
    }
  }
  for (int i = 0; i < 14; i++) {
    double nx = rnd(i, 0, 1301) * p->w;
    double ny = floor_y + sin(nx / (90.0 * p->u) + 1.3) * 6 * p->u + 2 * p->u;
    double rr = (1.2 + rnd(i, 0, 1302) * 1.6) * p->u;
    ellipse_material(p, nx, ny, rr, rr * 0.8, 34, 34, 39, 0.75, 1303 + i);
  }
  // A rock ledge with a crinoid on the left.
  double lx = p->w * 0.12, ly = floor_y + sin(lx / (90.0 * p->u) + 1.3) * 6 * p->u;
  ellipse_material(p, lx, ly - 6 * p->u, 26 * p->u, 15 * p->u, 24, 24, 29, 0.95, 1320);
  for (int arm = 0; arm < 5; arm++) {
    double ang = -SCENE_PI / 2.0 + (arm / 4.0 - 0.5) * 1.8;
    double px2 = lx, py2 = ly - 20 * p->u;
    for (int seg = 1; seg <= 6; seg++) {
      double f = seg / 6.0;
      double sway = sin(p->t * 0.3 + arm + f * 2.0) * f * 4 * p->u;
      double nx = lx + cos(ang) * f * 22 * p->u + sway;
      double ny = ly - 20 * p->u + sin(ang) * f * 22 * p->u;
      stroke(p, px2, py2, nx, ny, 1.1 * p->u, 60, 52, 62, 0.6);
      px2 = nx; py2 = ny;
    }
  }
  // A far rattail silhouette crossing high, very slow.
  {
    Salmon far = {p->w * (-0.2 + fmod(p->t * 0.012, 1.4)), p->h * 0.22,
                  44 * p->u, 1, 0, p->t * 0.8, 0.30, 0.16, 1330, 1};
    draw_salmon(p, &far);
  }
  // A second, far anglerfish: a body smudge and an esca dot.
  {
    double b2 = 0.5 + 0.5 * sin(p->t * 0.4 + 3.0);
    ellipse_material(p, p->w * 0.85, p->h * 0.72, 15 * p->u, 11 * p->u,
                     18, 16, 20, 0.18, 1331);
    glow_pool(p, p->w * 0.87, p->h * 0.68, 3.5 * p->u, 150, 190, 210, 0.4 * b2);
  }
  // ---- The female ----
  // Camera-close like the painted original: she fills a good part of the
  // frame so the teeth, skin and lure light read on a big screen.
  double L = 230.0 * p->u;
  double snap = smooth(18.95, 19.08, t32) * (1.0 - smooth(19.15, 19.45, t32));
  double lunge = smooth(19.0, 19.10, t32) * (1.0 - smooth(19.3, 19.9, t32));
  double hover_x = sin(p->t * 0.31) * 3 * p->u + sin(p->t * 0.83 + 1.0) * 2 * p->u;
  double hover_y = sin(p->t * 0.27 + 2.0) * 2.5 * p->u;
  double bx = p->w * (0.42 + 0.03 * sin(p->t * 0.05)) + hover_x + 0.10 * L * lunge;
  double by = p->h * 0.52 + 4 * p->u * sin(p->t * 0.13) + hover_y + snap * 2 * p->u;
  double pitch = 0.04 * sin(p->t * 0.1);
  double cp = cos(pitch), sp = sin(pitch);
  double breathe = 1.0 + 0.02 * sin(p->t * 1.4);
  double blink = smooth(0.2, 0.45, fmod(p->t * 0.25, 1.0)) *
                 (1.0 - smooth(0.75, 0.95, fmod(p->t * 0.25, 1.0)));
  double glow = 0.30 + 0.70 * blink;
  glow *= 1.0 - 0.35 * smooth(19.5, 20.5, t32) * (1.0 - smooth(22, 24, t32));
  double tailw = sin(p->t * 1.6) * 0.06 * L;
  double theta = 0.6 * snap;
  angler_body(p, bx, by, L, cp, sp, theta, glow, breathe, tailw, 0.96, 1);
  // ---- Illicium + esca ----
  double ex = 0.24 * L, ey = -0.18 * L, ang = -1.2;
  for (int seg = 0; seg < 8; seg++) {
    ang += 0.22 + 0.05 * sin(p->t * 0.7 + seg * 0.5);
    double nx = ex + cos(ang) * 0.045 * L, ny = ey + sin(ang) * 0.045 * L;
    stroke(p, bx + ex * cp - ey * sp, by + ex * sp + ey * cp,
           bx + nx * cp - ny * sp, by + nx * sp + ny * cp,
           0.006 * L, 46, 41, 46, 0.85);
    ex = nx; ey = ny;
  }
  double Esx = bx + ex * cp - ey * sp, Esy = by + ex * sp + ey * cp;
  glow_pool(p, Esx, Esy, 0.16 * L, 150, 195, 220, 0.34 * glow);
  glow_pool(p, Esx, Esy, 0.05 * L, 190, 220, 240, 0.65 * glow);
  ellipse_material(p, Esx, Esy, 0.02 * L, 0.014 * L, 210, 232, 245, 0.95 * glow, 1340);
  glow_pool(p, bx + 0.18 * L * cp, by + 0.18 * L * sp, 0.24 * L, 60, 80, 95, 0.12 * glow);
  glow_pool(p, Esx + 0.05 * L, floor_y, 0.20 * L, 40, 50, 60, 0.14 * glow);
  // ---- The curious lanternfish: staged approach, taken at the snap ----
  if (t32 > 2.0 && t32 < 19.15) {
    double px2, py2 = p->h * 0.45;
    if (t32 < 8.0) px2 = p->w * (1.15 - 0.37 * smooth(2, 8, t32));
    else if (t32 < 12.0) px2 = p->w * 0.78 - 4 * p->u * smooth(8, 12, t32);
    else if (t32 < 17.0) px2 = p->w * (0.78 - 0.16 * (smooth(12, 14, t32) * 0.5 +
                                                      smooth(15.5, 17, t32) * 0.5));
    else px2 = p->w * 0.62;
    px2 += sin(p->t * 0.9 + 3.0) * 3 * p->u;
    py2 += sin(p->t * 0.7) * 2.5 * p->u;
    double Mx = bx + 0.40 * L * cp - 0.06 * L * sp;
    double My = by + 0.40 * L * sp + 0.06 * L * cp;
    double to_mouth = smooth(17.5, 19.05, t32);
    px2 += (Mx - px2) * to_mouth;
    py2 += (My - py2) * to_mouth;
    double alpha = 0.85 * (1.0 - smooth(19.05, 19.12, t32));
    Salmon prey = {px2, py2, 14 * p->u, -1, 0, p->t * 6.0, 0.62, alpha, 1350, 1};
    draw_salmon(p, &prey);
    // Photophores along the belly catch the esca light.
    glow_pool(p, px2, py2 + 2 * p->u, 2.2 * p->u, 140, 220, 230, alpha * 0.8);
    glow_pool(p, px2 - 4 * p->u, py2 + 2 * p->u, 1.8 * p->u, 140, 220, 230, alpha * 0.55);
  }
  // Marine snow; flakes near the esca catch its light.
  for (int i = 0; i < 70; i++) {
    double px2 = rnd(i, 0, 1360) * p->w;
    double py2 = fmod(rnd(i, 0, 1361) * p->h + p->t * (4 + rnd(i, 0, 1362) * 9) * p->u,
                      (double)p->h);
    double dx = px2 - Esx, dy = py2 - Esy;
    double near = 1.0 - smooth(0.0, 0.15 * L, sqrt(dx * dx + dy * dy));
    blend(p, (int)px2, (int)py2, 140 + near * 60, 150 + near * 60, 165 + near * 55,
          0.3 * (0.4 + rnd(i, 0, 1363) * 0.6) + near * 0.4 * glow);
  }
}

// The bigfin squid, Magnapinna: huge lateral fins with travelling membranes,
// a flushing mantle, calm eyes, and ten elbow arms. All ten appendages are
// identical in the real animal (arms and tentacles indistinguishable) and
// all hold the elbow: proximal segment out near-perpendicular to the body,
// then the long distal filament straight down. On the strike the curtain
// parts and arms 4/5 whip toward the prey, tip first, over several frames —
// never a one-frame teleport.
static void megapinna(PhotoCtx *p, double mx, double my, double body, double amul,
                      double strike, double prey_x, double prey_y, bool full) {
  double flap = sin(p->t * 0.55);
  for (int side = -1; side <= 1; side += 2) {
    for (int lobe = 0; lobe < 2; lobe++) {
      double fl2 = sin(p->t * 0.55 - lobe * 0.4);
      double fw = body * (2.1 + 0.25 * fl2 * side) * (1.0 - lobe * 0.25);
      double fh = body * (0.85 - 0.12 * fl2 * side) * (1.0 - lobe * 0.2);
      double cx = mx + side * body * 1.15, cy = my - body * 0.25;
      // Fin membrane: a soft gradient lobe, lit at the root, thin at the rim.
      for (int y = (int)(cy - fh - 1); y <= (int)(cy + fh + 1); y++) {
        for (int x = (int)(cx - fw - 1); x <= (int)(cx + fw + 1); x++) {
          double nx = (x - cx) / fw, ny = (y - cy) / fh;
          double d = nx * nx + ny * ny;
          double cover = 1.0 - smooth(0.86, 1.03, d);
          if (cover <= 0) continue;
          double root = 1.0 - clamp01(fabs(nx));
          double grain = (noise(x / (5.0 * p->u), y / (5.0 * p->u), 1400 + lobe) - 0.5) * 0.1;
          double lit = 0.72 + root * 0.30 + grain;
          blend(p, x, y, 104 * lit, 80 * lit, 86 * lit,
                cover * amul * (0.34 - lobe * 0.10));
        }
      }
      // Rim highlight along the membrane edge.
      int steps = 40;
      for (int i = 0; i < steps; i++) {
        double a0 = i / (double)steps * SCENE_TAU, a1 = (i + 1) / (double)steps * SCENE_TAU;
        stroke(p, cx + cos(a0) * fw, cy + sin(a0) * fh,
               cx + cos(a1) * fw, cy + sin(a1) * fh,
               0.5 * p->u, 146, 118, 124, amul * 0.30);
      }
    }
    if (full) {
      double fw = body * (2.1 + 0.25 * flap * side);
      double fh = body * (0.85 - 0.12 * flap * side);
      for (int rib = 0; rib < 3; rib++) {
        double rf = (rib + 1) / 4.0;
        stroke(p, mx + side * body * 0.4, my - body * 0.25,
               mx + side * (body * 0.4 + fw * 1.6 * rf),
               my - body * 0.25 + (rf - 0.5) * fh * 1.4,
               0.5 * p->u, 126, 102, 108, amul * 0.22);
      }
    }
  }
  // Mantle, flushing pale on the strike, with chromatophore mottling.
  double mr = 128 + 60 * strike, mg = 102 + 60 * strike, mb = 106 + 55 * strike;
  ellipse_material(p, mx, my - body * 0.3, body * 0.55, body * 1.05,
                   mr, mg, mb, amul * 0.88, 1410);
  ellipse_material(p, mx - body * 0.1, my - body * 0.45, body * 0.32, body * 0.7,
                   156, 130, 132, amul * 0.55, 1411);
  // Head + big calm eyes with wet glints.
  ellipse_material(p, mx, my + body * 0.72, body * 0.62, body * 0.4,
                   122, 98, 102, amul * 0.92, 1412);
  for (int side = -1; side <= 1; side += 2) {
    ellipse_material(p, mx + side * body * 0.48, my + body * 0.7,
                     body * 0.2, body * 0.2, 16, 14, 20, amul * 0.95, 1413);
    glow_pool(p, mx + side * body * 0.44, my + body * 0.62,
              body * 0.05, 205, 215, 225, amul * 0.8);
  }
  // Ten elbow arms, all identical (as in the real animal): proximal segment
  // out to the joint near-perpendicular, then a long thin distal filament
  // hanging straight down, swaying with depth.
  int segs = full ? 16 : 8;
  for (int arm = 0; arm < 10; arm++) {
    double depth = arm / 9.0;
    double spread = (arm / 9.0 - 0.5) * 2.0 * (1.0 + strike * 0.5);
    double dim = (0.4 + depth * 0.6) * amul;
    double root_x = mx + spread * body * 0.5;
    double root_y = my + body * 1.0;
    // Outer arms hold the elbow wide and angular (near-perpendicular);
    // inner arms droop closer to vertical, as in the ROV footage.
    double outer = fabs(arm / 9.0 - 0.5) * 2.0;
    double ang = spread * (0.45 + outer * 0.85) +
                 sin(p->t * 0.11 + arm * 1.7) * 0.06 +
                 0.03 * sin(p->t * 0.09 + arm * 1.1);
    double prox = body * (1.2 + outer * 0.6 + rnd(arm, 0, 1420) * 0.6);
    double ex = root_x + sin(ang) * prox;
    double ey = root_y + cos(ang) * prox * 0.8;
    double ar = 138 * dim, ag = 112 * dim, ab = 116 * dim;
    stroke(p, root_x, root_y, ex, ey, 1.5 * p->u * dim + 0.5, ar, ag, ab, 0.85);
    ellipse_material(p, ex, ey, 1.6 * p->u * dim + 0.6, 1.4 * p->u * dim + 0.6,
                     164 * dim, 136 * dim, 140 * dim, 0.85, 1421 + arm);
    double hang = p->h * (full ? 0.5 + rnd(arm, 0, 1430) * 0.28 : 0.22);
    bool hunter = full && (arm == 4 || arm == 5) && strike > 0.01;
    double px = ex, py = ey;
    for (int seg = 1; seg <= segs; seg++) {
      double f = seg / (double)segs;
      double sway = sin(p->t * 0.23 + arm * 1.3 + f * 2.2) * f * f * 14 * p->u +
                    sin(p->t * 0.07 + arm) * f * 6 * p->u;
      double curl = smooth(0.82, 1.0, f) * 9 * p->u * sin(p->t * 0.07 + arm * 2.1);
      double nx = ex + sway + curl;
      double ny = ey + f * hang;
      if (hunter) {
        // Tip first: the far end of the filament leads the reach, the bend
        // travels down the arm behind it (f^3, not f^2). The strike envelope
        // ramps over ~2.5 s, so the whip plays across many frames.
        double reach = strike * f * f * f;
        nx += (prey_x - nx) * reach;
        ny += (prey_y - ny) * reach;
      }
      stroke(p, px, py, nx, ny, 1.1 * p->u * dim * (1.0 - f * 0.65) + 0.4,
             ar, ag, ab, 0.78 * (1.0 - f * 0.35));
      px = nx; py = ny;
    }
  }
}

// The 60 s hunt clock shared by kinds 20 and 21: prey enters 8-24 s, drifts
// into the curtain 24-38 s, the strike builds 37-40.5 s (a slow coil, then
// the whip — many frames, never a one-frame jump), the prey is taken into
// the mantle 40.5-43 s, and the animal settles 44-60 s.
static void megapina_hunt(PhotoCtx *p, double mx, double my, double body,
                          double *prey_x, double *prey_y, double *prey_a,
                          double *strike) {
  double ht = fmod(p->t, 60.0);
  *strike = smooth(37.0, 40.5, ht) * (1.0 - smooth(42.5, 47, ht));
  *prey_x = p->w * 0.9; *prey_y = p->h * 0.55; *prey_a = 0.0;
  if (ht > 8.0 && ht < 43.0) {
    double enter = smooth(8, 24, ht);
    double drift = smooth(24, 38, ht);
    *prey_x = p->w * (0.95 - 0.30 * enter - 0.13 * drift) +
              sin(p->t * 0.7 + 1.0) * 5 * p->u;
    *prey_y = p->h * (0.55 + 0.06 * sin(p->t * 0.3)) + sin(p->t * 0.9) * 4 * p->u;
    *prey_y += (my + body * 3.2 - *prey_y) * drift * 0.6;
    // The capture rides the same slow envelope as the arms: the tips close
    // on the prey, then draw it up into the mantle as the strike peaks.
    double cap = smooth(37.0, 40.5, ht);
    double lift = smooth(40.5, 43.0, ht);
    *prey_x += (mx - *prey_x) * cap;
    *prey_y += (my + body * 3.2 - *prey_y) * cap;
    *prey_x += (mx - *prey_x) * lift;
    *prey_y += (my + body * 0.9 - *prey_y) * lift;
    *prey_a = 0.8 * (1.0 - smooth(41.5, 43.0, ht));
  }
}

static void sediment_plain(PhotoCtx *p, double floor_y, double amp,
                           double r, double g, double b, bool tropical);

// Kind 14: the wreck. A canted trawler in dirty water — the hull is one
// implicit surface between a curved sheer and keel, shaded per pixel with
// five strake bands, seams, rust streaks, barnacle crust and portholes;
// deckhouse, wheelhouse, funnel, broken mast, rigging and torn net above.
static void wreck_scene(PhotoCtx *p) {
  open_water(p, 2);
  // Dirty green-grey water, not open blue: the wreck sits in murk.
  for (int y = 0; y < p->h; y++) {
    Uint8 *q = p->px + y * p->pitch;
    for (int x = 0; x < p->w; x++) {
      double r = q[0] * 0.9 + 8, g = q[1] * 1.5 + 14, b = q[2] * 1.3 + 16;
      q[0] = (Uint8)fmin(255, r); q[1] = (Uint8)fmin(255, g);
      q[2] = (Uint8)fmin(255, b); q += 4;
    }
  }
  double floor_y = p->h * 0.84;
  sediment_plain(p, floor_y, 10 * p->u, 30, 34, 38, false);
  double wx = p->w * 0.5, wy = floor_y - 6 * p->u;
  double hl = p->w * 0.34;
  double hh = 78.0 * p->u;
  double cant = -0.07, cc = cos(cant), cs = sin(cant);
  #define WPX(ox, oy) (wx + (ox) * cc - (oy) * cs)
  #define WPY(ox, oy) (wy + (ox) * cs + (oy) * cc)
  #define SHEER(f) (-hh * (0.42 - 0.10 * sin((f) * SCENE_PI) + 0.38 * (f) * (f)))
  #define KEEL(f) (-hh * 0.10 * (pow(1.0 - (f), 3.0) + pow((f), 4.0)))
  // Contact shadow on the sand.
  for (int y = (int)(floor_y - 6 * p->u); y <= (int)(floor_y + 14 * p->u); y++)
    for (int x = (int)(wx - hl * 1.05); x <= (int)(wx + hl * 1.05); x++) {
      double nx = (x - wx) / (hl * 1.05), ny = (y - (floor_y + 4 * p->u)) / (10 * p->u);
      double d = nx * nx + ny * ny;
      double cover = 1.0 - smooth(0.55, 1.05, d);
      if (cover > 0) blend(p, x, y, 5, 7, 9, cover * 0.55);
    }
  // Hull: one implicit surface. Invert the cant per pixel, find the station
  // f along the length, then the normalized depth between sheer and keel.
  // The steel sits near the vector original's (64,72,80): dark, wet, murky.
  static const double band_r[] = {66, 58, 50, 41, 32};
  static const double band_g[] = {74, 66, 57, 47, 37};
  static const double band_b[] = {82, 74, 64, 54, 43};
  int hx0 = (int)(wx - hl * 1.15), hx1 = (int)(wx + hl * 1.15);
  int hy0 = (int)(wy - hh * 0.75), hy1 = (int)(wy + hh * 0.35);
  for (int y = hy0; y <= hy1; y++) {
    for (int x = hx0; x <= hx1; x++) {
      double dx = x - wx, dy = y - wy;
      double ox = dx * cc + dy * cs, oy = -dx * cs + dy * cc;
      double f = (ox + hl) / (2.0 * hl);
      if (f < 0 || f > 1) continue;
      double top = SHEER(f), bot = KEEL(f);
      double q = (oy - top) / (bot - top + 1e-9);
      if (q < -0.02 || q > 1.02) continue;
      double cover = smooth(-0.02, 0.02, q) * (1.0 - smooth(0.98, 1.02, q));
      int band = (int)fmin(4.0, fmax(0.0, q * 5.0));
      double grain = (noise(x / (3.1 * p->u), y / (3.1 * p->u), 1600) - 0.5) * 0.14;
      // Moonlight rakes from the left, but the steel stays dark and wet.
      double rake = 0.78 + f * 0.14 + grain;
      double r = band_r[band] * rake, g = band_g[band] * rake, b = band_b[band] * rake;
      // Strake seams: dark valley + lit lip at each band boundary.
      double seam = fabs(q * 5.0 - (band + 1));
      if (band < 4 && seam < 0.06) {
        double k = 1.0 - seam / 0.06;
        r *= 1.0 - k * 0.5; g *= 1.0 - k * 0.5; b *= 1.0 - k * 0.5;
      } else if (band < 4 && seam < 0.12) {
        double k = 1.0 - (seam - 0.06) / 0.06;
        r += 15 * k; g += 17 * k; b += 19 * k;
      }
      // Rubbing strake: one dark band along mid-hull.
      if (fabs(q - 0.45) < 0.035) { r *= 0.45; g *= 0.45; b *= 0.45; }
      blend(p, x, y, r, g, b, cover * 0.97);
    }
  }
  // Raked stem: curved bow overhang, lit face.
  tri_material(p, WPX(hl, SHEER(1.0)), WPY(hl, SHEER(1.0)),
               WPX(hl * 1.12, SHEER(1.0) * 0.55), WPY(hl * 1.12, SHEER(1.0) * 0.55),
               WPX(hl * 0.9, KEEL(1.0)), WPY(hl * 0.9, KEEL(1.0)), 56, 64, 72, 0.97);
  tri_material(p, WPX(hl, SHEER(1.0)), WPY(hl, SHEER(1.0)),
               WPX(hl * 0.9, KEEL(1.0)), WPY(hl * 0.9, KEEL(1.0)),
               WPX(hl * 0.8, SHEER(0.9)), WPY(hl * 0.8, SHEER(0.9)), 47, 55, 63, 0.97);
  ellipse_material(p, WPX(hl * 0.9, SHEER(0.95) * 0.5), WPY(hl * 0.9, SHEER(0.95) * 0.5),
                   2.5 * p->u, 2.5 * p->u, 16, 20, 24, 0.9, 1601);
  // Lit sheer rail: a thin curved highlight along the deck edge only.
  for (int st = 0; st < 22; st++) {
    double f0 = st / 22.0, f1 = (st + 1) / 22.0;
    double x0 = -hl + 2 * hl * f0, x1 = -hl + 2 * hl * f1;
    stroke(p, WPX(x0, SHEER(f0)), WPY(x0, SHEER(f0)),
           WPX(x1, SHEER(f1)), WPY(x1, SHEER(f1)), 0.6 * p->u, 104, 116, 128, 0.45);
  }
  // Rust streaks under the fittings, and soft patches.
  for (int streak = 0; streak < 9; streak++) {
    double ox = -hl + rnd(streak, 0, 1602) * 2 * hl;
    double f = (ox + hl) / (2 * hl);
    double oy = SHEER(f) * (0.2 + rnd(streak, 0, 1603) * 0.4);
    double sl = (8 + rnd(streak, 0, 1604) * 18) * p->u;
    stroke(p, WPX(ox, oy), WPY(ox, oy), WPX(ox + 1 * p->u, oy + sl * 0.5),
           WPY(ox + 1 * p->u, oy + sl * 0.5), 0.8 * p->u, 122, 74, 44, 0.35);
    stroke(p, WPX(ox + 1 * p->u, oy + sl * 0.5), WPY(ox + 1 * p->u, oy + sl * 0.5),
           WPX(ox + 1.5 * p->u, oy + sl), WPY(ox + 1.5 * p->u, oy + sl),
           0.7 * p->u, 110, 68, 40, 0.15);
  }
  for (int patch = 0; patch < 4; patch++) {
    double ox = -hl + rnd(patch, 0, 1605) * 2 * hl;
    double f = (ox + hl) / (2 * hl);
    ellipse_material(p, WPX(ox, SHEER(f) * 0.5), WPY(ox, SHEER(f) * 0.5),
                     (4 + rnd(patch, 0, 1606) * 6) * p->u, 3 * p->u,
                     110, 72, 46, 0.35, 1607 + patch);
  }
  // Barnacle crust along the waterline + hydroid fuzz on the rail.
  for (int barn = 0; barn < 20; barn++) {
    double f = rnd(barn, 0, 1610);
    double ox = -hl + f * 2 * hl;
    double oy = SHEER(f) * 0.45 + rnd(barn, 0, 1611) * 4 * p->u;
    ellipse_material(p, WPX(ox, oy), WPY(ox, oy), 1.2 * p->u, 1.1 * p->u,
                     150, 148, 138, 0.5, 1612 + barn);
  }
  for (int fuzz = 0; fuzz < 8; fuzz++) {
    double f = rnd(fuzz, 0, 1620);
    double ox = -hl + f * 2 * hl;
    stroke(p, WPX(ox, SHEER(f)), WPY(ox, SHEER(f)),
           WPX(ox + 1 * p->u, SHEER(f) - 3 * p->u), WPY(ox + 1 * p->u, SHEER(f) - 3 * p->u),
           0.5 * p->u, 70, 88, 74, 0.6);
  }
  // Torn stern: a jagged void with curved ribs; two fish shelter inside.
  tri_material(p, WPX(-hl, SHEER(0.0)), WPY(-hl, SHEER(0.0)),
               WPX(-hl + hl * 0.24, -hh * 0.12), WPY(-hl + hl * 0.24, -hh * 0.12),
               WPX(-hl, KEEL(0.0)), WPY(-hl, KEEL(0.0)), 6, 10, 16, 0.95);
  for (int rib = 0; rib < 4; rib++) {
    double rx = -hl + hl * (0.03 + rib * 0.055);
    double f = (rx + hl) / (2 * hl);
    stroke(p, WPX(rx, SHEER(f) * 0.9), WPY(rx, SHEER(f) * 0.9),
           WPX(rx + hl * 0.015, -hh * 0.2), WPY(rx + hl * 0.015, -hh * 0.2),
           0.8 * p->u, 84, 92, 100, 0.85);
    stroke(p, WPX(rx + hl * 0.015, -hh * 0.2), WPY(rx + hl * 0.015, -hh * 0.2),
           WPX(rx + hl * 0.03, -hh * 0.05), WPY(rx + hl * 0.03, -hh * 0.05),
           0.7 * p->u, 74, 82, 90, 0.75);
  }
  for (int i = 0; i < 2; i++) {
    double fx = wx + (-hl + hl * 0.10 + i * hl * 0.06) * cc + sin(p->t * 0.8 + i) * 2 * p->u;
    double fy = wy + (-hh * 0.18 + i * 6 * p->u) * cc;
    Salmon shelter = {fx, fy, 9 * p->u, i ? 1.0 : -1.0, 0, p->t * 3.0 + i,
                      0.62, 0.6, 1630 + i, 1};
    draw_salmon(p, &shelter);
  }
  // Deckhouse: lit face, shaded stern end, roof line, door, windows.
  double dh_x = -hl * 0.34, dh_w = hl * 0.44, dh_h = 30 * p->u;
  double dh_deck = SHEER(0.33);
  tri_material(p, WPX(dh_x, dh_deck), WPY(dh_x, dh_deck),
               WPX(dh_x + dh_w, dh_deck), WPY(dh_x + dh_w, dh_deck),
               WPX(dh_x + dh_w, dh_deck - dh_h), WPY(dh_x + dh_w, dh_deck - dh_h),
               50, 57, 64, 0.97);
  tri_material(p, WPX(dh_x, dh_deck), WPY(dh_x, dh_deck),
               WPX(dh_x + dh_w, dh_deck - dh_h), WPY(dh_x + dh_w, dh_deck - dh_h),
               WPX(dh_x, dh_deck - dh_h), WPY(dh_x, dh_deck - dh_h), 50, 57, 64, 0.97);
  tri_material(p, WPX(dh_x, dh_deck), WPY(dh_x, dh_deck),
               WPX(dh_x, dh_deck - dh_h), WPY(dh_x, dh_deck - dh_h),
               WPX(dh_x + 6 * p->u, dh_deck - dh_h + 2 * p->u),
               WPY(dh_x + 6 * p->u, dh_deck - dh_h + 2 * p->u), 46, 53, 60, 0.9);
  stroke(p, WPX(dh_x, dh_deck - dh_h), WPY(dh_x, dh_deck - dh_h),
         WPX(dh_x + dh_w, dh_deck - dh_h), WPY(dh_x + dh_w, dh_deck - dh_h),
         0.7 * p->u, 108, 118, 128, 0.7);
  {
    double dx0 = dh_x + dh_w * 0.06;
    tri_material(p, WPX(dx0, dh_deck), WPY(dx0, dh_deck),
                 WPX(dx0 + 6 * p->u, dh_deck), WPY(dx0 + 6 * p->u, dh_deck),
                 WPX(dx0 + 6 * p->u, dh_deck - 12 * p->u), WPY(dx0 + 6 * p->u, dh_deck - 12 * p->u),
                 20, 24, 28, 0.95);
    tri_material(p, WPX(dx0, dh_deck), WPY(dx0, dh_deck),
                 WPX(dx0 + 6 * p->u, dh_deck - 12 * p->u), WPY(dx0 + 6 * p->u, dh_deck - 12 * p->u),
                 WPX(dx0, dh_deck - 12 * p->u), WPY(dx0, dh_deck - 12 * p->u), 20, 24, 28, 0.95);
  }
  for (int win = 0; win < 2; win++) {
    double ox = dh_x + dh_w * (0.3 + win * 0.35);
    tri_material(p, WPX(ox, dh_deck - dh_h * 0.7), WPY(ox, dh_deck - dh_h * 0.7),
                 WPX(ox + dh_w * 0.16, dh_deck - dh_h * 0.7), WPY(ox + dh_w * 0.16, dh_deck - dh_h * 0.7),
                 WPX(ox + dh_w * 0.16, dh_deck - dh_h * 0.35), WPY(ox + dh_w * 0.16, dh_deck - dh_h * 0.35),
                 10, 14, 18, 0.95);
    tri_material(p, WPX(ox, dh_deck - dh_h * 0.7), WPY(ox, dh_deck - dh_h * 0.7),
                 WPX(ox + dh_w * 0.16, dh_deck - dh_h * 0.35), WPY(ox + dh_w * 0.16, dh_deck - dh_h * 0.35),
                 WPX(ox, dh_deck - dh_h * 0.35), WPY(ox, dh_deck - dh_h * 0.35), 10, 14, 18, 0.95);
    stroke(p, WPX(ox, dh_deck - dh_h * 0.7), WPY(ox, dh_deck - dh_h * 0.7),
           WPX(ox + dh_w * 0.16, dh_deck - dh_h * 0.7), WPY(ox + dh_w * 0.16, dh_deck - dh_h * 0.7),
           0.5 * p->u, 120, 130, 140, 0.6);
    if (win == 1)
      stroke(p, WPX(ox, dh_deck - dh_h * 0.65), WPY(ox, dh_deck - dh_h * 0.65),
             WPX(ox + dh_w * 0.14, dh_deck - dh_h * 0.4), WPY(ox + dh_w * 0.14, dh_deck - dh_h * 0.4),
             0.5 * p->u, 150, 160, 170, 0.5);
  }
  // Wheelhouse with mullioned bridge window, radar stub, whip antenna.
  double wh_x = dh_x + dh_w * 0.15, wh_w = dh_w * 0.6, wh_h = 18 * p->u;
  tri_material(p, WPX(wh_x, dh_deck - dh_h), WPY(wh_x, dh_deck - dh_h),
               WPX(wh_x + wh_w, dh_deck - dh_h), WPY(wh_x + wh_w, dh_deck - dh_h),
               WPX(wh_x + wh_w, dh_deck - dh_h - wh_h), WPY(wh_x + wh_w, dh_deck - dh_h - wh_h),
               58, 65, 72, 0.97);
  tri_material(p, WPX(wh_x, dh_deck - dh_h), WPY(wh_x, dh_deck - dh_h),
               WPX(wh_x + wh_w, dh_deck - dh_h - wh_h), WPY(wh_x + wh_w, dh_deck - dh_h - wh_h),
               WPX(wh_x, dh_deck - dh_h - wh_h), WPY(wh_x, dh_deck - dh_h - wh_h),
               58, 65, 72, 0.97);
  stroke(p, WPX(wh_x + wh_w * 0.1, dh_deck - dh_h - wh_h * 0.65),
         WPY(wh_x + wh_w * 0.1, dh_deck - dh_h - wh_h * 0.65),
         WPX(wh_x + wh_w * 0.9, dh_deck - dh_h - wh_h * 0.65),
         WPY(wh_x + wh_w * 0.9, dh_deck - dh_h - wh_h * 0.65),
         1.3 * p->u, 10, 14, 18, 0.95);
  for (int mull = 1; mull < 4; mull++) {
    double mx2 = wh_x + wh_w * (0.1 + 0.8 * mull / 4.0);
    stroke(p, WPX(mx2, dh_deck - dh_h - wh_h * 0.75), WPY(mx2, dh_deck - dh_h - wh_h * 0.75),
           WPX(mx2, dh_deck - dh_h - wh_h * 0.55), WPY(mx2, dh_deck - dh_h - wh_h * 0.55),
           0.5 * p->u, 98, 106, 114, 0.9);
  }
  stroke(p, WPX(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h),
         WPY(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h),
         WPX(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h - 5 * p->u),
         WPY(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h - 5 * p->u),
         0.9 * p->u, 70, 78, 86, 0.9);
  ellipse_material(p, WPX(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h - 6 * p->u),
                   WPY(wh_x + wh_w * 0.7, dh_deck - dh_h - wh_h - 6 * p->u),
                   2 * p->u, 2 * p->u, 80, 88, 96, 0.9, 1640);
  stroke(p, WPX(wh_x + wh_w * 0.2, dh_deck - dh_h - wh_h),
         WPY(wh_x + wh_w * 0.2, dh_deck - dh_h - wh_h),
         WPX(wh_x + wh_w * 0.1, dh_deck - dh_h - wh_h - 12 * p->u),
         WPY(wh_x + wh_w * 0.1, dh_deck - dh_h - wh_h - 12 * p->u),
         0.5 * p->u, 60, 68, 76, 0.8);
  // Funnel: canted, dark band, ellipse top, rust streak down the aft side.
  double fu_x = dh_x + dh_w * 0.85;
  stroke(p, WPX(fu_x, dh_deck - dh_h), WPY(fu_x, dh_deck - dh_h),
         WPX(fu_x + 6 * p->u, dh_deck - dh_h - 22 * p->u),
         WPY(fu_x + 6 * p->u, dh_deck - dh_h - 22 * p->u),
         3.6 * p->u, 72, 78, 84, 0.97);
  stroke(p, WPX(fu_x + 4 * p->u, dh_deck - dh_h - 15 * p->u),
         WPY(fu_x + 4 * p->u, dh_deck - dh_h - 15 * p->u),
         WPX(fu_x + 5.5 * p->u, dh_deck - dh_h - 20 * p->u),
         WPY(fu_x + 5.5 * p->u, dh_deck - dh_h - 20 * p->u),
         3.6 * p->u, 26, 28, 30, 0.9);
  ellipse_material(p, WPX(fu_x + 6 * p->u, dh_deck - dh_h - 22 * p->u),
                   WPY(fu_x + 6 * p->u, dh_deck - dh_h - 22 * p->u),
                   3.5 * p->u, 1.5 * p->u, 20, 22, 24, 0.95, 1641);
  stroke(p, WPX(fu_x + 2 * p->u, dh_deck - dh_h - 4 * p->u),
         WPY(fu_x + 2 * p->u, dh_deck - dh_h - 4 * p->u),
         WPX(fu_x + 3 * p->u, dh_deck - dh_h + 8 * p->u),
         WPY(fu_x + 3 * p->u, dh_deck - dh_h + 8 * p->u),
         0.6 * p->u, 122, 74, 44, 0.3);
  // Broken mast forward with crosstree, derrick boom and hanging net.
  double mast_x = hl * 0.35, mast_deck = SHEER(0.68);
  double mast_top = mast_deck - 70 * p->u;
  stroke(p, WPX(mast_x, mast_deck), WPY(mast_x, mast_deck),
         WPX(mast_x - 4 * p->u, mast_top), WPY(mast_x - 4 * p->u, mast_top),
         1.4 * p->u, 68, 74, 80, 0.95);
  stroke(p, WPX(mast_x - 9 * p->u, mast_top + 14 * p->u),
         WPY(mast_x - 9 * p->u, mast_top + 14 * p->u),
         WPX(mast_x + 5 * p->u, mast_top + 14 * p->u),
         WPY(mast_x + 5 * p->u, mast_top + 14 * p->u),
         0.9 * p->u, 62, 68, 74, 0.9);
  stroke(p, WPX(mast_x - 2 * p->u, mast_top + 20 * p->u),
         WPY(mast_x - 2 * p->u, mast_top + 20 * p->u),
         WPX(mast_x - 34 * p->u, mast_top + 44 * p->u),
         WPY(mast_x - 34 * p->u, mast_top + 44 * p->u),
         1.1 * p->u, 58, 64, 70, 0.9);
  double hang_sway = sin(p->t * 0.4) * 3 * p->u;
  stroke(p, WPX(mast_x - 4 * p->u, mast_top), WPY(mast_x - 4 * p->u, mast_top),
         WPX(mast_x + 26 * p->u + hang_sway, mast_top + 34 * p->u),
         WPY(mast_x + 26 * p->u + hang_sway, mast_top + 34 * p->u),
         1.2 * p->u, 62, 68, 74, 0.9);
  // Slack rigging to bow and deckhouse, plus a cargo wire off the derrick.
  for (int wire = 0; wire < 3; wire++) {
    double tx = wire == 0 ? hl * 0.95 : wire == 1 ? dh_x + dh_w * 0.5 : mast_x - 34 * p->u;
    double ty = wire == 0 ? SHEER(0.97) : wire == 1 ? dh_deck - dh_h - wh_h : mast_top + 60 * p->u;
    double sag = 10 * p->u + sin(p->t * 0.3 + wire * 2.0) * 2 * p->u;
    double mx2 = (mast_x - 4 * p->u + tx) * 0.5, my2 = (mast_top + ty) * 0.5 + sag;
    stroke(p, WPX(mast_x - 4 * p->u, mast_top), WPY(mast_x - 4 * p->u, mast_top),
           WPX(mx2, my2), WPY(mx2, my2), 0.45 * p->u, 60, 66, 72, 0.6);
    stroke(p, WPX(mx2, my2), WPY(mx2, my2), WPX(tx, ty), WPY(tx, ty),
           0.45 * p->u, 60, 66, 72, 0.6);
  }
  for (int strand = 0; strand < 4; strand++) {
    double nx = mast_x + 10 * p->u + strand * 6 * p->u + hang_sway * 0.6;
    double ny = mast_top + 20 * p->u;
    double nl = (26 + rnd(strand, 0, 1650) * 14) * p->u;
    double nsway = sin(p->t * 0.5 + strand) * 3 * p->u;
    stroke(p, WPX(nx, ny), WPY(nx, ny), WPX(nx + nsway, ny + nl), WPY(nx + nsway, ny + nl),
           0.45 * p->u, 74, 84, 78, 0.5);
    for (int knot = 1; knot < 4; knot++) {
      double kf = knot / 4.0;
      stroke(p, WPX(nx + nsway * kf - 3 * p->u, ny + nl * kf),
             WPY(nx + nsway * kf - 3 * p->u, ny + nl * kf),
             WPX(nx + nsway * kf + 3 * p->u, ny + nl * kf + 2 * p->u),
             WPY(nx + nsway * kf + 3 * p->u, ny + nl * kf + 2 * p->u),
             0.4 * p->u, 74, 84, 78, 0.4);
    }
  }
  // Anchor chain leading off the bow toward the sand.
  for (int link = 0; link < 6; link++) {
    double lf = link / 5.0;
    double lx = WPX(hl * 0.9 + lf * 20 * p->u, SHEER(0.95) * 0.5 + lf * hh * 0.6);
    double ly = WPY(hl * 0.9 + lf * 20 * p->u, SHEER(0.95) * 0.5 + lf * hh * 0.6);
    int steps = 10;
    for (int i = 0; i < steps; i++) {
      double a0 = i / (double)steps * SCENE_TAU, a1 = (i + 1) / (double)steps * SCENE_TAU;
      stroke(p, lx + cos(a0) * 1.6 * p->u, ly + sin(a0) * 1.6 * p->u,
             lx + cos(a1) * 1.6 * p->u, ly + sin(a1) * 1.6 * p->u,
             0.4 * p->u, 66, 72, 78, 0.7);
    }
  }
  // Kelp anchored on the canted rail.
  fish_kelp_plant(p, WPX(-hl * 0.7, SHEER(0.15)), WPY(-hl * 0.7, SHEER(0.15)) + 2 * p->u,
                  40 * p->u, 40, 0.6);
  fish_kelp_plant(p, WPX(hl * 0.55, SHEER(0.78)), WPY(hl * 0.55, SHEER(0.78)) + 2 * p->u,
                  30 * p->u, 41, 0.55);
  // Three portholes; the middle one still holds a green light.
  double glow = 0.5 + 0.5 * sin(p->t * 0.4);
  for (int port = 0; port < 3; port++) {
    double f = 0.3 + port * 0.2;
    double ox = -hl + f * 2 * hl, oy = SHEER(f) * 0.4;
    double px = WPX(ox, oy), py = WPY(ox, oy);
    int steps = 16;
    for (int i = 0; i < steps; i++) {
      double a0 = i / (double)steps * SCENE_TAU, a1 = (i + 1) / (double)steps * SCENE_TAU;
      stroke(p, px + cos(a0) * 5 * p->u, py + sin(a0) * 5 * p->u,
             px + cos(a1) * 5 * p->u, py + sin(a1) * 5 * p->u,
             0.6 * p->u, 110, 100, 66, 0.9);
      stroke(p, px + cos(a0) * 3.6 * p->u, py + sin(a0) * 3.6 * p->u,
             px + cos(a1) * 3.6 * p->u, py + sin(a1) * 3.6 * p->u,
             0.5 * p->u, 70, 76, 80, 0.9);
    }
    if (port == 1) {
      glow_pool(p, px, py, 3.2 * p->u, 60, 140, 100, 0.4 * glow);
      glow_pool(p, px, py, 9 * p->u, 80, 180, 120, 0.16 * glow);
    }
    stroke(p, WPX(ox, oy + 5 * p->u), WPY(ox, oy + 5 * p->u),
           WPX(ox + 1 * p->u, oy + 16 * p->u), WPY(ox + 1 * p->u, oy + 16 * p->u),
           0.6 * p->u, 122, 74, 44, 0.3);
  }
  // Silt berm burying the keel.
  for (int y = (int)(wy - 6 * p->u); y <= (int)(wy + 18 * p->u); y++)
    for (int x = (int)(wx - hl * 0.9); x <= (int)(wx + hl * 0.9); x++) {
      double nx = (x - wx) / (hl * 0.9), ny = (y - (wy + 6 * p->u)) / (12 * p->u);
      double d = nx * nx + ny * ny;
      double cover = 1.0 - smooth(0.6, 1.05, d);
      if (cover > 0) blend(p, x, y, 24, 26, 28, cover * 0.9);
    }
  // Debris: fallen plates and a barrel on the sand.
  for (int i = 0; i < 3; i++) {
    double dx = rnd(i, 0, 1660) * p->w;
    double dy = floor_y + 3 * p->u;
    tri_material(p, dx - 7 * p->u, dy, dx + 7 * p->u, dy - 2 * p->u,
                 dx + 5 * p->u, dy + 4 * p->u, 52, 58, 64, 0.85);
  }
  {
    double bx2 = p->w * 0.18, by2 = floor_y + 2 * p->u;
    ellipse_material(p, bx2, by2, 8 * p->u, 5 * p->u, 58, 52, 46, 0.9, 1661);
    stroke(p, bx2 - 7 * p->u, by2, bx2 + 7 * p->u, by2, 0.5 * p->u, 36, 32, 28, 0.8);
  }
  // Foreground rock silhouette lower-left with kelp; far mast stump right.
  ellipse_material(p, p->w * 0.06, p->h * 0.98, 90 * p->u, 40 * p->u, 6, 9, 12, 0.95, 1662);
  fish_kelp_plant(p, p->w * 0.08, p->h * 0.96, 60 * p->u, 42, 0.8);
  {
    double mx2 = p->w * 0.9, my2 = floor_y;
    stroke(p, mx2, my2, mx2 + 6 * p->u, my2 - 50 * p->u, 1.3 * p->u, 20, 26, 32, 0.5);
  }
  #undef KEEL
  #undef SHEER
  #undef WPY
  #undef WPX
  // The school above the deck: residents, never in the steel.
  for (int i = 0; i < 8; i++) {
    double fx = wx - hl * 0.6 + rnd(i, 0, 1670) * hl * 1.2 + sin(p->t * 0.6 + i) * 5 * p->u;
    double fy = wy - hh * 0.55 - (14 + rnd(i, 0, 1671) * 22) * p->u +
                sin(p->t * 0.5 + i * 1.3) * 3 * p->u;
    Salmon resident = {fx, fy, (10 + rnd(i, 0, 1672) * 6) * p->u, i % 2 ? 1.0 : -1.0,
                       0, p->t * 4.0 + i, 0.72, 0.75, 1673 + i, 1};
    draw_salmon(p, &resident);
  }
  // The wanderer: enters off the left, inspects the bow, leaves off the right.
  {
    double f = fmod(p->t * 0.055, 1.45) - 0.22;
    double fx = f * p->w;
    double fy = wy - hh * 1.1 + sin(f * 6.0) * 10 * p->u;
    double pitch = cos(f * 6.0) * 0.10;
    Salmon wanderer = {fx, fy, 22 * p->u, 1, pitch, p->t * 4.5, 0.92, 0.85, 1680, 1};
    draw_salmon(p, &wanderer);
  }
  // Murk: a green-grey veil, drifting silt banks, and an edge vignette so
  // visibility falls off before the frame — you see the wreck, not the sea.
  for (int y = 0; y < p->h; y++)
    for (int x = 0; x < p->w; x++)
      blend(p, x, y, 14, 22, 24, 0.16);
  for (int bank = 0; bank < 4; bank++) {
    double drift = sin(p->t * (0.05 + rnd(bank, 0, 1690) * 0.04) + bank * 2.1);
    double bx2 = p->w * (0.15 + bank * 0.24) + drift * 30 * p->u;
    double by2 = floor_y - (6 + rnd(bank, 0, 1691) * 26) * p->u;
    double rx = (70 + rnd(bank, 0, 1692) * 60) * p->u;
    double ry = (14 + rnd(bank, 0, 1693) * 10) * p->u;
    for (int y = (int)(by2 - ry); y <= (int)(by2 + ry); y++)
      for (int x = (int)(bx2 - rx); x <= (int)(bx2 + rx); x++) {
        double nx = (x - bx2) / rx, ny = (y - by2) / ry;
        double d = nx * nx + ny * ny;
        double cover = 1.0 - smooth(0.4, 1.05, d);
        if (cover > 0) blend(p, x, y, 18, 26, 26, cover * 0.22);
      }
  }
  for (int y = 0; y < p->h; y++) {
    for (int x = 0; x < p->w; x++) {
      double ex = fmin(x, p->w - 1 - x) / (78.0 * p->u);
      double ey = fmin(y, p->h - 1 - y) / (78.0 * p->u);
      double v = 1.0 - fmin(1.0, fmin(ex, ey));
      if (v > 0) blend(p, x, y, 4, 8, 10, v * v * 0.28);
    }
  }
  particles(p, false);
}

// A 3x5 bitmap glyph cell for the ROV HUD, drawn as a filled rect so it
// stays legible at any raster scale (single pixels vanish on upscale).
static void hud_rect(PhotoCtx *p, double x, double y, double w, double h,
                     double r, double g, double b, double a) {
  int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w + 0.5), y1 = (int)(y + h + 0.5);
  for (int yy = y0; yy <= y1; yy++)
    for (int xx = x0; xx <= x1; xx++)
      blend(p, xx, yy, r, g, b, a);
}

static int hud_glyph_index(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  switch (c) {
    case 'C': return 10; case 'O': return 11; case 'I': return 12;
    case 'P': return 13; case 'A': return 14; case 'R': return 15;
    case 'E': return 16; case ':': return 17; case '-': return 18;
    case '.': return 19; case 'T': return 20; case 'U': return 21;
    case 'V': return 22; case 'M': return 23; case 'L': return 24;
    case 'J': return 25; case 'S': return 26; case 'H': return 27;
    case 'D': return 28; case 'Y': return 29; case 'G': return 30;
    case 'N': return 31; default: return 12;
  }
}

static void hud_text(PhotoCtx *p, double x, double y, const char *text,
                     double cw, double ch, double adv,
                     double r, double g, double b, double a) {
  static const Uint8 glyphs[][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,3,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,2,2}, {7,5,7,5,7}, {7,5,7,1,7},
    {7,4,4,4,7}, {7,5,5,5,7}, {2,2,2,2,2}, {7,5,7,4,4}, {7,5,7,5,5},
    {7,5,6,5,5}, {7,4,7,4,7}, {0,2,0,2,0}, {0,0,7,0,0}, {0,0,0,0,2},
    {7,2,2,2,2}, {5,5,5,5,7}, {5,5,5,5,2}, {5,7,7,5,5}, {4,4,4,4,7},
    {1,1,1,5,7}, {7,4,7,1,7}, {5,5,7,5,5}, {6,5,5,5,6}, {5,5,2,2,2},
    {7,4,5,5,7}, {5,7,7,5,5},
  };
  double cx = x;
  for (const char *q = text; *q; q++) {
    if (*q == ' ') { cx += adv * 0.7; continue; }
    int gi = hud_glyph_index(*q);
    for (int row = 0; row < 5; row++)
      for (int col = 0; col < 3; col++)
        if (glyphs[gi][row] & (4 >> col))
          hud_rect(p, cx + col * cw, y + row * ch, cw, ch, r, g, b, a);
    cx += adv;
  }
}

// Kind 21: the same Megapina hunt through a rover's camera — lamp-lit
// animal, snow blowing past, and the navigation display overlaid.
// Kept for reference: this kind renders the painted vector scene by request.
[[maybe_unused, deprecated("kept for reference only — this kind renders the painted vector scene by owner request; re-wiring it needs an explicit owner decision")]]
static void megapina_rov_scene(PhotoCtx *p) {
  open_water(p, 2);
  shade_water(p, 0.8);
  double drift_x = sin(p->t * 0.11) * 8 * p->u;
  double drift_y = sin(p->t * 0.09 + 1.0) * 6 * p->u;
  double mx = p->w * 0.5 + drift_x;
  double my = p->h * 0.26 + drift_y;
  double body = 34.0 * p->u;
  double prey_x, prey_y, prey_a, strike;
  megapina_hunt(p, mx, my, body, &prey_x, &prey_y, &prey_a, &strike);
  // The rover's lamps: two wide soft pools converging on the animal.
  glow_pool(p, mx - body * 1.5, my + body, body * 3.6, 150, 160, 175, 0.12);
  glow_pool(p, mx + body * 1.5, my + body, body * 3.6, 150, 160, 175, 0.12);
  megapinna(p, mx, my, body, 1.0, strike, prey_x, prey_y, true);
  if (prey_a > 0.02) {
    Salmon prey = {prey_x, prey_y, 12 * p->u, -1, 0, p->t * 7.0, 0.92, prey_a, 1450, 1};
    draw_salmon(p, &prey);
  }
  // Snow blowing past the camera, faster and nearer than kind 20.
  for (int i = 0; i < 50; i++) {
    double px = fmod(rnd(i, 0, 1460) * p->w + p->t * (6 + rnd(i, 0, 1461) * 10) * p->u,
                     (double)p->w);
    double py = fmod(rnd(i, 0, 1462) * p->h + p->t * (3 + rnd(i, 0, 1463) * 6) * p->u,
                     (double)p->h);
    double edge = smooth(0, 30 * p->u, px) * (1.0 - smooth(p->w - 30 * p->u, p->w, px));
    blend(p, (int)px, (int)py, 190, 200, 210, 0.35 * edge);
  }
  // ---- The navigation display ----
  double hr = 170, hg = 220, hb = 190;
  double pad = 14 * p->u;
  double cw = 2.4 * p->u, ch = 2.0 * p->u;
  double adv = cw * 3 + 2 * p->u;
  double lh = ch * 5 + 3 * p->u;
  const char *lines[] = {"DEPTH 2437M", "HDG 214", "TEMP 1.8C", "ALT 12M"};
  for (int line = 0; line < 4; line++)
    hud_text(p, pad, pad + line * lh, lines[line], cw, ch, adv, hr, hg, hb, 0.85);
  // Compass tape across the top centre.
  {
    double tape_w = p->w * 0.3, tape_x = p->w * 0.5 - tape_w * 0.5, tape_y = pad;
    double tape_h = ch * 5;
    stroke(p, tape_x, tape_y + tape_h, tape_x + tape_w, tape_y + tape_h,
           0.5 * p->u, hr, hg, hb, 0.5);
    double hdg = fmod(214.0 + p->t * 0.2, 360.0);
    for (int tick = -4; tick <= 4; tick++) {
      double tx = tape_x + tape_w * 0.5 + tick * tape_w * 0.1 -
                  fmod(hdg, 10.0) * tape_w * 0.01;
      stroke(p, tx, tape_y + tape_h * 0.6, tx, tape_y + tape_h,
             0.5 * p->u, hr, hg, hb, 0.6);
    }
    tri_material(p, p->w * 0.5 - 3 * p->u, tape_y + tape_h + 3 * p->u,
                 p->w * 0.5 + 3 * p->u, tape_y + tape_h + 3 * p->u,
                 p->w * 0.5, tape_y + tape_h, hr, hg, hb, 0.8);
  }
  // Corner brackets on the animal.
  {
    double chx = mx, chy = my + body * 0.5, cr = body * 1.6;
    for (int q = 0; q < 4; q++) {
      double a0 = q * SCENE_PI / 2.0 + 0.3, a1 = q * SCENE_PI / 2.0 + SCENE_PI / 2.0 - 0.3;
      double x0 = chx + cos(a0) * cr, y0 = chy + sin(a0) * cr;
      double x1 = chx + cos(a1) * cr, y1 = chy + sin(a1) * cr;
      stroke(p, x0, y0, x0 + (chx - x0) * 0.15, y0 + (chy - y0) * 0.15,
             0.6 * p->u, hr, hg, hb, 0.5);
      stroke(p, x1, y1, x1 + (chx - x1) * 0.15, y1 + (chy - y1) * 0.15,
             0.6 * p->u, hr, hg, hb, 0.5);
    }
  }
  // REC dot + timecode, bottom left.
  {
    double blink = fmod(p->t, 1.0) < 0.6 ? 1.0 : 0.2;
    glow_pool(p, pad, p->h - pad, 3.2 * p->u, 230, 80, 70, 0.9 * blink);
    int secs = (int)p->t;
    char tc[16];
    snprintf(tc, sizeof tc, "%02d:%02d:%02d", secs / 3600, (secs / 60) % 60, secs % 60);
    hud_text(p, pad + 8 * p->u, p->h - pad - ch * 5, tc, cw, ch, adv, hr, hg, hb, 0.85);
  }
  // Frame corners, like the camera housing.
  for (int corner = 0; corner < 4; corner++) {
    double cx = corner % 2 == 0 ? pad * 0.5 : p->w - pad * 0.5;
    double cy = corner < 2 ? pad * 0.5 : p->h - pad * 0.5;
    double dx = corner % 2 == 0 ? 1 : -1, dy = corner < 2 ? 1 : -1;
    stroke(p, cx, cy, cx + dx * 10 * p->u, cy, 0.6 * p->u, hr, hg, hb, 0.4);
    stroke(p, cx, cy, cx, cy + dy * 10 * p->u, 0.6 * p->u, hr, hg, hb, 0.4);
  }
}

static void megapina_scene(PhotoCtx *p) {
  open_water(p, 2);
  // Bathyal dark: the water column sinks toward black with depth, and a
  // soft vignette closes the edges in — the animal hangs in a pool of
  // almost-nothing, ominous, not lit like a tank.
  for (int y = 0; y < p->h; y++) {
    double d = y / (double)p->h;
    double sink = 0.85 - d * 0.45;
    Uint8 *q = p->px + y * p->pitch;
    for (int x = 0; x < p->w; x++) {
      double ex = (x / (double)p->w - 0.5) * 2.0;
      double ey = (d - 0.42) * 1.6;
      double vig = 1.0 - 0.38 * clamp01(ex * ex + ey * ey - 0.35);
      double k = sink * vig;
      q[0] = (Uint8)(q[0] * k); q[1] = (Uint8)(q[1] * k);
      q[2] = (Uint8)(q[2] * k); q += 4;
    }
  }
  double mx = p->w * (0.5 + 0.06 * sin(p->t * 0.05) + 0.02 * sin(p->t * 0.017));
  double my = p->h * (0.24 + 0.03 * sin(p->t * 0.04 + 1.0));
  double body = 34.0 * p->u;
  double prey_x, prey_y, prey_a, strike;
  megapina_hunt(p, mx, my, body, &prey_x, &prey_y, &prey_a, &strike);
  // The far animal first, behind the snow — barely there.
  megapinna(p, p->w * (0.82 + 0.02 * sin(p->t * 0.03)),
            p->h * (0.52 + 0.02 * sin(p->t * 0.025 + 1.0)),
            12.0 * p->u, 0.15, 0.0, 0, 0, false);
  glow_pool(p, mx, my, body * 3.0, 70, 62, 82, 0.07);
  megapinna(p, mx, my, body, 0.88, strike, prey_x, prey_y, true);
  if (prey_a > 0.02) {
    Salmon prey = {prey_x, prey_y, 12 * p->u, -1, 0, p->t * 7.0, 0.78, prey_a, 1440, 1};
    draw_salmon(p, &prey);
    glow_pool(p, prey_x, prey_y + 2 * p->u, 2 * p->u, 140, 200, 220, prey_a * 0.5);
  }
  // Marine snow in three parallax layers, dimmer in the dark.
  for (int i = 0; i < 40; i++) {
    double px = rnd(i, 0, 1441) * p->w + sin(p->t * 0.1 + i) * 4 * p->u;
    double py = fmod(rnd(i, 0, 1442) * p->h + p->t * 1.0 * p->u, (double)p->h);
    blend(p, (int)px, (int)py, 150, 155, 165, 0.09);
  }
  for (int i = 0; i < 25; i++) {
    double px = rnd(i, 0, 1443) * p->w + sin(p->t * 0.12 + i) * 5 * p->u;
    double py = fmod(rnd(i, 0, 1444) * p->h + p->t * 2.5 * p->u, (double)p->h);
    blend(p, (int)px, (int)py, 155, 160, 170, 0.18);
  }
  for (int i = 0; i < 8; i++) {
    double px = rnd(i, 0, 1445) * p->w + sin(p->t * 0.15 + i) * 6 * p->u;
    double py = fmod(rnd(i, 0, 1446) * p->h + p->t * 4.5 * p->u, (double)p->h);
    glow_pool(p, px, py, 2.2 * p->u, 165, 170, 180, 0.3);
  }
}

// A sea cucumber lying on the sediment: one continuous leathery cylinder
// shaded per pixel — peristaltic swell, paler sole, dorsal sheen, ambulacral
// grooves, waving tube feet, papillae (tall warts or low knobs), a crown of
// peltate feeding tentacles that dabs the sand and carries grains back.
static void cucumber(PhotoCtx *p, double cx, double cy, double len, double dir,
                     bool warty, double br, double bg, double bb, double a) {
  double hgt = len * 0.20;
  double wave_t = p->t * 0.45;
  #define CU_R(f) (1.0 + 0.08 * sin(wave_t - (f) * 5.0) * (0.3 + 0.7 * (f)))
  #define CU_Y(f) (cy - hgt * (0.12 * sin((f) * SCENE_PI)))
  #define CU_X(f) (cx + dir * len * ((f) - 0.5))
  // Real silhouette: both ends rounded, the posterior (f=1) fuller and
  // blunter than the mouth end — no thin tail. Asymmetric sine power.
  #define CU_TAPER(f) (0.05 + 0.95 * pow(sin((f) * SCENE_PI), 0.75 - 0.45 * (f)))
  #define CU_RH(f) (hgt * 0.5 * CU_TAPER(f) * CU_R(f))
  // Contact shadow hugging the sole — the body RESTS on the bed, so the
  // shadow sits right under the widest part, tight, not a hover gap.
  for (int y = (int)(cy + hgt * 0.42); y <= (int)(cy + hgt * 0.62); y++) {
    for (int x = (int)(cx - len * 0.52); x <= (int)(cx + len * 0.52); x++) {
      double nx = (x - cx) / (len * 0.52), ny = (y - (cy + hgt * 0.50)) / (hgt * 0.10);
      double d = nx * nx + ny * ny;
      double cover = 1.0 - smooth(0.6, 1.05, d);
      if (cover > 0) blend(p, x, y, 8, 10, 12, cover * a * 0.45);
    }
  }
  // Body: one implicit surface. For each column find f along the spine,
  // then shade by normalized height — dorsal light, flank, paler sole.
  int x0 = (int)(cx - len * 0.52), x1 = (int)(cx + len * 0.52);
  for (int x = x0; x <= x1; x++) {
    // No clamping: past the body ends there is no body, so the silhouette
    // closes to a rounded tip instead of a constant-height stub.
    double f = (x - cx) / (dir * len) + 0.5;
    if (f < 0.0 || f > 1.0) continue;
    double sy = CU_Y(f), rh = CU_RH(f);
    if (rh < 0.5) continue;
    for (int y = (int)(sy - rh - 1); y <= (int)(sy + rh + 1); y++) {
      double ny = (y - sy) / rh;
      double cover = 1.0 - smooth(0.94, 1.03, fabs(ny));
      if (cover <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double grain = (noise(x / (3.4 * p->u), y / (3.4 * p->u), 1500) - 0.5) * 0.16;
      double mottle = (noise(x / (26.0 * p->u), y / (14.0 * p->u), 1501) - 0.5) * 0.14;
      // Lit from above: dorsal sheen, mid flank, paler ventral sole.
      double lit = 0.62 + nz * 0.30 - ny * 0.16 + grain + mottle;
      double r = br * lit, g = bg * lit, b = bb * lit;
      if (ny < -0.55) {           // dorsal sheen band
        double k = smooth(-0.55, -0.95, ny) * 0.35;
        r += (br * 0.5 + 26) * k; g += (bg * 0.45 + 22) * k; b += (bb * 0.4 + 18) * k;
      } else if (ny > 0.30) {     // sole
        double k = smooth(0.30, 0.85, ny) * 0.7;
        r += (br * 0.25 + 18) * k; g += (bg * 0.2 + 15) * k; b += (bb * 0.15 + 12) * k;
      }
      // Ambulacral grooves: three faint longitudinal valleys.
      for (int row = -1; row <= 1; row++) {
        double gy = row * 0.28;
        double gd = fabs(ny - gy);
        if (gd < 0.035) {
          double k = (1.0 - gd / 0.035) * 0.22;
          r *= 1.0 - k; g *= 1.0 - k; b *= 1.0 - k;
        }
      }
      blend(p, x, y, r, g, b, cover * a);
    }
  }
  // Tube feet along the sole, each gently waving with a pale tip. Anchored
  // to the TRUE tapered surface (CU_RH), so none float off the body ends.
  for (int i = 0; i < 22; i++) {
    double f = 0.10 + (i / 21.0) * 0.80;
    double x = CU_X(f), y = CU_Y(f) + CU_RH(f) * 0.92;
    double wig = sin(p->t * 1.3 + i * 0.9) * 2 * p->u;
    double fl = (3 + rnd(i, 0, 1502) * 3) * p->u;
    stroke(p, x, y, x + wig, y + fl, 0.8 * p->u,
           br * 1.3 + 30, bg * 1.25 + 26, bb * 1.2 + 22, a * 0.8);
    ellipse_material(p, x + wig, y + fl, 1.2 * p->u, 1.0 * p->u,
                     br * 1.4 + 40, bg * 1.35 + 34, bb * 1.3 + 28, a * 0.8, 1503 + i);
  }
  // Papillae: tall conical warts (California) or low knobs (tropical),
  // each with a lit apex.
  int pap_n = warty ? 34 : 16;
  for (int i = 0; i < pap_n; i++) {
    double f = 0.10 + rnd(i, 0, 1510) * 0.80;
    double x = CU_X(f);
    // Anchor to the TRUE tapered surface so papillae sit ON the body, never
    // floating above it near the ends (the old detached-dots glitch).
    double top = CU_Y(f) - CU_RH(f) * 0.92;
    double ph = (warty ? 6 + rnd(i, 0, 1511) * 8 : 2 + rnd(i, 0, 1511) * 2.5) * p->u;
    double pw = (warty ? 3.0 : 2.0) * p->u;
    double sway = sin(p->t * 0.8 + i) * 0.8 * p->u;
    tri_material(p, x - pw, top + 0.5 * p->u, x + pw, top + 0.5 * p->u,
                 x + sway, top - ph, br * 1.15 + 14, bg * 1.1 + 12, bb * 1.05 + 10, a * 0.9);
    // A matte lit apex, not a glow — papillae are flesh, not fairy lights.
    blend(p, (int)(x + sway), (int)(top - ph), br * 1.3 + 30, bg * 1.25 + 26,
          bb * 1.2 + 22, a * 0.6);
  }
  // Mouth: at the snout tip, ON the sand line — the crown fans forward from
  // here along the bed, no vertical drop, no floating stub.
  double mx = CU_X(0.0), my = cy + hgt * 0.50;
  blend(p, (int)mx, (int)my, br * 0.35, bg * 0.35, bb * 0.35, a * 0.85);
  int tent_n = warty ? 12 : 10;
  for (int i = 0; i < tent_n; i++) {
    double spread = (i / (tent_n - 1.0) - 0.5) * 1.5;
    double cyc = fmod(p->t * 0.22 + rnd(i, 0, 1521), 1.0);
    // The feeding cycle, made VISIBLE: reach out (0-0.35), dab and load up
    // (0.35-0.55), then the whole tentacle RETRACTS — tip and shield come
    // back to the mouth (0.55-0.9), the load rides the shield in and is
    // wiped off. The arm shortens with the tip, so the curl reads.
    double reach = smooth(0.0, 0.35, cyc) * (1.0 - smooth(0.55, 0.90, cyc));
    double tl = (13 + reach * 14 + rnd(i, 0, 1523) * 8) * p->u;
    double sway = sin(p->t * 0.5 + i * 1.3) * 0.6 * p->u;
    double sand_y = cy + hgt * 0.50;
    double tx = mx - dir * tl;
    double ty = sand_y + spread * 1.2 * p->u + sway;
    // Draw as two strokes with a slight downward bow, a soft arm on the sand.
    // Flesh tones close to the body (the old +55/+70 offsets clipped red to
    // 255 and read as a detached orange speck on the dark sand).
    double midx = (mx + tx) / 2.0, midy = (my + ty) / 2.0 + 1.2 * p->u;
    stroke(p, mx, my, midx, midy, 1.1 * p->u,
           br * 1.05 + 12, bg * 1.05 + 10, bb * 1.05 + 8, a * 0.9);
    stroke(p, midx, midy, tx, ty, 1.0 * p->u,
           br * 1.05 + 12, bg * 1.05 + 10, bb * 1.05 + 8, a * 0.9);
    // Peltate tip: a small flattened shield dabbing the sand, not a ball.
    double sw = 2.6 * p->u;
    stroke(p, tx - sw, ty, tx + sw, ty, 1.5 * p->u,
           br * 1.12 + 18, bg * 1.1 + 14, bb * 1.08 + 10, a * 0.9);
    // The sand load: a small cluster of grains on the shield (a filled disc
    // plus two offset grains — big enough to read at the scene's unit, not a
    // sub-pixel speck). It rides the shield back to the mouth on the return.
    double load_r = 1.8 * p->u;
    if (cyc > 0.35 && cyc < 0.55) {
      ellipse_material(p, tx, ty - 1.6 * p->u, load_r, load_r * 0.8,
                       172, 156, 116, a * 0.9, 1524 + i);
      blend(p, (int)(tx + 1.6 * p->u), (int)(ty - 1.2 * p->u), 150, 138, 100, a * 0.8);
      blend(p, (int)(tx - 1.4 * p->u), (int)(ty - 0.8 * p->u), 158, 144, 106, a * 0.7);
    }
    if (cyc > 0.55 && cyc < 0.90) {
      // The load stays ON the retracting shield all the way to the mouth.
      ellipse_material(p, tx, ty - 1.6 * p->u, load_r, load_r * 0.8,
                       172, 156, 116, a * 0.9, 1524 + i);
      blend(p, (int)(tx + 1.6 * p->u), (int)(ty - 1.2 * p->u), 150, 138, 100, a * 0.8);
    }
    if (cyc > 0.88 && cyc < 0.97) {
      // Wiped into the mouth: a brief bright dab at the mouth itself.
      ellipse_material(p, mx, my, 2.0 * p->u, 1.6 * p->u, 168, 152, 112, a * 0.7, 1526 + i);
    }
  }
  // Anus: a tiny opening at the far end, not a raised ellipse — just a speck.
  blend(p, (int)CU_X(1.0), (int)CU_Y(1.0), br * 0.4, bg * 0.4, bb * 0.4, a * 0.8);
  #undef CU_RH
  #undef CU_TAPER
  #undef CU_X
  #undef CU_Y
  #undef CU_R
}

// Sediment plain with an undulating crest, grain and scattered pebbles.
static void sediment_plain(PhotoCtx *p, double floor_y, double amp,
                           double r, double g, double b, bool tropical) {
  for (int y = (int)(floor_y - amp - 6 * p->u); y < p->h; y++) {
    for (int x = 0; x < p->w; x++) {
      double crest = floor_y + sin(x / (110.0 * p->u) + 0.7) * amp * 0.6 +
                     sin(x / (43.0 * p->u) + 2.1) * amp * 0.4;
      double cover = smooth(crest - 3 * p->u, crest + 6 * p->u, y);
      if (cover <= 0) continue;
      double z = clamp01((y - crest) / (p->h - crest + 1));
      double grain = (noise(x / (2.4 * p->u), y / (2.4 * p->u), 1540) - 0.5) * 0.18;
      double ripple = tropical ? sin(x / (27.0 * p->u) + sin(y / (41.0 * p->u))) * 0.05 : 0;
      double caustic = tropical ?
          pow(fmax(0.0, sin(x / (31.0 * p->u) + p->t * 0.22) *
                        sin(y / (27.0 * p->u) - p->t * 0.18)), 10.0) * 0.16 : 0;
      double lit = 0.92 - z * 0.35 + grain + ripple + caustic;
      blend(p, x, y, r * lit, g * lit, b * lit, cover * 0.96);
    }
  }
}

static void cucumber_california_scene(PhotoCtx *p) {
  // Cold green-gold kelp light over a sediment plain. Seeded diagonal rays
  // (salts 1920-1924) so the slant/spacing/phase vary per run, with a slow
  // amplitude wave so the shafts are irregular, not an even comb.
  double slant = 0.16 + rnd(0, 0, 1920) * 0.18;       // 0.16..0.34
  double space = 74.0 + rnd(1, 0, 1921) * 30.0;       // 74..104 px
  double phase = p->t * 0.05 + rnd(2, 0, 1922) * 6.0;
  double inv_space = 1.0 / (space * p->u);
  double mod_k = 1.0 / (space * p->u * (2.3 + rnd(3, 0, 1923) * 2.4));
  double mod_ph = rnd(4, 0, 1924) * 6.0;
  for (int y = 0; y < p->h; y++) {
    double d = y / (double)p->h;
    double ray_y = y * slant * inv_space + phase;
    double mod_y = y * slant * mod_k + p->t * 0.05 + mod_ph;
    for (int x = 0; x < p->w; x++) {
      double n = noise(x / (140.0 * p->u), y / (110.0 * p->u), 1550) - 0.5;
      double ray = pow(fmax(0.0, sin(x * inv_space + ray_y)), 16.0);
      ray *= 0.35 + 0.65 * fmax(0.0, sin(x * mod_k + mod_y));
      double r = 16 - d * 10 + n * 7 + ray * 6;
      double g = 46 - d * 28 + n * 11 + ray * 10;
      double b = 40 - d * 24 + n * 9 + ray * 6;
      Uint8 *q = p->px + y * p->pitch + x * 4;
      q[0] = (Uint8)fmax(0, fmin(255, r)); q[1] = (Uint8)fmax(0, fmin(255, g));
      q[2] = (Uint8)fmax(0, fmin(255, b)); q[3] = 255;
    }
  }
  double floor_y = p->h * 0.80;
  sediment_plain(p, floor_y, 12 * p->u, 62, 66, 48, false);
  for (int i = 0; i < 60; i++) {
    double gx = rnd(i, 0, 1551) * p->w;
    double gy = floor_y + rnd(i, 0, 1552) * (p->h - floor_y) * 0.8;
    blend(p, (int)gx, (int)gy, 92, 90, 62, 0.3 + rnd(i, 0, 1553) * 0.3);
  }
  ellipse_material(p, p->w * 0.12, floor_y - 6 * p->u, 26 * p->u, 16 * p->u,
                   50, 56, 48, 0.9, 1554);
  ellipse_material(p, p->w * 0.90, floor_y - 4 * p->u, 20 * p->u, 13 * p->u,
                   46, 52, 44, 0.9, 1555);
  // Bases sit below the local sediment crest so the holdfasts read as
  // buried in the bed, not standing on top of it.
  fish_kelp_plant(p, p->w * 0.06, floor_y + 8 * p->u, p->h * 0.7, 30, 0.5);
  fish_kelp_plant(p, p->w * 0.95, floor_y + 8 * p->u, p->h * 0.65, 31, 0.45);
  // A rockfish holding station above the cucumber, for scale.
  Salmon rockfish = {p->w * 0.72 + sin(p->t * 0.6) * 4 * p->u,
                     p->h * 0.42 + sin(p->t * 0.35 + 1.0) * 6 * p->u,
                     26 * p->u, -1, 0, p->t * 4.0, 0.85, 0.8, 1560, 5};
  draw_salmon(p, &rockfish);
  double len = p->w * 0.62;
  double cx = p->w * 0.46, cy = floor_y - 6 * p->u;
  cucumber(p, cx, cy, len, 1, true, 150, 62, 34, 0.95);
  // A hermit crab crossing the foreground sediment IN FRONT of the cucumber
  // (below its body line, so it never overlaps the animal): a spiral whelk
  // shell it carries, cephalothorax out the aperture, two eyestalks, antennae,
  // a big left claw and walking legs that step. Sized to the scene — a few cm
  // beside a 30 cm cucumber — so it reads as a crab, not a speck.
  {
    double hx = p->w * (-0.1 + fmod(p->t * 0.02, 1.3));
    double hy = floor_y + (p->h - floor_y) * 0.55;
    double u = p->w * 0.0035;   // ~4.5 px per unit at 1280 wide: shell ~12 px
    double step = p->t * 6.0;
    // Contact shadow on the sediment.
    ellipse_material(p, hx, hy + 6.5 * u, 9 * u, 2.0 * u, 18, 20, 16, 0.35, 1572);
    // Walking legs: three per side, jointed, alternating step. Drawn first
    // so the body and shell sit over their roots.
    for (int l = 0; l < 3; l++) {
      double ph = step + l * 2.1;
      double lift = fmax(0.0, sin(ph)) * 1.6 * u;
      double lx = hx - 3 * u + l * 2.6 * u;
      double kx = lx + 1.8 * u, ky = hy + 3.2 * u - lift * 0.4;
      double fx = lx + 3.2 * u + cos(ph) * 1.4 * u, fy = hy + 6.2 * u - lift;
      stroke(p, lx, hy + 1.5 * u, kx, ky, 0.7 * u, 132, 72, 47, 0.85);
      stroke(p, kx, ky, fx, fy, 0.55 * u, 142, 80, 52, 0.85);
    }
    // The borrowed shell: a spiral whelk, spire up-right, aperture down-left
    // where the crab emerges. Whorls grow toward the aperture.
    double sx = hx + 3.2 * u, sy = hy - 2.2 * u;
    ellipse_material(p, sx, sy, 6.4 * u, 5.0 * u, 148, 128, 96, 0.95, 1570);
    ellipse_material(p, sx + 1.6 * u, sy - 1.4 * u, 4.2 * u, 3.2 * u, 162, 142, 108, 0.9, 1573);
    ellipse_material(p, sx + 2.8 * u, sy - 2.6 * u, 2.4 * u, 1.8 * u, 176, 156, 120, 0.9, 1574);
    ellipse_material(p, sx + 3.6 * u, sy - 3.4 * u, 1.2 * u, 1.0 * u, 190, 170, 132, 0.9, 1575);
    // Growth lines across the body whorl, and the dark aperture lip.
    stroke(p, sx - 4.5 * u, sy - 1.0 * u, sx + 3.0 * u, sy - 3.4 * u, 0.4 * u, 110, 94, 66, 0.5);
    stroke(p, sx - 5.0 * u, sy + 1.2 * u, sx + 2.0 * u, sy - 1.0 * u, 0.4 * u, 110, 94, 66, 0.45);
    ellipse_material(p, sx - 4.6 * u, sy + 2.2 * u, 2.2 * u, 2.6 * u, 60, 48, 36, 0.8, 1576);
    // Cephalothorax out the aperture, facing left (the way it walks).
    double bx = hx - 4.6 * u, by = hy + 0.8 * u;
    ellipse_material(p, bx, by, 3.0 * u, 2.2 * u, 152, 82, 52, 0.95, 1571);
    // Eyestalks: two short stalks with dark tips, looking ahead.
    stroke(p, bx - 1.6 * u, by - 1.4 * u, bx - 2.6 * u, by - 3.4 * u, 0.5 * u, 152, 82, 52, 0.9);
    stroke(p, bx - 0.4 * u, by - 1.6 * u, bx - 0.9 * u, by - 3.8 * u, 0.5 * u, 152, 82, 52, 0.9);
    ellipse_material(p, bx - 2.6 * u, by - 3.6 * u, 0.7 * u, 0.7 * u, 20, 16, 14, 0.95, 1577);
    ellipse_material(p, bx - 0.9 * u, by - 4.0 * u, 0.7 * u, 0.7 * u, 20, 16, 14, 0.95, 1578);
    // Antennae: two long thin feelers sweeping ahead.
    double ant = sin(p->t * 2.2) * 1.2 * u;
    stroke(p, bx - 2.2 * u, by - 0.6 * u, bx - 7.0 * u, by - 2.0 * u + ant, 0.3 * u, 160, 92, 60, 0.7);
    stroke(p, bx - 2.2 * u, by + 0.2 * u, bx - 6.6 * u, by + 0.8 * u - ant, 0.3 * u, 160, 92, 60, 0.7);
    // The big left claw (hermits keep one oversized cheliped): arm out front,
    // then the pincer — a fixed finger and a movable one that slowly opens.
    double cx2 = bx - 3.4 * u, cy2 = by + 2.0 * u;
    stroke(p, bx - 1.0 * u, by + 1.4 * u, cx2, cy2, 0.9 * u, 142, 76, 48, 0.9);
    ellipse_material(p, cx2 - 1.2 * u, cy2, 1.9 * u, 1.4 * u, 168, 96, 60, 0.95, 1579);
    double gape = 0.5 + 0.5 * sin(p->t * 1.3);
    stroke(p, cx2 - 2.6 * u, cy2 - 0.2 * u, cx2 - 4.4 * u, cy2 - 0.8 * u - gape * 0.8 * u,
           0.6 * u, 176, 104, 66, 0.95);
    stroke(p, cx2 - 2.6 * u, cy2 + 0.4 * u, cx2 - 4.2 * u, cy2 + 0.6 * u,
           0.6 * u, 168, 96, 60, 0.95);
    // A smaller right claw tucked under the body.
    stroke(p, bx + 0.5 * u, by + 1.8 * u, bx - 0.8 * u, by + 3.4 * u, 0.6 * u, 142, 76, 48, 0.8);
    ellipse_material(p, bx - 1.2 * u, by + 3.8 * u, 1.0 * u, 0.8 * u, 160, 90, 56, 0.9, 1580);
  }
  particles(p, false);
}

static void cucumber_tropical_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.78, true);
  double floor_y = p->h * 0.78;
  // Coral rubble: pale broken fragments on the sand.
  for (int i = 0; i < 26; i++) {
    double gx = rnd(i, 0, 1580) * p->w;
    double gy = floor_y + rnd(i, 0, 1581) * (p->h - floor_y) * 0.7;
    double gw = (3 + rnd(i, 0, 1582) * 6) * p->u;
    tri_material(p, gx, gy, gx + gw, gy + 1 * p->u, gx + gw * 0.4, gy - gw * 0.5,
                 184, 179, 154, 0.5 + rnd(i, 0, 1583) * 0.3);
  }
  // A small coral head with lit polyps.
  ellipse_material(p, p->w * 0.85, floor_y - 8 * p->u, 30 * p->u, 20 * p->u,
                   114, 99, 84, 0.9, 1584);
  for (int i = 0; i < 8; i++) {
    double px = p->w * 0.85 + (rnd(i, 0, 1585) - 0.5) * 40 * p->u;
    double py = floor_y - 14 * p->u - rnd(i, 0, 1586) * 16 * p->u;
    glow_pool(p, px, py, 1.8 * p->u, 224, 184, 124, 0.5 + 0.3 * sin(p->t * 1.5 + i));
  }
  // Damselfish flicking in the upper water.
  for (int i = 0; i < 3; i++) {
    Salmon damsel = {p->w * (0.2 + 0.25 * i) + sin(p->t * 0.5 + i * 2.0) * 16 * p->u,
                     p->h * (0.25 + 0.08 * i) + sin(p->t * 0.4 + i) * 9 * p->u,
                     12 * p->u, i % 2 ? 1.0 : -1.0, 0, p->t * 6.0 + i, 0.9, 0.7, 1590 + i, 5};
    draw_salmon(p, &damsel);
  }
  double len = p->w * 0.66;
  double cx = p->w * 0.48, cy = floor_y - 4 * p->u;
  cucumber(p, cx, cy, len, -1, false, 40, 38, 40, 0.95);
  // The species' signature: a fine film of sand dusting the back.
  for (int i = 0; i < 40; i++) {
    double f = rnd(i, 0, 1595);
    double sx = cx - len * 0.5 + f * len;
    double sy = cy - len * 0.20 * (0.55 * sin(f * SCENE_PI) + 0.18 * f) - len * 0.10;
    blend(p, (int)sx, (int)sy, 162, 152, 122, 0.25 + rnd(i, 0, 1596) * 0.2);
  }
  particles(p, true);
}

bool render_fish_photo_scene(RenderTarget *surface, int kind, Uint32 phase, int scale,
                             double fade, Uint32 seed) {
  // Geometry is calibrated to the original 100k-pixel composition. The
  // material pass rasterizes at up to 1.2M pixels (native on 1080p-class
  // windows) so the photoreal materials read as footage, not chunks; the
  // cap keeps 4K windows bounded. GLUQLO_FISH_PIXELS overrides the budget.
  // Sardine (1), reef squid (11), sargasso (13) and wreck (14) keep the OLD
  // 280k budget by request: at native resolution their fine detail reads
  // worse, not better — the softer raster is the look the owner liked.
  double output_pixels = surface->w * (double)surface->h;
  double reference = fmin(0.75, sqrt(100000.0 / output_pixels));
  double budget = (kind == 1 || kind == 11 || kind == 13 || kind == 14) ? 280000.0 : 1200000.0;
  const char *budget_env = getenv("GLUQLO_FISH_PIXELS");
  if (budget_env && *budget_env) {
    double v = atof(budget_env);
    if (v >= 100000.0 && v <= 8000000.0) budget = v;
  }
  double resolution = fmin(1.0, sqrt(budget / output_pixels));
  int rw = (int)(surface->w * resolution), rh = (int)(surface->h * resolution);
  if (rw < 1) rw = 1;
  if (rh < 1) rh = 1;
  // A small cache of streaming textures, keyed by renderer and raster size:
  // the app reuses one every frame, while the offscreen harness (a fresh
  // software renderer per capture) still finds its own entry. Entries are
  // evicted oldest-first so a destroyed renderer never leaves a live texture.
  enum { PHOTO_TEX_CACHE = 4 };
  static struct {
    SDL_Texture *tex;
    SDL_Renderer *renderer;
    int w, h;
    Uint64 used;
  } cache[PHOTO_TEX_CACHE];
  static Uint64 use_clock = 0;
  int slot = -1, oldest = 0;
  for (int i = 0; i < PHOTO_TEX_CACHE; i++) {
    if (cache[i].tex && cache[i].renderer == surface->renderer &&
        cache[i].w == rw && cache[i].h == rh) { slot = i; break; }
    if (!cache[i].tex) { oldest = i; }
    else if (cache[oldest].tex && cache[i].used < cache[oldest].used) oldest = i;
  }
  if (slot < 0) {
    slot = oldest;
    if (cache[slot].tex) SDL_DestroyTexture(cache[slot].tex);
    cache[slot].tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA32,
                                        SDL_TEXTUREACCESS_STREAMING, rw, rh);
    if (!cache[slot].tex) return false;
    cache[slot].renderer = surface->renderer;
    cache[slot].w = rw; cache[slot].h = rh;
    SDL_SetTextureBlendMode(cache[slot].tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(cache[slot].tex, SDL_SCALEMODE_LINEAR);
  }
  cache[slot].used = ++use_clock;
  SDL_Texture *tex = cache[slot].tex;
  void *pixels = NULL;
  int pitch = 0;
  if (!SDL_LockTexture(tex, NULL, &pixels, &pitch)) {
    SDL_DestroyTexture(tex);
    cache[slot].tex = NULL;
    return false;
  }
  photo_seed_salt = seed * 0x9e3779b9u;
  double geometry_unit = scale / 768.0 * (reference / resolution);
  PhotoCtx p = {(Uint8 *)pixels, pitch, rw, rh, geometry_unit, phase / 1000.0, seed};
  double geometry_floor = 0.4 * (reference / resolution);
  if (p.u < geometry_floor) p.u = geometry_floor;
  // Kinds 3, 4, 7, 9, 10, 12, 16, 17, 18 and 21 stay vector by request:
  // their painted look is the one the owner wants, not the material pass.
  if (kind == 0) kelp_scene(&p);
  else if (kind == 1) sardine_scene(&p);
  else if (kind == 2) barracuda_scene(&p);
  else if (kind == 5) abyss_scene(&p);
  else if (kind == 6) shark_scene(&p);
  else if (kind == 8) salmon_scene(&p);
  else if (kind == 11) reef_scene(&p);
  else if (kind == 13) sargasso_scene(&p);
  else if (kind == 14) wreck_scene(&p);
  else if (kind == 15) plankton_scene(&p);
  else if (kind == 20) megapina_scene(&p);
  else if (kind == 23) cucumber_california_scene(&p);
  else if (kind == 24) cucumber_tropical_scene(&p);
  else {
    SDL_UnlockTexture(tex);
    return false;
  }
  SDL_UnlockTexture(tex);
  SDL_SetTextureAlphaMod(tex, (Uint8)(clamp01(fade) * 255.0));
  SDL_RenderTexture(surface->renderer, tex, NULL, NULL);
  return true;
}
