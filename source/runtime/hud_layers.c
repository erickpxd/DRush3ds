#include "hud_layers.h"

#include <stdio.h>
#include <string.h>

#include "midp/gfx.h"
#include "vm/vm.h"

enum {
    WIDTH = PORTRAIT_WIDTH, HEIGHT = PORTRAIT_HEIGHT,
    TOP_H = PORTRAIT_HUD_HEIGHT, LOWER_Y = PORTRAIT_HUD_LOWER_Y,
    STAGE_END = PORTRAIT_STAGE_END, OFFSET = LOWER_Y - TOP_H,
};

static uint16_t hud_pixels[WIDTH * PORTRAIT_HUD_LAYER_HEIGHT];
static uint16_t stage_tail[WIDTH * (STAGE_END - LOWER_Y)];
static Surface hud = {hud_pixels, NULL, WIDTH, PORTRAIT_HUD_LAYER_HEIGHT};
enum DrawLayer { DRAW_OTHER, DRAW_STAGE, DRAW_HUD, DRAW_DIALOGUE_PROMPT };
static enum DrawLayer buffer_layer;
static bool enabled, drawn, invalid;
static const uint16_t *source_target, *present_target;
static const uint16_t *world_source, *world_present;
static NativeFn original_region, original_fill;
static const Thread *current_thread;

void hud_layers_configure(const char *game_path)
{
    enabled = drawn = invalid = false;
    buffer_layer = DRAW_OTHER;
    source_target = present_target = NULL;
    world_source = world_present = NULL;
    FILE *file = fopen(game_path, "rb");
    if (!file) return;
    // Compatibility fingerprint of the local 1.0.2 JAR.
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    unsigned char buffer[4096];
    size_t count, bytes = 0;
    while ((count = fread(buffer, 1, sizeof buffer, file)) != 0) {
        bytes += count;
        if (bytes > 339320) break;
        for (size_t i = 0; i < count; ++i)
            hash = (hash ^ buffer[i]) * UINT64_C(0x100000001b3);
    }
    enabled = !ferror(file) && bytes == 339320 && hash == UINT64_C(0xf2ea2dc466454cca);
    fclose(file);
}

static int call_graphics(NativeFn original, Thread *thread, Slot *args, Slot *ret)
{
    current_thread = thread;
    int result = original(thread, args, ret);
    current_thread = NULL;
    return result;
}

static int call_region(Thread *thread, Slot *args, Slot *ret)
{
    return call_graphics(original_region, thread, args, ret);
}

static int call_fill(Thread *thread, Slot *args, Slot *ret)
{
    return call_graphics(original_fill, thread, args, ret);
}

void __real_native_register(const NativeEntry *table);
void __wrap_native_register(const NativeEntry *table)
{
    static const NativeEntry hooks[] = {
        {"javax/microedition/lcdui/Graphics", "drawRegion0", NULL, call_region},
        {"javax/microedition/lcdui/Graphics", "fillRect", NULL, call_fill},
        {0},
    };
    if (enabled) {
        NativeFn region = NULL, fill = NULL;
        for (const NativeEntry *entry = table; entry->cls; ++entry) {
            if (strcmp(entry->cls, hooks[0].cls) != 0) continue;
            if (strcmp(entry->name, hooks[0].name) == 0) region = entry->fn;
            if (strcmp(entry->name, hooks[1].name) == 0) fill = entry->fn;
        }
        if (region && fill) {
            original_region = region;
            original_fill = fill;
            __real_native_register(hooks);
        }
    }
    __real_native_register(table);
}

static enum DrawLayer draw_layer(bool in_stage_clip, bool in_prompt_area)
{
    for (int i = current_thread->depth - 1; i > 0; --i) {
        const Frame *call = &current_thread->frames[i];
        const Method *method = call->m;
        if (!in_stage_clip && !in_prompt_area && strcmp(method->name, "af")) continue;
        const Frame *owner = &current_thread->frames[i - 1];
        if (strcmp(owner->m->name, "V") || strcmp(owner->m->cls->name, "i") ||
            strcmp(owner->m->desc, "()V")) continue;
        const uintptr_t offset = (uintptr_t)owner->pc - (uintptr_t)owner->m->code;
        if (offset == 1910 && owner->m->cls == method->cls &&
            !strcmp(method->name, "af") && !strcmp(method->desc, "()V"))
            return DRAW_HUD;
        if (in_prompt_area && offset == 1971)
            return DRAW_DIALOGUE_PROMPT;
        if (in_stage_clip)
            return DRAW_STAGE;
    }
    return DRAW_OTHER;
}

static int max(int x, int y) { return x > y ? x : y; }
static int min(int x, int y) { return x < y ? x : y; }

// Classify calls by their VM origin. Bounds guard the saved strip if the
// game ever draws outside the profiled HUD area.
static bool capture_hud(const Surface *dst, const Clip *clip, int y, int h)
{
    if (!current_thread || dst->w != WIDTH || dst->h != HEIGHT) return false;
    const int y1 = max(y, clip->y1), y2 = min(y + h, clip->y2);
    if (y1 >= y2) return false;
    const bool in_stage_clip = clip->x1 == 0 && clip->y1 == TOP_H &&
                               clip->x2 == WIDTH && clip->y2 == STAGE_END;
    const enum DrawLayer layer = draw_layer(in_stage_clip, y1 >= STAGE_END);
    if (layer == DRAW_STAGE) world_source = dst->px;
    if (layer == DRAW_OTHER || layer == DRAW_STAGE) {
        if (drawn && (dst->px == source_target || dst->px == present_target) &&
            (buffer_layer == DRAW_HUD || y1 < TOP_H || y2 > STAGE_END))
            invalid = true;
        return false;
    }
    if (y1 < LOWER_Y && y2 > TOP_H) {
        invalid = true;
        return false;
    }
    if (source_target != dst->px || buffer_layer != layer) {
        if (drawn) {
            invalid = true;
            return false;
        }
        memset(hud_pixels, 0, sizeof hud_pixels);
        source_target = dst->px;
        buffer_layer = layer;
    }
    if (!drawn) {
        if (layer == DRAW_HUD)
            memcpy(stage_tail, dst->px + LOWER_Y * WIDTH, sizeof stage_tail);
        drawn = true;
    }
    return true;
}

static Clip hud_clip(const Clip *clip, int top, int bottom, int offset)
{
    return (Clip){clip->x1, max(clip->y1, top) - offset,
                  clip->x2, min(clip->y2, bottom) - offset};
}

void __real_gfx_fill_rect(Surface *, const Clip *, int, int, int, int, uint16_t);
void __wrap_gfx_fill_rect(Surface *dst, const Clip *clip, int x, int y, int w, int h,
                          uint16_t color)
{
    if (capture_hud(dst, clip, y, h)) {
        const Clip top = hud_clip(clip, 0, TOP_H, 0);
        const Clip lower = hud_clip(clip, LOWER_Y, HEIGHT, OFFSET);
        __real_gfx_fill_rect(&hud, &top, x, y, w, h, color);
        __real_gfx_fill_rect(&hud, &lower, x, y - OFFSET, w, h, color);
    }
    __real_gfx_fill_rect(dst, clip, x, y, w, h, color);
}

void __real_gfx_blit(Surface *, const Clip *, const Surface *, int, int, int, int, int, int, int);
void __wrap_gfx_blit(Surface *dst, const Clip *clip, const Surface *src, int sx, int sy,
                     int w, int h, int transform, int x, int y)
{
    const bool composite = current_thread &&
        dst->w == WIDTH && dst->h == HEIGHT && sx == 0 && sy == 0 &&
        w == WIDTH && h == HEIGHT && x == 0 && y == 0 && transform == TRANS_NONE &&
        clip->x1 == 0 && clip->y1 == 0 && clip->x2 == WIDTH && clip->y2 == HEIGHT;
    if (composite && src->px == world_source)
        world_present = dst->px;
    if (composite && drawn && src->px == source_target && !present_target) {
        present_target = dst->px;
    } else if (capture_hud(dst, clip, y, transform >= 4 ? w : h)) {
        const Clip top = hud_clip(clip, 0, TOP_H, 0);
        const Clip lower = hud_clip(clip, LOWER_Y, HEIGHT, OFFSET);
        __real_gfx_blit(&hud, &top, src, sx, sy, w, h, transform, x, y);
        __real_gfx_blit(&hud, &lower, src, sx, sy, w, h, transform, x, y - OFFSET);
    }
    __real_gfx_blit(dst, clip, src, sx, sy, w, h, transform, x, y);
}

static bool agrees_with_frame(const uint16_t *pixels, const uint16_t *hud_layer)
{
    // Check the opaque regions outside the three overlap rows. This also
    // prevents showing stale counters after a transition or missing draw call.
    for (int y = 0; y < HEIGHT; ++y) {
        if (y >= TOP_H && y < STAGE_END) continue;
        const uint16_t *original = pixels + y * WIDTH;
        const uint16_t *bar = hud_layer ? hud_layer + (y < TOP_H ? y : y - OFFSET) * WIDTH : NULL;
        for (int x = 0; x < WIDTH; ++x)
            if ((original[x] ^ (bar ? bar[x] : 0)) & 0x7fff) return false;
    }
    return true;
}

HudLayers hud_layers_present(const uint16_t *pixels, int width, int height)
{
    HudLayers layers = {0};
    if (pixels && width == WIDTH && height == HEIGHT) {
        if (drawn && !invalid && pixels == present_target && agrees_with_frame(pixels, hud_pixels)) {
            layers = (HudLayers){
                .hud = hud_pixels,
                .stage_tail = buffer_layer == DRAW_HUD ? stage_tail : NULL,
                .stage = true,
                .dialogue = buffer_layer == DRAW_DIALOGUE_PROMPT,
            };
        } else if (!drawn && !invalid && pixels == world_present) {
            // During closing the world redraws behind the existing prompt.
            // Accept the cached prompt only if the presented margins match it.
            if (agrees_with_frame(pixels, NULL)) {
                layers.stage = true;
            } else if (buffer_layer == DRAW_DIALOGUE_PROMPT && world_source == source_target &&
                       agrees_with_frame(pixels, hud_pixels)) {
                layers = (HudLayers){.hud = hud_pixels, .stage = true, .dialogue = true};
            }
        }
    }
    drawn = invalid = false;
    present_target = NULL;
    world_source = world_present = NULL;
    return layers;
}
