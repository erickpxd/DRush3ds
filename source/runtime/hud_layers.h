#ifndef DRUSH_HUD_LAYERS_H
#define DRUSH_HUD_LAYERS_H

#include <stdbool.h>
#include <stdint.h>
#include "portrait.h"

typedef struct {
    const uint16_t *hud;
    const uint16_t *stage_tail;
    bool stage;
    bool dialogue;
} HudLayers;

void hud_layers_configure(const char *game_path);
HudLayers hud_layers_present(const uint16_t *pixels, int width, int height);

#endif
