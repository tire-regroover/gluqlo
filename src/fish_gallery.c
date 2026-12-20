#include "scene_gallery.h"
#include "gfx_primitives.h"

/*
 * Fish gallery: whole-screen underwater scenes, kinds 0-9. Each scene is a pure
 * function of (kind, phase, scale, fade, seed) and repaints the whole surface,
 * fading in and out with `fade` over the landscape. The water is cold and real:
 * kelp forests, hunting packs, the abyssal dark. Nothing cute.
 *
 * Shared helpers: a banded vertical water gradient, slanted god rays, drifting
 * particulate, swaying kelp ribbons, and a fish silhouette built from ellipses
 * and a beating tail. All sizes are in u = scale/768 units.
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

// A fish silhouette: body ellipse, beating tail, dorsal fin, eye glint.
// dir = +1 swims right. pitch tilts the body. Colors are the body's.
static void fish(double x, double y, double len, double dir, double pitch, double tail_beat,
                 double r, double g, double b, double a, bool eye) {
  double hgt = len * 0.32;
  double cp = cos(pitch), sp = sin(pitch);
  // Tail: two triangles beating behind.
  double tx = x - dir * len * 0.52, ty = y - dir * len * 0.52 * sp / cp;
  double flap = sin(tail_beat) * hgt * 0.55;
  filledTrigonRGBA(F.s, (int)tx, (int)ty,
                   (int)(tx - dir * len * 0.3), (int)(ty - hgt * 0.5 + flap),
                   (int)(tx - dir * len * 0.3), (int)(ty + hgt * 0.5 + flap),
                   (Uint8)(r * 0.8), (Uint8)(g * 0.8), (Uint8)(b * 0.8), fa(a));
  // Body.
  filledEllipseRGBA(F.s, (int)x, (int)y, (int)(len * 0.5), (int)(hgt * 0.5),
                    (Uint8)r, (Uint8)g, (Uint8)b, fa(a));
  // Dorsal fin.
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.1), (int)(y - hgt * 0.4),
                   (int)(x + dir * len * 0.18), (int)(y - hgt * 0.4),
                   (int)(x - dir * len * 0.02), (int)(y - hgt * 0.95),
                   (Uint8)(r * 0.85), (Uint8)(g * 0.85), (Uint8)(b * 0.85), fa(a));
  if (eye) {
    pixelRGBA(F.s, (int)(x + dir * len * 0.34), (int)(y - hgt * 0.1), 220, 228, 235, fa(a * 0.9));
  }
}

// A slow shark: long torso, high dorsal, crescent tail, no eye glint. Menace.
static void shark(double x, double y, double len, double dir, double beat, double shade,
                  double a) {
  double hgt = len * 0.22;
  double flap = sin(beat) * hgt * 0.7;
  double tx = x - dir * len * 0.55;
  // Crescent tail: upper lobe long, lower short.
  filledTrigonRGBA(F.s, (int)tx, (int)y,
                   (int)(tx - dir * len * 0.22), (int)(y - hgt * 1.3 + flap),
                   (int)(tx - dir * len * 0.08), (int)(y + flap * 0.3),
                   (Uint8)shade, (Uint8)(shade + 4), (Uint8)(shade + 8), fa(a));
  filledTrigonRGBA(F.s, (int)tx, (int)y,
                   (int)(tx - dir * len * 0.14), (int)(y + hgt * 0.7 + flap),
                   (int)(tx - dir * len * 0.04), (int)(y + flap * 0.3),
                   (Uint8)shade, (Uint8)(shade + 4), (Uint8)(shade + 8), fa(a));
  filledEllipseRGBA(F.s, (int)x, (int)y, (int)(len * 0.5), (int)(hgt * 0.5),
                    (Uint8)shade, (Uint8)(shade + 4), (Uint8)(shade + 8), fa(a));
  // Snout.
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.42), (int)(y - hgt * 0.2),
                   (int)(x + dir * len * 0.62), (int)(y + hgt * 0.05),
                   (int)(x + dir * len * 0.42), (int)(y + hgt * 0.25),
                   (Uint8)shade, (Uint8)(shade + 4), (Uint8)(shade + 8), fa(a));
  // Dorsal: the signature.
  filledTrigonRGBA(F.s, (int)(x - dir * len * 0.05), (int)(y - hgt * 0.4),
                   (int)(x + dir * len * 0.16), (int)(y - hgt * 0.4),
                   (int)(x - dir * len * 0.14), (int)(y - hgt * 1.5),
                   (Uint8)shade, (Uint8)(shade + 4), (Uint8)(shade + 8), fa(a));
  // Pectoral.
  filledTrigonRGBA(F.s, (int)(x + dir * len * 0.1), (int)(y + hgt * 0.3),
                   (int)(x - dir * len * 0.12), (int)(y + hgt * 1.1),
                   (int)(x - dir * len * 0.05), (int)(y + hgt * 0.3),
                   (Uint8)(shade - 2), (Uint8)(shade + 2), (Uint8)(shade + 6), fa(a));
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
  // The striker: angled up toward the fry.
  double sf = fmod(F.t * 0.09, 1.0);
  double sx = F.s->w * (0.35 + sf * 0.4), sy = F.s->h * (0.72 - sf * 0.35);
  fish(sx, sy, 52.0 * F.u, 1, -0.5, F.t * 9.0, 150, 168, 180, 0.9, true);
  particulate(30, 140, 160, 180, 0.25);
}

// Kind 3: the reef at night. Dark coral heads, anemone tendrils, a moray
// ribbon threading out of a crevice, cleaner-shrimp lights blinking.
static void fish_reef_night(void) {
  water(6, 14, 26, 2, 4, 10, 0.97);
  double floor_y = F.s->h * 0.8;
  // Coral heads: stacked dark lobes with faint polyp glow.
  for (int i = 0; i < 6; i++) {
    double cx = (i + 0.5) * F.s->w / 6.0 + (frnd(i, 81) - 0.5) * 40.0 * F.u;
    double cy = floor_y + frnd(i, 82) * 20.0 * F.u;
    double cr = (26.0 + frnd(i, 83) * 22.0) * F.u;
    for (int lobe = 0; lobe < 4; lobe++) {
      double lx = cx + (frnd(i * 4 + lobe, 84) - 0.5) * cr * 1.4;
      double ly = cy - frnd(i * 4 + lobe, 85) * cr * 0.8;
      filledCircleRGBA(F.s, (int)lx, (int)ly, (int)(cr * 0.5), 26, 30, 44, fa(0.9));
    }
    for (int polyp = 0; polyp < 5; polyp++) {
      double px = cx + (frnd(i * 5 + polyp, 86) - 0.5) * cr * 1.6;
      double py = cy - frnd(i * 5 + polyp, 87) * cr;
      double blink = 0.5 + 0.5 * sin(F.t * 1.3 + i * 2.0 + polyp);
      pixelRGBA(F.s, (int)px, (int)py, 120, 200, 190, fa(0.5 * blink));
    }
  }
  boxRGBA(F.s, 0, (int)floor_y + (int)(14.0 * F.u), F.s->w - 1, F.s->h - 1, 10, 12, 20, fa(0.95));
  // The moray: a thick ribbon emerging from a crevice, head weaving.
  double mx = F.s->w * 0.32, my = floor_y + 6.0 * F.u;
  double px = mx, py = my;
  for (int seg = 1; seg <= 12; seg++) {
    double f = seg / 12.0;
    double nx = mx + f * 70.0 * F.u + sin(F.t * 0.9 + f * 3.0) * 8.0 * F.u;
    double ny = my - f * 46.0 * F.u + sin(F.t * 0.7 + f * 4.0) * 5.0 * F.u;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny, (int)(7.0 * F.u * (1.0 - f * 0.5) + 1),
                  58, 66, 52, fa(0.9));
    px = nx; py = ny;
  }
  filledEllipseRGBA(F.s, (int)px, (int)py, (int)(7.0 * F.u), (int)(4.0 * F.u), 66, 74, 58, fa(0.95));
  pixelRGBA(F.s, (int)(px + 3.0 * F.u), (int)(py - 1.0 * F.u), 210, 220, 190, fa(0.9));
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

// Kind 8: the salmon run. Cold river-green water, a dozen strong fish holding
// station against the current, bodies flexing, one leaping the falls line.
static void fish_salmon_run(void) {
  water(18, 44, 40, 6, 18, 18, 0.95);
  // Current streaks.
  for (int i = 0; i < 14; i++) {
    double y = frnd(i, 111) * F.s->h;
    double x = fmod(frnd(i, 112) * F.s->w - F.t * 60.0 * F.u, (double)F.s->w);
    if (x < 0) x += F.s->w;
    lineRGBA(F.s, (int)x, (int)y, (int)(x + (30.0 + frnd(i, 113) * 40.0) * F.u), (int)y,
             120, 170, 160, fa(0.2));
  }
  // The run: fish facing left, holding against the flow, flexing.
  for (int i = 0; i < 10; i++) {
    double fx = F.s->w * (0.15 + frnd(i, 114) * 0.7) + sin(F.t * 0.6 + i * 2.0) * 10.0 * F.u;
    double fy = F.s->h * (0.25 + frnd(i, 115) * 0.55);
    double flex = sin(F.t * 3.5 + i * 1.4) * 0.12;
    double len = (30.0 + frnd(i, 116) * 12.0) * F.u;
    fish(fx, fy, len, -1, flex, F.t * 5.0 + i, 110, 128, 120, 0.85, true);
    // Hooked jaw hint and red flank.
    lineRGBA(F.s, (int)(fx - len * 0.35), (int)(fy + len * 0.05),
             (int)(fx + len * 0.3), (int)(fy + len * 0.05), 150, 80, 70, fa(0.4));
  }
  // The leaper: an arc across the upper water.
  double lf = fmod(F.t * 0.12, 1.0);
  double lx = F.s->w * (0.2 + lf * 0.6);
  double ly = F.s->h * 0.3 - sin(lf * SCENE_PI) * F.s->h * 0.18;
  fish(lx, ly, 36.0 * F.u, 1, -0.6 + lf * 1.2, F.t * 10.0, 140, 155, 145, 0.9, true);
  // Spray at the leap point.
  if (lf < 0.15 || lf > 0.85) {
    for (int d = 0; d < 6; d++) {
      pixelRGBA(F.s, (int)(lx + (frnd(d, 117) - 0.5) * 20.0 * F.u),
                (int)(ly + frnd(d, 118) * 10.0 * F.u), 200, 225, 220, fa(0.6));
    }
  }
  particulate(30, 150, 190, 180, 0.25);
}

// Kind 9: the whale fall. The deep floor, a vast pale skeleton half-buried,
// hagfish ribbons knotting at the ribs, a slow snow of bone-white motes.
static void fish_whale_fall(void) {
  water(4, 6, 10, 1, 1, 3, 0.99);
  double floor_y = F.s->h * 0.78;
  boxRGBA(F.s, 0, (int)floor_y, F.s->w - 1, F.s->h - 1, 12, 13, 16, fa(0.95));
  double cx = F.s->w * 0.5, cy = floor_y + 6.0 * F.u;
  // Spine: a long pale curve.
  double px = cx - F.s->w * 0.3, py = cy;
  for (int seg = 1; seg <= 16; seg++) {
    double f = seg / 16.0;
    double nx = cx - F.s->w * 0.3 + f * F.s->w * 0.6;
    double ny = cy - sin(f * SCENE_PI) * 10.0 * F.u;
    thickLineRGBA(F.s, (int)px, (int)py, (int)nx, (int)ny, (int)(3.0 * F.u), 150, 148, 138, fa(0.8));
    // Ribs arcing down from the spine.
    if (seg % 2 == 0 && seg < 14) {
      double rib_len = (30.0 + sin(f * SCENE_PI) * 26.0) * F.u;
      for (int side = -1; side <= 1; side += 2) {
        double rx = nx + side * rib_len * 0.35;
        lineRGBA(F.s, (int)nx, (int)ny, (int)rx, (int)(ny + rib_len * 0.8),
                 130, 128, 120, fa(0.65));
      }
    }
    px = nx; py = ny;
  }
  // Skull: a broad pale mass at one end.
  filledEllipseRGBA(F.s, (int)(cx - F.s->w * 0.32), (int)cy, (int)(34.0 * F.u), (int)(16.0 * F.u),
                    140, 138, 128, fa(0.8));
  // Hagfish: dark ribbons knotting at the ribs.
  for (int h = 0; h < 4; h++) {
    double hx = cx + (frnd(h, 121) - 0.5) * F.s->w * 0.4;
    double hy = cy - 4.0 * F.u;
    double ppx = hx, ppy = hy;
    for (int seg = 1; seg <= 8; seg++) {
      double nx = hx + sin(F.t * 0.7 + h * 2.0 + seg * 0.9) * 10.0 * F.u;
      double ny = hy - seg * 3.0 * F.u + cos(F.t * 0.5 + h + seg) * 3.0 * F.u;
      thickLineRGBA(F.s, (int)ppx, (int)ppy, (int)nx, (int)ny, (int)(2.0 * F.u),
                    60, 54, 62, fa(0.8));
      ppx = nx; ppy = ny;
    }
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
    default: fish_whale_fall(); break;
  }
}