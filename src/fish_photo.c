#include "scene_gallery.h"

/*
 * Reference-driven procedural materials for the close salmon and reef squid
 * scenes. Everything is evaluated in C++: no photographic textures, sprites
 * or video frames are used as scene assets. The geometry is an implicit,
 * antialiased surface shaded per pixel rather than a collection of polygons.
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

typedef struct {
  double x, y, len, dir, pitch, beat, shade, alpha;
  int id;
} Salmon;

static void draw_salmon(PhotoCtx *p, const Salmon *s) {
  double cp = cos(s->pitch), sp = sin(s->pitch);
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
        double d = s->len * 0.095 * salmon_profile(f);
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
      double depth = s->len * 0.095 * salmon_profile(f);
      double ny = (oy - spine) / depth;
      double body = 1.0 - smooth(0.965, 1.025, fabs(ny));
      if (body <= 0) continue;
      double nz = sqrt(fmax(0.0, 1.0 - ny * ny));
      double diffuse = 0.66 + nz * 0.27 - ny * 0.13;
      double silver = 132 * s->shade;
      double r = silver, g = silver + 10, b = silver + 7;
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
      if (ny < 0.35 && spot > 0.78) {
        double px = ix + 0.25 + rnd(ix, iy, 112) * 0.5;
        double py = iy + 0.25 + rnd(ix, iy, 113) * 0.5;
        double ds = (sx - px) * (sx - px) + (sy - py) * (sy - py);
        double sr = 0.025 + rnd(ix, iy, 114) * 0.055;
        double mark = (1.0 - smooth(sr * 0.55, sr, ds)) * 0.55;
        r *= 1.0 - mark * 0.55; g *= 1.0 - mark * 0.52; b *= 1.0 - mark * 0.50;
      }
      // Fine cycloid scale edges, subordinate to the volume lighting.
      double scales = sin(f * 420.0 + floor(ny * 14.0) * 0.7) * sin(ny * 88.0);
      r += scales * 2.2; g += scales * 2.4; b += scales * 2.3;
      // Operculum and closed mouth.
      double gill = exp(-pow((f - (0.205 + ny * ny * 0.012)) / 0.0045, 2.0)) *
                    (1.0 - smooth(0.68, 0.85, fabs(ny))) * 0.34;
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
  if (kind == 8) salmon_scene(&p);
  else if (kind == 11) reef_scene(&p);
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
