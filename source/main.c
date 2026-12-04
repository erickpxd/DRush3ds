#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "portrait.h"

#define GRID_W 20
#define GRID_H 15
#define TILE 16
#define DIAGNOSTIC_OBJECTS (GRID_W * GRID_H + 1)

static unsigned char board[GRID_H][GRID_W];

static bool init_portrait_test(C3D_Tex *texture)
{
    if (!C3D_TexInit(texture, PORTRAIT_TEXTURE_WIDTH, PORTRAIT_TEXTURE_HEIGHT, GPU_RGB565)) {
        return false;
    }
    uint16_t *pixels = malloc(PORTRAIT_WIDTH * PORTRAIT_HEIGHT * sizeof(*pixels));
    if (!pixels) {
        C3D_TexDelete(texture);
        return false;
    }

    for (unsigned y = 0; y < PORTRAIT_HEIGHT; ++y) {
        for (unsigned x = 0; x < PORTRAIT_WIDTH; ++x) {
            uint16_t color = y < PORTRAIT_HEIGHT / 2
                ? (x < PORTRAIT_WIDTH / 2 ? 0xf800 : 0x07e0)
                : (x < PORTRAIT_WIDTH / 2 ? 0x001f : 0xffe0);
            if (x < 4 || y < 4 || x >= PORTRAIT_WIDTH - 4 || y >= PORTRAIT_HEIGHT - 4) {
                color = 0xffff;
            }
            pixels[y * PORTRAIT_WIDTH + x] = color;
        }
    }

    memset(texture->data, 0, texture->size);
    portrait_pack_rgb565(texture->data, pixels);
    free(pixels);
    C3D_TexFlush(texture);
    C3D_TexSetFilter(texture, GPU_NEAREST, GPU_NEAREST);
    return true;
}

static void init_board(void) {
    for (int y=0;y<GRID_H;y++) {
        for (int x=0;x<GRID_W;x++) {
            board[y][x] = (x==0 || y==0 || x==GRID_W-1 || y==GRID_H-1) ? 1 : 0;
        }
    }
    for (int x=3;x<16;x++) board[10][x]=1;
    board[10][9]=0;
}

static int show_init_error(const char *message) {
    printf("%s\nSTART: exit\n", message);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
    gfxExit();
    return 1;
}

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) {
        return show_init_error("Citro3D init failed");
    }
    if (!C2D_Init(DIAGNOSTIC_OBJECTS)) {
        C3D_Fini();
        return show_init_error("Citro2D init failed");
    }
    C2D_Prepare();
    C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    if (!top) {
        C2D_Fini();
        C3D_Fini();
        return show_init_error("Screen target failed");
    }
    init_board();
    int player_x=2, player_y=2;
#ifdef DRUSH_DEBUG
    unsigned int frames = 0;
#endif
    printf("DiamondRush3DS - diagnostic POC\n");
    printf("Not the commercial game.\n");
    printf("D-pad: move, START: exit\n");
    printf("ARMv6K baseline\n");
    printf("SELECT: portrait test\n");
    C3D_Tex portrait_texture;
    bool portrait_loaded = false;
    bool show_portrait = false;
    const Tex3DS_SubTexture portrait_region = {
        .width = PORTRAIT_WIDTH,
        .height = PORTRAIT_HEIGHT,
        .left = 0.0f,
        .top = 1.0f,
        .right = (float)PORTRAIT_WIDTH / PORTRAIT_TEXTURE_WIDTH,
        .bottom = 1.0f - (float)PORTRAIT_HEIGHT / PORTRAIT_TEXTURE_HEIGHT,
    };
    const u32 bg=C2D_Color32(22,28,42,255);
    const u32 wall=C2D_Color32(78,125,116,255);
    const u32 floor=C2D_Color32(34,46,65,255);
    const u32 character=C2D_Color32(248,213,91,255);
    while (aptMainLoop()) {
        hidScanInput();
        const u32 pressed=hidKeysDown();
        if (pressed & KEY_START) break;
        if (pressed & KEY_SELECT) {
            if (!portrait_loaded) {
                portrait_loaded = init_portrait_test(&portrait_texture);
            }
            if (portrait_loaded) {
                show_portrait = !show_portrait;
            } else {
                printf("\x1b[9;1HPortrait texture allocation failed");
            }
        }
        if (!show_portrait) {
            int nx=player_x, ny=player_y;
            if (pressed & KEY_DUP) --ny;
            else if (pressed & KEY_DDOWN) ++ny;
            else if (pressed & KEY_DLEFT) --nx;
            else if (pressed & KEY_DRIGHT) ++nx;
            if (nx >= 0 && nx < GRID_W && ny >=0 && ny < GRID_H && !board[ny][nx]) {
                player_x=nx; player_y=ny;
            }
        }
        if (!C3D_FrameBegin(C3D_FRAME_SYNCDRAW)) continue;
        C2D_TargetClear(top, bg);
        C2D_SceneBegin(top);
        if (show_portrait) {
            C2D_Image image = { &portrait_texture, &portrait_region };
            C2D_DrawImageAt(image, (400 - PORTRAIT_OUTPUT_WIDTH) / 2, 0, 0, NULL,
                            (float)PORTRAIT_OUTPUT_WIDTH / PORTRAIT_WIDTH,
                            (float)PORTRAIT_OUTPUT_HEIGHT / PORTRAIT_HEIGHT);
        } else {
            for (int y=0;y<GRID_H;y++) {
                for (int x=0;x<GRID_W;x++) {
                    C2D_DrawRectSolid(40+x*TILE, y*TILE, 0, TILE-1, TILE-1, board[y][x]?wall:floor);
                }
            }
            C2D_DrawRectSolid(40+player_x*TILE+2,player_y*TILE+2,0, TILE-4,TILE-4,character);
        }
        C3D_FrameEnd(0);
#ifdef DRUSH_DEBUG
        ++frames;
        if ((frames % 120)==0) {
            printf("\x1b[5;1HFrames: %u  Pos: %d,%d   ",frames,player_x,player_y);
            printf("\x1b[7;1HPrevious GPU: %.2f ms   ", C3D_GetDrawingTime());
            printf("\x1b[8;1HCPU submit: %.2f ms   ", C3D_GetProcessingTime());
        }
#endif
    }
    // A blocking frame begin waits for the GPU queue before freeing its inputs.
    if (C3D_FrameBegin(0)) C3D_FrameEnd(0);
    if (portrait_loaded) C3D_TexDelete(&portrait_texture);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
