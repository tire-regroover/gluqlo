#include "clock_render.h"
#include "diagnostics.h"
#include "gfx_primitives.h"
#include "i18n.h"
#include "scene_core.h"
#include "backdrop.h"
#include "sky_events.h"
// Pango/Cairo/Fontconfig/GLib provide the non-Latin date fallback on desktop. Android has
// none of them in the NDK, so the Java framework fills both halves of that job through JNI:
// java.text.DateFormatSymbols supplies the localized names that bionic's strftime cannot
// (setlocale(LC_TIME, "") always yields "C"), and android.graphics Paint/Canvas supply the
// system-font glyph fallback that fontconfig provides here. See src/date_android.cpp and
// dev/android/README.md.
#ifndef __ANDROID__
#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>
#include <glib.h>
#else
#include "date_android.h"
#endif
#include <ctype.h>
#ifndef _WIN32
#include <langinfo.h>
#include <strings.h>
#include <unistd.h>
#else
#include <io.h>
#define strcasecmp _stricmp
#endif
#include <limits.h>
#include <locale.h>
#include <time.h>

#ifndef FONT
#define FONT "gluqlo.ttf"
#endif
#ifndef DATE_FONT_PRIMARY_PATH
#define DATE_FONT_PRIMARY_PATH "/usr/share/gluqlo/Audiowide-Regular.ttf"
#endif
#ifndef DATE_FONT_PATH
#define DATE_FONT_PATH "ChakraPetch-Bold.ttf"
#endif

static char resolved_clock_font[1024] = "";
static char resolved_date_font[1024] = "";
#ifndef __ANDROID__
static char pango_registered_date_font[1024] = "";
#endif

static bool is_readable_file(const char *path);

static int date_y = 0;
SDL_Texture *date_texture_cache = NULL;
static int date_texture_w = 0, date_texture_h = 0;
static int date_outline_pad = 0;
static int date_surface_yday = -1;
static int past_yday = -1;
static unsigned date_locale_epoch = 0;
static int burnin_x = 0, burnin_y = 0;

SDL_Rect hourBackground;
SDL_Rect minBackground;
static SDL_Rect bgrect;
static SDL_Texture *bg_texture = NULL;
static SDL_Texture *ampm_textures[2] = {NULL, NULL};
static int ampm_w[2] = {0, 0}, ampm_h[2] = {0, 0};

static SDL_Texture *digit_glyph_tex[10] = {NULL};
static int digit_glyph_w[10] = {0};
static int digit_glyph_h[10] = {0};
static int digit_glyph_min_y[10] = {0};
static float digit_glyph_opt_x[10] = {0};
static float digit_glyph_left_edge[10] = {0};
static float digit_glyph_right_edge[10] = {0};
static int digit_ref_surf_h = 0;
static float digit_ref_cap_mid = 0.0f;
#define DIGIT_PROFILE_BINS 64
static float digit_left_profile[10][DIGIT_PROFILE_BINS];
static float digit_right_profile[10][DIGIT_PROFILE_BINS];
static bool digit_profile_valid[10] = {false};
static int digit_pair_gap_cache[10][10];
static int digit_pair_gap_nom = -1;

static SDL_Texture *card_cache_tex[2] = {NULL, NULL};
static char card_cache_digits[2][3] = {"", ""};
static SDL_Texture *flip_card_tex = NULL;

// Smooth orientation/resize transition: the last composed frame is copied into
// a texture just before present, and after a resize it is letterboxed at its
// old aspect while the relaid-out scene shows through as it fades out. Without
// this, a device rotation snaps instantly to the new layout. The copy is armed
// only while the window is visible, so the steady-state clock pays one readback
// per frame only when a rotation could actually be seen coming.
static SDL_Texture *orientation_tex = NULL;
static int orientation_tex_w = 0, orientation_tex_h = 0;
static Uint64 orientation_start = 0;
static bool orientation_capture_armed = false;
static bool orientation_visible = false;
static bool orientation_logged_readback = false;
static bool orientation_suspended = false;
#define ORIENTATION_FADE_MS 300

void orientation_transition_arm(void) {
#ifdef __ANDROID__
  // Rotation only happens on Android; desktop resizes keep the instant switch
  // and pay no readback cost. While the window is visible every frame keeps a
  // fresh snapshot, so a rotation at any moment can fade from what was on
  // screen. One glReadPixels per frame is the price; at the clock's 10 fps it
  // is a few milliseconds, and the fade itself runs at 60 fps only briefly.
  orientation_visible = true;
  if (!orientation_suspended) orientation_capture_armed = true;
#else
  // Desktop: no continuous capture (a manual window resize would pay readback
  // on every idle frame). The transition still works if a snapshot exists.
  if (!orientation_suspended) orientation_capture_armed = true;
#endif
}

void orientation_transition_suspend(void) {
  // The menu is open: 60 fps drags/flings must not each pay a full-screen
  // glReadPixels + texture upload (a synchronous GPU stall, tens of ms on
  // mobile GLES). Drop the snapshot; a rotation while the menu is up switches
  // instantly, which is fine — the menu covers the scene anyway.
  orientation_suspended = true;
  orientation_capture_armed = false;
  orientation_transition_end();
}

void orientation_transition_resume(void) {
  orientation_suspended = false;
  // Re-arm exactly like a show/expose: the next drawn frame captures a fresh
  // snapshot (Android then keeps capturing every visible frame).
  orientation_transition_arm();
}

void orientation_transition_pause(void) {
  // Window hidden/minimized: stop capturing; the stale snapshot is dropped so
  // the next visible frame arms a fresh one.
  orientation_visible = false;
  orientation_capture_armed = false;
  orientation_transition_end();
}

// Runs at the end of render_clock(), before SDL_RenderPresent(): the backbuffer
// still holds the fully composed frame here, the one moment a readback is
// guaranteed to see the right pixels on every driver (after present the
// backbuffer is undefined).
static void orientation_capture_frame(void) {
  if (!orientation_capture_armed || !renderer) return;
  orientation_capture_armed = false;
  SDL_Surface *shot = SDL_RenderReadPixels(renderer, NULL);
  if (!shot) {
    if (!orientation_logged_readback) {
      diagnostic_warning("Orientation transition: frame readback unavailable (%s); "
                         "rotation will switch instantly.\n", SDL_GetError());
      orientation_logged_readback = true;
    }
    return;
  }
  SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, shot);
  if (tex) {
    if (orientation_tex) SDL_DestroyTexture(orientation_tex);
    orientation_tex = tex;
    orientation_tex_w = shot->w;
    orientation_tex_h = shot->h;
    SDL_SetTextureBlendMode(orientation_tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(orientation_tex, SDL_SCALEMODE_LINEAR);
  }
  SDL_DestroySurface(shot);
#ifdef __ANDROID__
  if (orientation_visible && !orientation_suspended) orientation_capture_armed = true;
#endif
}

void orientation_transition_begin(void) {
  if (!orientation_tex) return;  // no snapshot: fall back to the instant switch
  orientation_start = SDL_GetTicks();
}

bool orientation_transition_active(void) {
  // orientation_start is 0 until begin() runs; a snapshot alone is not a fade.
  return orientation_tex != NULL && orientation_start != 0 &&
         SDL_GetTicks() - orientation_start < ORIENTATION_FADE_MS;
}

void orientation_transition_end(void) {
  if (orientation_tex) SDL_DestroyTexture(orientation_tex);
  orientation_tex = NULL;
  orientation_tex_w = orientation_tex_h = 0;
  orientation_start = 0;
}

// Draw the crossfade after the new frame is composed. The old frame is scaled
// to fit (letterbox) inside the new output, so the picture never stretches; it
// fades out over the new layout with a smoothstep curve.
static void render_orientation_transition(void) {
  Uint64 elapsed = SDL_GetTicks() - orientation_start;
  if (elapsed >= ORIENTATION_FADE_MS) {
    orientation_transition_end();
    return;
  }
  float t = (float)elapsed / (float)ORIENTATION_FADE_MS;
  float eased = t * t * (3.0f - 2.0f * t);  // smoothstep
  int out_w = screen->w, out_h = screen->h;
  float scale = (float)out_w / orientation_tex_w;
  if ((float)out_h / orientation_tex_h < scale) scale = (float)out_h / orientation_tex_h;
  SDL_FRect dst = {0, 0, orientation_tex_w * scale, orientation_tex_h * scale};
  dst.x = (out_w - dst.w) * 0.5f;
  dst.y = (out_h - dst.h) * 0.5f;
  SDL_SetRenderClipRect(renderer, NULL);
  SDL_SetTextureAlphaMod(orientation_tex, (Uint8)(255 * (1.0f - eased)));
  SDL_RenderTexture(renderer, orientation_tex, NULL, &dst);
}

// draw rounded box onto an SDL_Surface (used once at startup for the card
// texture) see
// http://lists.libsdl.org/pipermail/sdl-libsdl.org/2006-December/058868.html
void fill_rounded_box_b(SDL_Surface *dst, SDL_Rect *coords, int r, SDL_Color color, Uint8 alpha) {
  const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(dst->format);
  Uint32 pixcolor = SDL_MapRGBA(fmt, NULL, color.r, color.g, color.b, alpha);

  int i, j;
  int rpsqrt2 = (int)(r / sqrt(2));
  int yd = dst->pitch / fmt->bytes_per_pixel;
  int w = coords->w / 2 - 1;
  int h = coords->h / 2 - 1;
  int xo = coords->x + w;
  int yo = coords->y + h;

  w -= r;
  h -= r;

  if (w <= 0 || h <= 0) return;

  SDL_LockSurface(dst);
  Uint32 *pixels = (Uint32 *)(dst->pixels);

  int sy = (yo - h) * yd;
  int ey = (yo + h) * yd;
  int sx = xo - w;
  int ex = xo + w;

  for (i = sy; i <= ey; i += yd)
    for (j = sx - r; j <= ex + r; j++) pixels[i + j] = pixcolor;

  int d = -r;
  int x2m1 = -1;
  int y = r;

  for (int x = 0; x <= rpsqrt2; x++) {
    x2m1 += 2;
    d += x2m1;
    if (d >= 0) {
      y--;
      d -= y * 2;
    }

    for (i = sx - x; i <= ex + x; i++) {
      pixels[sy - y * yd + i] = pixcolor;
    }

    for (i = sx - y; i <= ex + y; i++) {
      pixels[sy - x * yd + i] = pixcolor;
    }

    for (i = sx - y; i <= ex + y; i++) {
      pixels[ey + x * yd + i] = pixcolor;
    }

    for (i = sx - x; i <= ex + x; i++) {
      pixels[ey + y * yd + i] = pixcolor;
    }
  }

  SDL_UnlockSurface(dst);
}


void render_ampm(RenderTarget *surface, SDL_Rect *rect, int pm) {
  int idx = pm ? 1 : 0;
  if (!ampm_textures[idx]) {
    char mode[3];
    snprintf(mode, 3, "%cM", pm ? 'P' : 'A');
    SDL_Surface *ampm = TTF_RenderText_Blended(font_mode, mode, 0, FONT_COLOR);
    if (!ampm) return;
    ampm_w[idx] = ampm->w;
    ampm_h[idx] = ampm->h;
    ampm_textures[idx] = SDL_CreateTextureFromSurface(surface->renderer, ampm);
    SDL_DestroySurface(ampm);
    if (!ampm_textures[idx]) return;
  }
  int offset = (int)(rect->h * 0.127);
  SDL_FRect dst = {(float)(rect->x + rect->h * 0.07),
                   (float)(rect->y + (pm ? rect->h - offset - ampm_h[idx] : offset)),
                   (float)ampm_w[idx], (float)ampm_h[idx]};
  SDL_RenderTexture(surface->renderer, ampm_textures[idx], NULL, &dst);
}


static SDL_Texture *get_digit_glyph_texture(char ch, int *w, int *h, int *min_y_out) {
  if (ch < '0' || ch > '9') return NULL;
  int idx = ch - '0';
  // Ensure digit '0' is measured first so all digits share one cap-box reference height.
  if (idx != 0 && !digit_glyph_tex[0]) {
    int dummy_w, dummy_h;
    get_digit_glyph_texture('0', &dummy_w, &dummy_h, NULL);
  }
  if (!digit_glyph_tex[idx]) {
    SDL_Surface *surf = TTF_RenderGlyph_Blended(font_time, (Uint32)ch, FONT_COLOR);
    if (!surf) {
      diagnostic_error("Unable to render clock digit '%c': %s\n", ch, SDL_GetError());
      return NULL;
    }
    if (digit_ref_surf_h <= 0) {
      int fh = TTF_GetFontHeight(font_time);
      digit_ref_surf_h = surf->h > fh ? surf->h : fh;
      if (digit_ref_surf_h < 1) digit_ref_surf_h = 1;
    }
    int min_x = surf->w, max_x = -1;
    int min_y = surf->h, max_y = -1;
    const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(surf->format);
    if (fmt && SDL_LockSurface(surf)) {
      for (int y = 0; y < surf->h; y++) {
        const Uint8 *row = (const Uint8 *)surf->pixels + y * surf->pitch;
        for (int x = 0; x < surf->w; x++) {
          Uint32 px;
          memcpy(&px, row + x * fmt->bytes_per_pixel, fmt->bytes_per_pixel);
          Uint8 r, g, b, a;
          SDL_GetRGBA(px, fmt, NULL, &r, &g, &b, &a);
          if (a > 0) {
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
            if (y < min_y) min_y = y;
            if (y > max_y) max_y = y;
          }
        }
      }
      SDL_UnlockSurface(surf);
    }
    if (max_x >= min_x && max_y >= min_y) {
      int crop_w = max_x - min_x + 1;
      int crop_h = max_y - min_y + 1;
      if (idx == 0 || digit_ref_cap_mid <= 0.0f) {
        digit_ref_cap_mid = 0.5f * (float)(min_y + max_y + 1);
      }

      // Measure optical center of mass, capped outer edge profiles (protrusion
      // perception), and shared-height 2D contour profiles for pair kerning.
      double sum_a = 0.0, sum_ax = 0.0;
      double left_void_sum = 0.0, right_void_sum = 0.0;
      double left_edge_sum = 0.0, right_edge_sum = 0.0;
      double edge_cap = crop_w * 0.22;
      for (int b = 0; b < DIGIT_PROFILE_BINS; b++) {
        digit_left_profile[idx][b] = -1.0f;
        digit_right_profile[idx][b] = -1.0f;
      }
      if (fmt && SDL_LockSurface(surf)) {
        for (int y = 0; y < crop_h; y++) {
          const Uint8 *row = (const Uint8 *)surf->pixels + (y + min_y) * surf->pitch;
          int lx = crop_w, rx = -1;
          for (int x = 0; x < crop_w; x++) {
            Uint32 px;
            memcpy(&px, row + (x + min_x) * fmt->bytes_per_pixel, fmt->bytes_per_pixel);
            Uint8 r, g, b, a;
            SDL_GetRGBA(px, fmt, NULL, &r, &g, &b, &a);
            if (a >= 96) {
              if (lx == crop_w) lx = x;
              rx = x;
            }
            if (a > 0) {
              sum_a += a;
              sum_ax += a * (x + 0.5);
            }
          }
          if (lx < crop_w && rx >= 0) {
            float l_dist = (float)lx;
            float r_dist = (float)(crop_w - 1 - rx);
            left_void_sum += l_dist;
            right_void_sum += r_dist;
            left_edge_sum += (l_dist < edge_cap ? l_dist : edge_cap);
            right_edge_sum += (r_dist < edge_cap ? r_dist : edge_cap);
            int bin = ((y + min_y) * DIGIT_PROFILE_BINS) / digit_ref_surf_h;
            if (bin < 0) bin = 0;
            if (bin >= DIGIT_PROFILE_BINS) bin = DIGIT_PROFILE_BINS - 1;
            if (digit_left_profile[idx][bin] < 0.0f || l_dist < digit_left_profile[idx][bin])
              digit_left_profile[idx][bin] = l_dist;
            if (digit_right_profile[idx][bin] < 0.0f || r_dist < digit_right_profile[idx][bin])
              digit_right_profile[idx][bin] = r_dist;
          }
        }
        SDL_UnlockSurface(surf);
      }
      float left_void = (float)(left_void_sum / crop_h);
      float right_void = (float)(right_void_sum / crop_h);
      float com_shift = sum_a > 0.0 ? (float)(crop_w * 0.5 - sum_ax / sum_a) : 0.0f;
      float sb_shift = (right_void - left_void) * 0.5f;
      digit_glyph_left_edge[idx] = (float)(left_edge_sum / crop_h);
      digit_glyph_right_edge[idx] = (float)(right_edge_sum / crop_h);
      digit_glyph_opt_x[idx] = 0.5f * com_shift + 0.5f * sb_shift;
      digit_profile_valid[idx] = true;

      SDL_Surface *cropped = SDL_CreateSurface(crop_w, crop_h, surf->format);
      if (cropped) {
        SDL_Rect src_rect = {min_x, min_y, crop_w, crop_h};
        SDL_SetSurfaceBlendMode(surf, SDL_BLENDMODE_NONE);
        SDL_BlitSurface(surf, &src_rect, cropped, NULL);
        digit_glyph_w[idx] = crop_w;
        digit_glyph_h[idx] = crop_h;
        digit_glyph_min_y[idx] = min_y;
        digit_glyph_tex[idx] = SDL_CreateTextureFromSurface(renderer, cropped);
        SDL_DestroySurface(cropped);
      } else {
        digit_glyph_w[idx] = surf->w;
        digit_glyph_h[idx] = surf->h;
        digit_glyph_min_y[idx] = 0;
        digit_glyph_tex[idx] = SDL_CreateTextureFromSurface(renderer, surf);
      }
    } else {
      digit_glyph_w[idx] = surf->w;
      digit_glyph_h[idx] = surf->h;
      digit_glyph_min_y[idx] = 0;
      digit_glyph_opt_x[idx] = 0.0f;
      digit_glyph_left_edge[idx] = 0.0f;
      digit_glyph_right_edge[idx] = 0.0f;
      digit_profile_valid[idx] = false;
      digit_glyph_tex[idx] = SDL_CreateTextureFromSurface(renderer, surf);
    }
    SDL_DestroySurface(surf);
    if (!digit_glyph_tex[idx]) return NULL;
    SDL_SetTextureBlendMode(digit_glyph_tex[idx], SDL_BLENDMODE_BLEND);
  }
  *w = digit_glyph_w[idx];
  *h = digit_glyph_h[idx];
  if (min_y_out) *min_y_out = digit_glyph_min_y[idx];
  return digit_glyph_tex[idx];
}


static double pair_optical_separation(int a, int b, double gap) {
  double bin_h = digit_ref_surf_h > 0 ? (double)digit_ref_surf_h / (double)DIGIT_PROFILE_BINS : 1.0;
  double sum = 0.0;
  int cnt = 0;
  // Symmetric 2D Euclidean contour-to-contour distance with p=-2 power mean.
  for (int i = 0; i < DIGIT_PROFILE_BINS; i++) {
    float ra = digit_right_profile[a][i];
    if (ra < 0.0f) continue;
    double best2 = 1e18;
    for (int j = 0; j < DIGIT_PROFILE_BINS; j++) {
      float lb = digit_left_profile[b][j];
      if (lb < 0.0f) continue;
      double dx = ra + gap + lb;
      double dy = (i - j) * bin_h;
      double d2 = (dx > 0.0 ? dx * dx : 0.0) + dy * dy;
      if (d2 < best2) best2 = d2;
    }
    if (best2 < 1e17) {
      if (best2 < 1.0) best2 = 1.0;
      sum += 1.0 / best2;
      cnt++;
    }
  }
  for (int j = 0; j < DIGIT_PROFILE_BINS; j++) {
    float lb = digit_left_profile[b][j];
    if (lb < 0.0f) continue;
    double best2 = 1e18;
    for (int i = 0; i < DIGIT_PROFILE_BINS; i++) {
      float ra = digit_right_profile[a][i];
      if (ra < 0.0f) continue;
      double dx = ra + gap + lb;
      double dy = (i - j) * bin_h;
      double d2 = (dx > 0.0 ? dx * dx : 0.0) + dy * dy;
      if (d2 < best2) best2 = d2;
    }
    if (best2 < 1e17) {
      if (best2 < 1.0) best2 = 1.0;
      sum += 1.0 / best2;
      cnt++;
    }
  }
  return cnt > 0 ? sqrt(cnt / sum) : gap;
}


static double pair_min_clearance_2d(int a, int b, double gap) {
  double bin_h = digit_ref_surf_h > 0 ? (double)digit_ref_surf_h / (double)DIGIT_PROFILE_BINS : 1.0;
  double best = 1e9;
  for (int i = 0; i < DIGIT_PROFILE_BINS; i++) {
    float ra = digit_right_profile[a][i];
    if (ra < 0.0f) continue;
    for (int j = 0; j < DIGIT_PROFILE_BINS; j++) {
      float lb = digit_left_profile[b][j];
      if (lb < 0.0f) continue;
      double dx = ra + gap + lb;
      double dy = (i - j) * bin_h;
      if (dx < 0.0 && fabs(dy) < bin_h * 3.0) return -1000.0;
      double d = (dx >= 0.0) ? hypot(dx, dy) : fabs(dy);
      if (d < best) best = d;
    }
  }
  return best;
}


static int get_digit_pair_gap(int a, int b, int nominal_gap) {
  if (a < 0 || a > 9 || b < 0 || b > 9) return nominal_gap;
  if (!digit_profile_valid[a] || !digit_profile_valid[b]) return nominal_gap;

  // Ensure digit '0' is loaded as the optical spacing reference ("00").
  if (!digit_profile_valid[0]) {
    int dummy_w, dummy_h;
    get_digit_glyph_texture('0', &dummy_w, &dummy_h, NULL);
  }
  if (!digit_profile_valid[0]) return nominal_gap;

  if (digit_pair_gap_nom != nominal_gap) {
    for (int i = 0; i < 10; i++)
      for (int j = 0; j < 10; j++) digit_pair_gap_cache[i][j] = INT_MIN;
    digit_pair_gap_nom = nominal_gap;
  }
  if (digit_pair_gap_cache[a][b] != INT_MIN) return digit_pair_gap_cache[a][b];

  double target = pair_optical_separation(0, 0, (double)nominal_gap);
  double min_clear_req = nominal_gap * 0.92;
  double clo = -nominal_gap * 1.5, chi = nominal_gap * 2.5;
  for (int it = 0; it < 20; it++) {
    double mid = 0.5 * (clo + chi);
    if (pair_min_clearance_2d(a, b, mid) < min_clear_req)
      clo = mid;
    else
      chi = mid;
  }
  double min_gap = chi;
  double max_tuck = -nominal_gap * 1.1;
  if (min_gap < max_tuck) min_gap = max_tuck;

  double lo = min_gap, hi = nominal_gap * 2.5;
  for (int it = 0; it < 20; it++) {
    double mid = 0.5 * (lo + hi);
    if (pair_optical_separation(a, b, mid) < target)
      lo = mid;
    else
      hi = mid;
  }
  int best = (int)lround(0.5 * (lo + hi));
  if (best < (int)ceil(min_gap)) best = (int)ceil(min_gap);
  digit_pair_gap_cache[a][b] = best;
  return best;
}


void blit_digits(RenderTarget *surface, SDL_Rect *rect, int spc, char digits[], Uint8 mod_r,
                 Uint8 mod_g, Uint8 mod_b) {
  (void)spc;
  float card_mid_y = (float)rect->y + rect->h * 0.5f;
  if (digits[1]) {
    int nom_gap = (int)lround(rect->w * 0.030);
    if (nom_gap < 2) nom_gap = 2;
    int w0 = 0, h0 = 0, min_y0 = 0, w1 = 0, h1 = 0, min_y1 = 0;
    SDL_Texture *t0 = get_digit_glyph_texture(digits[0], &w0, &h0, &min_y0);
    SDL_Texture *t1 = get_digit_glyph_texture(digits[1], &w1, &h1, &min_y1);
    if (!t0 || !t1) return;
    int d0 = digits[0] - '0';
    int d1 = digits[1] - '0';
    int gap = get_digit_pair_gap(d0, d1, nom_gap);
    int total_width = w0 + gap + w1;

    // Balance perceived outer edges (protrusion-capped) while keeping both
    // card margins comfortably bounded and symmetric when space is tight.
    float base_m = (rect->w - total_width) * 0.5f;
    float opt_shift = (digit_glyph_right_edge[d1] - digit_glyph_left_edge[d0]) * 0.45f;
    float min_margin = rect->w * 0.065f;
    float avail = base_m - min_margin;
    if (avail < 0.0f) avail = 0.0f;
    if (opt_shift > avail) opt_shift = avail;
    if (opt_shift < -avail) opt_shift = -avail;
    float x = (float)rect->x + base_m + opt_shift;

    float y0 = card_mid_y - digit_ref_cap_mid + (float)min_y0;
    float y1 = card_mid_y - digit_ref_cap_mid + (float)min_y1;
    SDL_FRect dst0 = {x, y0, (float)w0, (float)h0};
    SDL_SetTextureColorMod(t0, mod_r, mod_g, mod_b);
    SDL_RenderTexture(surface->renderer, t0, NULL, &dst0);
    SDL_FRect dst1 = {x + w0 + gap, y1, (float)w1, (float)h1};
    SDL_SetTextureColorMod(t1, mod_r, mod_g, mod_b);
    SDL_RenderTexture(surface->renderer, t1, NULL, &dst1);
  } else {
    int w0 = 0, h0 = 0, min_y0 = 0;
    SDL_Texture *t0 = get_digit_glyph_texture(digits[0], &w0, &h0, &min_y0);
    if (!t0) return;
    int d0 = digits[0] - '0';
    float opt_shift = digit_glyph_opt_x[d0];
    float y0 = card_mid_y - digit_ref_cap_mid + (float)min_y0;
    SDL_FRect dst0 = {(float)rect->x + (rect->w - w0) * 0.5f + opt_shift, y0, (float)w0,
                      (float)h0};
    SDL_SetTextureColorMod(t0, mod_r, mod_g, mod_b);
    SDL_RenderTexture(surface->renderer, t0, NULL, &dst0);
  }
}


static void draw_card_divider(RenderTarget *surface, SDL_Rect *background) {
  if (!animate) return;
  bool is_h = surface->h < surface->w;
  float div_h = (float)((int)((is_h ? surface->h : surface->w) * 0.005));
  if (div_h < 1.0f) div_h = 1.0f;
  float div_y = (float)(background->y + (background->h - (int)div_h) / 2);
  SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_NONE);
  SDL_SetRenderDrawColor(surface->renderer, 7, 9, 15, 255);
  SDL_FRect r1 = {(float)background->x, div_y, (float)background->w, div_h};
  SDL_RenderFillRect(surface->renderer, &r1);
  SDL_SetRenderDrawColor(surface->renderer, 0x3c, 0x47, 0x5d, 255);
  SDL_FRect r2 = {(float)background->x, div_y + div_h, (float)background->w, 1.0f};
  SDL_RenderFillRect(surface->renderer, &r2);
}


void render_digits(RenderTarget *surface, SDL_Rect *background, int card_idx, char digits[],
                   char prevdigits[], int maxsteps, int step) {
  bool is_h = surface->h < surface->w;
  int spc = (int)(is_h ? surface->h * .0125 : surface->w * .0125);
  SDL_FRect bg_dst = {(float)background->x, (float)background->y, (float)background->w,
                      (float)background->h};

  if (step == maxsteps - 1) {
    if (!card_cache_tex[card_idx] || strcmp(card_cache_digits[card_idx], digits) != 0) {
      if (!card_cache_tex[card_idx]) {
        card_cache_tex[card_idx] =
            SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                              background->w, background->h);
        if (card_cache_tex[card_idx])
          SDL_SetTextureBlendMode(card_cache_tex[card_idx], SDL_BLENDMODE_BLEND);
      }
      if (card_cache_tex[card_idx]) {
        SDL_Texture *prev_target = SDL_GetRenderTarget(surface->renderer);
        SDL_SetRenderTarget(surface->renderer, card_cache_tex[card_idx]);
        SDL_SetRenderDrawColor(surface->renderer, 0, 0, 0, 0);
        SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_NONE);
        SDL_RenderClear(surface->renderer);
        SDL_FRect local_rect = {0, 0, (float)background->w, (float)background->h};
        SDL_SetTextureBlendMode(bg_texture, SDL_BLENDMODE_NONE);
        SDL_RenderTexture(surface->renderer, bg_texture, NULL, &local_rect);
        SDL_SetTextureBlendMode(bg_texture, SDL_BLENDMODE_BLEND);
        SDL_Rect local_i = {0, 0, background->w, background->h};
        blit_digits(surface, &local_i, spc, digits, 255, 255, 255);
        SDL_SetRenderTarget(surface->renderer, prev_target);
        snprintf(card_cache_digits[card_idx], sizeof(card_cache_digits[card_idx]), "%s", digits);
      }
    }
    if (card_cache_tex[card_idx]) {
      SDL_RenderTexture(surface->renderer, card_cache_tex[card_idx], NULL, &bg_dst);
    } else {
      SDL_RenderTexture(surface->renderer, bg_texture, NULL, &bg_dst);
      blit_digits(surface, background, spc, digits, 255, 255, 255);
    }
    draw_card_divider(surface, background);
    return;
  }

  // Flip animation frame: draw static card background + top half of new digits
  SDL_RenderTexture(surface->renderer, bg_texture, NULL, &bg_dst);
  SDL_Rect top_clip = {background->x, background->y, background->w, background->h / 2};
  SDL_SetRenderClipRect(surface->renderer, &top_clip);
  blit_digits(surface, background, spc, digits, 255, 255, 255);
  SDL_SetRenderClipRect(surface->renderer, NULL);

  int halfsteps = maxsteps / 2;
  int upperhalf = (step + 1) <= halfsteps;
  if (upperhalf) {
    SDL_Rect bot_clip = {background->x, background->y + background->h / 2, background->w,
                         background->h - background->h / 2};
    SDL_SetRenderClipRect(surface->renderer, &bot_clip);
    blit_digits(surface, background, spc, prevdigits, 255, 255, 255);
    SDL_SetRenderClipRect(surface->renderer, NULL);
  }

  double scale, intensity;
  if (upperhalf) {
    scale = 1.0 - (1.0 * step) / (halfsteps - 1);
    intensity = 1.0 - (1.0 * step) / (halfsteps - 1);
  } else {
    scale = ((1.0 * step) - halfsteps + 1) / halfsteps;
    intensity = ((1.0 * step) - halfsteps + 1) / halfsteps;
  }
  Uint8 mod = (Uint8)(255.0 * intensity);

  // Render flipping flap onto reusable GPU target texture, then draw scaled
  // half!
  if (!flip_card_tex) {
    flip_card_tex = SDL_CreateTexture(surface->renderer, SDL_PIXELFORMAT_RGBA8888,
                                      SDL_TEXTUREACCESS_TARGET, background->w, background->h);
    if (flip_card_tex) SDL_SetTextureBlendMode(flip_card_tex, SDL_BLENDMODE_BLEND);
  }
  if (flip_card_tex) {
    SDL_Texture *prev_target = SDL_GetRenderTarget(surface->renderer);
    SDL_SetRenderTarget(surface->renderer, flip_card_tex);
    SDL_SetRenderDrawColor(surface->renderer, 0, 0, 0, 0);
    SDL_SetRenderDrawBlendMode(surface->renderer, SDL_BLENDMODE_NONE);
    SDL_RenderClear(surface->renderer);
    SDL_FRect local_rect = {0, 0, (float)background->w, (float)background->h};
    SDL_SetTextureBlendMode(bg_texture, SDL_BLENDMODE_NONE);
    SDL_RenderTexture(surface->renderer, bg_texture, NULL, &local_rect);
    SDL_SetTextureBlendMode(bg_texture, SDL_BLENDMODE_BLEND);
    SDL_Rect local_i = {0, 0, background->w, background->h};
    blit_digits(surface, &local_i, spc, upperhalf ? prevdigits : digits, mod, mod, mod);
    SDL_SetRenderTarget(surface->renderer, prev_target);

    float half_h = (float)(background->h / 2);
    SDL_FRect src_half = {0.0f, upperhalf ? 0.0f : half_h, (float)background->w, half_h};
    float scaled_h = (float)(background->h * scale);
    float dst_half_h = scaled_h * 0.5f;
    SDL_FRect dst_half = {(float)background->x,
                          (float)background->y + (upperhalf ? ((background->h - scaled_h) * 0.5f)
                                                            : (background->h * 0.5f)),
                          (float)background->w, dst_half_h};
    SDL_RenderTexture(surface->renderer, flip_card_tex, &src_half, &dst_half);
  }

  draw_card_divider(surface, background);
}


typedef struct {
  Uint32 cp;
  SDL_Surface *surf;
  int w, h;
  int adv;
  int bmin_x, bmax_x;
  int *left_edge;
  int *right_edge;
} DateGlyph;

static DateGlyph render_date_glyph(TTF_Font *font, Uint32 cp, SDL_Color color,
                                   bool is_light_weight) {
  DateGlyph g = {cp, NULL, 0, 0, 0, 0, -1, NULL, NULL};
  TTF_GetGlyphMetrics(font, cp, NULL, NULL, NULL, NULL, &g.adv);
  SDL_Surface *raw = TTF_RenderGlyph_Blended(font, cp, color);
  if (!raw) return g;

  if (is_light_weight) {
    // Thicken Book/Regular glyphs by ~1.33x relative to previous pass:
    // full 1px + 0.33px horizontal, full 1px vertical, and diagonal fill.
    int tw = raw->w + 2;
    int th = raw->h + 1;
    SDL_Surface *thick = SDL_CreateSurface(tw, th, SDL_PIXELFORMAT_ARGB8888);
    if (thick) {
      SDL_FillSurfaceRect(thick, NULL, 0);
      SDL_SetSurfaceBlendMode(raw, SDL_BLENDMODE_BLEND);
      SDL_Rect r0 = {0, 0, raw->w, raw->h};
      SDL_BlitSurface(raw, NULL, thick, &r0);

      SDL_SetSurfaceAlphaMod(raw, 255);
      SDL_Rect rx = {1, 0, raw->w, raw->h};
      SDL_BlitSurface(raw, NULL, thick, &rx);

      SDL_SetSurfaceAlphaMod(raw, 85);
      SDL_Rect rx2 = {2, 0, raw->w, raw->h};
      SDL_BlitSurface(raw, NULL, thick, &rx2);

      SDL_SetSurfaceAlphaMod(raw, 255);
      SDL_Rect ry = {0, 1, raw->w, raw->h};
      SDL_BlitSurface(raw, NULL, thick, &ry);

      SDL_SetSurfaceAlphaMod(raw, 210);
      SDL_Rect rxy = {1, 1, raw->w, raw->h};
      SDL_BlitSurface(raw, NULL, thick, &rxy);

      SDL_SetSurfaceAlphaMod(raw, 60);
      SDL_Rect rx2y = {2, 1, raw->w, raw->h};
      SDL_BlitSurface(raw, NULL, thick, &rx2y);

      SDL_DestroySurface(raw);
      g.surf = thick;
    } else {
      g.surf = raw;
    }
  } else {
    g.surf = raw;
  }

  g.w = g.surf->w;
  g.h = g.surf->h;
  g.bmin_x = g.w;
  g.bmax_x = -1;
  g.left_edge = (int *)malloc((size_t)g.h * sizeof(int));
  g.right_edge = (int *)malloc((size_t)g.h * sizeof(int));
  if (!g.left_edge || !g.right_edge) {
    free(g.left_edge);
    free(g.right_edge);
    g.left_edge = NULL;
    g.right_edge = NULL;
    return g;
  }
  for (int y = 0; y < g.h; y++) {
    g.left_edge[y] = g.w;
    g.right_edge[y] = -1;
  }

  const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(g.surf->format);
  if (fmt && SDL_LockSurface(g.surf)) {
    for (int y = 0; y < g.h; y++) {
      const Uint8 *row = (const Uint8 *)g.surf->pixels + y * g.surf->pitch;
      for (int x = 0; x < g.w; x++) {
        Uint32 px;
        memcpy(&px, row + x * fmt->bytes_per_pixel, fmt->bytes_per_pixel);
        Uint8 r, gr, b, a;
        SDL_GetRGBA(px, fmt, NULL, &r, &gr, &b, &a);
        if (a >= 96) {
          if (g.left_edge[y] == g.w) g.left_edge[y] = x;
          g.right_edge[y] = x;
          if (x < g.bmin_x) g.bmin_x = x;
          if (x > g.bmax_x) g.bmax_x = x;
        }
      }
    }
    SDL_UnlockSurface(g.surf);
  }
  return g;
}

static void free_date_glyph(DateGlyph *g) {
  if (g->surf) SDL_DestroySurface(g->surf);
  free(g->left_edge);
  free(g->right_edge);
  g->surf = NULL;
  g->left_edge = NULL;
  g->right_edge = NULL;
}

static double date_pair_optical_sep(const DateGlyph *a, const DateGlyph *b, double dx, int vpad) {
  if (!a->right_edge || !b->left_edge) return -1.0;
  int h = a->h < b->h ? a->h : b->h;
  double sum = 0.0;
  int cnt = 0;
  for (int y = 0; y < h; y++) {
    double best = 1e9;
    int lo = y - vpad < 0 ? 0 : y - vpad;
    int hi = y + vpad >= h ? h - 1 : y + vpad;
    for (int yy = lo; yy <= hi; yy++) {
      if (a->right_edge[yy] >= 0 && b->left_edge[yy] < b->w) {
        double d = (dx + b->left_edge[yy]) - a->right_edge[yy];
        if (d < best) best = d;
      }
    }
    if (best < 1e8) {
      if (best < 1.0) best = 1.0;
      sum += 1.0 / (best * best);
      cnt++;
    }
  }
  return cnt > 0 ? sqrt(cnt / sum) : -1.0;
}

static SDL_Surface *render_date_surface_with_spacing(TTF_Font *font, const char *text,
                                                   SDL_Color color) {
  if (!font || !text || !*text) return NULL;
  int font_h = TTF_GetFontHeight(font);
  if (font_h < 1) font_h = 1;
  bool is_light_weight = TTF_GetFontWeight(font) < TTF_FONT_WEIGHT_MEDIUM;

  Uint32 codepoints[128];
  int n_cp = 0;
  const char *p = text;
  size_t len = strlen(text);
  while (len > 0 && n_cp < (int)(sizeof(codepoints) / sizeof(codepoints[0]))) {
    Uint32 cp = SDL_StepUTF8(&p, &len);
    if (cp == 0) break;
    codepoints[n_cp++] = cp;
  }
  if (n_cp == 0) return NULL;

  double tracking = font_h * 0.14;
  if (tracking < 2.0) tracking = 2.0;
  int vpad = font_h / 16;
  if (vpad < 2) vpad = 2;
  double min_clear = tracking * 0.72;
  if (min_clear < 1.5) min_clear = 1.5;

  // Use "nn" at target tracking as the optical spacing reference.
  DateGlyph ref_n = render_date_glyph(font, 'n', color, is_light_weight);
  double ref_w = (ref_n.bmax_x >= ref_n.bmin_x) ? (double)(ref_n.bmax_x - ref_n.bmin_x + 1)
                                                : (double)ref_n.adv;
  double target_sep = date_pair_optical_sep(&ref_n, &ref_n, ref_w + tracking, vpad);
  if (target_sep < 1.0) target_sep = tracking;
  free_date_glyph(&ref_n);

  DateGlyph glyphs[128];
  double pos_x[128];
  for (int i = 0; i < n_cp; i++) {
    glyphs[i] = render_date_glyph(font, codepoints[i], color, is_light_weight);
    pos_x[i] = 0.0;
  }

  for (int i = 0; i < n_cp; i++) {
    if (i == 0) {
      pos_x[i] = (glyphs[i].bmax_x >= glyphs[i].bmin_x) ? -(double)glyphs[i].bmin_x : 0.0;
      continue;
    }
    const DateGlyph *prev = &glyphs[i - 1];
    const DateGlyph *curr = &glyphs[i];

    if (curr->cp == ' ') {
      double prev_right = (prev->bmax_x >= 0) ? (pos_x[i - 1] + prev->bmax_x + 1)
                                              : (pos_x[i - 1] + prev->adv);
      double word_gap = curr->adv * 0.95;
      if (word_gap < font_h * 0.28) word_gap = font_h * 0.28;
      pos_x[i] = prev_right + word_gap;
      continue;
    }
    if (prev->cp == ' ') {
      pos_x[i] = pos_x[i - 1] - ((curr->bmax_x >= curr->bmin_x) ? (double)curr->bmin_x : 0.0);
      continue;
    }

    if (curr->cp == ',' && prev->right_edge && curr->bmax_x >= curr->bmin_x) {
      // Tuck comma tightly to the lower-right contour of the preceding glyph.
      int y_start = (prev->h * 55) / 100;
      int low_max = -1;
      for (int y = y_start; y < prev->h; y++) {
        if (prev->right_edge[y] > low_max) low_max = prev->right_edge[y];
      }
      double prev_right_low = low_max >= 0 ? (double)low_max : (double)prev->bmax_x;
      double comma_gap = tracking * 0.45;
      if (comma_gap < 1.5) comma_gap = 1.5;
      pos_x[i] = pos_x[i - 1] + prev_right_low + 1.0 + comma_gap - curr->bmin_x;
      continue;
    }

    // Solve horizontal step optically against target_sep with collision guard.
    int h = prev->h < curr->h ? prev->h : curr->h;
    double min_dx = -1e9;
    if (prev->right_edge && curr->left_edge) {
      for (int y = 0; y < h; y++) {
        int lo = y - vpad < 0 ? 0 : y - vpad;
        int hi = y + vpad >= h ? h - 1 : y + vpad;
        for (int yy = lo; yy <= hi; yy++) {
          if (prev->right_edge[yy] >= 0 && curr->left_edge[yy] < curr->w) {
            double need = (double)prev->right_edge[yy] - curr->left_edge[yy] + min_clear;
            if (need > min_dx) min_dx = need;
          }
        }
      }
    }
    if (min_dx < -1e8) min_dx = prev->adv;

    double max_dx = (prev->bmax_x >= 0 && curr->bmax_x >= curr->bmin_x)
                        ? (double)(prev->bmax_x - curr->bmin_x + 1) + tracking * 1.35
                        : (double)prev->adv + tracking;
    if (max_dx < min_dx) max_dx = min_dx;

    double lo = min_dx, hi = max_dx;
    for (int it = 0; it < 16; it++) {
      double mid = 0.5 * (lo + hi);
      double sep = date_pair_optical_sep(prev, curr, mid, vpad);
      if (sep < 0.0 || sep < target_sep)
        lo = mid;
      else
        hi = mid;
    }
    pos_x[i] = pos_x[i - 1] + 0.5 * (lo + hi);
  }

  double max_right = 1.0;
  for (int i = 0; i < n_cp; i++) {
    if (glyphs[i].bmax_x >= 0) {
      double r = pos_x[i] + glyphs[i].w;
      if (r > max_right) max_right = r;
    }
  }
  int total_w = (int)ceil(max_right) + 2;
  int max_h = font_h + (is_light_weight ? 1 : 0);
  if (total_w < 1) total_w = 1;
  if (max_h < 1) max_h = 1;

  SDL_Surface *dst = SDL_CreateSurface(total_w, max_h, SDL_PIXELFORMAT_ARGB8888);
  if (dst) {
    SDL_FillSurfaceRect(dst, NULL, 0);
    for (int i = 0; i < n_cp; i++) {
      if (glyphs[i].surf && glyphs[i].cp != ' ') {
        int blit_h = glyphs[i].h > max_h ? max_h : glyphs[i].h;
        SDL_Rect src = {0, 0, glyphs[i].w, blit_h};
        SDL_Rect drect = {(int)lround(pos_x[i]), 0, glyphs[i].w, blit_h};
        SDL_SetSurfaceBlendMode(glyphs[i].surf, SDL_BLENDMODE_BLEND);
        SDL_BlitSurface(glyphs[i].surf, &src, dst, &drect);
      }
    }
  }
  for (int i = 0; i < n_cp; i++) free_date_glyph(&glyphs[i]);
  return dst;
}







// Whether the opened date font can draw every codepoint of the text. TTF_GetGlyphScript
// is not usable here (it returns the same value for Latin and CJK in this SDL_ttf), so
// coverage is tested directly.
static bool date_font_covers_text(TTF_Font *font, const char *text) {
  const char *p = text;
  size_t len = strlen(text);
  bool any = false;
  while (len > 0) {
    Uint32 cp = SDL_StepUTF8(&p, &len);
    if (cp == 0) break;
    any = true;
    if (!TTF_FontHasGlyph(font, cp)) return false;
  }
  return any;
}

#ifndef __ANDROID__
static bool register_date_font_for_pango(const char *path) {
  if (!path || !*path) return false;
  if (strcmp(path, pango_registered_date_font) == 0) return true;

  FcConfig *config = FcConfigGetCurrent();
  if (!config || !FcConfigAppFontAddFile(config, (const FcChar8 *)path) ||
      !FcConfigBuildFonts(config)) {
    diagnostic_warning("Unable to register date font with Fontconfig: %s\n", path);
    return false;
  }
  snprintf(pango_registered_date_font, sizeof(pango_registered_date_font), "%s", path);
  return true;
}

static void collect_pango_font_families(PangoLayout *layout, char *out, size_t out_size) {
  if (!out || out_size == 0) return;
  out[0] = '\0';

  char seen[16][96] = {{0}};
  int seen_count = 0;
  PangoLayoutIter *iter = pango_layout_get_iter(layout);
  if (!iter) return;
  do {
    PangoLayoutRun *run = pango_layout_iter_get_run_readonly(iter);
    if (!run || !run->item || !run->item->analysis.font) continue;
    PangoFontDescription *description = pango_font_describe(run->item->analysis.font);
    if (!description) continue;
    const char *family = pango_font_description_get_family(description);
    bool already_seen = false;
    for (int i = 0; family && i < seen_count; i++) {
      if (strcmp(seen[i], family) == 0) {
        already_seen = true;
        break;
      }
    }
    if (family && *family && !already_seen && seen_count < 16) {
      snprintf(seen[seen_count++], sizeof(seen[0]), "%s", family);
      size_t used = strlen(out);
      snprintf(out + used, out_size - used, "%s%s", used ? ", " : "", family);
    }
    pango_font_description_free(description);
  } while (pango_layout_iter_next_run(iter));
  pango_layout_iter_free(iter);
}

static void set_pango_context_language(PangoContext *context, const char *locale) {
  if (!locale || !*locale) return;
  char language[32];
  size_t used = 0;
  while (*locale && *locale != '.' && *locale != '@' && used + 1 < sizeof(language)) {
    language[used++] = *locale == '_' ? '-' : (char)tolower((unsigned char)*locale);
    locale++;
  }
  language[used] = '\0';
  if (used > 0) pango_context_set_language(context, pango_language_from_string(language));
}

static PangoLayout *create_pango_date_layout(TTF_Font *font, const char *text, int max_width,
                                              const char *language, char *used_fonts,
                                              size_t used_fonts_size) {
  const char *family = TTF_GetFontFamilyName(font);
  PangoFontMap *font_map = pango_cairo_font_map_get_default();
  PangoContext *context = font_map ? pango_font_map_create_context(font_map) : NULL;
  PangoLayout *layout = context ? pango_layout_new(context) : NULL;
  PangoFontDescription *description = pango_font_description_new();
  if (!context || !layout || !description) {
    if (description) pango_font_description_free(description);
    if (layout) g_object_unref(layout);
    if (context) g_object_unref(context);
    return NULL;
  }

  cairo_font_options_t *font_options = cairo_font_options_create();
  cairo_font_options_set_antialias(font_options, CAIRO_ANTIALIAS_GRAY);
  pango_cairo_context_set_font_options(context, font_options);
  cairo_font_options_destroy(font_options);

  pango_font_description_set_family(description, family ? family : "sans-serif");
  pango_font_description_set_weight(description, PANGO_WEIGHT_BOLD);
  pango_layout_set_font_description(layout, description);
  if (!language || !*language) language = setlocale(LC_TIME, NULL);
  set_pango_context_language(context, language);
  pango_layout_set_auto_dir(layout, TRUE);
  pango_layout_set_single_paragraph_mode(layout, TRUE);
  pango_layout_set_text(layout, text, -1);


  double size = TTF_GetFontSize(font);
  double min_size = size * 0.55;
  int width = 0, height = 0;
  bool fits = false;
  while (size >= min_size) {
    pango_font_description_set_absolute_size(description, size * PANGO_SCALE);
    pango_layout_set_font_description(layout, description);
    pango_layout_get_pixel_size(layout, &width, &height);
    if (pango_layout_get_unknown_glyphs_count(layout) != 0) break;
    if (width <= max_width) {
      fits = true;
      break;
    }
    size -= size * 0.08;
  }
  pango_font_description_free(description);

  if (!fits || width < 1 || height < 1) {
    g_object_unref(layout);
    g_object_unref(context);
    return NULL;
  }

  collect_pango_font_families(layout, used_fonts, used_fonts_size);
  g_object_unref(context);
  return layout;
}

static SDL_Surface *render_pango_layout_surface(PangoLayout *layout, SDL_Color color) {
  int width = 0, height = 0;
  pango_layout_get_pixel_size(layout, &width, &height);
  cairo_surface_t *cairo_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
  cairo_t *cairo = cairo_create(cairo_surface);
  cairo_font_options_t *font_options = cairo_font_options_create();
  cairo_font_options_set_antialias(font_options, CAIRO_ANTIALIAS_GRAY);
  cairo_set_font_options(cairo, font_options);
  cairo_font_options_destroy(font_options);
  cairo_set_source_rgba(cairo, color.r / 255.0, color.g / 255.0, color.b / 255.0,
                        color.a / 255.0);
  pango_cairo_update_layout(cairo, layout);
  pango_cairo_show_layout(cairo, layout);
  cairo_surface_flush(cairo_surface);

  SDL_Surface *surface = NULL;
  if (cairo_status(cairo) == CAIRO_STATUS_SUCCESS &&
      cairo_surface_status(cairo_surface) == CAIRO_STATUS_SUCCESS) {
    surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888);
  }
  if (surface && SDL_LockSurface(surface)) {
    const Uint8 *source = cairo_image_surface_get_data(cairo_surface);
    int source_stride = cairo_image_surface_get_stride(cairo_surface);
    const SDL_PixelFormatDetails *format = SDL_GetPixelFormatDetails(surface->format);
    for (int y = 0; y < height; y++) {
      const Uint32 *source_row = (const Uint32 *)(source + y * source_stride);
      Uint8 *destination_row = (Uint8 *)surface->pixels + y * surface->pitch;
      for (int x = 0; x < width; x++) {
        Uint32 pixel = source_row[x];
        Uint8 a = (Uint8)(pixel >> 24);
        Uint8 r = (Uint8)(pixel >> 16);
        Uint8 g = (Uint8)(pixel >> 8);
        Uint8 b = (Uint8)pixel;
        if (a > 0 && a < 255) {
          r = (Uint8)((r * 255 + a / 2) / a);
          g = (Uint8)((g * 255 + a / 2) / a);
          b = (Uint8)((b * 255 + a / 2) / a);
        }
        Uint32 mapped = SDL_MapRGBA(format, NULL, r, g, b, a);
        memcpy(destination_row + x * format->bytes_per_pixel, &mapped,
               format->bytes_per_pixel);
      }
    }
    SDL_UnlockSurface(surface);
    SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_BLEND);
  } else if (surface) {
    SDL_DestroySurface(surface);
    surface = NULL;
  }

  cairo_destroy(cairo);
  cairo_surface_destroy(cairo_surface);
  return surface;
}

static SDL_Surface *render_pango_date_surface(TTF_Font *font, const char *text, SDL_Color color,
                                               int max_width) {
  PangoLayout *layout = create_pango_date_layout(font, text, max_width, NULL, NULL, 0);
  if (!layout) return NULL;
  SDL_Surface *surface = render_pango_layout_surface(layout, color);
  g_object_unref(layout);
  return surface;
}
#endif  /* !__ANDROID__ */

static SDL_Surface *render_localized_date(TTF_Font *font, const char *text, SDL_Color color,
                                          int max_width) {
  if (date_font_covers_text(font, text)) {
    // The bundled face has every glyph: draw with SDL_ttf from the opened file, with the
    // font's own kerning. A family lookup through fontconfig can silently swap the face,
    // so this path avoids it.
    TTF_SetFontKerning(font, true);
    return TTF_RenderText_Blended(font, text, strlen(text), color);
  }
#ifndef __ANDROID__
  // The bundled face is missing glyphs (a non-Latin locale): use Pango so fontconfig can
  // fall back to a font that has them. If that fails, the caller uses the numeric date
  // rather than drawing blanks.
  return render_pango_date_surface(font, text, color, max_width);
#else
  // No fontconfig in the NDK: hand the text to the framework, where Paint's default typeface
  // walks the same kind of fallback chain (Roboto -> Noto Sans CJK -> Noto Sans Tibetan ...)
  // that Pango drives here, so no font has to be shipped or registered. NULL on any failure,
  // so the caller still draws the numeric date rather than tofu.
  return android_render_date_surface(text, color, (float)TTF_GetFontSize(font), max_width);
#endif
}

#ifndef __ANDROID__
static bool convert_locale_text_to_utf8(const char *source, const char *codeset, char *text,
                                        size_t text_size) {
  if (!source || !codeset || !*codeset || !text || text_size == 0) return false;

  GError *error = NULL;
  gsize bytes_written = 0;
  gchar *utf8 = g_convert(source, -1, "UTF-8", codeset, NULL, &bytes_written, &error);
  if (!utf8) {
    diagnostic_warning("Unable to convert date from %s to UTF-8: %s\n", codeset,
            error ? error->message : "unknown conversion error");
    if (error) g_error_free(error);
    return false;
  }
  if (bytes_written >= text_size) {
    diagnostic_warning("Converted date exceeds the available output buffer\n");
    g_free(utf8);
    return false;
  }

  memcpy(text, utf8, bytes_written + 1);
  g_free(utf8);
  return true;
}
#endif  /* !__ANDROID__ */


static bool format_localized_date(const struct tm *date, char *text, size_t text_size) {
#ifdef __ANDROID__
  // Bionic has no locale-switching libc: setlocale(LC_TIME, "") always yields "C", so
  // strftime would return English names whatever the device locale, and there is no
  // gettext-style translation in the NDK either. The names come from the framework instead,
  // composed into desktop's literal "%A, %d %B %Y" layout. java.text rather than android.icu
  // because minSdk is 21 and android.icu is API 24+; on Android java.text already delegates
  // to ICU. false on any JNI failure makes the caller draw the numeric date.
  return android_format_long_date(date, text, text_size);
#else
#ifdef _WIN32
  const char *codeset = NULL;
  g_get_charset(&codeset);
#else
  const char *codeset = nl_langinfo(CODESET);
#endif
  char locale_text[256];
  if (strftime(locale_text, sizeof(locale_text), "%A, %d %B %Y", date) == 0) return false;
  return convert_locale_text_to_utf8(locale_text, codeset, text, text_size);
#endif
}


// Dark, slightly transparent outline baked around the date glyphs so the text stays
// readable over a bright sky. It works on whatever surface the date paths produced, so it
// does not touch font loading or the script routing. The glyph area is dilated by pad,
// painted with the outline colour at strength/255 of the local alpha, then the original
// text is composited back on top.
static SDL_Surface *date_outline_surface(SDL_Surface *src, int pad, int strength) {
  if (!src || pad < 1) return src;
  SDL_Surface *flat = src;
  if (src->format != SDL_PIXELFORMAT_ARGB8888) {
    flat = SDL_ConvertSurface(src, SDL_PIXELFORMAT_ARGB8888);
    if (!flat) return src;
  }

  SDL_Surface *dst = SDL_CreateSurface(flat->w + 2 * pad, flat->h + 2 * pad,
                                       SDL_PIXELFORMAT_ARGB8888);
  if (!dst) {
    if (flat != src) SDL_DestroySurface(flat);
    return src;
  }
  SDL_FillSurfaceRect(dst, NULL, 0);

  enum { OUT_R = 6, OUT_G = 8, OUT_B = 16 };
  bool locked = SDL_LockSurface(flat) && SDL_LockSurface(dst);
  if (locked) {
    const Uint32 *sp = (const Uint32 *)flat->pixels;
    Uint32 *dp = (Uint32 *)dst->pixels;
    int spitch = flat->pitch / 4, dpitch = dst->pitch / 4;
    for (int y = 0; y < dst->h; y++) {
      for (int x = 0; x < dst->w; x++) {
        int max_a = 0;
        for (int dy = -pad; dy <= pad; dy++) {
          int sy = y - pad + dy;
          if (sy < 0 || sy >= flat->h) continue;
          const Uint32 *row = sp + (size_t)sy * spitch;
          for (int dx = -pad; dx <= pad; dx++) {
            int sx = x - pad + dx;
            if (sx < 0 || sx >= flat->w) continue;
            int a = (int)(row[sx] >> 24);
            if (a > max_a) max_a = a;
          }
        }
        if (!max_a) continue;
        int a = max_a * strength / 255;
        dp[(size_t)y * dpitch + x] =
            ((Uint32)a << 24) | ((Uint32)OUT_R << 16) | ((Uint32)OUT_G << 8) | (Uint32)OUT_B;
      }
    }
    SDL_UnlockSurface(dst);
    SDL_UnlockSurface(flat);
  }

  SDL_SetSurfaceBlendMode(flat, SDL_BLENDMODE_BLEND);
  SDL_Rect where = {pad, pad, flat->w, flat->h};
  SDL_BlitSurface(flat, NULL, dst, &where);
  if (flat != src) SDL_DestroySurface(flat);
  return dst;
}

void render_clock(int maxsteps, int step, bool ambient_frame) {
  static Uint64 last_profile_report = 0;
  char buffer[3], buffer2[3];
  struct tm _time_val;
  struct tm *_time = &_time_val;
  time_t rawtime;
  static const int offset_x[] = {-1, 0, 1, 1, 1, 0, -1, -1};
  static const int offset_y[] = {0, -1, -1, 0, 1, 1, 0, -1};
  int phase, new_burnin_x, new_burnin_y;
  Uint64 frame_start = profile_rendering ? SDL_GetTicks() : 0;
  Uint64 backdrop_elapsed = 0;

  time(&rawtime);
  if (!localtime_safe(&rawtime, _time)) {
    diagnostic_error("Unable to convert the current time to local time\n");
    return;
  }
  phase = (rawtime / 300) % 8;
  new_burnin_x = offset_x[phase] * (screen->w / 80);
  new_burnin_y = offset_y[phase] * (screen->h / 80);
  if (new_burnin_x != burnin_x || new_burnin_y != burnin_y) {
    hourBackground.x += new_burnin_x - burnin_x;
    hourBackground.y += new_burnin_y - burnin_y;
    minBackground.x += new_burnin_x - burnin_x;
    minBackground.y += new_burnin_y - burnin_y;
    burnin_x = new_burnin_x;
    burnin_y = new_burnin_y;
  }
  Uint32 now = scene_time();
  observe_effects_begin(show_effect_info);
  // Render the live backdrop every frame (including during card flips) so
  // sky, hill, weather, and battle events continue animating smoothly.
  {
    Uint64 backdrop_start = profile_rendering ? SDL_GetTicks() : 0;
    render_backdrop(screen, now);
    if (profile_rendering) backdrop_elapsed = SDL_GetTicks() - backdrop_start;
  }

  bool time_changed = _time->tm_hour != past_h || _time->tm_min != past_m;
  bool redraw = ambient_frame || !time_changed;
  int render_steps = redraw ? 20 : maxsteps;
  int render_step = redraw ? 19 : step;
  bool card_drawn[2] = {false, false};

  // draw hours
  if (show_clock) {
    int h = twentyfourh ? _time->tm_hour : (_time->tm_hour + 11) % 12 + 1;
    int prev_h = twentyfourh ? past_h : (past_h + 11) % 12 + 1;
    bool hour_static = redraw || _time->tm_hour == past_h;
    int hour_steps = hour_static ? 20 : render_steps;
    int hour_step = hour_static ? 19 : render_step;
    if (leadingzero) {
      snprintf(buffer, 3, "%02d", h);
      snprintf(buffer2, 3, "%02d", hour_static ? h : prev_h);
    } else {
      snprintf(buffer, 3, "%d", h);
      snprintf(buffer2, 3, "%d", hour_static ? h : prev_h);
    }
    render_digits(screen, &hourBackground, 0, buffer, buffer2, hour_steps, hour_step);
    if (!twentyfourh) render_ampm(screen, &hourBackground, _time->tm_hour >= 12);
    card_drawn[0] = true;
  }

  // draw minutes
  if (show_clock) {
    bool min_static = redraw || _time->tm_min == past_m;
    snprintf(buffer, 3, "%02d", _time->tm_min);
    snprintf(buffer2, 3, "%02d", min_static ? _time->tm_min : past_m);
    render_digits(screen, &minBackground, 1, buffer, buffer2, min_static ? 20 : render_steps,
                  min_static ? 19 : render_step);
    card_drawn[1] = true;
  }

  if (show_date && (_time->tm_yday != date_surface_yday ||
                    i18n_locale_epoch() != date_locale_epoch)) {
    char date[256];
    char numeric_date[64];
    SDL_Surface *new_date_surface = NULL;
    if (format_localized_date(_time, date, sizeof(date))) {
      new_date_surface =
          render_localized_date(font_date, date, DATE_COLOR, (int)(screen->w * 0.9f));
      if (!new_date_surface) {
        diagnostic_warning("Unable to render localized date with available fonts; using numeric date.\n");
      }
    }
    if (new_date_surface && new_date_surface->w > screen->w * 0.9f) {
      SDL_DestroySurface(new_date_surface);
      new_date_surface = NULL;
    }
    if (!new_date_surface) {
      snprintf(numeric_date, sizeof(numeric_date), "%04d \xC2\xB7 %02d \xC2\xB7 %02d",
               _time->tm_year + 1900, _time->tm_mon + 1, _time->tm_mday);
      new_date_surface = render_date_surface_with_spacing(font_date, numeric_date, DATE_COLOR);
    }
    if (!new_date_surface) {
      diagnostic_error("Unable to render date: %s\n", SDL_GetError());
    } else {
      int pad = font_date ? TTF_GetFontHeight(font_date) / 28 : 0;
      if (pad < 1) pad = 1;
      if (pad > 3) pad = 3;
      SDL_Surface *outlined = date_outline_surface(new_date_surface, pad, 150);
      if (outlined != new_date_surface) SDL_DestroySurface(new_date_surface);
      new_date_surface = outlined;
      date_outline_pad = pad;
      if (date_texture_cache) SDL_DestroyTexture(date_texture_cache);
      date_texture_w = new_date_surface->w;
      date_texture_h = new_date_surface->h;
      date_texture_cache = SDL_CreateTextureFromSurface(renderer, new_date_surface);
      SDL_DestroySurface(new_date_surface);
      if (date_texture_cache) {
        SDL_SetTextureBlendMode(date_texture_cache, SDL_BLENDMODE_BLEND);
        date_surface_yday = _time->tm_yday;
        date_locale_epoch = i18n_locale_epoch();
      }
    }
  }
  // The clock cards stay through a retro scene, but the date line hides during a
  // framed cinematic (kinds 2 and 3): it is a game screen and its own parchment
  // bar already carries the text the eye wants below the horizon. The open-world
  // reference kinds keep the date. However, 't' (toggle date) overrides this.
  bool retro_showing = retro_event_kind(now) >= 2;
  if (show_date && date_texture_cache && date_surface_yday == _time->tm_yday && (!retro_showing || date_user_toggled)) {
    SDL_FRect date_coords = {(float)((screen->w - date_texture_w) / 2 + burnin_x),
                             (float)(date_y + burnin_y - date_outline_pad), (float)date_texture_w,
                             (float)date_texture_h};
    SDL_RenderTexture(renderer, date_texture_cache, NULL, &date_coords);
    past_yday = _time->tm_yday;
  }

  SceneWeather weather = get_scene_weather(now);
  SDL_Rect *clock_cards[] = {&hourBackground, &minBackground};
  for (size_t card_index = 0; card_index < sizeof(clock_cards) / sizeof(clock_cards[0]);
       card_index++) {
    SDL_Rect *card = clock_cards[card_index];
    if (!card_drawn[card_index]) continue;
    SDL_SetRenderClipRect(renderer, card);
    int drops = (int)(card->w / 42.0 * weather.rain);
    for (int i = 0; i < drops; i++) {
      Uint32 seed = (Uint32)(i + card_index * 97) * 2246822519u + 3266489917u;
      int drop_x = card->x + seed % card->w;
      int length = 4 + (seed >> 24) % 7;
      int speed = 7 + (seed >> 12) % 7;
      int drop_y = card->y + (int)((seed + now * speed / 90) % card->h);
      Uint8 alpha = (Uint8)(24 + (seed >> 18) % 30);
      thickLineRGBA(screen, drop_x, drop_y, drop_x - 1, drop_y - length, 1, 151, 174, 211, alpha);
    }
    int flakes = (int)(card->w / 50.0 * weather.snow);
    for (int i = 0; i < flakes; i++) {
      Uint32 seed = (Uint32)(i + card_index * 61) * 1664525u + 1013904223u;
      int flake_x = card->x + seed % card->w;
      int flake_y = card->y + (int)((seed + now * (2 + (seed >> 16) % 4) / 80) % card->h);
      pixelRGBA(screen, flake_x, flake_y, 208, 221, 236, 110);
    }
  }
  SDL_SetRenderClipRect(renderer, NULL);
  int scene_scale = screen->h < screen->w ? screen->h : screen->w;
  render_foreground_event(screen, now, scene_scale);
  render_rare_screen_fade(screen, now);

  render_application_overlay();
  // Orientation crossfade: the old frame fades out over the newly laid-out
  // scene. While it runs, keep snapshotting the composited result so a second
  // rotation mid-fade starts from what is actually on screen.
  if (orientation_transition_active()) {
    render_orientation_transition();
    orientation_transition_arm();
  }
  orientation_capture_frame();
  // present frame
  SDL_RenderPresent(renderer);
  if (profile_rendering) {
    Uint64 frame_elapsed = SDL_GetTicks() - frame_start;
    if (frame_elapsed >= 50 && frame_start - last_profile_report >= 1000) {
      diagnostic_warning("Gluqlo slow frame: %llu ms (backdrop: %llu ms)\n",
              (unsigned long long)frame_elapsed, (unsigned long long)backdrop_elapsed);
      last_profile_report = frame_start;
    }
  }

  if (render_step == render_steps - 1) {
    past_h = _time->tm_hour;
    past_m = _time->tm_min;
  }
}


void render_animation() {
  if (!animate || !show_clock) {
    render_clock(20, 19, false);
    return;
  }

  const int DURATION = 260;
  const int FRAME_COUNT = 20;
  Uint64 start_tick = SDL_GetTicks();
  for (int frame = 0; frame < FRAME_COUNT; frame++) {
    render_clock(FRAME_COUNT, frame, false);
    Uint64 elapsed = SDL_GetTicks() - start_tick;
    Uint64 next_frame = (Uint64)DURATION * (frame + 1) / FRAME_COUNT;
    if (elapsed < next_frame) SDL_Delay((Uint32)(next_frame - elapsed));
  }
}


void destroy_clock_caches(void) {
  for (int i = 0; i < 10; i++) {
    if (digit_glyph_tex[i]) {
      SDL_DestroyTexture(digit_glyph_tex[i]);
      digit_glyph_tex[i] = NULL;
    }
    digit_glyph_min_y[i] = 0;
    digit_glyph_opt_x[i] = 0.0f;
    digit_glyph_left_edge[i] = 0.0f;
    digit_glyph_right_edge[i] = 0.0f;
    digit_profile_valid[i] = false;
  }
  digit_ref_surf_h = 0;
  digit_ref_cap_mid = 0.0f;
  digit_pair_gap_nom = -1;
  for (int i = 0; i < 2; i++) {
    if (card_cache_tex[i]) {
      SDL_DestroyTexture(card_cache_tex[i]);
      card_cache_tex[i] = NULL;
    }
    card_cache_digits[i][0] = '\0';
    if (ampm_textures[i]) {
      SDL_DestroyTexture(ampm_textures[i]);
      ampm_textures[i] = NULL;
    }
  }
  if (flip_card_tex) {
    SDL_DestroyTexture(flip_card_tex);
    flip_card_tex = NULL;
  }
  if (bg_texture) {
    SDL_DestroyTexture(bg_texture);
    bg_texture = NULL;
  }
}


static bool is_readable_file(const char *path) {
  if (!path || path[0] == '\0') return false;
#if defined(__ANDROID__)
  // Bundled assets live inside the APK, where POSIX access() cannot see them. SDL routes
  // relative paths to internal storage and then to the asset system, so probe the same
  // way: access() first (a real file on disk), then SDL_GetPathInfo() on the path as SDL
  // would resolve it.
  if (access(path, R_OK) == 0) return true;
  if (path[0] == '/') return false;  // absolute path outside the APK: access only
  return SDL_GetPathInfo(path, NULL);
#elif defined(_WIN32)
  return _access(path, 4) == 0;
#else
  return access(path, R_OK) == 0;
#endif
}


#ifndef __ANDROID__
static bool find_font_via_fontconfig(const char *pattern_str, const char *required_family,
                                     char *out, size_t out_size) {
  if (!FcInit()) return false;
  FcPattern *pat = FcNameParse((const FcChar8 *)pattern_str);
  if (!pat) return false;
  FcConfigSubstitute(NULL, pat, FcMatchPattern);
  FcDefaultSubstitute(pat);
  FcResult result;
  FcPattern *match = FcFontMatch(NULL, pat, &result);
  FcPatternDestroy(pat);
  if (!match) return false;

  bool family_ok = (required_family == NULL);
  if (!family_ok) {
    FcChar8 *matched_family = NULL;
    for (int i = 0; FcPatternGetString(match, FC_FAMILY, i, &matched_family) == FcResultMatch;
         i++) {
      if (matched_family && strcasecmp((const char *)matched_family, required_family) == 0) {
        family_ok = true;
        break;
      }
    }
  }

  FcChar8 *file = NULL;
  bool found = false;
  if (family_ok && FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch && file) {
    const char *path = (const char *)file;
    if (is_readable_file(path)) {
      snprintf(out, out_size, "%s", path);
      found = true;
    }
  }
  FcPatternDestroy(match);
  return found;
}
#endif  /* !__ANDROID__ */


static bool font_supports_date_text(const char *path) {
  TTF_Font *probe = TTF_OpenFont(path, 16.0f);
  if (!probe) return false;
  static const char *required = "0123456789 \xC2\xB7";
  bool ok = true;
  const char *p = required;
  size_t len = strlen(required);
  while (len > 0) {
    Uint32 cp = SDL_StepUTF8(&p, &len);
    if (cp == 0 || !TTF_FontHasGlyph(probe, cp)) {
      ok = false;
      break;
    }
  }
  TTF_CloseFont(probe);
  return ok;
}


static bool font_supports_clock_text(const char *path) {
  TTF_Font *probe = TTF_OpenFont(path, 16.0f);
  if (!probe) return false;
  static const char *required = "0123456789AMP";
  bool ok = true;
  for (const char *p = required; *p; p++) {
    if (!TTF_FontHasGlyph(probe, (Uint32)(unsigned char)*p)) {
      ok = false;
      break;
    }
  }
  TTF_CloseFont(probe);
  return ok;
}


static const char *resolve_date_font_path(void) {
  if (resolved_date_font[0] != '\0' && is_readable_file(resolved_date_font)) {
    return resolved_date_font;
  }

  const char *env_date_font = getenv("GLUQLO_DATE_FONT");
  if (is_readable_file(env_date_font) && font_supports_date_text(env_date_font)) {
    snprintf(resolved_date_font, sizeof(resolved_date_font), "%s", env_date_font);
    return resolved_date_font;
  }

  const char *base_path = SDL_GetBasePath();
  char local_date_font[1024] = "";
  char local_asset_date_font[1024] = "";
  char local_petch[1024] = "";
  char local_asset_petch[1024] = "";
  if (base_path) {
    snprintf(local_date_font, sizeof(local_date_font), "%sAudiowide-Regular.ttf", base_path);
    snprintf(local_asset_date_font, sizeof(local_asset_date_font),
             "%sassets/Audiowide-Regular.ttf", base_path);
    snprintf(local_petch, sizeof(local_petch), "%sChakraPetch-Bold.ttf", base_path);
    snprintf(local_asset_petch, sizeof(local_asset_petch), "%sassets/ChakraPetch-Bold.ttf", base_path);
  }
  // Audiowide is the date font. Chakra Petch is the fallback if Audiowide cannot be found.
  const char *bundled_fonts[] = {
      local_asset_date_font[0] ? local_asset_date_font : NULL,
      local_date_font[0] ? local_date_font : NULL,
      "./assets/Audiowide-Regular.ttf",
      "./Audiowide-Regular.ttf",
      DATE_FONT_PRIMARY_PATH,
      local_asset_petch[0] ? local_asset_petch : NULL,
      local_petch[0] ? local_petch : NULL,
      "./assets/ChakraPetch-Bold.ttf",
      "./ChakraPetch-Bold.ttf",
      DATE_FONT_PATH,
  };
  for (size_t i = 0; i < sizeof(bundled_fonts) / sizeof(bundled_fonts[0]); i++) {
    if (is_readable_file(bundled_fonts[i]) && font_supports_date_text(bundled_fonts[i])) {
      snprintf(resolved_date_font, sizeof(resolved_date_font), "%s", bundled_fonts[i]);
      return resolved_date_font;
    }
  }

#ifndef __ANDROID__
  // Fall back to installed bold sans-serif fonts if the bundled date font is unavailable.
  static const struct {
    const char *family;
    const char *pattern;
  } preferred_fonts[] = {
      {"DejaVu Sans", "DejaVu Sans:weight=bold:lang=en"},
      {"DejaVu Sans", "DejaVu Sans:style=Bold"},
      {"Liberation Sans", "Liberation Sans:weight=bold:lang=en"},
      {"Noto Sans", "Noto Sans:weight=bold:lang=en"},
  };
  for (size_t i = 0; i < sizeof(preferred_fonts) / sizeof(preferred_fonts[0]); i++) {
    char candidate[1024];
    if (find_font_via_fontconfig(preferred_fonts[i].pattern, preferred_fonts[i].family, candidate,
                                 sizeof(candidate)) &&
        font_supports_date_text(candidate)) {
      snprintf(resolved_date_font, sizeof(resolved_date_font), "%s", candidate);
      return resolved_date_font;
    }
  }

  static const char *fc_fallbacks[] = {
      "sans:weight=bold:lang=en", "sans-serif:weight=bold",
      "sans:lang=en",             "sans-serif",
      "DejaVu Sans"};
  for (size_t i = 0; i < sizeof(fc_fallbacks) / sizeof(fc_fallbacks[0]); i++) {
    char candidate[1024];
    if (find_font_via_fontconfig(fc_fallbacks[i], NULL, candidate, sizeof(candidate)) &&
        font_supports_date_text(candidate)) {
      snprintf(resolved_date_font, sizeof(resolved_date_font), "%s", candidate);
      return resolved_date_font;
    }
  }
#endif
  return NULL;
}


static const char *resolve_clock_font_path(void) {
  if (resolved_clock_font[0] != '\0' && is_readable_file(resolved_clock_font)) {
    return resolved_clock_font;
  }

  const char *env_font = getenv("GLUQLO_FONT");
  if (is_readable_file(env_font) && font_supports_clock_text(env_font)) {
    snprintf(resolved_clock_font, sizeof(resolved_clock_font), "%s", env_font);
    return resolved_clock_font;
  }

  const char *base_path = SDL_GetBasePath();
  char local_font[1024] = "";
  char local_asset_font[1024] = "";
  if (base_path) {
    snprintf(local_font, sizeof(local_font), "%sgluqlo.ttf", base_path);
    snprintf(local_asset_font, sizeof(local_asset_font), "%sassets/gluqlo.ttf", base_path);
  }

  const char *clock_font_paths[] = {
      FONT,
      local_font[0] ? local_font : NULL,
      local_asset_font[0] ? local_asset_font : NULL,
      "./gluqlo.ttf",
      "./assets/gluqlo.ttf",
  };
  for (size_t i = 0; i < sizeof(clock_font_paths) / sizeof(clock_font_paths[0]); i++) {
    if (is_readable_file(clock_font_paths[i]) && font_supports_clock_text(clock_font_paths[i])) {
      snprintf(resolved_clock_font, sizeof(resolved_clock_font), "%s", clock_font_paths[i]);
      return resolved_clock_font;
    }
  }

#ifndef __ANDROID__
  char fc_gluqlo[1024];
  if (find_font_via_fontconfig("Gluqlo", "Gluqlo", fc_gluqlo, sizeof(fc_gluqlo)) &&
      font_supports_clock_text(fc_gluqlo)) {
    snprintf(resolved_clock_font, sizeof(resolved_clock_font), "%s", fc_gluqlo);
    return resolved_clock_font;
  }
#endif

  // Fallback to the resolved date font if gluqlo.ttf is not installed anywhere.
  const char *fallback = resolve_date_font_path();
  if (fallback && font_supports_clock_text(fallback)) {
    snprintf(resolved_clock_font, sizeof(resolved_clock_font), "%s", fallback);
    return resolved_clock_font;
  }
  return NULL;
}


void layout_clock(double display_scale_factor) {
  int out_w = width, out_h = height;
  SDL_GetCurrentRenderOutputSize(renderer, &out_w, &out_h);
  if (out_w < 1) out_w = 1;
  if (out_h < 1) out_h = 1;
  screen->w = out_w;
  screen->h = out_h;

  int scaled_w = (int)(out_w * display_scale_factor);
  int scaled_h = (int)(out_h * display_scale_factor);
  bool is_horizontal = scaled_w > scaled_h;

  if (font_time) TTF_CloseFont(font_time);
  if (font_mode) TTF_CloseFont(font_mode);
  if (font_date) TTF_CloseFont(font_date);
  const char *clock_font_path = resolve_clock_font_path();
  const char *date_font_path = resolve_date_font_path();
  float date_font_size = (float)((is_horizontal ? scaled_h : scaled_w) / 13.0);
  font_date = date_font_path ? TTF_OpenFont(date_font_path, date_font_size) : NULL;
#ifndef __ANDROID__
  if (date_font_path) register_date_font_for_pango(date_font_path);
#endif
  if (!font_date) {
    diagnostic_error("TTF_OpenFont (date font): %s\n",
            date_font_path ? SDL_GetError() : "no suitable date font found");
    exit(1);
  }

  int rectsize, spacing, radius;
  int date_h = TTF_GetFontHeight(font_date);
  int date_gap = date_h / 2;

  if (is_horizontal) {
    rectsize = (int)(scaled_h * 0.6);
    spacing = (int)(scaled_w * .031);
    radius = (int)(rectsize * .0952);
  } else {
    spacing = (int)(scaled_h * .031);
    int max_rectsize = (scaled_h - date_h - date_gap * 2 - spacing) / 2;
    rectsize = scaled_w * 0.6 < max_rectsize ? (int)(scaled_w * 0.6) : max_rectsize;
    radius = (int)(rectsize * .0952);
  }
  if (rectsize < 4) rectsize = 4;

  // Size clock digits relative to the actual card size so even the widest
  // pair ("44") keeps generous, balanced margins in both landscape & portrait.
  font_time = clock_font_path ? TTF_OpenFont(clock_font_path, (float)(rectsize / 1.06)) : NULL;
  font_mode = clock_font_path ? TTF_OpenFont(clock_font_path, (float)(rectsize / 9.9)) : NULL;
  if (!font_time || !font_mode) {
    diagnostic_error("TTF_OpenFont (clock font): %s\n",
            clock_font_path ? SDL_GetError() : "no suitable clock font found");
    exit(1);
  }

  destroy_clock_caches();
  if (date_texture_cache) {
    SDL_DestroyTexture(date_texture_cache);
    date_texture_cache = NULL;
  }
  date_surface_yday = -1;
  past_yday = -1;
  burnin_x = 0;
  burnin_y = 0;

  int jitter_width = 1, jitter_height = 1;
  if (display_scale_factor != 1.0) {
    jitter_width = (int)((out_w - scaled_w) * 0.5);
    jitter_height = (int)((out_h - scaled_h) * 0.5);
  }

  hourBackground.w = rectsize;
  hourBackground.h = rectsize;
  minBackground.w = rectsize;
  minBackground.h = rectsize;

  if (is_horizontal) {
    hourBackground.x = (int)(0.5 * (scaled_w - (2 * rectsize) - spacing) + jitter_width);
    hourBackground.y = (scaled_h - rectsize - date_gap - date_h) / 2 + jitter_height;
    minBackground.x = hourBackground.x + rectsize + spacing;
    minBackground.y = hourBackground.y;
    date_y = hourBackground.y + rectsize + date_gap;
  } else {
    hourBackground.y =
        (scaled_h - (2 * rectsize) - spacing - date_gap - date_h) / 2 + jitter_height;
    hourBackground.x = (scaled_w - rectsize) / 2 + jitter_width;
    minBackground.y = hourBackground.y + rectsize + spacing;
    minBackground.x = hourBackground.x;
    date_y = minBackground.y + rectsize + date_gap;
  }

  bgrect.x = 0;
  bgrect.y = 0;
  bgrect.w = rectsize;
  bgrect.h = rectsize;
  SDL_Surface *bg_surf = SDL_CreateSurface(rectsize, rectsize, SDL_PIXELFORMAT_RGBA8888);
  if (bg_surf) {
    fill_rounded_box_b(bg_surf, &bgrect, radius, CARD_BORDER_COLOR, 232);
    int border_width = rectsize / 120;
    if (border_width < 1) border_width = 1;
    SDL_Rect cardrect = {border_width, border_width, rectsize - 2 * border_width,
                         rectsize - 2 * border_width};
    int inner_radius = radius > border_width ? radius - border_width : 1;
    fill_rounded_box_b(bg_surf, &cardrect, inner_radius, BACKGROUND_COLOR, 190);
    bg_texture = SDL_CreateTextureFromSurface(renderer, bg_surf);
    SDL_DestroySurface(bg_surf);
    if (bg_texture) SDL_SetTextureBlendMode(bg_texture, SDL_BLENDMODE_BLEND);
  }
}
