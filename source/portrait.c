#include "portrait.h"
#include <stddef.h>

static bool pack(uint16_t *texture, const uint16_t *pixels, unsigned atlas_y,
                 unsigned start, unsigned end, bool from_ds, bool track_hud,
                 const uint16_t *stage_tail)
{
    // PICA200 tiles are row-major, with Morton order within each tile.
    static const unsigned x_bits[8] = {0, 1, 4, 5, 16, 17, 20, 21};
    static const unsigned y_bits[8] = {0, 2, 8, 10, 32, 34, 40, 42};
    bool changed = false;
    for (unsigned y = start; y < end; y += 8) {
        for (unsigned x = 0; x < PORTRAIT_WIDTH; x += 8) {
            uint16_t *tile = texture + (atlas_y + y) * PORTRAIT_TEXTURE_WIDTH + x * 8;
            for (unsigned dy = 0; dy < 8 && y + dy < end; ++dy) {
                const unsigned line = y + dy;
                const uint16_t *row = stage_tail && line >= PORTRAIT_HUD_LOWER_Y
                    ? stage_tail + (line - PORTRAIT_HUD_LOWER_Y) * PORTRAIT_WIDTH + x
                    : pixels + line * PORTRAIT_WIDTH + x;
                for (unsigned dx = 0; dx < 8; ++dx) {
                    const uint16_t color = row[dx];
                    const unsigned green = (color >> 5) & 31;
                    const uint16_t packed = from_ds
                        ? (uint16_t)(((color & 31) << 11) | (green << 6)
                                     | ((green >> 4) << 5) | ((color >> 10) & 31))
                        : color;
                    uint16_t *dst = &tile[y_bits[dy] + x_bits[dx]];
                    if (track_hud && !changed && *dst != packed) changed = true;
                    *dst = packed;
                }
            }
        }
    }
    return changed;
}

void portrait_pack_rgb565(uint16_t *texture, const uint16_t *pixels)
{
    pack(texture, pixels, 0, 0, PORTRAIT_HEIGHT, false, false, NULL);
}

void portrait_pack_ds_rgb555(uint16_t *texture, const uint16_t *pixels)
{
    pack(texture, pixels, 0, 0, PORTRAIT_HEIGHT, true, false, NULL);
}

bool portrait_pack_layers(uint16_t *texture, const uint16_t *pixels,
                          const uint16_t *hud, const uint16_t *stage_tail)
{
    pack(texture, pixels, 0, PORTRAIT_HUD_HEIGHT, PORTRAIT_STAGE_END,
         true, false, stage_tail);
    return pack(texture, hud, PORTRAIT_HUD_ATLAS_Y, 0, PORTRAIT_HUD_LAYER_HEIGHT,
                true, true, NULL);
}
