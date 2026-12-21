#include <gccore.h>
#include <wiiuse/wpad.h>
#include <fat.h>
#include <malloc.h>
#include <ogc/lwp_watchdog.h>
#include <ogc/console.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../smoothie3ds/source/game.h"
#include "display.h"
#include "media.h"

#define SCREEN_W 640
#define SCREEN_H 480
#define SCENE_H 384
#define UI_Y SCENE_H
#define FIFO_SIZE (256 * 1024)

static Game game;
static GXRModeObj *screen_mode;
static void *framebuffer;
static void *fifo_buffer;
static uint8_t *screen_rgb;
static uint8_t *scene_fb;
static uint16_t *texture_data;
static int active_row;
static int active_index;
static int pointer_x;
static int pointer_y;
static int pointer_valid;
static int drag_active;
static int drag_row;
static int drag_index;

const char *asset_dir = "sd:/apps/smoothie/romfs/";
char asset_error[320];

static void draw_texture(void);

void wii_display_rgb(const uint8_t *rgb, int width, int height)
{
    if (!rgb || width <= 0 || height <= 0) return;
    memset(screen_rgb, 0, SCREEN_W * SCREEN_H * 3);

    float scale_x = (float)SCREEN_W / width;
    float scale_y = (float)SCREEN_H / height;
    float scale = scale_x < scale_y ? scale_x : scale_y;
    int draw_w = (int)(width * scale);
    int draw_h = (int)(height * scale);
    int offset_x = (SCREEN_W - draw_w) / 2;
    int offset_y = (SCREEN_H - draw_h) / 2;

    for (int y = 0; y < draw_h; y++) {
        int sy = y * height / draw_h;
        for (int x = 0; x < draw_w; x++) {
            int sx = x * width / draw_w;
            const uint8_t *src = rgb + ((size_t)sy * width + sx) * 3;
            uint8_t *dst = screen_rgb + ((size_t)(y + offset_y) * SCREEN_W + x + offset_x) * 3;
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
        }
    }
    draw_texture();
}

static size_t texture_index(int x, int y)
{
    size_t tile = (size_t)(y / 4) * (SCREEN_W / 4) + (x / 4);
    return tile * 16 + (y % 4) * 4 + (x % 4);
}

static void draw_texture(void)
{
    GXTexObj texture;
    Mtx model;
    Mtx44 projection;

    for (int y = 0; y < SCREEN_H; y++) {
        for (int x = 0; x < SCREEN_W; x++) {
            const uint8_t *p = screen_rgb + ((size_t)y * SCREEN_W + x) * 3;
            texture_data[texture_index(x, y)] =
                (uint16_t)(((p[0] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[2] >> 3));
        }
    }

    DCFlushRange(texture_data, SCREEN_W * SCREEN_H * sizeof(uint16_t));
    GX_InvalidateTexAll();
    GX_InitTexObj(&texture, texture_data, SCREEN_W, SCREEN_H, GX_TF_RGB565,
                  GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InitTexObjFilterMode(&texture, GX_NEAR, GX_NEAR);
    GX_LoadTexObj(&texture, GX_TEXMAP0);

    guMtxIdentity(model);
    GX_LoadPosMtxImm(model, GX_PNMTX0);
    guOrtho(projection, 0, SCREEN_H, 0, SCREEN_W, 0, 100);
    GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);

    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    GX_Position2f32(0, 0);             GX_TexCoord2f32(0, 0);
    GX_Position2f32(SCREEN_W, 0);      GX_TexCoord2f32(1, 0);
    GX_Position2f32(SCREEN_W, SCREEN_H); GX_TexCoord2f32(1, 1);
    GX_Position2f32(0, SCREEN_H);      GX_TexCoord2f32(0, 1);
    GX_End();
    GX_DrawDone();
    GX_CopyDisp(framebuffer, GX_TRUE);
    GX_Flush();
    VIDEO_SetNextFramebuffer(framebuffer);
    VIDEO_Flush();
    VIDEO_WaitVSync();
}

static int gx_init(void)
{
    GXColor clear = {0, 0, 0, 255};
    Mtx44 projection;

    VIDEO_Init();
    screen_mode = VIDEO_GetPreferredMode(NULL);
    framebuffer = MEM_K0_TO_K1(SYS_AllocateFramebuffer(screen_mode));
    if (!framebuffer) return 0;
    VIDEO_Configure(screen_mode);
    VIDEO_SetNextFramebuffer(framebuffer);
    VIDEO_SetBlack(FALSE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (screen_mode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();

    console_init(framebuffer, 20, 20, screen_mode->fbWidth,
                 screen_mode->xfbHeight, screen_mode->fbWidth * VI_DISPLAY_PIX_SZ);
    fifo_buffer = memalign(32, FIFO_SIZE);
    if (!fifo_buffer) return 0;
    memset(fifo_buffer, 0, FIFO_SIZE);
    GX_Init(fifo_buffer, FIFO_SIZE);
    GX_SetCopyClear(clear, 0x00ffffff);
    GX_SetViewport(0, 0, screen_mode->fbWidth, screen_mode->efbHeight, 0, 1);
    GX_SetDispCopyYScale((f32)screen_mode->xfbHeight / screen_mode->efbHeight);
    GX_SetScissor(0, 0, screen_mode->fbWidth, screen_mode->efbHeight);
    GX_SetDispCopySrc(0, 0, screen_mode->fbWidth, screen_mode->efbHeight);
    GX_SetDispCopyDst(screen_mode->fbWidth, screen_mode->xfbHeight);
    GX_SetCopyFilter(screen_mode->aa, screen_mode->sample_pattern, GX_TRUE, screen_mode->vfilter);
    GX_SetFieldMode(screen_mode->field_rendering,
                    (screen_mode->viHeight == 2 * screen_mode->xfbHeight) ? GX_ENABLE : GX_DISABLE);
    GX_SetCullMode(GX_CULL_NONE);
    GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GX_SetNumChans(1);
    GX_SetNumTexGens(1);
    GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL);
    GX_SetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    guOrtho(projection, 0, SCREEN_H, 0, SCREEN_W, 0, 100);
    GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);
    GX_SetDispCopyGamma(GX_GM_1_0);

    screen_rgb = malloc(SCREEN_W * SCREEN_H * 3);
    scene_fb = malloc(400 * 240 * 3);
    texture_data = memalign(32, SCREEN_W * SCREEN_H * sizeof(uint16_t));
    return screen_rgb && scene_fb && texture_data;
}

static void pixel(int x, int y, int r, int g, int b, int alpha)
{
    if ((unsigned)x >= SCREEN_W || (unsigned)y >= SCREEN_H || alpha <= 0) return;
    uint8_t *p = screen_rgb + ((size_t)y * SCREEN_W + x) * 3;
    p[0] = (p[0] * (255 - alpha) + r * alpha) / 255;
    p[1] = (p[1] * (255 - alpha) + g * alpha) / 255;
    p[2] = (p[2] * (255 - alpha) + b * alpha) / 255;
}

static void fill(int x, int y, int w, int h, int r, int g, int b)
{
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            pixel(xx, yy, r, g, b, 255);
}

static void ui_text(int x, int y, const char *value, int r, int g, int b, float scale)
{
    const Font *font = &game.font;
    for (; *value; value++) {
        if (*value < 32 || *value > 126) continue;
        int index = *value - 32;
        int width = font->w[index];
        const uint8_t *glyph = font->g[index];
        int dw = (int)(width * scale + 0.5f);
        int dh = (int)(font->h * scale + 0.5f);
        for (int dx = 0; dx < dw; dx++) {
            int sx = (int)(dx / scale);
            for (int dy = 0; dy < dh; dy++) {
                int sy = (int)(dy / scale);
                pixel(x + dx, y + dy, r, g, b, glyph[sx * font->h + sy]);
            }
        }
        x += dw;
    }
}

static void ui_button(int x, int y, int w, const char *label)
{
    fill(x, y, w, 25, 38, 52, 122);
    ui_text(x + 5, y + 6, label, 255, 244, 214, 0.75f);
}

static void sprite(int x, int y, const Spr *spr, int max_w, int max_h)
{
    float scale = 1.0f;
    if (spr->w > max_w) scale = (float)max_w / spr->w;
    if (spr->h * scale > max_h) scale = (float)max_h / spr->h;
    int dw = (int)(spr->w * scale);
    int dh = (int)(spr->h * scale);
    for (int dx = 0; dx < dw; dx++) {
        int sx = (int)(dx / scale);
        for (int dy = 0; dy < dh; dy++) {
            int sy = (int)(dy / scale);
            const uint8_t *p = spr->d + ((size_t)sx * spr->h + sy) * 4;
            pixel(x + dx, y + dy, p[0], p[1], p[2], p[3]);
        }
    }
}

static void draw_selector_row(int y, const char *label, int selected, int first,
                              const char *const *names)
{
    ui_text(8, y + 6, label, 255, 244, 214, 0.9f);
    for (int i = 0; i < 5; i++) {
        int x = 75 + i * 112;
        if (selected == i) fill(x, y + 1, 108, 30, 106, 92, 48);
        else fill(x, y + 1, 108, 30, 38, 52, 122);
        sprite(x + 3, y + 3, &game.ing[first + i], 26, 26);
        ui_text(x + 32, y + 8, names[i], 255, 244, 214, 0.65f);
    }
}

static void draw_ui(void)
{
    fill(0, UI_Y, SCREEN_W, SCREEN_H - UI_Y, 26, 35, 100);
    fill(0, UI_Y, SCREEN_W, 3, 114, 144, 232);
    if (game.state == ST_ASK) {
        ui_text(12, 395, "Keep blending the rest?", 255, 244, 214, 1.0f);
        ui_button(180, 424, 110, "YES (A)");
        ui_button(320, 424, 110, "NO (B)");
        return;
    }
    if (game.state == ST_WIN) {
        ui_text(12, 395, "Finished! Press A or PLUS to quit.", 255, 244, 214, 0.9f);
        return;
    }
    draw_selector_row(387, "FRUIT", active_row == 0 ? active_index : game.fruit,
                     0, FRUIT_NAME);
    draw_selector_row(418, "MEAT", active_row == 1 ? active_index : game.meat,
                     FRUIT_N, MEAT_NAME);
    ui_button(200, 451, 105, game.lid_on ? "LID: ON" : "LID: OFF");
    ui_button(318, 451, 105, "BLEND");
    ui_button(436, 451, 105, "CLEAR");
    ui_text(8, 455, "POINT", 190, 210, 245, 0.65f);
}

static void draw_pointer(void)
{
    if (!pointer_valid) return;
    for (int d = -9; d <= 9; d++) {
        pixel(pointer_x + d, pointer_y, 255, 255, 255, 255);
        pixel(pointer_x, pointer_y + d, 255, 255, 255, 255);
    }
    for (int d = -6; d <= 6; d++) {
        pixel(pointer_x + d, pointer_y, 235, 45, 45, 255);
        pixel(pointer_x, pointer_y + d, 235, 45, 45, 255);
    }
    if (drag_active) {
        int ingredient = drag_row == 0 ? drag_index : FRUIT_N + drag_index;
        sprite(pointer_x - 14, pointer_y - 14, &game.ing[ingredient], 28, 28);
    }
}

static void render_game(void)
{
    Surf top = {scene_fb, 400, 240};
    draw_top(&top, &game);
    for (int y = 0; y < SCENE_H; y++) {
        int sy = y * 240 / SCENE_H;
        for (int x = 0; x < SCREEN_W; x++) {
            int sx = x * 400 / SCREEN_W;
            const uint8_t *src = scene_fb + ((size_t)sx * 240 + (239 - sy)) * 3;
            uint8_t *dst = screen_rgb + ((size_t)y * SCREEN_W + x) * 3;
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
        }
    }
    draw_ui();
    draw_pointer();
    draw_texture();
}

static void select_fruit(int index)
{
    game_touch(&game, CELL_X(index) + CELL_W / 2, FRUIT_Y + CELL_H / 2);
}

static void select_meat(int index)
{
    game_touch(&game, CELL_X(index) + CELL_W / 2, MEAT_Y + CELL_H / 2);
}

static int pointer_item_index(int x)
{
    if (x < 75 || x >= 635) return -1;
    return (x - 75) / 112;
}

static void handle_pointer_click(void)
{
    if (!pointer_valid) return;
    if (game.state == ST_ASK) {
        if (pointer_y >= 424 && pointer_y < 449) {
            if (pointer_x >= 180 && pointer_x < 300) game_answer(&game, 1);
            else if (pointer_x >= 320 && pointer_x < 440) game_answer(&game, 0);
        }
        return;
    }
    if (game.state == ST_WIN) {
        game.quit = 1;
        return;
    }
    if (game.state != ST_IDLE) return;

    int index = pointer_item_index(pointer_x);
    if (index >= 0 && pointer_y >= 387 && pointer_y < 418) {
        active_row = 0;
        active_index = index;
        drag_active = 1;
        drag_row = 0;
        drag_index = index;
    } else if (index >= 0 && pointer_y >= 418 && pointer_y < 449) {
        active_row = 1;
        active_index = index;
        drag_active = 1;
        drag_row = 1;
        drag_index = index;
    } else if (pointer_y >= 451 && pointer_y < 476) {
        if (pointer_x >= 200 && pointer_x < 305)
            game_touch(&game, BTN_X(0) + BTN_W / 2, BTN_Y + BTN_H / 2);
        else if (pointer_x >= 318 && pointer_x < 423)
            game_touch(&game, BTN_X(1) + BTN_W / 2, BTN_Y + BTN_H / 2);
        else if (pointer_x >= 436 && pointer_x < 541)
            game_touch(&game, BTN_X(2) + BTN_W / 2, BTN_Y + BTN_H / 2);
    }
}

static int pointer_over_blender(void)
{
    return pointer_valid && pointer_x >= 240 && pointer_x < 420 &&
           pointer_y >= 120 && pointer_y < 360;
}

static void drop_ingredient(void)
{
    if (game.lid_on) {
        set_msg(&game, "Take the lid off first.", NULL);
        return;
    }
    if (drag_row == 0) {
        game.fruit = drag_index;
        game.fruit_in = 1;
        game.fly_f = 0;
        set_msg(&game, "Fruit added.", NULL);
        active_row = 1;
    } else {
        game.meat = drag_index;
        game.meat_in = 1;
        game.fly_m = 0;
        set_msg(&game, "Meat added.", NULL);
        active_row = 0;
    }
}

static void handle_input(u32 pressed, u32 held)
{
    ir_t ir;
    WPAD_IR(0, &ir);
    pointer_valid = ir.valid;
    if (pointer_valid) {
        pointer_x = (int)ir.x;
        pointer_y = (int)ir.y;
        if (pointer_x < 0) pointer_x = 0;
        if (pointer_x >= SCREEN_W) pointer_x = SCREEN_W - 1;
        if (pointer_y < 0) pointer_y = 0;
        if (pointer_y >= SCREEN_H) pointer_y = SCREEN_H - 1;

        int index = pointer_item_index(pointer_x);
        if (index >= 0 && pointer_y >= 387 && pointer_y < 418) {
            active_row = 0;
            active_index = index;
        } else if (index >= 0 && pointer_y >= 418 && pointer_y < 449) {
            active_row = 1;
            active_index = index;
        }
    }

    if (drag_active) {
        if (held & WPAD_BUTTON_A) return;
        if (pointer_over_blender() && game.state == ST_IDLE)
            drop_ingredient();
        drag_active = 0;
        return;
    }

    if (pressed & (WPAD_BUTTON_HOME | WPAD_BUTTON_PLUS)) {
        game.quit = 1;
        return;
    }
    if ((pressed & WPAD_BUTTON_A) && pointer_valid) {
        handle_pointer_click();
        return;
    }
    if (game.state == ST_ASK) {
        if (pressed & WPAD_BUTTON_A) game_answer(&game, 1);
        else if (pressed & WPAD_BUTTON_B) game_answer(&game, 0);
        return;
    }
    if (game.state == ST_WIN) {
        if (pressed & (WPAD_BUTTON_A | WPAD_BUTTON_PLUS)) game.quit = 1;
        return;
    }
    if (pressed & WPAD_BUTTON_UP) active_row = 0;
    if (pressed & WPAD_BUTTON_DOWN) active_row = 1;
    if (pressed & WPAD_BUTTON_LEFT) active_index = (active_index + 4) % 5;
    if (pressed & WPAD_BUTTON_RIGHT) active_index = (active_index + 1) % 5;
    if (game.state != ST_IDLE) return;

    if (pressed & WPAD_BUTTON_A) {
        if (active_row == 0) {
            select_fruit(active_index);
            active_row = 1;
        } else {
            select_meat(active_index);
            active_row = 0;
        }
    }
    if (pressed & WPAD_BUTTON_B)
        game_touch(&game, BTN_X(0) + BTN_W / 2, BTN_Y + BTN_H / 2);
    if (pressed & WPAD_BUTTON_1)
        game_touch(&game, BTN_X(1) + BTN_W / 2, BTN_Y + BTN_H / 2);
    if (pressed & WPAD_BUTTON_2)
        game_touch(&game, BTN_X(2) + BTN_W / 2, BTN_Y + BTN_H / 2);
}

static int find_asset_directory(void)
{
    static const char *const candidates[] = {
        "sd:/apps/smoothie/romfs/",
        "sd:/SmoothieOperator-Wii/apps/smoothie/romfs/",
        "sd:/romfs/"
    };
    for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; i++) {
        char path[192];
        snprintf(path, sizeof path, "%sblender_00.bin", candidates[i]);
        FILE *file = fopen(path, "rb");
        if (file) {
            fclose(file);
            asset_dir = candidates[i];
            return 1;
        }
    }
    snprintf(asset_error, sizeof asset_error,
             "Cannot find blender_00.bin in SD app romfs folder");
    return 0;
}

int main(void)
{
    if (!gx_init()) {
        printf("Unable to initialize Wii graphics memory.\n");
        return 1;
    }
    WPAD_Init();
    WPAD_SetDataFormat(0, WPAD_FMT_BTNS_ACC_IR);
    WPAD_SetVRes(0, SCREEN_W, SCREEN_H);
    if (!fatInitDefault()) {
        printf("Could not mount the SD card.\n");
        return 1;
    }
    if (!find_asset_directory() || !game_init(&game)) {
        printf("Smoothie asset error:\n%s\n", asset_error);
        return 1;
    }

    active_row = 0;
    active_index = 0;
    wii_play_movie("intro", 15);

    while (SYS_MainLoop() && !game.quit) {
        WPAD_ScanPads();
        handle_input(WPAD_ButtonsDown(0), WPAD_ButtonsHeld(0));
        if (game.quit) break;

        if (game.cutscene) {
            game.cutscene = 0;
            wii_play_cutscene("dry_cleaned", 81, 15);
            clear_blender(&game);
            set_msg(&game, "Don't forget to put the lid on!", NULL);
        }

        game_update(&game);
        if (game.play_call) {
            int call = game.play_call;
            game.play_call = 0;
            wii_play_movie(call == 1 ? "call1" : "call2", 15);
            if (call == 2) game.state = ST_ASK;
        }
        if (game.play_end) {
            game.play_end = 0;
            wii_play_movie("ending", 15);
        }

        render_game();
    }

    fatUnmount("sd:");
    return 0;
}
