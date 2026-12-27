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

static Uint32 phash(int x, int y, int salt) {
  Uint32 h = (Uint32)x * 0x8da6b343u ^ (Uint32)y * 0xd8163841u ^ (Uint32)salt * 0xcb1ab31fu;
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

static double noise(double x, double y, int salt) {
  int ix = (int)floor(x), iy = (int)floor(y);
  double fx = x - ix, fy = y - iy;
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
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

static void water_and_bed(PhotoCtx *p, bool reef) {
  double horizon = p->h * (reef ? 0.56 : 0.61);
  for (int y = 0; y < p->h; y++) {
    double depth = y / (double)p->h;
    for (int x = 0; x < p->w; x++) {
      double broad = noise(x / (170.0 * p->u), y / (130.0 * p->u), 41) - 0.5;
      double ray = pow(fmax(0.0, sin((x + y * 0.31) / (83.0 * p->u) + p->t * 0.06)), 18.0);
      double r, g, b;
      if (reef) {
        r = 24 + depth * 7 + broad * 9 + ray * 5;
        g = 91 - depth * 27 + broad * 13 + ray * 10;
        b = 126 - depth * 34 + broad * 15 + ray * 13;
      } else {
        r = 43 - depth * 17 + broad * 10 + ray * 8;
        g = 76 - depth * 31 + broad * 14 + ray * 12;
        b = 57 - depth * 24 + broad * 11 + ray * 10;
      }
      double water_r = r, water_g = g, water_b = b;
      if (y > horizon - 12.0 * p->u) {
        double z = clamp01((y - horizon) / (p->h - horizon));
        // Screen-space cobble cells stay irregular and rounded. Making the
        // cells deeper every row produced artificial floorboard-like strips.
        double cell = reef ? 10.0 : 14.0;
        double vx = x / (cell * p->u), vy = (y - horizon) / (cell * p->u * 0.72);
        int ix = (int)floor(vx), iy = (int)floor(vy);
        double best = 1e9, second = 1e9, by = 0, id = 0;
        for (int yy = -1; yy <= 1; yy++) {
          for (int xx = -1; xx <= 1; xx++) {
            int cx = ix + xx, cy = iy + yy;
            double px = cx + 0.16 + rnd(cx, cy, 51) * 0.68;
            double py = cy + 0.16 + rnd(cx, cy, 52) * 0.68;
            double dx = vx - px, dy = (vy - py) * 1.18;
            double d = sqrt(dx * dx + dy * dy);
            if (d < best) {
              second = best; best = d; by = dy;
              id = rnd(cx, cy, 53);
            } else if (d < second) second = d;
          }
        }
        double gap = second - best;
        double grain = noise(x / (2.3 * p->u), y / (2.3 * p->u), 57) - 0.5;
        double caustic = pow(fmax(0.0, sin(x / (27.0 * p->u) + sin(y / (19.0 * p->u) + p->t * 0.4)) *
                                      sin(y / (31.0 * p->u) - p->t * 0.23)), 8.0);
        if (gap < 0.035) {
          r = reef ? 19 : 27; g = reef ? 49 : 43; b = reef ? 48 : 29;
        } else {
          double nz = sqrt(fmax(0.0, 1.0 - best * best * 1.35));
          double lit = 0.60 + nz * 0.31 - by * 0.14 + grain * 0.15 + caustic * 0.16;
          if (reef) {
            r = (55 + id * 65) * lit; g = (91 + id * 59) * lit; b = (91 + id * 51) * lit;
          } else {
            r = (68 + id * 61) * lit; g = (65 + id * 55) * lit; b = (40 + id * 39) * lit;
          }
        }
        double haze = (1.0 - z) * 0.25;
        r = r * (1.0 - haze) + (reef ? 28 : 40) * haze;
        g = g * (1.0 - haze) + (reef ? 79 : 63) * haze;
        b = b * (1.0 - haze) + (reef ? 91 : 43) * haze;
        double edge = smooth(horizon - 12.0 * p->u, horizon + 24.0 * p->u, y);
        r = water_r + (r - water_r) * edge;
        g = water_g + (g - water_g) * edge;
        b = water_b + (b - water_b) * edge;
      }
      Uint8 *d = p->px + y * p->pitch + x * 4;
      d[0] = (Uint8)fmax(0.0, fmin(255.0, r));
      d[1] = (Uint8)fmax(0.0, fmin(255.0, g));
      d[2] = (Uint8)fmax(0.0, fmin(255.0, b));
      d[3] = 255;
    }
  }
}

static double salmon_profile(double f) {
  static const double v[] = {0.12, 0.38, 0.61, 0.78, 0.90, 0.97, 1.0,
                             0.98, 0.89, 0.75, 0.57, 0.38, 0.20};
  double q = fmax(0.0, fmin(12.0, f * 12.0));
  int i = (int)q;
  if (i > 11) i = 11;
  return v[i] + (v[i + 1] - v[i]) * (q - i);
}

typedef struct Salmon {
  double x, y, len, dir, pitch, beat, shade, alpha;
  int id;
  int species = 0; // 0 salmonid, 1 silver shoaler, 2 barracuda, 3 tuna, 4 shark, 5 reef fish
} Salmon;

static void draw_salmon(PhotoCtx *p, const Salmon *s) {
  double cp = cos(s->pitch), sp = sin(s->pitch);
  double body_ratio = s->species == 1 ? 0.075 : s->species == 2 ? 0.063 :
                      s->species == 3 ? 0.108 : s->species == 4 ? 0.088 :
                      s->species == 5 ? 0.125 : 0.095;
  int x0 = (int)(s->x - s->len * 0.68), x1 = (int)(s->x + s->len * 0.68);
  int y0 = (int)(s->y - s->len * 0.27), y1 = (int)(s->y + s->len * 0.27);
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      double dx = x - s->x, dy = y - s->y;
      double ox = s->dir * dx * cp + dy * sp, oy = -s->dir * dx * sp + dy * cp;
      double f = (s->len * 0.44 - ox) / (s->len * 0.80);
      double spine = sin(s->beat - f * 3.4) * s->len * 0.020 * pow(fmax(0.0, f), 2.4);
      double fr = 0, fg = 0, fb = 0, cover = 0;
      // Small caudal membrane and its lagged foil angle.
      double u = -ox - s->len * 0.36;
      if (u > 0 && u < s->len * 0.18) {
        double ta = sin(s->beat - 4.0) * 0.34;
        double centre = sin(s->beat - 3.4) * s->len * 0.020 - tan(ta) * u;
        double q = u / (s->len * 0.18);
        double span = s->len * 0.050 * pow(q, 0.72);
        double notch = q > 0.72 ? s->len * 0.021 * smooth(0.72, 1.0, q) : 0;
        double ay = fabs(oy - centre);
        if (ay < span && (ay > notch || q < 0.80)) {
          cover = (1.0 - smooth(span - 1.2, span + 0.8, ay)) * 0.52;
          double rays = 0.88 + 0.12 * sin(atan2(oy - centre, u) * 28.0);
          fr = 103 * s->shade * rays; fg = 113 * s->shade * rays; fb = 105 * s->shade * rays;
        }
      }
      if (f > 0 && f < 1) {
        double d = s->len * body_ratio * salmon_profile(f);
        double base = spine - d;
        // Low, swept dorsal and anal membranes.
        if (f > 0.36 && f < 0.62) {
          double q = (f - 0.36) / 0.26;
          double height = s->len * 0.034 * pow(sin(q * SCENE_PI), 0.70) * (1.12 - q * 0.42);
          if (oy < base && oy > base - height) {
            cover = 0.46; fr = 100 * s->shade; fg = 111 * s->shade; fb = 106 * s->shade;
          }
        }
        double belly = spine + d;
        if (f > 0.69 && f < 0.82) {
          double q = (f - 0.69) / 0.13;
          double height = s->len * 0.024 * sin(q * SCENE_PI);
          if (oy > belly && oy < belly + height) {
            cover = 0.42; fr = 100 * s->shade; fg = 109 * s->shade; fb = 101 * s->shade;
          }
        }
      }
      if (cover > 0) blend(p, x, y, fr, fg, fb, cover * s->alpha);
      if (f <= 0 || f >= 1) continue;
      double depth = s->len * body_ratio * salmon_profile(f);
      double ny = (oy - spine) / depth;
      double body = 1.0 - smooth(0.965, 1.025, fabs(ny));
      if (body <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double diffuse = 0.66 + nz * 0.27 - ny * 0.13;
      double silver = 132 * s->shade;
      double r = silver, g = silver + 10, b = silver + 7;
      if (s->species == 1) { r = 112 * s->shade; g = 145 * s->shade; b = 164 * s->shade; }
      else if (s->species == 2) { r = 117 * s->shade; g = 135 * s->shade; b = 137 * s->shade; }
      else if (s->species == 3) { r = 75 * s->shade; g = 102 * s->shade; b = 137 * s->shade; }
      else if (s->species == 4) { r = 76 * s->shade; g = 111 * s->shade; b = 139 * s->shade; }
      else if (s->species == 5) { r = 142 * s->shade; g = 116 * s->shade; b = 87 * s->shade; }
      if (ny < -0.35) { r *= 0.70; g *= 0.77; b *= 0.79; }
      if (ny > 0.40) { r += 18; g += 18; b += 12; }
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
      // Fine cycloid scale edges, subordinate to the volume lighting.
      double scales = s->species == 4 ? 0 :
                      sin(f * 420.0 + floor(ny * 14.0) * 0.7) * sin(ny * 88.0);
      r += scales * 2.2; g += scales * 2.4; b += scales * 2.3;
      // Operculum and closed mouth.
      double gill = exp(-pow((f - (0.205 + ny * ny * 0.012)) / 0.0045, 2.0)) *
                    (1.0 - smooth(0.68, 0.85, fabs(ny))) * 0.34;
      if (s->species == 4) {
        gill = 0;
        for (int slit = 0; slit < 5; slit++)
          gill += exp(-pow((f - (0.19 + slit * 0.018 + ny * ny * 0.006)) / 0.0035, 2.0)) *
                  (1.0 - smooth(0.62, 0.82, fabs(ny))) * 0.28;
      }
      r *= 1.0 - gill; g *= 1.0 - gill; b *= 1.0 - gill;
      if (f < 0.085) {
        double mouth = exp(-pow((ny - 0.10) / 0.035, 2.0)) * smooth(0.085, 0.03, f) * 0.42;
        r *= 1.0 - mouth; g *= 1.0 - mouth; b *= 1.0 - mouth;
      }
      blend(p, x, y, r, g, b, body * s->alpha);
      // A small bronze eye with a dark pupil and restrained corneal glint.
      double ex = s->len * (0.44 - 0.80 * 0.105), ey = sin(s->beat - 0.105 * 3.4) *
                  s->len * 0.020 * pow(0.105, 2.4) - s->len * 0.030;
      double ed = sqrt((ox - ex) * (ox - ex) + (oy - ey) * (oy - ey)) / s->len;
      if (ed < 0.017) {
        double pupil = 1.0 - smooth(0.008, 0.010, ed);
        double iris = 1.0 - smooth(0.013, 0.016, ed);
        blend(p, x, y, 115, 121, 96, iris * body * s->alpha);
        blend(p, x, y, 7, 12, 13, pupil * body * s->alpha);
        double glint = 1.0 - smooth(0.001, 0.003,
                         sqrt((ox - ex + s->len * 0.004) * (ox - ex + s->len * 0.004) +
                              (oy - ey + s->len * 0.004) * (oy - ey + s->len * 0.004)) / s->len);
        blend(p, x, y, 218, 230, 215, glint * body * s->alpha * 0.78);
      }
      // Swept pectoral membrane behind the gill.
      double pox = s->len * 0.208, poy = spine + depth * 0.25;
      double q = (pox - ox) / (s->len * 0.13);
      if (q > 0 && q < 1) {
        double centre = poy + q * s->len * 0.055 + sin(s->beat * 0.48 + s->id) * s->len * 0.005;
        double width = s->len * 0.015 * sin(q * SCENE_PI);
        double fin = (1.0 - smooth(width * 0.8, width + 0.8, fabs(oy - centre))) * 0.38;
        blend(p, x, y, 108 * s->shade, 116 * s->shade, 108 * s->shade, fin * s->alpha);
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
  for (int y = 0; y < p->h; y++) {
    double d = y / (double)p->h;
    for (int x = 0; x < p->w; x++) {
      double n = noise(x / (150.0 * p->u), y / (120.0 * p->u), 700 + palette) - 0.5;
      double ray = pow(fmax(0.0, sin((x + y * 0.27) / (96.0 * p->u) + p->t * 0.04)), 20.0);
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

static void kelp_stalk(PhotoCtx *p, double x, double base, double height, int id, double alpha) {
  double px = x, py = base;
  for (int i = 1; i <= 14; i++) {
    double f = i / 14.0;
    double nx = x + sin(p->t * 0.43 + id + f * 2.8) * f * f * 24 * p->u;
    double ny = base - f * height;
    stroke(p, px, py, nx, ny, (1.3 + (1 - f) * 1.4) * p->u,
           55, 92 + id % 3 * 8, 48, alpha * 0.85);
    if ((i & 1) == 0) {
      double side = (i % 4 == 0) ? 1 : -1;
      double leaf = (13 + rnd(i, id, 720) * 13) * p->u;
      stroke(p, nx, ny, nx + side * leaf, ny - leaf * 0.27 + sin(p->t * 0.7 + i) * 2 * p->u,
             2.4 * p->u, 65, 105 + id % 3 * 8, 51, alpha * 0.72);
    }
    px = nx; py = ny;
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
  double head_x = x + len * (0.25 + emerge * 0.60), head_y = y - len * 0.10 - strike * len * 0.12;
  double px = x, py = y;
  for (int i = 1; i <= 18; i++) {
    double f = i / 18.0;
    double nx = x + (head_x - x) * f;
    double ny = y + (head_y - y) * f + sin(f * SCENE_PI * 1.5 - p->t * 1.1) * len * 0.08 * sin(f * SCENE_PI);
    double width = len * 0.065 * (1.0 - f * 0.52);
    stroke(p, px, py, nx, ny, width, 88 + emerge * 20, 99 + emerge * 18, 62, 0.96);
    px = nx; py = ny;
  }
  ellipse_material(p, head_x, head_y, len * 0.12, len * 0.075,
                   102 + strike * 20, 108 + strike * 18, 66, 0.98, 742);
  ellipse_material(p, head_x + len * 0.045, head_y - len * 0.026, len * 0.012, len * 0.012,
                   182, 174, 111, 0.95, 743);
  ellipse_material(p, head_x + len * 0.047, head_y - len * 0.026, len * 0.006, len * 0.006,
                   5, 8, 7, 1.0, 744);
  stroke(p, head_x + len * 0.02, head_y + len * (0.025 + strike * 0.035),
         head_x + len * 0.115, head_y + len * 0.015, len * 0.006, 28, 24, 18, 0.72);
}

static void kelp_scene(PhotoCtx *p) {
  water_and_bed(p, false);
  for (int i = 0; i < 9; i++)
    kelp_stalk(p, p->w * (0.04 + i * 0.115), p->h * 0.92,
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
    kelp_stalk(p, p->w * (0.02 + i * 0.19), p->h * 1.02,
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
  double turn = 1.0 - smooth(0.65, 0.73, phase) + smooth(0.82, 0.90, phase);
  Salmon striker = {striker_x, p->h * (0.48 - attack * 0.10), 126 * p->u * (0.45 + 0.55 * clamp01(turn)),
                    (double)(attack > 0.55 && phase < 0.68 ? 1 : -1), -attack * 0.08,
                    p->t * 3.2 + attack * 4.0, 0.96, 0.96, 810, 2};
  draw_salmon(p, &striker);
  particles(p, true);
}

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
      double rim = exp(-pow((d - 0.90) / 0.08, 2.0));
      double body = (1.0 - smooth(0.93, 1.04, d)) * (0.17 + rim * 0.43);
      double organs = 0;
      for (int k = 0; k < 4; k++) {
        double a = k * SCENE_PI * 0.5 + 0.4;
        double ox = cos(a) * 0.34, oy = sin(a) * 0.25 - 0.05;
        organs += exp(-pow((sqrt((nx - ox) * (nx - ox) + (ny - oy) * (ny - oy)) - 0.14) / 0.045, 2.0));
      }
      blend(p, xx, yy, 174 + organs * 26, 190 + organs * 8, 218 + organs * 18,
            (body + organs * 0.10) * alpha);
    }
  }
  for (int arm = 0; arm < 8; arm++) {
    double ax = x + (arm - 3.5) * rx * 0.17;
    double ay = y + ry * 0.20;
    double wave = sin(p->t * 1.3 + arm + id) * size * 0.10;
    stroke(p, ax, ay, ax + wave * 0.45, ay + size * 0.43, size * 0.018,
           158, 173, 207, alpha * 0.26);
    stroke(p, ax + wave * 0.45, ay + size * 0.43, ax + wave, ay + size * 0.72,
           size * 0.010, 151, 166, 199, alpha * 0.18);
  }
}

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
  Salmon far = {p->w * (1.20 - fmod(p->t / 55.0, 1.0) * 1.40), p->h * 0.73,
                128 * p->u, -1, 0.025, p->t * 1.8, 0.46, 0.42, 880, 4};
  draw_salmon(p, &far);
  for (int i = 0; i < 5; i++) {
    Salmon pilot = {x - (40 + i * 18) * p->u + sin(p->t * 0.5 + i) * 8 * p->u,
                    y + (i % 2 ? -36 : 35) * p->u, (13 + i * 2) * p->u, 1, 0,
                    p->t * 3.3 + i, 0.74, 0.62, 881 + i, 1};
    draw_salmon(p, &pilot);
  }
  Salmon shark = {x, y, 222 * p->u, 1, sin(p->t * 0.24) * 0.035,
                  p->t * 2.0 + sin(p->t * 0.4) * 0.4, 0.98, 0.96, 890, 4};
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

static void tide_pool_scene(PhotoCtx *p) {
  sand_flat(p, p->h * 0.58, true);
  for (int i = 0; i < 7; i++) {
    ellipse_material(p, p->w * (i < 3 ? 0.02 + i * 0.035 : 0.91 + (i - 3) * 0.035),
                     p->h * (0.52 + (i % 3) * 0.13), (31 + i * 5) * p->u,
                     (44 + i * 7) * p->u, 65, 72, 65, 0.94, 910 + i);
  }
  for (int i = 0; i < 10; i++)
    kelp_stalk(p, p->w * (0.09 + i * 0.085), p->h * 0.90,
               (45 + rnd(i, 0, 911) * 65) * p->u, 50 + i, 0.68);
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

static void sargasso_scene(PhotoCtx *p) {
  open_water(p, 0);
  for (int raft = 0; raft < 9; raft++) {
    double x = p->w * (0.05 + rnd(raft, 0, 1000) * 0.90);
    double y = p->h * (0.18 + rnd(raft, 0, 1001) * 0.38) + sin(p->t * 0.35 + raft) * 7 * p->u;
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

static void wreck_hull(PhotoCtx *p, double cx, double cy, double size, double cant) {
  double cp = cos(cant), sp = sin(cant);
  for (int y = (int)(cy - size * 0.30); y <= (int)(cy + size * 0.35); y++) {
    for (int x = (int)(cx - size * 0.65); x <= (int)(cx + size * 0.65); x++) {
      double dx = x - cx, dy = y - cy;
      double ox = dx * cp + dy * sp, oy = -dx * sp + dy * cp;
      double f = ox / size;
      if (f < -0.48 || f > 0.52) continue;
      double top = -size * 0.055, bottom = size * (0.15 - f * 0.11);
      double bow = f > 0.34 ? (0.52 - f) / 0.18 : 1.0;
      if (oy < top || oy > bottom * bow) continue;
      double rust = noise(ox / (9.0 * p->u), oy / (7.0 * p->u), 1020);
      double light = 0.65 - oy / size * 0.55 + rust * 0.25;
      blend(p, x, y, (70 + rust * 35) * light, (76 + rust * 18) * light,
            (72 + rust * 12) * light, 0.96);
    }
  }
  // Deckhouse, funnel, mast, rigging and illuminated portholes.
  stroke(p, cx - size * 0.12, cy - size * 0.07, cx + size * 0.14, cy - size * 0.07,
         size * 0.055, 83, 88, 81, 0.95);
  stroke(p, cx - size * 0.03, cy - size * 0.12, cx + size * 0.04, cy - size * 0.12,
         size * 0.035, 67, 70, 65, 0.94);
  stroke(p, cx, cy - size * 0.10, cx - size * 0.07, cy - size * 0.48,
         size * 0.009, 66, 69, 62, 0.86);
  stroke(p, cx - size * 0.07, cy - size * 0.46, cx + size * 0.31, cy - size * 0.03,
         size * 0.0025, 80, 83, 73, 0.50);
  for (int i = 0; i < 5; i++)
    ellipse_material(p, cx + (i - 2) * size * 0.12, cy + size * 0.025,
                     size * 0.017, size * 0.017, i == 2 ? 92 : 49, i == 2 ? 126 : 59,
                     i == 2 ? 91 : 55, 0.82, 1021 + i);
}

static void wreck_scene(PhotoCtx *p) {
  open_water(p, 0);
  shade_water(p, 0.55);
  light_shaft(p, p->w * 0.53, p->w * 0.22, 0.08);
  double wreck_size = fmin(p->w * 0.72, p->h * 1.05);
  wreck_hull(p, p->w * 0.52, p->h * 0.62, wreck_size, -0.12);
  for (int i = 0; i < 15; i++)
    kelp_stalk(p, p->w * (0.03 + i * 0.07), p->h * 0.96,
               (25 + rnd(i, 0, 1022) * 55) * p->u, 80 + i, 0.52);
  for (int i = 0; i < 8; i++) {
    Salmon fish = {p->w * (0.15 + rnd(i, 0, 1023) * 0.72) + sin(p->t * 0.3 + i) * 10 * p->u,
                   p->h * (0.24 + rnd(i, 0, 1024) * 0.48), (14 + rnd(i, 0, 1025) * 15) * p->u,
                   -1, 0, p->t * 2.5 + i, 0.60, 0.57, 1020 + i, 1};
    draw_salmon(p, &fish);
  }
  particles(p, false);
}

static void bloom_point(PhotoCtx *p, double t, double *x, double *y) {
  *x = p->w * (0.50 + sin(t * 0.31) * 0.30);
  *y = p->h * (0.43 + sin(t * 0.62) * 0.20);
}

static void plankton_scene(PhotoCtx *p) {
  open_water(p, 2);
  for (int i = 0; i < 8; i++)
    coral_dome(p, p->w * (0.04 + i * 0.14), p->h * 0.91,
               (25 + rnd(i, 0, 1030) * 35) * p->u, 90 + i, 0.30);
  for (int i = 0; i < 240; i++) {
    double x = rnd(i, 0, 1031) * p->w, y = rnd(i, 0, 1032) * p->h;
    double glow = 0.05 + 0.10 * pow(fmax(0.0, sin(p->t * 0.7 + i)), 8.0);
    blend(p, (int)x, (int)y, 58, 151, 215, glow);
  }
  for (int i = 0; i < 90; i++) {
    double t = p->t - i * 0.075, x, y;
    bloom_point(p, t, &x, &y);
    for (int j = 0; j < 3; j++) {
      double ox = (rnd(i * 3 + j, 0, 1033) - 0.5) * 24 * p->u;
      double oy = (rnd(i * 3 + j, 0, 1034) - 0.5) * 18 * p->u;
      blend(p, (int)(x + ox), (int)(y + oy), 63, 190, 239, (1 - i / 90.0) * 0.34);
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
  double wave = sin(phase);
  ellipse_material(p, x, y, size * 0.34, size * (0.135 + wave * 0.008),
                   94, 105, 108, 0.98, 1091);
  ellipse_material(p, x + dir * size * 0.35, y - size * 0.035,
                   size * 0.083, size * 0.070, 103, 112, 113, 0.98, 1092);
  ellipse_material(p, x + dir * size * 0.383, y - size * 0.055,
                   size * 0.008, size * 0.008, 7, 10, 11, 0.98, 1093);
  for (int side = -1; side <= 1; side += 2) {
    stroke(p, x + dir * size * 0.12, y + side * size * 0.09,
           x - dir * size * (0.02 + wave * 0.05), y + side * size * 0.23,
           size * 0.025, 83, 94, 97, 0.90);
    stroke(p, x - dir * size * 0.31, y + side * size * 0.04,
           x - dir * size * 0.44, y + side * size * (0.12 + wave * 0.03),
           size * 0.023, 82, 93, 96, 0.90);
  }
}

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

bool render_fish_photo_scene(RenderTarget *surface, int kind, Uint32 phase, int scale,
                             double fade, Uint32 seed) {
  // Bound CPU material evaluation to roughly 100k pixels regardless of the
  // window size; linear reconstruction keeps the result smooth at full size.
  double resolution = sqrt(100000.0 / (surface->w * (double)surface->h));
  resolution = fmin(0.75, resolution);
  int rw = (int)(surface->w * resolution), rh = (int)(surface->h * resolution);
  if (rw < 1) rw = 1;
  if (rh < 1) rh = 1;
  SDL_Texture *tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STREAMING, rw, rh);
  if (!tex) return false;
  void *pixels = NULL;
  int pitch = 0;
  if (!SDL_LockTexture(tex, NULL, &pixels, &pitch)) {
    SDL_DestroyTexture(tex);
    return false;
  }
  PhotoCtx p = {(Uint8 *)pixels, pitch, rw, rh, scale / 768.0, phase / 1000.0, seed};
  if (p.u < 0.4) p.u = 0.4;
  if (kind == 0) kelp_scene(&p);
  else if (kind == 1) sardine_scene(&p);
  else if (kind == 2) barracuda_scene(&p);
  else if (kind == 3) reef_night_scene(&p);
  else if (kind == 4) jelly_scene(&p);
  else if (kind == 6) shark_scene(&p);
  else if (kind == 7) tide_pool_scene(&p);
  else if (kind == 8) salmon_scene(&p);
  else if (kind == 9) whale_fall_scene(&p);
  else if (kind == 10) octopus_scene(&p);
  else if (kind == 11) reef_scene(&p);
  else if (kind == 12) vent_scene(&p);
  else if (kind == 13) sargasso_scene(&p);
  else if (kind == 14) wreck_scene(&p);
  else if (kind == 15) plankton_scene(&p);
  else if (kind == 16) turtle_scene(&p);
  else if (kind == 17) eel_garden_scene(&p);
  else if (kind == 18) ice_scene(&p);
  else if (kind == 19) trench_scene(&p);
  else {
    SDL_UnlockTexture(tex);
    SDL_DestroyTexture(tex);
    return false;
  }
  SDL_UnlockTexture(tex);
  SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
  SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
  SDL_SetTextureAlphaMod(tex, (Uint8)(clamp01(fade) * 255.0));
  SDL_RenderTexture(surface->renderer, tex, NULL, NULL);
  SDL_DestroyTexture(tex);
  return true;
}
