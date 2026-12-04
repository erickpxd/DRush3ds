#include "portrait.h"

#include <assert.h>
#include <stddef.h>
#include <stdio.h>

int main(void)
{
    static uint16_t source[PORTRAIT_WIDTH * PORTRAIT_HEIGHT];
    static uint16_t texture[PORTRAIT_TEXTURE_WIDTH * PORTRAIT_TEXTURE_HEIGHT];

    for (size_t i = 0; i < sizeof(source) / sizeof(*source); ++i) {
        source[i] = (uint16_t)(i ^ (i >> 16));
    }
    for (size_t i = 0; i < sizeof(texture) / sizeof(*texture); ++i) {
        texture[i] = 0xabcd;
    }
    portrait_pack_rgb565(texture, source);

    for (unsigned y = 0; y < PORTRAIT_TEXTURE_HEIGHT; ++y) {
        for (unsigned x = 0; x < PORTRAIT_TEXTURE_WIDTH; ++x) {
            unsigned index = (x / 8 + (y / 8) * (PORTRAIT_TEXTURE_WIDTH / 8)) * 64;
            for (unsigned bit = 0; bit < 3; ++bit) {
                index |= ((x >> bit) & 1u) << (2 * bit);
                index |= ((y >> bit) & 1u) << (2 * bit + 1);
            }
            const uint16_t expected = (x < PORTRAIT_WIDTH && y < PORTRAIT_HEIGHT)
                ? source[y * PORTRAIT_WIDTH + x] : 0xabcd;
            assert(texture[index] == expected);
        }
    }
    assert(PORTRAIT_OUTPUT_WIDTH * PORTRAIT_HEIGHT == PORTRAIT_OUTPUT_HEIGHT * PORTRAIT_WIDTH);
    assert(PORTRAIT_OUTPUT_HEIGHT == 240);
    assert(PORTRAIT_HUD_HEIGHT % 8 == 0);
    assert(PORTRAIT_STAGE_HEIGHT == PORTRAIT_OUTPUT_HEIGHT);
    source[0] = 0x801f; // red
    source[1] = 0x83e0; // green
    source[2] = 0xfc00; // blue
    source[3] = 0xffff; // white
    portrait_pack_ds_rgb555(texture, source);
    assert(texture[0] == 0xf800);
    assert(texture[1] == 0x07e0);
    assert(texture[4] == 0x001f);
    assert(texture[5] == 0xffff);
    static uint16_t hud[PORTRAIT_WIDTH * PORTRAIT_HUD_LAYER_HEIGHT];
    static uint16_t tail[PORTRAIT_WIDTH * (PORTRAIT_STAGE_END - PORTRAIT_HUD_LOWER_Y)];
    assert(portrait_pack_layers(texture, source, hud, tail));
    assert(!portrait_pack_layers(texture, source, hud, tail));
    source[PORTRAIT_HUD_HEIGHT * PORTRAIT_WIDTH] ^= 1;
    tail[0] ^= 1;
    assert(!portrait_pack_layers(texture, source, hud, tail));
    hud[PORTRAIT_WIDTH * PORTRAIT_HUD_LAYER_HEIGHT - 1] ^= 1;
    assert(portrait_pack_layers(texture, source, hud, tail));
    puts("portrait: pixel order, padding, aspect ratio and HUD atlas passed");
    return 0;
}
