#include "effect_info.h"
#include "clock_render.h"
#include "diagnostics.h"
#include "i18n.h"

typedef struct {
  const char *effect;
  int kind;
  const char *name;
  const char *description;
} KindInfo;

#include "effect_info_data.inc"

static TTF_Font *info_font = NULL;
static float info_font_size = 0.0f;

void effect_info_shutdown(void) {
  if (info_font) TTF_CloseFont(info_font);
  info_font = NULL;
  info_font_size = 0.0f;
}

static const KindInfo *find_kind_info(const EffectSpec *spec, int kind) {
  if (!spec) return NULL;
  for (size_t i = 0; i < sizeof(kind_info) / sizeof(kind_info[0]); i++) {
    if (kind_info[i].kind == kind && strcmp(kind_info[i].effect, spec->name) == 0)
      return &kind_info[i];
  }
  return NULL;
}

const char *effect_kind_name(const EffectSpec *spec, int kind) {
  const KindInfo *info = find_kind_info(spec, kind);
  return info ? info->name : i18n("Unknown kind");
}

const char *effect_kind_description(const EffectSpec *spec, int kind) {
  const KindInfo *info = find_kind_info(spec, kind);
  return info ? info->description : i18n("No description available.");
}

void effect_info_render(void) {
  if (!font_date || screen->w < 80 || screen->h < 60) return;
  float size = (float)screen->h / 45.0f;
  if (size < 12.0f) size = 12.0f;
  if (size > 22.0f) size = 22.0f;
  if (!info_font) {
    info_font = TTF_CopyFont(font_date);
    if (!info_font) {
      diagnostic_error("Unable to create effect info font: %s\n", SDL_GetError());
      return;
    }
  }
  if (size != info_font_size && !TTF_SetFontSize(info_font, size)) {
    diagnostic_error("Unable to size effect info font: %s\n", SDL_GetError());
    return;
  }
  info_font_size = size;
  size_t count;
  const RunningEffect *effects = observed_effects(&count);
  int x = 12, y = 12, max_w = screen->w * 2 / 3;
  int clip_bottom = screen->h / 2;  // Don't render past halfway down
  SDL_Rect clip = {x, y, max_w, clip_bottom};
  SDL_SetRenderClipRect(renderer, &clip);
  bool found = false;
  for (size_t i = 0; i < count; i++) {
    const RunningEffect *run = &effects[i];
    if (!run->spec || run->kind == -2) continue;
    found = true;
    char text[4096];
    if (run->kind < 0) {
      if (info_descriptions)
        snprintf(text, sizeof(text), i18n("Event %zu: %s  |  %.1f / %.1f s\n%s"), i,
                 run->spec->name, run->window.phase / 1000.0, run->window.duration / 1000.0,
                 effect_kind_description(run->spec, run->kind));
      else
        snprintf(text, sizeof(text), i18n("Event %zu: %s  |  %.1f / %.1f s"), i,
                 run->spec->name, run->window.phase / 1000.0, run->window.duration / 1000.0);
    } else {
      if (info_descriptions)
        snprintf(text, sizeof(text), i18n("Event %zu: %s  |  Kind %d: %s  |  %.1f / %.1f s\n%s"), i,
                 run->spec->name, run->kind, effect_kind_name(run->spec, run->kind),
                 run->window.phase / 1000.0, run->window.duration / 1000.0,
                 effect_kind_description(run->spec, run->kind));
      else
        snprintf(text, sizeof(text), i18n("Event %zu: %s  |  Kind %d: %s  |  %.1f / %.1f s"), i,
                 run->spec->name, run->kind, effect_kind_name(run->spec, run->kind),
                 run->window.phase / 1000.0, run->window.duration / 1000.0);
    }
    SDL_Surface *surface = TTF_RenderText_Blended_Wrapped(info_font, text, 0,
                                                           (SDL_Color){235, 240, 255, 255}, max_w - 16);
    if (!surface) {
      diagnostic_error("Unable to render effect info: %s\n", SDL_GetError());
      break;
    }
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (!texture) {
      diagnostic_error("Unable to create effect info texture: %s\n", SDL_GetError());
      SDL_DestroySurface(surface);
      break;
    }
    SDL_FRect background = {(float)x, (float)y, (float)(surface->w + 16), (float)(surface->h + 12)};
    SDL_FRect target = {(float)(x + 8), (float)(y + 6), (float)surface->w, (float)surface->h};
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 15, 27, 215);
    SDL_RenderFillRect(renderer, &background);
    SDL_RenderTexture(renderer, texture, NULL, &target);
    y += surface->h + 18;
    SDL_DestroyTexture(texture);
    SDL_DestroySurface(surface);
    if (y >= clip.y + clip.h) break;
  }
  if (!found) {
    const char *text = event_sequence_active() ? i18n("Between events") : i18n("No events running");
    SDL_Surface *surface = TTF_RenderText_Blended(info_font, text, 0, (SDL_Color){235, 240, 255, 255});
    if (surface) {
      SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
      if (texture) {
        SDL_FRect background = {(float)x, (float)y, (float)(surface->w + 16), (float)(surface->h + 12)};
        SDL_FRect target = {(float)(x + 8), (float)(y + 6), (float)surface->w, (float)surface->h};
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 10, 15, 27, 215);
        SDL_RenderFillRect(renderer, &background);
        SDL_RenderTexture(renderer, texture, NULL, &target);
        y += surface->h + 18;
        SDL_DestroyTexture(texture);
      } else {
        diagnostic_error("Unable to create effect info texture: %s\n", SDL_GetError());
      }
      SDL_DestroySurface(surface);
    } else {
      diagnostic_error("Unable to render effect info: %s\n", SDL_GetError());
    }
  }
  // The next queued event, decided ahead of time by the schedule (q toggles).
  if (info_next_event && y < clip_bottom) {
    NextEvent next;
    char text[4096];
    if (next_scheduled_event(&next)) {
      double in_s = next.in_ms / 1000.0;
      char when[64];
      if (in_s < 90.0)
        snprintf(when, sizeof(when), i18n("in %.0f s"), in_s);
      else
        snprintf(when, sizeof(when), i18n("in %.1f min"), in_s / 60.0);
      if (next.kind >= 0)
        snprintf(text, sizeof(text), i18n("Next: %s  |  Kind %d: %s  |  %s"), next.spec->name,
                 next.kind, effect_kind_name(next.spec, next.kind), when);
      else
        snprintf(text, sizeof(text), i18n("Next: %s  |  %s"), next.spec->name, when);
      if (info_descriptions && next.kind >= 0) {
        size_t len = strlen(text);
        snprintf(text + len, sizeof(text) - len, "\n%s",
                 effect_kind_description(next.spec, next.kind));
      }
    } else {
      snprintf(text, sizeof(text), "%s", i18n("Next: nothing queued"));
    }
    SDL_Surface *surface = TTF_RenderText_Blended_Wrapped(info_font, text, 0,
                                                           (SDL_Color){180, 220, 190, 255}, max_w - 16);
    if (surface) {
      SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
      if (texture) {
        SDL_FRect background = {(float)x, (float)y, (float)(surface->w + 16), (float)(surface->h + 12)};
        SDL_FRect target = {(float)(x + 8), (float)(y + 6), (float)surface->w, (float)surface->h};
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 10, 22, 15, 215);
        SDL_RenderFillRect(renderer, &background);
        SDL_RenderTexture(renderer, texture, NULL, &target);
        SDL_DestroyTexture(texture);
      } else {
        diagnostic_error("Unable to create effect info texture: %s\n", SDL_GetError());
      }
      SDL_DestroySurface(surface);
    } else {
      diagnostic_error("Unable to render effect info: %s\n", SDL_GetError());
    }
  }
  SDL_SetRenderClipRect(renderer, NULL);
}
