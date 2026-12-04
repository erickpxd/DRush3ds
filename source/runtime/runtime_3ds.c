#include <3ds.h>
#include <citro2d.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>

#include "midp/midp.h"
#include "audio_3ds.h"
#include "hud_layers.h"
#include "nanojava_bridge.h"
#include "panel_3ds.h"
#include "pal/pal.h"
#include "portrait.h"

#define APP_DIR "sdmc:/3ds/DiamondRush3DS-runtime"

static const char rms_path[] = APP_DIR "/rms";
static bool rms_ready;
static C3D_Tex texture;
static C3D_RenderTarget *top;
static u32 pressed, released;
static u32 former_buttons, touch_button;
static bool panel_active, panel_redraw;
static const u32 dpad_buttons = KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT;
static int y_code = '*';
static bool select_used_for_digit;
static bool layers_shown;
static bool dialogue_shown;
static enum { VIDEO_AUTO, VIDEO_SHARP, VIDEO_SMOOTH, VIDEO_ROTATED, VIDEO_COUNT } video_mode;
static const char *const video_names[] = {"Automático", "Tela inteira", "Suave", "Girado 1:1"};
static bool filter_changed = true;

#define FRAME_REGION(y, h) { \
    .width = PORTRAIT_WIDTH, .height = (h), .left = 0.0f, \
    .right = (float)PORTRAIT_WIDTH / PORTRAIT_TEXTURE_WIDTH, \
    .top = 1.0f - (float)(y) / PORTRAIT_TEXTURE_HEIGHT, \
    .bottom = 1.0f - (float)((y) + (h)) / PORTRAIT_TEXTURE_HEIGHT, \
}
static const Tex3DS_SubTexture full_region = FRAME_REGION(0, PORTRAIT_HEIGHT);
static const Tex3DS_SubTexture stage_region = FRAME_REGION(PORTRAIT_HUD_HEIGHT, PORTRAIT_STAGE_HEIGHT);
static const Tex3DS_SubTexture hud_top = FRAME_REGION(PORTRAIT_HUD_ATLAS_Y, PORTRAIT_HUD_HEIGHT);
static const Tex3DS_SubTexture hud_bottom =
    FRAME_REGION(PORTRAIT_HUD_ATLAS_Y + PORTRAIT_HUD_HEIGHT, PORTRAIT_HEIGHT - PORTRAIT_HUD_LOWER_Y);
#undef FRAME_REGION

static const struct { u32 button; int code, rotated_code; } keymap[] = {
    {KEY_DUP, -1, -3}, {KEY_DDOWN, -2, -4}, {KEY_DLEFT, -3, -2}, {KEY_DRIGHT, -4, -1},
    {KEY_A, -5, -5}, {KEY_L, -6, -6}, {KEY_R, -7, -7}, {KEY_X, '5', '5'},
};

static void draw_frame(const uint16_t *pixels, HudLayers layers);

int64_t pal_time_ms(void)
{
    const uint64_t ticks = svcGetSystemTick();
    return (int64_t)((ticks / SYSCLOCK_ARM11) * 1000 +
                     (ticks % SYSCLOCK_ARM11) * 1000 / SYSCLOCK_ARM11);
}

int64_t pal_epoch_ms(void)
{
    struct timeval wall;
    if (gettimeofday(&wall, NULL) != 0) return 0;
    return (int64_t)wall.tv_sec * 1000 + wall.tv_usec / 1000;
}

void pal_console_write(const char *s, int len)
{
#ifdef DRUSH_DEBUG
    if (!panel_active && len > 0) fwrite(s, 1, (size_t)len, stdout);
#else
    (void)s;
    (void)len;
#endif
}

bool pal_poll_event(NjEvent *ev)
{
    for (size_t i = 0; i < sizeof(keymap) / sizeof(keymap[0]); ++i) {
        const int code = video_mode == VIDEO_ROTATED ? keymap[i].rotated_code : keymap[i].code;
        if (pressed & keymap[i].button) {
            pressed &= ~keymap[i].button;
            *ev = (NjEvent){EV_KEY_DOWN, code, 0};
            return true;
        }
        if (released & keymap[i].button) {
            released &= ~keymap[i].button;
            *ev = (NjEvent){EV_KEY_UP, code, 0};
            return true;
        }
    }
    if (pressed & KEY_Y) {
        pressed &= ~KEY_Y;
        *ev = (NjEvent){EV_KEY_DOWN, y_code, 0};
        return true;
    }
    if (released & KEY_Y) {
        released &= ~KEY_Y;
        *ev = (NjEvent){EV_KEY_UP, y_code, 0};
        return true;
    }
    return false;
}

static void poll_runtime(void)
{
    if (!aptMainLoop()) {
        nanojava_request_exit();
        return;
    }
    hidScanInput();
    if (panel_active && (hidKeysDown() & KEY_TOUCH)) {
        touchPosition point;
        hidTouchRead(&point);
        const int action = runtime_panel_hit(point.px, point.py);
        if (action == PANEL_TOUCH_VOLUME) runtime_audio_cycle_gain();
        touch_button = action >= 0 ? (u32)action : 0;
        panel_redraw = true;
    } else if (touch_button && !(hidKeysHeld() & KEY_TOUCH)) {
        touch_button = 0;
        panel_redraw = true;
    }
    u32 buttons = hidKeysHeld() | touch_button;
    if (buttons & KEY_B) buttons |= KEY_R;
    pressed = buttons & ~former_buttons;
    released = former_buttons & ~buttons;
    former_buttons = buttons;
    if (pressed & KEY_START) {
        nanojava_request_exit();
        return;
    }
    if (pressed & KEY_Y) {
        // Latch the code so releasing SELECT first still releases the same key.
        y_code = buttons & KEY_SELECT ? '0' : '*';
        if (y_code == '0') select_used_for_digit = true;
    }
    if (released & KEY_SELECT) {
        // Defer the video shortcut until we know SELECT was not a modifier.
        if (!select_used_for_digit && !((buttons | released) & dpad_buttons)) {
            video_mode = (video_mode + 1) % VIDEO_COUNT;
            filter_changed = true;
            panel_redraw = true;
            if (!panel_active) printf("Video: %s\n", video_names[video_mode]);
        }
        select_used_for_digit = false;
    }
    midp_poll();
    runtime_audio_pump();
    if (panel_active && (panel_redraw || runtime_panel_dirty())) {
        draw_frame(NULL, (HudLayers){0});
    }
}

void pal_wait(int64_t until_ms)
{
    int64_t delay = until_ms < 0 ? 8 : until_ms - pal_time_ms();
    if (delay > 8) delay = 8;
    if (delay > 0) svcSleepThread(delay * 1000000);
}

void pal_screen_size(int *w, int *h)
{
    *w = PORTRAIT_WIDTH;
    *h = PORTRAIT_HEIGHT;
}

static void draw_frame(const uint16_t *pixels, HudLayers layers)
{
    // FrameBegin waits for the previous draw before the CPU rewrites the texture.
    if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW)) return;
    if (pixels) {
        const bool use_stage = panel_active && video_mode == VIDEO_AUTO && layers.stage;
        const bool split = use_stage && layers.hud;
        bool hud_changed = false;
        if (split) {
            hud_changed = portrait_pack_layers(texture.data, pixels, layers.hud, layers.stage_tail);
        } else {
            portrait_pack_ds_rgb555(texture.data, pixels);
        }
        const bool dialogue = split && layers.dialogue;
        if (split != layers_shown || dialogue != dialogue_shown || hud_changed) {
            panel_redraw = true;
        }
        layers_shown = split;
        dialogue_shown = dialogue;
        C3D_TexFlush(&texture);
        C2D_TargetClear(top, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(top);
        if (filter_changed) {
            const GPU_TEXTURE_FILTER_PARAM filter = video_mode == VIDEO_SMOOTH ? GPU_LINEAR : GPU_NEAREST;
            C3D_TexSetFilter(&texture, filter, filter);
            C3D_TexBind(0, &texture);
            filter_changed = false;
        }
        C2D_Image frame = { &texture, &full_region };
        if (video_mode == VIDEO_ROTATED) {
            C2D_DrawImageAtRotated(frame, 200.0f, 120.0f, 0, 1.57079632679f, NULL, 1.0f, 1.0f);
        } else if (use_stage) {
            frame.subtex = &stage_region;
            C2D_DrawImageAt(frame, (400 - PORTRAIT_WIDTH) / 2, 0, 0, NULL, 1.0f, 1.0f);
        } else {
            C2D_DrawImageAt(frame, (400 - PORTRAIT_OUTPUT_WIDTH) / 2, 0, 0, NULL,
                            (float)PORTRAIT_OUTPUT_WIDTH / PORTRAIT_WIDTH,
                            (float)PORTRAIT_OUTPUT_HEIGHT / PORTRAIT_HEIGHT);
        }
    }
    if (panel_active && (panel_redraw || runtime_panel_dirty())) {
        const C2D_Image hud[] = {{&texture, &hud_top}, {&texture, &hud_bottom}};
        const unsigned volume = pal_audio_available() ? runtime_audio_gain() : 0;
        runtime_panel_draw(video_names[video_mode], volume, touch_button,
                           layers_shown ? hud : NULL, dialogue_shown);
        panel_redraw = false;
    }
    C3D_FrameEnd(0);
}

void pal_present(const uint16_t *px, int w, int h)
{
    const HudLayers layers = hud_layers_present(px, w, h);
    if (!nanojava_is_exiting() && px && w == PORTRAIT_WIDTH && h == PORTRAIT_HEIGHT) {
        draw_frame(px, layers);
    }
}

void pal_soft_labels(const char *left, const char *right)
{
    if (panel_active) runtime_panel_labels(left, right);
}

const char *pal_data_dir(void)
{
    return rms_ready ? rms_path : NULL;
}

static void wait_for_exit(void)
{
    puts("START: exit");
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
}

void pal_fatal(const char *msg)
{
    runtime_audio_exit();
    if (panel_active) {
        if (C3D_FrameBegin(0)) C3D_FrameEnd(0);
        consoleInit(GFX_BOTTOM, NULL);
        panel_active = false;
    }
    printf("Nano Java error:\n%s\n", msg);
    wait_for_exit();
    exit(EXIT_FAILURE);
}

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);
    puts("DiamondRush3DS - Java ME runtime");
    puts("D-pad: move   A: fire   L/R: soft keys");
    puts("X: 5   Y: *   SELECT+Y: 0");
    puts("SELECT: switch display mode");
    puts("START: exit");
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) {
        puts("Citro3D initialization failed");
        wait_for_exit();
        gfxExit();
        return 1;
    }
    if (!C2D_Init(224)) {
        puts("Citro2D initialization failed");
        wait_for_exit();
        C3D_Fini();
        gfxExit();
        return 1;
    }
    C2D_Prepare();
    top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    const bool texture_ready = top && C3D_TexInit(
        &texture, PORTRAIT_TEXTURE_WIDTH, PORTRAIT_TEXTURE_HEIGHT, GPU_RGB565);
    int code = 1;
    if (texture_ready) {
        memset(texture.data, 0, texture.size);
        struct stat info;
        rms_ready = mkdir(rms_path, 0777) == 0 ||
            (errno == EEXIST && stat(rms_path, &info) == 0 && S_ISDIR(info.st_mode));
        if (!rms_ready) puts("RMS directory unavailable");
        if (!runtime_audio_init()) puts("Audio unavailable");
        gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
        gfxSetDoubleBuffering(GFX_BOTTOM, true);
        panel_active = runtime_panel_init();
        if (panel_active) {
            runtime_panel_labels(NULL, NULL);
            draw_frame(NULL, (HudLayers){0});
        } else {
            consoleInit(GFX_BOTTOM, NULL);
            puts("Touch panel unavailable");
        }
        code = nanojava_run(APP_DIR "/classlib.jar", APP_DIR "/game.jar", poll_runtime);
    } else {
        puts("Cannot allocate display texture");
    }
    runtime_audio_exit();
    if (code) {
        if (panel_active) {
            if (C3D_FrameBegin(0)) C3D_FrameEnd(0);
            consoleInit(GFX_BOTTOM, NULL);
            panel_active = false;
        }
        const char *error = nanojava_error();
        if (error) puts(error);
        wait_for_exit();
    }
    if (C3D_FrameBegin(0)) C3D_FrameEnd(0);
    runtime_panel_exit();
    if (texture_ready) C3D_TexDelete(&texture);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return code;
}
