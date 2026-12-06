#include "../../src/gluqlo.h"
#include "../../src/clock_render.h"
#include "../../src/scene_core.h"
#include <pango/pangocairo.h>
#include <stdio.h>
#include <vector>

SDL_Renderer *renderer = NULL;
RenderTarget *screen = NULL;
TTF_Font *font_time = NULL;
TTF_Font *font_mode = NULL;
TTF_Font *font_date = NULL;
const SDL_Color FONT_COLOR = {0xda, 0xda, 0xe2, 0xff};
const SDL_Color DATE_COLOR = {0xb9, 0xc6, 0xdf, 0xff};
const SDL_Color BACKGROUND_COLOR = {0x14, 0x17, 0x22, 0xff};
const SDL_Color CARD_BORDER_COLOR = {0x38, 0x3e, 0x4c, 0xff};
bool twentyfourh = false;
bool leadingzero = false;
bool animate = true;
bool profile_rendering = false;
int width = 1280;
int height = 1180;
int past_h = 1, past_m = 41;

void render_backdrop(RenderTarget *, Uint32) {}
void render_foreground_event(RenderTarget *, Uint32, int) {}
void render_rare_screen_fade(RenderTarget *, Uint32) {}
Uint32 scene_time(void) { return 0; }
SceneWeather get_scene_weather(Uint32) {
  SceneWeather weather = {};
  return weather;
}
void thickLineRGBA(RenderTarget *, int, int, int, int, int, Uint8, Uint8, Uint8, Uint8) {}
void pixelRGBA(RenderTarget *, int, int, Uint8, Uint8, Uint8, Uint8) {}

#include "../../src/clock_render.c"

struct LanguageSample {
  const char *label;
  const char *locale;
  const char *date;
};

static void draw_label(cairo_t *cr, const char *text, double x, double y, double size,
                       double r, double g, double b) {
  cairo_select_font_face(cr, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, size);
  cairo_set_source_rgb(cr, r, g, b);
  cairo_move_to(cr, x, y);
  cairo_show_text(cr, text);
}

static bool draw_sdl_surface(cairo_t *cr, SDL_Surface *surface, double x, double y) {
  if (!surface) return false;
  const SDL_PixelFormatDetails *format = SDL_GetPixelFormatDetails(surface->format);
  if (!format || !SDL_LockSurface(surface)) return false;

  std::vector<Uint32> pixels((size_t)surface->w * surface->h);
  for (int row = 0; row < surface->h; row++) {
    const Uint8 *src = (const Uint8 *)surface->pixels + row * surface->pitch;
    for (int col = 0; col < surface->w; col++) {
      Uint32 pixel = 0;
      memcpy(&pixel, src + col * format->bytes_per_pixel, format->bytes_per_pixel);
      Uint8 r, g, b, a;
      SDL_GetRGBA(pixel, format, NULL, &r, &g, &b, &a);
      Uint32 pr = (r * a + 127) / 255;
      Uint32 pg = (g * a + 127) / 255;
      Uint32 pb = (b * a + 127) / 255;
      pixels[(size_t)row * surface->w + col] = ((Uint32)a << 24) | (pr << 16) | (pg << 8) | pb;
    }
  }
  SDL_UnlockSurface(surface);

  cairo_surface_t *image = cairo_image_surface_create_for_data(
      (unsigned char *)pixels.data(), CAIRO_FORMAT_ARGB32, surface->w, surface->h,
      surface->w * (int)sizeof(Uint32));
  bool ok = cairo_surface_status(image) == CAIRO_STATUS_SUCCESS;
  if (ok) {
    cairo_set_source_surface(cr, image, x, y);
    cairo_paint(cr);
  }
  cairo_surface_destroy(image);
  return ok;
}

static bool test_c_locale_long_date(void) {
  if (!setlocale(LC_TIME, "C")) {
    fprintf(stderr, "Unable to select the C locale for the date-format check\n");
    return false;
  }

  struct tm sample = {};
  sample.tm_wday = 0;
  sample.tm_mday = 6;
  sample.tm_mon = 11;
  sample.tm_year = 126;
  char text[128];
  text[0] = '\0';
  if (!format_localized_date(&sample, text, sizeof(text)) ||
      strcmp(text, "Sunday, 06 December 2026") != 0) {
    fprintf(stderr, "C locale should produce a long English date; got: %s\n", text);
    return false;
  }
  return true;
}

static bool test_latin1_date_conversion(void) {
  const char latin1_date[] = {'d', 'i', 'm', 'a', 'n', 'c', 'h', 'e', ' ', '6', ' ', 'd',
                              (char)0xe9, 'c', 'e', 'm', 'b', 'r', 'e', ' ', '2', '0', '2',
                              '6', '\0'};
  char utf8_date[128];
  if (!convert_locale_text_to_utf8(latin1_date, "ISO-8859-1", utf8_date, sizeof(utf8_date)) ||
      strcmp(utf8_date, "dimanche 6 décembre 2026") != 0) {
    fprintf(stderr, "ISO-8859-1 date text was not converted to UTF-8 correctly\n");
    return false;
  }
  return true;
}

int main(void) {
  if (!test_c_locale_long_date() || !test_latin1_date_conversion()) return 1;
  if (!SDL_Init(0) || !TTF_Init()) {
    fprintf(stderr, "Unable to initialize SDL_ttf: %s\n", SDL_GetError());
    return 1;
  }
  if (!register_date_font_for_pango("assets/ChakraPetch-Bold.ttf")) return 1;
  font_date = TTF_OpenFont("assets/ChakraPetch-Bold.ttf", 46.0f);
  if (!font_date) {
    fprintf(stderr, "Unable to open bundled date font: %s\n", SDL_GetError());
    return 1;
  }

  static const LanguageSample samples[] = {
      {"Greek (el-GR)", "el-GR", "Κυριακή, 6 Δεκεμβρίου 2026"},
      {"Thai (th-TH)", "th-TH", "วันอาทิตย์ที่ 6 ธันวาคม 2569"},
      {"Russian (ru-RU)", "ru-RU", "воскресенье, 6 декабря 2026 г."},
      {"Japanese (ja-JP)", "ja-JP", "2026年12月6日（日曜日）"},
      {"Arabic (ar-SA)", "ar-SA", "الأحد، 6 ديسمبر 2026"},
      {"Hindi (hi-IN)", "hi-IN", "रविवार, ६ दिसम्बर २०२६"},
      {"French (fr-FR)", "fr-FR", "dimanche 6 décembre 2026"},
  };
  const int width = 1280;
  const int header_height = 150;
  const int row_height = 145;
  const int height = header_height + (int)(sizeof(samples) / sizeof(samples[0])) * row_height;
  cairo_surface_t *sheet = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
  cairo_t *cr = cairo_create(sheet);
  cairo_set_source_rgb(cr, 0.075, 0.082, 0.105);
  cairo_paint(cr);
  draw_label(cr, "Localized date font-fallback preview", 40, 56, 32, 0.88, 0.88, 0.92);
  draw_label(cr, "Primary: Chakra Petch Bold | PangoCairo shaping + Fontconfig regional fallback",
             42, 94, 18, 0.62, 0.66, 0.73);
  draw_label(cr, "Each row lists the actual font families used to render its date.", 42, 123, 16,
             0.62, 0.66, 0.73);

  bool ok = true;
  for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); i++) {
    int row_y = header_height + (int)i * row_height;
    cairo_set_source_rgba(cr, 0.24, 0.26, 0.32, 0.8);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, 40, row_y);
    cairo_line_to(cr, width - 40, row_y);
    cairo_stroke(cr);

    PangoLayout *layout =
        create_pango_date_layout(font_date, samples[i].date, width - 100, samples[i].locale,
                                 NULL, 0);
    if (!layout) {
      fprintf(stderr, "%s could not be rendered without missing glyphs\n", samples[i].label);
      ok = false;
      continue;
    }
    char used_fonts[256];
    collect_pango_font_families(layout, used_fonts, sizeof(used_fonts));
    int text_width = 0, text_height = 0;
    pango_layout_get_pixel_size(layout, &text_width, &text_height);

    draw_label(cr, samples[i].label, 42, row_y + 32, 17, 0.60, 0.64, 0.72);
    char evidence[320];
    snprintf(evidence, sizeof(evidence), "Rendered with: %s", used_fonts);
    draw_label(cr, evidence, 42, row_y + 58, 14, 0.48, 0.53, 0.62);
    SDL_Surface *rendered = render_pango_layout_surface(layout, DATE_COLOR);
    if (!rendered || !draw_sdl_surface(cr, rendered, (width - text_width) / 2.0, row_y + 72)) {
      ok = false;
    }
    if (rendered) SDL_DestroySurface(rendered);
    g_object_unref(layout);
    (void)text_height;
  }

  cairo_status_t status = cairo_surface_write_to_png(sheet, "dev/captures/date_font_languages.png");
  if (status != CAIRO_STATUS_SUCCESS) {
    fprintf(stderr, "Unable to save language preview: %s\n", cairo_status_to_string(status));
    ok = false;
  }
  cairo_destroy(cr);
  cairo_surface_destroy(sheet);
  TTF_CloseFont(font_date);
  TTF_Quit();
  SDL_Quit();
  return ok ? 0 : 1;
}
