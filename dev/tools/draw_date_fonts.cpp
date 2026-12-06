// Render a side-by-side comparison sheet of candidate date fonts below the actual clock cards.
// Saves to dev/captures/date_font_candidates.bmp (convert to PNG with python3).
#include "../../src/gluqlo.h"
#include "../../src/clock_render.h"
#include "../../src/scene_core.h"
#include <stdio.h>
#include <stdlib.h>

SDL_Renderer *renderer = NULL;
RenderTarget *screen = NULL;
TTF_Font *font_time = NULL;
TTF_Font *font_mode = NULL;
TTF_Font *font_date = NULL;
const SDL_Color FONT_COLOR = {0xda, 0xda, 0xe2, 0xff};
const SDL_Color DATE_COLOR = {0xc2, 0xc2, 0xcc, 0xff};
const SDL_Color BACKGROUND_COLOR = {0x14, 0x17, 0x22, 0xff};
const SDL_Color CARD_BORDER_COLOR = {0x38, 0x3e, 0x4c, 0xff};

bool twentyfourh = false;
bool leadingzero = false;
bool animate = true;
bool profile_rendering = false;
int width = 1024;
int height = 768;
int past_h = 1, past_m = 41;

void render_backdrop(RenderTarget *, Uint32) {}
void render_foreground_event(RenderTarget *, Uint32, int) {}
void render_rare_screen_fade(RenderTarget *, Uint32) {}
Uint32 scene_time(void) { return 0; }
SceneWeather get_scene_weather(Uint32) {
  SceneWeather w = {};
  return w;
}
void thickLineRGBA(RenderTarget *, int, int, int, int, int, Uint8, Uint8, Uint8, Uint8) {}
void pixelRGBA(RenderTarget *, int, int, Uint8, Uint8, Uint8, Uint8) {}

#include "../../src/clock_render.c"

struct Candidate {
  const char *label;
  const char *path;
};

int main(void) {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  if (!TTF_Init()) return 1;

  const Candidate cands[] = {
      {"Previous: DejaVu Sans Bold", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"},
      {"Barlow Condensed Bold", "/tmp/font_candidates/BarlowCondensed-Bold.ttf"},
      {"Barlow Condensed SemiBold", "/tmp/font_candidates/BarlowCondensed-SemiBold.ttf"},
      {"Barlow Semi Condensed Bold", "/tmp/font_candidates/BarlowSemiCondensed-Bold.ttf"},
      {"IBM Plex Sans Condensed Bold", "/tmp/font_candidates/IBMPlexSansCondensed-Bold.ttf"},
      {"IBM Plex Sans Condensed SemiBold", "/tmp/font_candidates/IBMPlexSansCondensed-SemiBold.ttf"},
      {"PT Sans Narrow Bold", "/tmp/font_candidates/PTSansNarrow-Bold.ttf"},
      {"Rajdhani SemiBold", "/tmp/font_candidates/Rajdhani-SemiBold.ttf"},
      {"Chakra Petch SemiBold", "/tmp/font_candidates/ChakraPetch-SemiBold.ttf"},
      {"New default: Chakra Petch Bold", "/tmp/font_candidates/ChakraPetch-Bold.ttf"},
      {"Oxanium SemiBold", "/tmp/font_candidates/Oxanium-SemiBold.ttf"},
      {"Share Tech Regular", "/tmp/font_candidates/ShareTech-Regular.ttf"},
      {"Saira Semi Condensed Bold", "/tmp/font_candidates/SairaSemiCondensed-Bold.ttf"},
      {"Space Grotesk SemiBold", "/tmp/font_candidates/SpaceGrotesk-SemiBold.ttf"},
  };
  const int N = (int)(sizeof(cands) / sizeof(cands[0]));

  // Top section: landscape clock cards (1024x490) + N rows of date comparisons
  int W = 1024;
  int clock_h = 490;
  int row_h = 92;
  int H = clock_h + N * row_h + 24;
  width = W;
  height = 768;

  SDL_Surface *out = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA8888);
  renderer = SDL_CreateSoftwareRenderer(out);
  RenderTarget rt = {renderer, W, 768};
  screen = &rt;

  // Build landscape card geometry explicitly (matching 1024x768 layout_clock).
  int rectsize = (int)(768 * 0.6);
  int spacing = (int)(W * 0.031);
  int radius = (int)(rectsize * 0.0952);
  const char *clock_font = resolve_clock_font_path();
  font_time = TTF_OpenFont(clock_font, (float)(rectsize / 1.06));
  font_mode = TTF_OpenFont(clock_font, (float)(rectsize / 9.9));

  SDL_Surface *bg_surf = SDL_CreateSurface(rectsize, rectsize, SDL_PIXELFORMAT_RGBA8888);
  SDL_Rect bg_r = {0, 0, rectsize, rectsize};
  fill_rounded_box_b(bg_surf, &bg_r, radius, CARD_BORDER_COLOR, 232);
  int bw = rectsize / 120;
  if (bw < 1) bw = 1;
  SDL_Rect cr = {bw, bw, rectsize - 2 * bw, rectsize - 2 * bw};
  fill_rounded_box_b(bg_surf, &cr, radius > bw ? radius - bw : 1, BACKGROUND_COLOR, 210);
  bg_texture = SDL_CreateTextureFromSurface(renderer, bg_surf);
  SDL_SetTextureBlendMode(bg_texture, SDL_BLENDMODE_BLEND);
  SDL_DestroySurface(bg_surf);

  SDL_SetRenderDrawColor(renderer, 20, 18, 28, 255);
  SDL_RenderClear(renderer);

  int total_cards_w = rectsize * 2 + spacing;
  int start_x = (W - total_cards_w) / 2;
  SDL_Rect hbox = {start_x, 16, rectsize, rectsize};
  SDL_Rect mbox = {start_x + rectsize + spacing, 16, rectsize, rectsize};

  char hbuf[3] = "1";
  char mbuf[3] = "41";
  render_digits(screen, &hbox, 0, hbuf, hbuf, 20, 19);
  render_ampm(screen, &hbox, 0);
  render_digits(screen, &mbox, 1, mbuf, mbuf, 20, 19);

  TTF_Font *label_font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15.0f);
  SDL_Color label_col = {150, 158, 178, 255};
  float date_font_size = (float)(768 / 16.0);
  const char *sample = "2026 \xC2\xB7 12 \xC2\xB7 06";

  for (int i = 0; i < N; i++) {
    int ry = clock_h + i * row_h;

    // Subtle divider line
    SDL_SetRenderDrawColor(renderer, 46, 48, 64, 255);
    SDL_FRect div = {24.0f, (float)ry, (float)(W - 48), 1.0f};
    SDL_RenderFillRect(renderer, &div);

    // Label on the left
    if (label_font) {
      SDL_Surface *ls = TTF_RenderText_Blended(label_font, cands[i].label, 0, label_col);
      if (ls) {
        SDL_Texture *lt = SDL_CreateTextureFromSurface(renderer, ls);
        SDL_FRect lr = {28.0f, (float)(ry + 8), (float)ls->w, (float)ls->h};
        SDL_RenderTexture(renderer, lt, NULL, &lr);
        SDL_DestroyTexture(lt);
        SDL_DestroySurface(ls);
      }
    }

    // Rendered date centered in the row
    TTF_Font *df = TTF_OpenFont(cands[i].path, date_font_size);
    if (df) {
      SDL_Surface *ds = render_date_surface_with_spacing(df, sample, DATE_COLOR);
      if (ds) {
        SDL_Texture *dt = SDL_CreateTextureFromSurface(renderer, ds);
        SDL_SetTextureBlendMode(dt, SDL_BLENDMODE_BLEND);
        SDL_FRect dr = {(float)((W - ds->w) / 2), (float)(ry + 28), (float)ds->w, (float)ds->h};
        SDL_RenderTexture(renderer, dt, NULL, &dr);
        SDL_DestroyTexture(dt);
        SDL_DestroySurface(ds);
      }
      TTF_CloseFont(df);
    }
  }

  if (label_font) TTF_CloseFont(label_font);
  SDL_RenderPresent(renderer);
  SDL_SaveBMP(out, "dev/captures/date_font_candidates.bmp");

  destroy_clock_caches();
  if (font_time) TTF_CloseFont(font_time);
  if (font_mode) TTF_CloseFont(font_mode);
  if (font_date) TTF_CloseFont(font_date);
  SDL_DestroyRenderer(renderer);
  SDL_DestroySurface(out);
  TTF_Quit();
  SDL_Quit();
  return 0;
}
