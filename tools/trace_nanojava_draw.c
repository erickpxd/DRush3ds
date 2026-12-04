/* Linux host diagnostic. Log drawing calls without modifying VM state. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "midp/gfx.h"
#include "pal/pal.h"
#include "vm/vm.h"

static FILE *trace;
static NativeFn original_draw_region;
static NativeFn original_fill_rect;
static unsigned int frame;
static const Thread *draw_thread;

/* Persistent drawing surface because the MIDlet redraws most HUD sprites
 * only when their state changes. The lower strip includes overlapping icons. */
enum {
    WIDTH = 240, HEIGHT = 320, TOP_HEIGHT = 40, STAGE_BOTTOM = 280, LOWER_Y = 277,
    STAGE_HEIGHT = STAGE_BOTTOM - TOP_HEIGHT, HUD_HEIGHT = TOP_HEIGHT + HEIGHT - LOWER_Y,
};
static uint16_t hud_pixels[WIDTH * HUD_HEIGHT];
static uint16_t stage_pixels[WIDTH * STAGE_HEIGHT];
static Surface hud = {hud_pixels, NULL, WIDTH, HUD_HEIGHT};
static const uint16_t *hud_target, *composited_target;
static unsigned hud_calls;
static bool saved_layers;

static int trace_call(NativeFn original, Thread *thread, Slot *args, Slot *result)
{
    draw_thread = thread;
    int status = original(thread, args, result);
    draw_thread = NULL;
    return status;
}

static int trace_draw_region(Thread *thread, Slot *args, Slot *result)
{
    return trace_call(original_draw_region, thread, args, result);
}

static int trace_fill_rect(Thread *thread, Slot *args, Slot *result)
{
    return trace_call(original_fill_rect, thread, args, result);
}

void __real_native_register(const NativeEntry *table);
void __wrap_native_register(const NativeEntry *table)
{
    static const NativeEntry draw_hook[] = {
        {"javax/microedition/lcdui/Graphics", "drawRegion0", NULL, trace_draw_region},
        {"javax/microedition/lcdui/Graphics", "fillRect", NULL, trace_fill_rect},
        {0},
    };
    for (const NativeEntry *entry = table; entry->cls; ++entry) {
        if (strcmp(entry->cls, draw_hook[0].cls) != 0)
            continue;
        if (strcmp(entry->name, draw_hook[0].name) == 0)
            original_draw_region = entry->fn;
        if (strcmp(entry->name, draw_hook[1].name) == 0)
            original_fill_rect = entry->fn;
        if (original_draw_region && original_fill_rect && !trace) {
            const char *path = getenv("NANOJAVA_DRAW_TRACE");
            if (path) {
                trace = fopen(path, "w");
                if (!trace) {
                    perror(path);
                    exit(EXIT_FAILURE);
                }
                fputs("call\tframe\tms\ttarget\tclip\tsource\tregion\tdest\ttransform\tjava_stack\n",
                      trace);
                __real_native_register(draw_hook);
            }
            break;
        }
    }
    __real_native_register(table);
}

/* This profile is for the locally tested JAR 1.0.2 only. */
static bool hud_call(const Surface *dst)
{
    if (!draw_thread || dst->w != WIDTH || dst->h != HEIGHT)
        return false;
    for (int i = draw_thread->depth - 1; i > 0; --i) {
        const Method *method = draw_thread->frames[i].m;
        const Frame *owner = &draw_thread->frames[i - 1];
        if (strcmp(method->cls->name, "i") == 0 && strcmp(method->name, "af") == 0 &&
            strcmp(method->desc, "()V") == 0 && owner->m->cls == method->cls &&
            strcmp(owner->m->name, "V") == 0 && strcmp(owner->m->desc, "()V") == 0 &&
            (uintptr_t)owner->pc - (uintptr_t)owner->m->code == 1910) {
            if (hud_target != dst->px) {
                memset(hud_pixels, 0, sizeof hud_pixels);
                hud_target = dst->px;
            }
            if (!hud_calls)
                memcpy(stage_pixels, dst->px + TOP_HEIGHT * WIDTH, sizeof stage_pixels);
            ++hud_calls;
            return true;
        }
    }
    return false;
}

static void write_layer(const char *path, const uint16_t *pixels, int height)
{
    FILE *out = fopen(path, "wb");
    if (!out) {
        perror(path);
        exit(EXIT_FAILURE);
    }
    fprintf(out, "P6\n%d %d\n255\n", WIDTH, height);
    for (int i = 0; i < WIDTH * height; ++i) {
        const uint32_t color = gfx_unpack(pixels[i]);
        const unsigned char rgb[] = {color >> 16, color >> 8, color};
        fwrite(rgb, 1, sizeof rgb, out);
    }
    if (ferror(out)) {
        perror(path);
        exit(EXIT_FAILURE);
    }
    if (fclose(out) != 0) {
        perror(path);
        exit(EXIT_FAILURE);
    }
}

static Clip hud_clip(const Clip *clip, int top, int bottom, int offset)
{
    int y1 = clip->y1 > top ? clip->y1 : top;
    int y2 = clip->y2 < bottom ? clip->y2 : bottom;
    return (Clip){clip->x1, y1 - offset, clip->x2, y2 - offset};
}

void __real_gfx_fill_rect(Surface *dst, const Clip *clip, int x, int y, int w, int h,
                          uint16_t color);
void __wrap_gfx_fill_rect(Surface *dst, const Clip *clip, int x, int y, int w, int h,
                          uint16_t color)
{
    if (hud_call(dst)) {
        Clip top = hud_clip(clip, 0, TOP_HEIGHT, 0);
        Clip bottom = hud_clip(clip, LOWER_Y, HEIGHT, LOWER_Y - TOP_HEIGHT);
        __real_gfx_fill_rect(&hud, &top, x, y, w, h, color);
        __real_gfx_fill_rect(&hud, &bottom, x, y - (LOWER_Y - TOP_HEIGHT), w, h, color);
    }
    __real_gfx_fill_rect(dst, clip, x, y, w, h, color);
}

static void log_application_stack(const Thread *thread)
{
    for (int i = thread->depth - 1; i >= 0; --i) {
        const Frame *call = &thread->frames[i];
        const Method *method = call->m;
        const char *name = method->cls->name;
        if (strncmp(name, "javax/", 6) == 0 || strncmp(name, "java/", 5) == 0 ||
            strncmp(name, "nanojava/", 9) == 0)
            continue;
        fprintf(trace, "\t%s.%s%s@%" PRIuPTR, name, method->name, method->desc,
                (uintptr_t)call->pc - (uintptr_t)method->code);
    }
}

void __real_gfx_blit(Surface *dst, const Clip *clip, const Surface *src, int sx, int sy,
                     int w, int h, int transform, int x, int y);
void __wrap_gfx_blit(Surface *dst, const Clip *clip, const Surface *src, int sx, int sy,
                     int w, int h, int transform, int x, int y)
{
    if (draw_thread) {
        fprintf(trace, "blit\t%u\t%" PRId64 "\t%p:%dx%d\t%d,%d,%d,%d\t%p:%dx%d"
                "\t%d,%d,%d,%d\t%d,%d\t%d",
                frame, (int64_t)pal_time_ms(), (void *)dst->px, dst->w, dst->h,
                clip->x1, clip->y1, clip->x2, clip->y2, (void *)src->px, src->w, src->h,
                sx, sy, w, h, x, y, transform);
        log_application_stack(draw_thread);
        fputc('\n', trace);
        if (hud_call(dst)) {
            Clip top = hud_clip(clip, 0, TOP_HEIGHT, 0);
            Clip bottom = hud_clip(clip, LOWER_Y, HEIGHT, LOWER_Y - TOP_HEIGHT);
            __real_gfx_blit(&hud, &top, src, sx, sy, w, h, transform, x, y);
            __real_gfx_blit(&hud, &bottom, src, sx, sy, w, h, transform, x,
                            y - (LOWER_Y - TOP_HEIGHT));
        }
        if (hud_calls && src->px == hud_target && dst->w == WIDTH && dst->h == HEIGHT &&
            sx == 0 && sy == 0 && w == WIDTH && h == HEIGHT && x == 0 && y == 0 &&
            transform == TRANS_NONE)
            composited_target = dst->px;
    }
    __real_gfx_blit(dst, clip, src, sx, sy, w, h, transform, x, y);
}

void __real_pal_present(const uint16_t *pixels, int width, int height);
void __wrap_pal_present(const uint16_t *pixels, int width, int height)
{
    if (trace) {
        if (hud_calls && composited_target == pixels && width == WIDTH && height == HEIGHT) {
            /* The three overlap rows contain the world under transparent HUD pixels. */
            unsigned hud_mismatch = 0, stage_mismatch = 0, overlap = 0;
            for (int y = 0; y < HEIGHT; ++y) {
                const uint16_t *original = pixels + y * WIDTH;
                if (y >= TOP_HEIGHT && y < STAGE_BOTTOM) {
                    const uint16_t *layer = stage_pixels + (y - TOP_HEIGHT) * WIDTH;
                    for (int x = 0; x < WIDTH; ++x) {
                        const bool changed = ((layer[x] ^ original[x]) & 0x7fff) != 0;
                        if (y < LOWER_Y)
                            stage_mismatch += changed;
                        else
                            overlap += changed;
                    }
                } else {
                    const int hud_y = y < TOP_HEIGHT ? y : y - LOWER_Y + TOP_HEIGHT;
                    const uint16_t *layer = hud_pixels + hud_y * WIDTH;
                    for (int x = 0; x < WIDTH; ++x)
                        hud_mismatch += ((layer[x] ^ original[x]) & 0x7fff) != 0;
                }
            }
            if (!saved_layers && !hud_mismatch && !stage_mismatch && overlap) {
                write_layer("stage-layer.ppm", stage_pixels, STAGE_HEIGHT);
                write_layer("hud-layer.ppm", hud_pixels, HUD_HEIGHT);
                saved_layers = true;
            }
            fprintf(trace, "hud\t%u\t%" PRId64 "\t%u\t%u\t%u\t%u\n",
                    frame, (int64_t)pal_time_ms(), hud_calls, hud_mismatch, stage_mismatch, overlap);
        } else {
            hud_target = NULL;
        }
        fprintf(trace, "present\t%u\t%" PRId64 "\t%p:%dx%d\n", frame++,
                (int64_t)pal_time_ms(), (const void *)pixels, width, height);
        fflush(trace);
        hud_calls = 0;
        composited_target = NULL;
    }
    __real_pal_present(pixels, width, height);
}
