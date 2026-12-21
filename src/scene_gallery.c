#include "scene_gallery.h"
#include "gfx_primitives.h"

static void gallery_color(double position, Uint8 *red, Uint8 *green, Uint8 *blue) {
  double angle = position * SCENE_TAU;
  *red = (Uint8)(128.0 + 127.0 * cos(angle));
  *green = (Uint8)(128.0 + 127.0 * cos(angle - 2.0943951));
  *blue = (Uint8)(128.0 + 127.0 * cos(angle - 4.1887902));
}


static void complex_multiply(double ar, double ai, double br, double bi, double *real,
                             double *imag) {
  *real = ar * br - ai * bi;
  *imag = ar * bi + ai * br;
}


static bool complex_divide(double ar, double ai, double br, double bi, double *real,
                           double *imag) {
  double denominator = br * br + bi * bi;
  if (denominator < 1e-14) return false;
  *real = (ar * br + ai * bi) / denominator;
  *imag = (ai * br - ar * bi) / denominator;
  return true;
}


static void complex_power(double real, double imag, int power, double *out_real,
                          double *out_imag) {
  double result_real = 1.0, result_imag = 0.0;
  for (int i = 0; i < power; i++) {
    double next_real, next_imag;
    complex_multiply(result_real, result_imag, real, imag, &next_real, &next_imag);
    result_real = next_real;
    result_imag = next_imag;
  }
  *out_real = result_real;
  *out_imag = result_imag;
}


// Angle in radians for the morphing Julia kinds, set once per frame by render_fractal_gallery.
static double fractal_morph = 0.0;

static double fractal_escape(int kind, double point_x, double point_y, double *trap) {
  double zr = 0.0, zi = 0.0, cr = point_x, ci = point_y;
  double previous_r = 0.0, previous_i = 0.0;
  if (kind == 0 || kind == 14 || kind == 15) {
    zr = point_x;
    zi = point_y;
    cr = kind == 0 ? -0.18 : (kind == 14 ? -0.42 : 0.28);
    ci = kind == 0 ? 0.71 : (kind == 14 ? 0.61 : -0.53);
  } else if (kind == 17) {
    zr = point_x;
    zi = point_y;
    cr = 0.0;
    ci = 0.0;
  } else if (kind == 18) {
    zr = point_x;
    zi = point_y;
    cr = 2.8 + point_x * 0.55;
    ci = 0.0;
  } else if (kind == 19) {
    zr = point_x;
    zi = point_y;
    cr = -0.21;
    ci = 0.68;
  } else if (kind == 27 || kind == 28 || kind == 29) {
    // Julia sets: the starting point is the pixel, and c is fixed.
    zr = point_x;
    zi = point_y;
    if (kind == 27) {
      cr = -0.123;
      ci = 0.745;
    } else if (kind == 28) {
      cr = -0.391;
      ci = -0.587;
    } else {
      cr = -0.4;
      ci = 0.6;
    }
  } else if (kind == 20) {
    // Dragon Julia set: c = -0.70176 - 0.3842i.
    zr = point_x;
    zi = point_y;
    cr = -0.70176;
    ci = -0.3842;
  } else if (kind == 21) {
    // Morphing Julia set: c follows a Lissajous path set by the frame's phase, so the set reshapes.
    zr = point_x;
    zi = point_y;
    cr = -0.4 + 0.25 * cos(fractal_morph);
    ci = 0.6 + 0.2 * sin(1.6 * fractal_morph);
  } else if (kind == 23) {
    // Dendrite Julia set: c = -0.835 - 0.2321i.
    zr = point_x;
    zi = point_y;
    cr = -0.835;
    ci = -0.2321;
  } else if (kind == 25) {
    // Lambda fractal: starts at z = 0.5, and the pixel sets the parameter c.
    zr = 0.5;
    zi = 0.0;
  } else if (kind == 26) {
    zr = point_x;
    zi = point_y;
  }

  // Kinds 30-55 (appended): Julia constants, Newton and Nova starts, and fixed-c magnets.
  if (kind >= 30 && kind <= 41) {
    static const double JULIA_C[12][2] = {
        {-0.8, 0.156},    {0.285, 0.01},   {-0.7269, 0.1889}, {0.37, 0.1},
        {-0.54, 0.54},    {-1.0, 0.0},     {0.45, 0.1428},    {-0.1, 0.651},
        {-0.75, 0.11},    {0.355, 0.355},  {-0.4, 0.1},       {-0.2, 0.75}};
    zr = point_x;
    zi = point_y;
    cr = JULIA_C[kind - 30][0];
    ci = JULIA_C[kind - 30][1];
  } else if (kind == 42 || kind == 43 || kind == 54) {
    zr = point_x;
    zi = point_y;
    cr = kind == 42 ? -0.55 : (kind == 43 ? 0.3 : -0.2);
    ci = kind == 42 ? 0.55 : (kind == 43 ? 0.5 : 0.7);
  } else if (kind >= 49 && kind <= 52) {
    zr = point_x;
    zi = point_y;
  } else if (kind == 53) {
    zr = point_x;
    zi = point_y;
    cr = 0.3;
    ci = 0.5;
  } else if (kind == 55) {
    zr = point_x;
    zi = point_y;
    cr = 2.0;
    ci = 0.0;
  }

  *trap = 10.0;
  for (int iteration = 0; iteration < 52; iteration++) {
    double radius_squared = zr * zr + zi * zi;
    if (radius_squared > 256.0) {
      return iteration + 1.0 - log(log(sqrt(radius_squared))) / log(2.0);
    }

    double next_r = 0.0, next_i = 0.0;
    if (kind == 8 || kind == 9) {
      int power = kind == 8 ? 3 : 4;
      double pr, pi, dr, di, quotient_r, quotient_i;
      complex_power(zr, zi, power, &pr, &pi);
      complex_power(zr, zi, power - 1, &dr, &di);
      dr *= power;
      di *= power;
      if (!complex_divide(pr - 1.0, pi, dr, di, &quotient_r, &quotient_i)) break;
      next_r = zr - quotient_r * 0.72;
      next_i = zi - quotient_i * 0.72;
      if (radius_squared < 1e-8) return iteration + 1.0;
      if (fabs(pr - 1.0) + fabs(pi) < 0.0008) return iteration + 1.0;
    } else if (kind == 10) {
      double zr2, zi2, zr3, zi3, denominator_r, denominator_i, quotient_r, quotient_i;
      complex_power(zr, zi, 2, &zr2, &zi2);
      complex_power(zr, zi, 3, &zr3, &zi3);
      double numerator_r = zr3 + 3.0 * (cr - 1.0) * zr + cr * (2.0 - cr);
      double numerator_i = zi3 + 3.0 * (cr - 1.0) * zi;
      denominator_r = 3.0 * zr2 + 3.0 * (cr - 2.0) * zr +
                      (cr - 1.0) * (cr - 2.0) + 1.0;
      denominator_i = 3.0 * zi2 + 3.0 * (cr - 2.0) * zi;
      if (!complex_divide(numerator_r, numerator_i, denominator_r, denominator_i, &quotient_r,
                          &quotient_i)) break;
      next_r = quotient_r;
      next_i = quotient_i;
    } else if (kind == 11) {
      double zr2, zi2, zr3, zi3;
      complex_power(zr, zi, 2, &zr2, &zi2);
      complex_multiply(zr2, zi2, zr, zi, &zr3, &zi3);
      next_r = zr3 + cr;
      next_i = zi3 + ci;
    } else if (kind == 12) {
      double zr2, zi2, zr4, zi4;
      complex_power(zr, zi, 2, &zr2, &zi2);
      complex_multiply(zr2, zi2, zr2, zi2, &zr4, &zi4);
      next_r = zr4 + cr;
      next_i = zi4 + ci;
    } else if (kind == 13) {
      double zr2, zi2, zr5, zi5;
      complex_power(zr, zi, 2, &zr2, &zi2);
      complex_power(zr, zi, 5, &zr5, &zi5);
      next_r = zr5 + cr;
      next_i = zi5 + ci;
    } else if (kind == 16 || kind == 17) {
      int power = kind == 16 ? 3 : 4;
      double pr, pi, dr, di, quotient_r, quotient_i;
      complex_power(zr, zi, power, &pr, &pi);
      complex_power(zr, zi, power - 1, &dr, &di);
      if (!complex_divide(pr - 1.0, pi, power * dr, power * di, &quotient_r, &quotient_i)) break;
      next_r = zr - quotient_r;
      next_i = zi - quotient_i;
      if (fabs(pr - 1.0) + fabs(pi) < 0.0005) return iteration + 1.0;
    } else if (kind == 18) {
      double product_r, product_i;
      complex_multiply(zr, zi, 1.0 - zr, -zi, &product_r, &product_i);
      complex_multiply(cr, ci, product_r, product_i, &next_r, &next_i);
    } else if (kind == 19) {
      double zr2, zi2;
      complex_power(zr, zi, 2, &zr2, &zi2);
      next_r = zr2 + cr;
      next_i = zi2 + ci;
      *trap = fmin(*trap, fabs(sqrt(zr2 + zi2) - 0.7));
    } else if (kind == 22) {
      // Mandelbar cubic: z = conj(z)^3 + c.
      double cube_r, cube_i;
      complex_power(zr, -zi, 3, &cube_r, &cube_i);
      next_r = cube_r + cr;
      next_i = cube_i + ci;
    } else if (kind == 20 || kind == 21 || kind == 23) {
      // Quadratic Julia step: z = z^2 + c.
      double zr2, zi2;
      complex_power(zr, zi, 2, &zr2, &zi2);
      next_r = zr2 + cr;
      next_i = zi2 + ci;
      *trap = fmin(*trap, fabs(sqrt(zr2 + zi2) - 0.7));
    } else if (kind == 24 || kind == 29) {
      // Multibrot power 5: z = z^5 + c.
      double power_r, power_i;
      complex_power(zr, zi, 5, &power_r, &power_i);
      next_r = power_r + cr;
      next_i = power_i + ci;
    } else if (kind == 25) {
      // Lambda fractal: z = c * z * (1 - z).
      double product_r, product_i;
      complex_multiply(zr, zi, 1.0 - zr, -zi, &product_r, &product_i);
      complex_multiply(cr, ci, product_r, product_i, &next_r, &next_i);
    } else if (kind == 26) {
      // Newton's method for z^5 - 1: five basins of attraction.
      double pr, pi, dr, di, quotient_r, quotient_i;
      complex_power(zr, zi, 5, &pr, &pi);
      complex_power(zr, zi, 4, &dr, &di);
      dr *= 5.0;
      di *= 5.0;
      if (!complex_divide(pr - 1.0, pi, dr, di, &quotient_r, &quotient_i)) break;
      next_r = zr - quotient_r * 0.8;
      next_i = zi - quotient_i * 0.8;
      if (fabs(pr - 1.0) + fabs(pi) < 0.0008) return iteration + 1.0;
    } else if (kind >= 42) {
      // Kinds 42-55 (appended): powers, folds and tricorns, then Newton and Nova, then magnets.
      if (kind <= 48 || kind == 53 || kind == 54) {
        bool fold = kind == 46 || kind == 47;
        bool conj = kind == 48 || kind == 54;
        int power = (kind == 42 || kind == 46 || kind == 48 || kind == 53) ? 3
                    : (kind == 43 || kind == 47)           ? 4
                    : kind == 44                           ? 6
                    : kind == 45                           ? 7
                                                           : 2;
        double bx = fold ? fabs(zr) : zr;
        double by = fold ? fabs(zi) : zi;
        if (conj) by = -by;
        double pr, pi;
        complex_power(bx, by, power, &pr, &pi);
        next_r = pr + cr;
        next_i = pi + ci;
      } else if (kind == 49) {
        // Cubic offset: z^3 - z + p/2, where p is the pixel.
        double z3r, z3i;
        complex_power(zr, zi, 3, &z3r, &z3i);
        next_r = z3r - zr + 0.5 * cr;
        next_i = z3i - zi + 0.5 * ci;
      } else if (kind == 55) {
        // Magnet type I: z = ((z^2 + c - 1) / (2z + c - 2))^2.
        double z2r, z2i, qr, qi;
        complex_power(zr, zi, 2, &z2r, &z2i);
        if (!complex_divide(z2r + cr - 1.0, z2i + ci, 2.0 * zr + cr - 2.0, 2.0 * zi + ci, &qr,
                            &qi))
          break;
        complex_multiply(qr, qi, qr, qi, &next_r, &next_i);
      } else {
        // Newton steps z - p(z)/p'(z) for each kind's polynomial; kind 49 adds c (Nova).
        double z2r, z2i, z3r, z3i, pr, pi, dr, di, qr, qi;
        complex_power(zr, zi, 2, &z2r, &z2i);
        complex_power(zr, zi, 3, &z3r, &z3i);
        if (kind == 50) {
          pr = z3r - 2.0 * zr + 2.0;
          pi = z3i - 2.0 * zi;
          dr = 3.0 * z2r - 2.0;
          di = 3.0 * z2i;
        } else if (kind == 51) {
          pr = z3r + zr - 1.0;
          pi = z3i + zi;
          dr = 3.0 * z2r + 1.0;
          di = 3.0 * z2i;
        } else {
          double z4r, z4i, z5r, z5i;
          complex_power(zr, zi, 4, &z4r, &z4i);
          complex_power(zr, zi, 5, &z5r, &z5i);
          pr = z5r - zr;
          pi = z5i - zi;
          dr = 5.0 * z4r - 1.0;
          di = 5.0 * z4i;
        }
        if (fabs(pr) + fabs(pi) < 0.0008) return iteration + 1.0;
        if (!complex_divide(pr, pi, dr, di, &qr, &qi)) break;
        next_r = zr - qr;
        next_i = zi - qi;
      }
    } else {
      double x = zr, y = zi;
      if (kind == 1 || kind == 14) {
        x = fabs(x);
        y = fabs(y);
      } else if (kind == 2) {
        y = -y;
      } else if (kind == 3 || kind == 15) {
        x = fabs(x);
      } else if (kind == 4) {
        x = fabs(x);
        y = fabs(y);
      } else if (kind == 5) {
        x = fabs(x);
        y = -fabs(y);
      } else if (kind == 6) {
        previous_r = zr;
        previous_i = zi;
      }

      double square_r, square_i;
      complex_multiply(x, y, x, y, &square_r, &square_i);
      if (kind == 7) {
        cr = (cr + zr) * 0.5;
        ci = (ci + zi) * 0.5;
      }
      if (kind == 6) {
        next_r = square_r + cr - 0.5 * previous_r;
        next_i = square_i + ci - 0.5 * previous_i;
      } else {
        next_r = square_r + cr;
        next_i = square_i + ci;
      }
    }
    zr = next_r;
    zi = next_i;
    *trap = fmin(*trap, sqrt(zr * zr + zi * zi));
  }
  return 52.0;
}


void render_fractal_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale, double fade,
                            Uint32 seed) {
  enum { MIN_COLUMNS = 64, MAX_COLUMNS = 144 };
  if (kind < 0 || kind >= FRACTAL_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;

  int columns = scale / 11;
  if (columns < MIN_COLUMNS) columns = MIN_COLUMNS;
  if (columns > MAX_COLUMNS) columns = MAX_COLUMNS;
  int rows = columns * surface->h / surface->w;
  if (rows < 36) rows = 36;
  int block_w = (surface->w + columns - 1) / columns;
  int block_h = (surface->h + rows - 1) / rows;
  double aspect = surface->w / (double)surface->h;
  double rotation = 0.08 * sin(phase / 6700.0);
  double cosine = cos(rotation), sine = sin(rotation);
  double zoom = 1.0 + 0.12 * sin(phase / 5200.0);
  fractal_morph = phase / 9000.0;
  double center_x = kind == 0 || kind == 14 || kind == 15 ? 0.0 : -0.42;
  double center_y = 0.0;
  Uint32 palette_shift = seed % 1000;

  boxRGBA(surface, 0, 0, surface->w - 1, surface->h - 1, 3, 5, 18, (Uint8)(28.0 * fade));
  for (int row = 0; row < rows; row++) {
    for (int column = 0; column < columns; column++) {
      double px = ((column + 0.5) / columns - 0.5) * 3.35 * aspect / zoom;
      double py = ((row + 0.5) / rows - 0.5) * 2.5 / zoom;
      double point_x = px * cosine - py * sine + center_x;
      double point_y = px * sine + py * cosine + center_y;
      double trap = 10.0;
      double iterations = fractal_escape(kind, point_x, point_y, &trap);
      if (iterations >= 52.0 && kind != 8 && kind != 9 && kind != 16 && kind != 17) continue;

      double contour = iterations / 10.0 + phase / 9300.0 + palette_shift / 1800.0;
      if (kind == 8 || kind == 9 || kind == 16 || kind == 17) {
        contour += fmod(iterations, 4.0) * 0.19;
      } else if (kind == 19) {
        contour += 0.13 / (0.02 + trap);
      } else {
        contour += 0.12 * log(1.0 + iterations);
      }
      Uint8 red, green, blue;
      gallery_color(contour + kind * 0.037, &red, &green, &blue);
      int x1 = column * block_w, y1 = row * block_h;
      int x2 = x1 + block_w - 1, y2 = y1 + block_h - 1;
      if (x2 >= surface->w) x2 = surface->w - 1;
      if (y2 >= surface->h) y2 = surface->h - 1;
      Uint8 alpha = (Uint8)((125.0 + 112.0 * (1.0 - fmin(1.0, iterations / 52.0))) * fade);
      boxRGBA(surface, x1, y1, x2, y2, red, green, blue, alpha);
    }
  }
}


static void gallery_line(RenderTarget *surface, double x1, double y1, double x2, double y2,
                         double hue, double fade, int width) {
  Uint8 red, green, blue;
  gallery_color(hue, &red, &green, &blue);
  thickLineRGBA(surface, (int)x1, (int)y1, (int)x2, (int)y2, width, red, green, blue,
                (Uint8)(205.0 * fade));
}


void render_demoscene_gallery(RenderTarget *surface, int kind, Uint32 phase, int scale,
                              double fade, Uint32 seed) {
  if (kind < 0 || kind >= DEMOSCENE_GALLERY_KIND_COUNT || surface->w <= 0 || surface->h <= 0) return;
  double time = phase / 1800.0;
  double cx = surface->w * 0.5, cy = surface->h * 0.5;
  int stroke = scale / 300;
  if (stroke < 1) stroke = 1;

  if (kind == 0 || kind == 14) {
    int ribbons = kind == 0 ? 5 : 8;
    int segments = kind == 0 ? 96 : 72;
    for (int ribbon = 0; ribbon < ribbons; ribbon++) {
      double x0 = 0.0;
      double y0 = cy + sin(time + ribbon) * scale * 0.05;
      for (int step = 1; step <= segments; step++) {
        double nx = step / (double)segments;
        double x1 = nx * surface->w;
        double y1 = cy + sin(nx * SCENE_TAU * (kind == 0 ? 1.2 : 2.7) + time * 0.8 +
                             ribbon * 0.78) * scale * (kind == 0 ? 0.12 : 0.055);
        gallery_line(surface, x0, y0, x1, y1, nx + ribbon * 0.13 + time * 0.05, fade, stroke);
        x0 = x1;
        y0 = y1;
      }
    }


  } else if (kind == 1 || kind == 10) {
    int segments = kind == 1 ? 320 : 260;
    double old_x = cx + scale * 0.28, old_y = cy;
    for (int step = 1; step <= segments; step++) {
      double t = step * SCENE_TAU / segments;
      double radius = kind == 1 ? scale * 0.28 : scale * (0.2 + 0.08 * cos(7.0 * t + time));
      double x = cx + radius * cos((kind == 1 ? 3.0 : 5.0) * t + time);
      double y = cy + radius * sin((kind == 1 ? 2.0 : 4.0) * t - time * 0.7);
      gallery_line(surface, old_x, old_y, x, y, t / SCENE_TAU + time * 0.04, fade, stroke);
      old_x = x;
      old_y = y;
    }
  } else if (kind == 2 || kind == 7 || kind == 16) {
    int orbits = kind == 2 ? 3 : (kind == 7 ? 8 : 5);
    for (int orbit = 0; orbit < orbits; orbit++) {
      double angle = time * (0.35 + orbit * 0.04) + orbit * SCENE_TAU / orbits;
      int rx = (int)(scale * (kind == 2 ? 0.28 : 0.12 + orbit * 0.065));
      int ry = (int)(rx * (kind == 16 ? 0.32 : 0.58));
      ellipseRGBA(surface, (int)cx, (int)cy, rx, ry,
                  (Uint8)(70 + orbit * 23), (Uint8)(170 + (orbit * 13) % 80),
                  (Uint8)(240 - orbit * 14), (Uint8)(170 * fade));
      double ex = cx + cos(angle) * rx;
      double ey = cy + sin(angle) * ry;
      filledCircleRGBA(surface, (int)ex, (int)ey, stroke * 2 + 2, 255, 235, 169,
                       (Uint8)(230 * fade));
    }
  } else if (kind == 3 || kind == 11 || kind == 13) {
    int petals = kind == 3 ? 9 : (kind == 11 ? 12 : 18);
    for (int petal = 0; petal < petals; petal++) {
      double angle = petal * SCENE_TAU / petals + time * 0.16;
      double inner = scale * (kind == 13 ? 0.08 : 0.035);
      double outer = scale * (kind == 3 ? 0.41 : (0.12 + 0.025 * (petal % 5)));
      double tip_x = cx + cos(angle) * outer;
      double tip_y = cy + sin(angle) * outer;
      double side = scale * (kind == 11 ? 0.05 : 0.025);
      gallery_line(surface, cx + cos(angle) * inner, cy + sin(angle) * inner, tip_x, tip_y,
                   petal / (double)petals + time * 0.03, fade, stroke + 1);
      if (kind != 3) {
        gallery_line(surface, tip_x, tip_y, cx + cos(angle + side / outer) * outer * 0.83,
                     cy + sin(angle + side / outer) * outer * 0.83,
                     petal / (double)petals + 0.2, fade * 0.75, stroke);
      }
    }
    for (int ring = 1; ring <= (kind == 13 ? 8 : 4); ring++) {
      int radius = (int)(scale * (kind == 13 ? 0.045 : 0.07) * ring);
      circleRGBA(surface, (int)cx, (int)cy, radius, 83, 200, 255,
                 (Uint8)((145.0 - ring * 8.0) * fade));
    }
  } else if (kind == 4 || kind == 5 || kind == 12) {
    int rings = kind == 4 ? 12 : 9;
    for (int ring = 0; ring < rings; ring++) {
      double depth = fmod(ring / (double)rings + time / 4.0, 1.0);
      double radius = scale * (kind == 4 ? 0.08 + depth * 0.43 :
                              kind == 5 ? 0.08 + depth * 0.35 : 0.06 + depth * 0.48);
      int rx = (int)radius;
      int ry = (int)(radius * (kind == 12 ? 0.4 : 0.72));
      ellipseRGBA(surface, (int)cx, (int)cy, rx, ry, 65, (Uint8)(140 + depth * 100), 255,
                  (Uint8)((95 + depth * 125) * fade));
    }
    if (kind == 5) {
      double sweep = time * 0.75;
      lineRGBA(surface, (int)cx, (int)cy,
               (int)(cx + cos(sweep) * scale * 0.44),
               (int)(cy + sin(sweep) * scale * 0.44), 88, 255, 171, (Uint8)(215 * fade));
      for (int blip = 0; blip < 12; blip++) {
        Uint32 hash = seed + (Uint32)blip * 2654435761u;
        double angle = (hash % 6283) / 1000.0;
        double radius = scale * (0.08 + ((hash >> 12) % 1000) / 1400.0);
        filledCircleRGBA(surface, (int)(cx + cos(angle) * radius),
                         (int)(cy + sin(angle) * radius * 0.72), stroke + 2,
                         112, 255, 176, (Uint8)(190 * fade));
      }
    }
  } else if (kind == 6 || kind == 18) {
    int cols = kind == 6 ? 36 : 24;
    for (int col = 0; col < cols; col++) {
      /* Bars tile the full width: the first starts at the left edge, so no gap opens there. */
      int left = col * surface->w / cols;
      int right = (col + 1) * surface->w / cols - 2;
      double amount = 0.5 + 0.5 * sin(col * 0.63 + time * (kind == 6 ? 1.4 : 0.85));
      int height = (int)(surface->h * (kind == 6 ? 0.12 + amount * 0.55
                                                   : 0.08 + amount * 0.38));
      int segments = kind == 6 ? 1 : 8;
      for (int segment = 0; segment < segments; segment++) {
        int top = surface->h - height * (segment + 1) / segments;
        int bottom = surface->h - height * segment / segments;
        Uint8 red, green, blue;
        gallery_color(col / (double)cols + segment * 0.04, &red, &green, &blue);
        boxRGBA(surface, left, top, right, bottom, red, green, blue,
                (Uint8)((kind == 6 ? 195 : 145) * fade));
      }
    }
  } else if (kind == 8) {
    /* Copper twister: the classic Amiga rotating column. Every scanline is a
       horizontal slice of a square bar turning about a vertical axis. The four
       faces carry fixed copper palettes, shaded in flat steps like a copper
       list, and the slice width follows the rotation so the column pinches and
       swells as it spins. The twist travels up the screen while the whole axis
       sways in a slow sine, the way a copper-list wobble moves the bar. */
    static const Uint8 face_rgb[4][3] = {
        {255, 190, 92}, {226, 64, 48}, {70, 100, 214}, {58, 196, 176}};
    double spin = phase / 1400.0;
    double half = scale * 0.16;
    int step = 2;
    SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_BLEND);
    for (int y = 0; y < surface->h; y += step) {
      double ny = y / (double)surface->h;
      double angle = spin + ny * SCENE_TAU * 1.35 + 0.35 * sin(phase / 2600.0 + ny * 4.0);
      double axis = cx + sin(phase / 3100.0 + ny * SCENE_TAU * 0.8) * scale * 0.055;
      /* Project the square's corners onto this scanline. Corner c sits at
         angle + 45deg + c*90deg; face c spans corners c..c+1 and faces the
         viewer while sin(angle + 90deg + c*90deg) > 0. */
      double corner[4];
      for (int c = 0; c < 4; c++)
        corner[c] = cos(angle + SCENE_TAU / 8.0 + c * SCENE_TAU / 4.0);
      for (int c = 0; c < 4; c++) {
        double facing = sin(angle + SCENE_TAU / 4.0 + c * SCENE_TAU / 4.0);
        if (facing <= 0.02) continue;
        double a = corner[c], b = corner[(c + 1) & 3];
        int sx = (int)(axis + (a < b ? a : b) * half);
        int ex = (int)(axis + (a < b ? b : a) * half);
        if (ex <= sx) continue;
        /* Flat copper shading across the face: dark edge, lit centre stripe. */
        const int bands = 5;
        for (int s = 0; s < bands; s++) {
          int px0 = sx + (ex - sx) * s / bands;
          int px1 = sx + (ex - sx) * (s + 1) / bands - 1;
          if (px1 < px0) px1 = px0;
          double shade = (s == 2 ? 1.0 : (s == 1 || s == 3 ? 0.78 : 0.55)) *
                         (0.62 + 0.38 * facing);
          boxRGBA(surface, px0, y, px1, y + step - 1,
                  (Uint8)(face_rgb[c][0] * shade), (Uint8)(face_rgb[c][1] * shade),
                  (Uint8)(face_rgb[c][2] * shade), (Uint8)(235.0 * fade));
        }
        /* Bright glint riding the centre of each face. */
        int gx = (sx + ex) / 2;
        lineRGBA(surface, gx, y, gx, y + step - 1, 255, 246, 220,
                 (Uint8)(110.0 * fade * facing));
      }
    }
  } else if (kind == 9 || kind == 15) {
    for (int layer = 0; layer < (kind == 9 ? 16 : 9); layer++) {
      double radius = scale * (kind == 9 ? 0.045 + layer * 0.027 : 0.09 + layer * 0.07);
      double angle = time * (0.2 + layer * 0.012) + layer * 0.42;
      int sides = kind == 9 ? 4 : 6;
      double old_x = cx + radius * cos(angle);
      double old_y = cy + radius * sin(angle);
      for (int side = 1; side <= sides; side++) {
        double next_angle = angle + side * SCENE_TAU / sides;
        double x = cx + radius * cos(next_angle);
        double y = cy + radius * sin(next_angle);
        gallery_line(surface, old_x, old_y, x, y, layer * 0.08 + time * 0.02, fade, stroke);
        old_x = x;
        old_y = y;
      }
    }
  } else if (kind == 17) {
    const int edges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7},
                              {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    double px[8], py[8];
    double spin = time * 0.24;
    for (int vertex = 0; vertex < 8; vertex++) {
      double x = vertex & 1 ? 1.0 : -1.0;
      double y = vertex & 2 ? 1.0 : -1.0;
      double z = vertex & 4 ? 1.0 : -1.0;
      double rx = x * cos(spin) - z * sin(spin);
      double rz = x * sin(spin) + z * cos(spin);
      double perspective = 2.8 / (2.8 - rz * 0.35);
      px[vertex] = cx + rx * scale * 0.22 * perspective;
      py[vertex] = cy + y * scale * 0.22 * perspective;
    }
    for (int edge = 0; edge < 12; edge++) {
      gallery_line(surface, px[edges[edge][0]], py[edges[edge][0]],
                   px[edges[edge][1]], py[edges[edge][1]], edge / 12.0 + time * 0.03, fade,
                   stroke + 1);
    }
  } else if (kind == 19) {
    for (int row = 0; row < 42; row++) {
      double y = (row + 0.5) * surface->h / 42.0;
      double previous_x = 0.0, previous_y = y;
      for (int col = 1; col <= 60; col++) {
        double x = col * surface->w / 60.0;
        double wave = sin(x * 0.012 + time + row * 0.12) +
                      cos(x * 0.018 - time * 0.7 + row * 0.08);
        double next_y = y + wave * scale * 0.012;
        gallery_line(surface, previous_x, previous_y, x, next_y,
                     row / 42.0 + wave * 0.06, fade * 0.68, 1);
        previous_x = x;
        previous_y = next_y;
      }
    }
  } else if (kind == 20) {
    // Spiral galaxy: three arms of points wind out from the centre and slowly turn.
    for (int arm = 0; arm < 3; arm++) {
      double previous_x = cx, previous_y = cy;
      for (int step = 1; step <= 90; step++) {
        double t = step / 90.0;
        double radius = scale * 0.46 * t;
        double angle = t * 7.0 + arm * SCENE_TAU / 3.0 + time * 0.6;
        double x = cx + cos(angle) * radius;
        double y = cy + sin(angle) * radius * 0.55;
        gallery_line(surface, previous_x, previous_y, x, y, arm / 3.0 + t * 0.4 + time * 0.03,
                     fade * (1.0 - t * 0.5), stroke);
        previous_x = x;
        previous_y = y;
      }
    }
  } else if (kind == 21) {
    // Concentric wobble rings: nine rings that breathe, turning in alternate directions.
    for (int ring = 0; ring < 9; ring++) {
      double base = scale * (0.07 + ring * 0.045);
      double turn = (ring & 1 ? -1.0 : 1.0) * time * 0.35;
      double previous_x = 0.0, previous_y = 0.0;
      for (int step = 0; step <= 96; step++) {
        double a = step / 96.0 * SCENE_TAU;
        double wobble = 1.0 + 0.12 * sin(a * (ring + 3) + time * 1.3);
        double x = cx + cos(a + turn) * base * wobble;
        double y = cy + sin(a + turn) * base * wobble * 0.55;
        if (step > 0) {
          gallery_line(surface, previous_x, previous_y, x, y, ring / 9.0 + time * 0.02,
                       fade * 0.9, stroke);
        }
        previous_x = x;
        previous_y = y;
      }
    }
  } else if (kind == 22) {
    // Constellation web: 24 stars drift on a loose ring, joined by lines wherever two are close.
    double sx[24], sy[24];
    for (int star = 0; star < 24; star++) {
      double a = star * SCENE_TAU / 24.0 + sin(time * 0.5 + star) * 0.15;
      double r = scale * (0.3 + 0.08 * sin(time * 0.7 + star * 1.9));
      sx[star] = cx + cos(a) * r;
      sy[star] = cy + sin(a) * r * 0.6;
    }
    for (int i = 0; i < 24; i++) {
      for (int j = i + 1; j < 24; j++) {
        double dx = sx[i] - sx[j], dy = sy[i] - sy[j];
        double distance = sqrt(dx * dx + dy * dy);
        if (distance < scale * 0.28) {
          double closeness = 1.0 - distance / (scale * 0.28);
          gallery_line(surface, sx[i], sy[i], sx[j], sy[j], i / 24.0 + time * 0.02,
                       fade * closeness, stroke);
        }
      }
      filledCircleRGBA(surface, (int)sx[i], (int)sy[i], 2 + stroke, 255, 240, 200,
                       (Uint8)(220 * fade));
    }
  } else if (kind == 23) {
    // Hexagon tunnel: nested hexagons recede and turn, so the rings seem to rush inwards.
    for (int ring = 0; ring < 14; ring++) {
      double depth = fmod(ring * 0.1 + time * 0.12, 1.4) / 1.4;
      double radius = scale * (0.05 + 0.5 * depth * depth);
      double turn = time * 0.3 + depth * 0.9;
      double previous_x = 0.0, previous_y = 0.0;
      for (int side = 0; side <= 6; side++) {
        double a = turn + side * SCENE_TAU / 6.0;
        double x = cx + cos(a) * radius;
        double y = cy + sin(a) * radius * 0.6;
        if (side > 0) {
          gallery_line(surface, previous_x, previous_y, x, y, depth + time * 0.02,
                       fade * (0.3 + 0.7 * depth), stroke);
        }
        previous_x = x;
        previous_y = y;
      }
    }
  } else if (kind == 24) {
    // Noodle carpet: a bundle of cartoon noodles rippling like a flying carpet,
    // a plain white mushroom resting on top. Each noodle is a thick outlined
    // strand with a pale highlight riding its crest; the strands fan across the
    // width and ripple out of step, and all bank together through a lazy
    // figure-eight.
    double px = cx + sin(time * 0.6) * scale * 0.26;
    double py = cy + sin(time * 1.2 + 0.5) * scale * 0.09;
    double bank = cos(time * 0.6) * 0.16;  // tip into the turns like a carpet
    int segs = 18;
    double L = scale * 0.46, th = scale * 0.05;
    double sa = sin(bank);  // for the mushroom's lean with the bundle
    Uint8 solid = (Uint8)(255 * fade);
    int sw = scale / 260;
    if (sw < 2) sw = 2;
    // The mushroom rides the middle strand, so remember its crest there.
    int mi = (segs - 1) / 2;
    double mx = 0, my = 0;
    enum { NOODLES = 3 };
    for (int n = 0; n < NOODLES; n++) {
      double off = (n - (NOODLES - 1) / 2.0) * th * 2.3;  // stacked across the ribbon
      double phase = n * 0.7;                             // strands ripple out of step
      double tilt = (n - 1) * 0.26 + 0.05;                // strands sit well askew
      double Ln = L * (1.0 + (n - 1) * 0.10);             // strands differ in length
      double ca2 = cos(bank + tilt), sa2 = sin(bank + tilt);
      int top_x[18], top_y[18], mid_x[18], mid_y[18], bot_x[18], bot_y[18];
      for (int i = 0; i < segs; i++) {
        double u = (double)i / (segs - 1);
        double lx = (u - 0.5) * Ln;
        double edge = sin(u * SCENE_PI);  // ripple damped at the ends
        double rip = sin(u * 9.0 - time * 3.4 + phase) * th * 1.5 * edge;
        double ys[3] = {rip + off - th * 0.5, rip + off, rip + off + th * 0.5};
        int *xs[3] = {top_x, mid_x, bot_x}, *yy[3] = {top_y, mid_y, bot_y};
        for (int band = 0; band < 3; band++) {
          xs[band][i] = (int)(px + lx * ca2 - ys[band] * sa2);
          yy[band][i] = (int)(py + lx * sa2 + ys[band] * ca2);
        }
        if (n == NOODLES / 2 && i == mi) {
          mx = (top_x[mi] + mid_x[mi]) / 2.0;
          my = (top_y[mi] + mid_y[mi]) / 2.0;
        }
      }
      // The strand, toasted: lower half in deep brown crust, buttered top in
      // pale gold, exactly as the original carpet was shaded.
      for (int i = 0; i + 1 < segs; i++) {
        filledTrigonRGBA(surface, mid_x[i], mid_y[i], mid_x[i + 1], mid_y[i + 1], bot_x[i + 1],
                         bot_y[i + 1], 178, 108, 52, solid);
        filledTrigonRGBA(surface, mid_x[i], mid_y[i], bot_x[i + 1], bot_y[i + 1], bot_x[i],
                         bot_y[i], 178, 108, 52, solid);
        filledTrigonRGBA(surface, top_x[i], top_y[i], top_x[i + 1], top_y[i + 1], mid_x[i + 1],
                         mid_y[i + 1], 240, 190, 96, solid);
        filledTrigonRGBA(surface, top_x[i], top_y[i], mid_x[i + 1], mid_y[i + 1], mid_x[i],
                         mid_y[i], 240, 190, 96, solid);
      }
      // Bold cartoon outlines on both long edges and the end caps.
      for (int i = 0; i + 1 < segs; i++) {
        thickLineRGBA(surface, top_x[i], top_y[i], top_x[i + 1], top_y[i + 1], sw, 40, 22, 14,
                      solid);
        thickLineRGBA(surface, bot_x[i], bot_y[i], bot_x[i + 1], bot_y[i + 1], sw, 40, 22, 14,
                      solid);
      }
      thickLineRGBA(surface, top_x[0], top_y[0], bot_x[0], bot_y[0], sw, 40, 22, 14, solid);
      thickLineRGBA(surface, top_x[segs - 1], top_y[segs - 1], bot_x[segs - 1], bot_y[segs - 1], sw,
                    40, 22, 14, solid);
    }
    // The mushroom: plain white, resting at the centre of the noodle bundle and
    // nodding with its ripple. A solid tapered stem (not a line) with a broad
    // dome cap that overhangs it, both outlined in dark brown, leaning with the
    // bundle's bank so it reads as a real fungus.
    double bob = sin(time * 2.2) * th * 0.18;
    double base_y = my - th * 0.15 + bob;
    double stem_h = th * 1.2, stem_w = th * 0.5;
    double cap_w = th * 2.0, cap_h = th * 1.15;
    double lean = sa * stem_h * 0.8;
    double stem_top = base_y - stem_h, stem_cx = mx + lean;
    for (int dy = 0; dy <= (int)stem_h; dy++) {
      double t2 = (double)dy / stem_h;
      double w = stem_w * (1.0 - 0.30 * t2);
      double xc = mx + lean * t2;
      int yy = (int)(base_y - dy);
      rectangleRGBA(surface, (int)(xc - w) - 1, yy, (int)(xc + w) + 1, yy, 40, 22, 14, solid);
      rectangleRGBA(surface, (int)(xc - w), yy, (int)(xc + w), yy, 240, 238, 232, solid);
    }
    for (int dy = -(int)cap_h; dy <= 0; dy++) {
      double u = (double)dy / cap_h;
      double w = cap_w * sqrt(u > -1.0 ? 1.0 - u * u : 0.0);
      int yy = (int)(stem_top + dy);
      rectangleRGBA(surface, (int)(stem_cx - w) - 1, yy, (int)(stem_cx + w) + 1, yy, 40, 22, 14,
                    solid);
      rectangleRGBA(surface, (int)(stem_cx - w), yy, (int)(stem_cx + w), yy, 248, 247, 245, solid);
    }
    // Gill band along the cap's underside and a soft highlight on the dome.
    filledEllipseRGBA(surface, (int)stem_cx, (int)(stem_top - 1), (int)(cap_w * 0.70),
                      (int)(cap_h * 0.16), 206, 202, 194, solid);
    filledEllipseRGBA(surface, (int)(stem_cx - cap_w * 0.34), (int)(stem_top - cap_h * 0.60),
                      (int)(cap_w * 0.30), (int)(cap_h * 0.22), 255, 255, 255,
                      (Uint8)(190 * fade));
  } else if (kind == 25) {
    // The herbalist's hour: a seven-pointed leaf turns lazily at the centre while
    // pale rings of smoke rise from below, wobble, widen and dissipate.
    double lx = cx, ly = cy - scale * 0.08;
    double turn = time * 0.3;
    for (int leaf = 0; leaf < 7; leaf++) {
      double a = turn + leaf * SCENE_TAU / 7.0;
      double len = scale * (0.12 + 0.015 * sin(time * 0.9 + leaf * 1.3));
      double wa = a + SCENE_PI / 2;
      double wid = len * 0.17;
      double mxp = lx + cos(a) * len * 0.55, myp = ly + sin(a) * len * 0.55;
      double tipx = lx + cos(a) * len, tipy = ly + sin(a) * len;
      double hue = 0.32 + 0.04 * sin(time + leaf);
      gallery_line(surface, lx, ly, mxp + cos(wa) * wid, myp + sin(wa) * wid, hue, fade * 0.95,
                   stroke);
      gallery_line(surface, mxp + cos(wa) * wid, myp + sin(wa) * wid, tipx, tipy, hue,
                   fade * 0.95, stroke);
      gallery_line(surface, tipx, tipy, mxp - cos(wa) * wid, myp - sin(wa) * wid, hue,
                   fade * 0.95, stroke);
      gallery_line(surface, mxp - cos(wa) * wid, myp - sin(wa) * wid, lx, ly, hue, fade * 0.95,
                   stroke);
    }
    for (int ring = 0; ring < 5; ring++) {
      double ph = fmod(time * 0.20 + ring * 0.2, 1.0);
      double rr = scale * (0.04 + ph * 0.15) * (1.0 + 0.12 * sin(time * 2.2 + ring * 1.7));
      double rx = cx + sin(ph * 7.0 + ring * 2.1) * scale * 0.06;
      double ry2 = cy + scale * 0.40 - ph * scale * 0.70;
      ellipseRGBA(surface, (int)rx, (int)ry2, (int)rr, (int)(rr * 0.42), 208, 224, 202,
                  (Uint8)(140.0 * (1.0 - ph) * fade));
    }
  }
}
