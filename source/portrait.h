#ifndef DRUSH_PORTRAIT_H
#define DRUSH_PORTRAIT_H

#include <stdbool.h>
#include <stdint.h>

enum {
    PORTRAIT_WIDTH = 240,
    PORTRAIT_HEIGHT = 320,
    PORTRAIT_TEXTURE_WIDTH = 256,
    PORTRAIT_TEXTURE_HEIGHT = 512,
    PORTRAIT_OUTPUT_WIDTH = 180,
    PORTRAIT_OUTPUT_HEIGHT = 240,
    PORTRAIT_HUD_HEIGHT = 40,
    PORTRAIT_STAGE_HEIGHT = PORTRAIT_HEIGHT - 2 * PORTRAIT_HUD_HEIGHT,
    PORTRAIT_STAGE_END = PORTRAIT_HUD_HEIGHT + PORTRAIT_STAGE_HEIGHT,
    PORTRAIT_HUD_LOWER_Y = PORTRAIT_STAGE_END - 3,
    PORTRAIT_HUD_LAYER_HEIGHT = PORTRAIT_HUD_HEIGHT + PORTRAIT_HEIGHT - PORTRAIT_HUD_LOWER_Y,
    PORTRAIT_HUD_ATLAS_Y = PORTRAIT_HEIGHT,
};

// Convert top-down, contiguous RGB565 pixels to an 8x8 tiled PICA200 texture.
// The caller supplies a full texture allocation distinct from the input.
void portrait_pack_rgb565(uint16_t *texture, const uint16_t *pixels);
// Nano Java stores red in bits 0–4, green in 5–9 and blue in 10–14.
void portrait_pack_ds_rgb555(uint16_t *texture, const uint16_t *pixels);
// Returns whether the HUD atlas changed. The texture must be initialized.
bool portrait_pack_layers(uint16_t *texture, const uint16_t *pixels,
                          const uint16_t *hud, const uint16_t *stage_tail);

#endif
