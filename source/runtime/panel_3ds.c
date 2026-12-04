#include "panel_3ds.h"
#include "portrait.h"

#include <stdio.h>
#include <string.h>

enum { BUTTON_X = 16, BUTTON_Y = 126, BUTTON_W = 138, BUTTON_H = 56, RIGHT_X = 166 };
static C3D_RenderTarget *screen;
static C2D_TextBuf text_buffer;
static char left_label[32], right_label[32];
static bool dirty;

bool runtime_panel_init(void)
{
    text_buffer = C2D_TextBufNew(200);
    if (!text_buffer) return false;
    screen = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    if (!screen) {
        runtime_panel_exit();
        return false;
    }
    dirty = true;
    return true;
}

void runtime_panel_exit(void)
{
    if (text_buffer) C2D_TextBufDelete(text_buffer);
    text_buffer = NULL;
    screen = NULL;
}

int runtime_panel_hit(int x, int y)
{
    if (y >= 41 && y < 66 && x >= 187 && x < 304) return PANEL_TOUCH_VOLUME;
    if (y >= BUTTON_Y && y < BUTTON_Y + BUTTON_H) {
        if (x >= BUTTON_X && x < BUTTON_X + BUTTON_W) return KEY_L;
        if (x >= RIGHT_X && x < RIGHT_X + BUTTON_W) return KEY_R;
    }
    if (y >= 69 && y < 106 && x >= 16 && x < 304) return KEY_SELECT;
    return 0;
}

void runtime_panel_labels(const char *left, const char *right)
{
    if (!left || !*left) left = "Left soft key";
    if (!right || !*right) right = "Right soft key";
    if (!strcmp(left_label, left) && !strcmp(right_label, right)) return;
    snprintf(left_label, sizeof left_label, "%s", left);
    snprintf(right_label, sizeof right_label, "%s", right);
    dirty = true;
}

bool runtime_panel_dirty(void) { return dirty; }

static void label(const char *str, float x, float y, float size, float max_width, u32 color)
{
    C2D_Text text;
    if (!C2D_TextParse(&text, text_buffer, str)) return;
    C2D_TextOptimize(&text);
    float width;
    C2D_TextGetDimensions(&text, size, size, &width, NULL);
    if (width > max_width) size *= max_width / width;
    C2D_DrawText(&text, C2D_WithColor, x, y, 0.5f, size, size, color);
}

void runtime_panel_draw(const char *mode, unsigned volume, u32 touch_button,
                        const C2D_Image *hud, bool dialogue)
{
    const u32 bg = C2D_Color32(18, 25, 31, 255);
    const u32 card = C2D_Color32(33, 47, 55, 255);
    const u32 active = C2D_Color32(50, 88, 84, 255);
    const u32 ink = C2D_Color32(243, 247, 244, 255);
    const u32 muted = C2D_Color32(175, 196, 190, 255);
    const u32 accent = C2D_Color32(145, 220, 191, 255);

    C2D_TargetClear(screen, bg);
    C2D_SceneBegin(screen);
    C2D_TextBufClear(text_buffer);
    if (hud) {
        const float x = (320 - PORTRAIT_WIDTH) / 2.0f;
        if (!dialogue) C2D_DrawImageAt(hud[0], x, 0, 0, NULL, 1.0f, 1.0f);
        C2D_DrawImageAt(hud[1], x, 240 - (PORTRAIT_HEIGHT - PORTRAIT_HUD_LOWER_Y),
                        0, NULL, 1.0f, 1.0f);
    } else {
        label("Diamond Rush", 16, 13, 0.78f, 288, ink);
    }
    label(volume ? "Áudio ativo" : "Áudio indisponível", 16, 43, 0.46f, 164,
          volume ? accent : muted);
    if (volume) {
        char volume_text[24];
        snprintf(volume_text, sizeof volume_text, "Volume  %u%%", volume);
        C2D_DrawRectSolid(187, 41, 0, 117, 25, card);
        label(volume_text, 198, 45, 0.49f, 95, accent);
    }
    C2D_DrawRectSolid(16, 69, 0, 288, 37, card);
    label("VIDEO / SELECT", 26, 79, 0.42f, 102, muted);
    label(mode, 135, 77, 0.52f, 156, ink);
    C2D_DrawRectSolid(BUTTON_X, BUTTON_Y, 0, BUTTON_W, BUTTON_H,
                      touch_button == KEY_L ? active : card);
    C2D_DrawRectSolid(RIGHT_X, BUTTON_Y, 0, BUTTON_W, BUTTON_H,
                      touch_button == KEY_R ? active : card);
    label("L", BUTTON_X + 10, BUTTON_Y + 5, 0.45f, 118, accent);
    label("R", RIGHT_X + 10, BUTTON_Y + 5, 0.45f, 118, accent);
    label(left_label, BUTTON_X + 10, BUTTON_Y + 25, 0.57f, 118, ink);
    label(right_label, RIGHT_X + 10, BUTTON_Y + 25, 0.57f, 118, ink);
    if (hud) {
        label("X = 5   Y = *   SELECT = vídeo", 16, 184, 0.42f, 288, muted);
    } else {
        label("A Ação   B Voltar   X = 5   Y = *", 16, 209, 0.46f, 288, muted);
    }
    dirty = false;
}
