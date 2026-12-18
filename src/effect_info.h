#ifndef GLUQLO_EFFECT_INFO_H
#define GLUQLO_EFFECT_INFO_H

#include "scene_core.h"

const char *effect_kind_name(const EffectSpec *spec, int kind);
const char *effect_kind_description(const EffectSpec *spec, int kind);
void effect_info_render(void);
void effect_info_shutdown(void);

#endif
