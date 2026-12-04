/* The Linux host supplies the original frame. Exercise the 3DS texture
 * packing and read back the same regions sampled by the 3DS renderer. */
#include "hud_layers.h"
#include "midp/gfx.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static uint16_t texture[PORTRAIT_TEXTURE_WIDTH * PORTRAIT_TEXTURE_HEIGHT];
static unsigned full_before, split_frames, dialogue_frames, world_only, resumed_frames;
static unsigned full_after, overlap;

static unsigned index_of(unsigned x, unsigned y)
{
    unsigned index = (y / 8 * (PORTRAIT_TEXTURE_WIDTH / 8) + x / 8) * 64;
    for (unsigned bit = 0; bit < 3; ++bit) {
        index |= ((x >> bit) & 1u) << (2 * bit);
        index |= ((y >> bit) & 1u) << (2 * bit + 1);
    }
    return index;
}

static uint16_t rgb565(uint16_t pixel)
{
    unsigned r = pixel & 31, g = (pixel >> 5) & 31, b = (pixel >> 10) & 31;
    return (r << 11) | ((g * 2 + (g >> 4)) << 5) | b;
}

static void write_layer(const char *path, unsigned first, unsigned height)
{
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n%d %u\n255\n", PORTRAIT_WIDTH, height);
    for (unsigned y = first; y < first + height; ++y) {
        for (unsigned x = 0; x < PORTRAIT_WIDTH; ++x) {
            const uint16_t p = texture[index_of(x, y)];
            const uint32_t color = gfx_unpack((p >> 11) | ((p >> 6 & 31) << 5) |
                                              ((p & 31) << 10));
            const unsigned char rgb[] = {color >> 16, color >> 8, color};
            assert(fwrite(rgb, 1, sizeof rgb, file) == sizeof rgb);
        }
    }
    assert(fclose(file) == 0);
}

static void finish(void)
{
    printf("3DS atlas: %u full before, %u gameplay, %u dialogue, %u world only, %u resumed, "
           "%u full after, %u overlap pixels\n",
           full_before, split_frames, dialogue_frames, world_only, resumed_frames, full_after, overlap);
}

static void configure_test(void) __attribute__((constructor));
static void configure_test(void)
{
    const char *path = getenv("NANOJAVA_LAYER_JAR");
    assert(path);
    hud_layers_configure(path);
    atexit(finish);
}

void __real_pal_present(const uint16_t *pixels, int width, int height);
void __wrap_pal_present(const uint16_t *pixels, int width, int height)
{
    const HudLayers layers = hud_layers_present(pixels, width, height);
    assert(width == PORTRAIT_WIDTH && height == PORTRAIT_HEIGHT);
    if (layers.hud) {
        assert(layers.stage);
        assert(layers.dialogue == (layers.stage_tail == NULL));
        portrait_pack_layers(texture, pixels, layers.hud, layers.stage_tail);
        for (unsigned y = PORTRAIT_HUD_HEIGHT; y < PORTRAIT_STAGE_END; ++y) {
            for (unsigned x = 0; x < PORTRAIT_WIDTH; ++x) {
                const uint16_t original = pixels[y * PORTRAIT_WIDTH + x];
                const uint16_t clean = !layers.stage_tail || y < PORTRAIT_HUD_LOWER_Y ? original :
                    layers.stage_tail[(y - PORTRAIT_HUD_LOWER_Y) * PORTRAIT_WIDTH + x];
                const uint16_t uploaded = texture[index_of(x, y)];
                assert(uploaded == rgb565(clean));
                if (uploaded != rgb565(original)) ++overlap;
            }
        }
        for (unsigned y = 0; y < PORTRAIT_HUD_LAYER_HEIGHT; ++y)
            for (unsigned x = 0; x < PORTRAIT_WIDTH; ++x)
                assert(texture[index_of(x, PORTRAIT_HUD_ATLAS_Y + y)] ==
                       rgb565(layers.hud[y * PORTRAIT_WIDTH + x]));
        if (layers.dialogue && ++dialogue_frames == 1) {
            write_layer("dialogue-stage.ppm", PORTRAIT_HUD_HEIGHT, PORTRAIT_STAGE_HEIGHT);
            write_layer("dialogue-prompt.ppm", PORTRAIT_HUD_ATLAS_Y, PORTRAIT_HUD_LAYER_HEIGHT);
        } else if (!layers.dialogue) {
            if (dialogue_frames) ++resumed_frames;
            if (++split_frames == 1) {
                write_layer("stage-layer.ppm", PORTRAIT_HUD_HEIGHT, PORTRAIT_STAGE_HEIGHT);
                write_layer("hud-layer.ppm", PORTRAIT_HUD_ATLAS_Y, PORTRAIT_HUD_LAYER_HEIGHT);
            }
        }
    } else {
        portrait_pack_ds_rgb555(texture, pixels);
        for (unsigned y = 0; y < PORTRAIT_HEIGHT; ++y)
            for (unsigned x = 0; x < PORTRAIT_WIDTH; ++x)
                assert(texture[index_of(x, y)] == rgb565(pixels[y * PORTRAIT_WIDTH + x]));
        if (layers.stage)
            ++world_only;
        else if (split_frames)
            ++full_after;
        else
            ++full_before;
    }
    __real_pal_present(pixels, width, height);
}
