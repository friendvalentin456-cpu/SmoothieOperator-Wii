// Blending stage: game rules + drawing. Pure C (no libctru) so it can be previewed on a PC.
#pragma once
#include "gfx.h"
#include <math.h>

#define FRUIT_N 5
#define MEAT_N  5
// Number of different smoothies the player must discover. Set this to your real
// number (the original 3DS build used 19) and edit combo_allowed() if some pairs are not valid.
#ifndef TOTAL_COMBOS
#define TOTAL_COMBOS (FRUIT_N * MEAT_N)
#endif

// Story beats: the phone calls play right after the 4th and 9th NEW smoothie; after the second
// call a menu asks whether to keep going (YES = keep blending until all TOTAL_COMBOS, NO = ending).
#define CALL1_AT 4
#define CALL2_AT 9

#define BLEND_FRAMES 26     // blender_00 no lid, 01 lid on, 02..22 blending loop, 23..25 finished smoothie
#ifndef BLEND_TICKS_PER_FRAME
#define BLEND_TICKS_PER_FRAME 4
#endif
#define FLY_TICKS    22
#define RESULT_TICKS 170

static const char *FRUIT_NAME[FRUIT_N] = {"Apple", "Banana", "Pineapple", "Strawberry", "Watermelon"};
static const char *MEAT_NAME[MEAT_N]   = {"Bacon", "Chicken", "Ham", "Hamburger", "Sausage"};
static const char *FILE_NAME[FRUIT_N + MEAT_N] = {"apple", "banana", "pineapple", "strawberry", "watermelon",
                                                  "bacon", "chicken", "ham", "hamburger", "sausage"};

// layout of the bottom (touch) screen
#define CELL_W 60
#define CELL_H 58
#define CELL_X(i) (6 + (i) * 62)
#define FRUIT_Y 34
#define MEAT_Y  112
#define BTN_Y   180
#define BTN_W   96
#define BTN_H   40
#define BTN_X(i) (8 + (i) * 104)

// layout of the top screen
#define BLENDER_X 166
#define BLENDER_Y 89
#define LID_REST_X 250
#define LID_REST_Y 172
#define LID_ON_X   178
#define LID_ON_Y   91

enum { ST_IDLE, ST_BLEND, ST_RESULT, ST_ASK, ST_WIN };

typedef struct {
    Spr blender[BLEND_FRAMES], lid, ing[10], sm[10];
    Font font; uint8_t *backdrop; int ok;
    int fruit, meat, fruit_in, meat_in, fly_f, fly_m;
    int lid_on, lid_anim; float lid_t;
    int state, bt, rt, shown_frame;
    uint8_t found[FRUIT_N][MEAT_N]; int found_n;
    char msg[80], sub[80]; int msg_t;
    int quit, tick;
    int play_end;               // set when the last smoothie is made: main.c plays the ending montage
    int cutscene;               // set when the lid-off splatter cutscene should play (main.c plays it)
    int play_call;              // 1 or 2: main.c plays call1/call2 (set after smoothie CALL1_AT / CALL2_AT)
    uint8_t call_done[2];       // each call only ever plays once
} Game;

static void set_msg(Game *g, const char *a, const char *b) {
    snprintf(g->msg, sizeof g->msg, "%s", a); snprintf(g->sub, sizeof g->sub, "%s", b ? b : ""); g->msg_t = 260;
}

static int game_init(Game *g) {
    memset(g, 0, sizeof *g); g->fruit = g->meat = -1; g->ok = 0;
    char n[32];
    for (int i = 0; i < BLEND_FRAMES; i++) { snprintf(n, sizeof n, "blender_%02d", i); if (!load_spr(&g->blender[i], n)) return 0; }
    if (!load_spr(&g->lid, "lid")) return 0;
    for (int i = 0; i < 10; i++) {
        snprintf(n, sizeof n, "ing_%s", FILE_NAME[i]); if (!load_spr(&g->ing[i], n)) return 0;
        snprintf(n, sizeof n, "sm_%s", FILE_NAME[i]);  if (!load_spr(&g->sm[i], n)) return 0;
    }
    if (!load_font(&g->font)) return 0;
    char path[256];
#ifdef WII_APP
    snprintf(path, sizeof path, "%sbackdrop.bin", asset_dir);
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(asset_error, 320, "Cannot open %s", path); return 0; }
#else
    snprintf(path, sizeof path, ASSET_DIR "backdrop.bin");
    FILE *f = fopen(path, "rb"); if (!f) return 0;
#endif
    g->backdrop = malloc(400 * 240 * 3);
    if (!g->backdrop || fread(g->backdrop, 1, 400 * 240 * 3, f) != 400 * 240 * 3) {
#ifdef WII_APP
        snprintf(asset_error, 320, "Cannot read complete %s", path);
#endif
        fclose(f); return 0;
    }
    fclose(f);
    set_msg(g, "Select a fruit and meat, then add the lid.", NULL);
    g->ok = 1; return 1;
}

static void clear_blender(Game *g) {
    g->fruit = g->meat = -1; g->fruit_in = g->meat_in = 0; g->fly_f = g->fly_m = 0;
    g->lid_on = 0; g->lid_anim = 0; g->lid_t = 0; g->state = ST_IDLE; g->bt = g->rt = 0;
}

static int inside(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }

// "keep going?" menu (bottom screen buttons)
#define ASK_W 120
#define ASK_H 56
#define ASK_Y 112
#define ASK_YES_X 28
#define ASK_NO_X  172

// answer the menu: YES keeps blending, NO jumps to the ending
static void game_answer(Game *g, int yes) {
    if (g->state != ST_ASK) return;
    if (yes) {
        g->state = ST_IDLE;
        char line[80]; snprintf(line, sizeof line, "%d more to find. Keep blending!", TOTAL_COMBOS - g->found_n);
        set_msg(g, line, NULL);
    } else {
        g->state = ST_WIN; g->play_end = 1;
    }
}

// call once when the touch screen is first pressed (x,y in bottom-screen pixels)
static void game_touch(Game *g, int x, int y) {
    if (g->state == ST_WIN) { g->quit = 1; return; }
    if (g->state == ST_ASK) {
        if (inside(x, y, ASK_YES_X, ASK_Y, ASK_W, ASK_H)) game_answer(g, 1);
        else if (inside(x, y, ASK_NO_X, ASK_Y, ASK_W, ASK_H)) game_answer(g, 0);
        return;
    }
    if (g->state != ST_IDLE) return;
    for (int i = 0; i < FRUIT_N; i++) {
        if (inside(x, y, CELL_X(i), FRUIT_Y, CELL_W, CELL_H)) {
            if (g->lid_on) { set_msg(g, "Take the lid off first.", NULL); return; }
            g->fruit = i; g->fruit_in = 0; g->fly_f = 1; set_msg(g, "Fruit added.", NULL); return;
        }
        if (inside(x, y, CELL_X(i), MEAT_Y, CELL_W, CELL_H)) {
            if (g->lid_on) { set_msg(g, "Take the lid off first.", NULL); return; }
            g->meat = i; g->meat_in = 0; g->fly_m = 1; set_msg(g, "Meat added.", NULL); return;
        }
    }
    if (inside(x, y, BTN_X(0), BTN_Y, BTN_W, BTN_H)) {            // lid
        g->lid_on = !g->lid_on; g->lid_anim = 1;
        set_msg(g, g->lid_on ? "Lid secured." : "Lid removed.", NULL);
    } else if (inside(x, y, BTN_X(2), BTN_Y, BTN_W, BTN_H)) {     // clear
        clear_blender(g); set_msg(g, "Blender cleared.", NULL);
    } else if (inside(x, y, BTN_X(1), BTN_Y, BTN_W, BTN_H)) {     // blend
        if (g->fruit < 0 || g->meat < 0) {
            if (g->fruit < 0 && g->meat < 0 && !g->lid_on) set_msg(g, "Choose fruit, meat, and secure the lid.", NULL);
            else set_msg(g, "Choose one fruit and one meat.", NULL);
        } else if (!g->lid_on) g->cutscene = 1;                   // lid off: splatter cutscene, handled in main.c
        else if (g->lid_anim) set_msg(g, "Oops! Put the lid on first.", NULL);
        else { g->state = ST_BLEND; g->bt = 0; g->msg_t = 0; }
    }
}

// call 60 times per second
static void game_update(Game *g) {
    g->tick++; if (g->msg_t > 0) g->msg_t--;
    if (g->lid_anim) {
        g->lid_t += g->lid_on ? 1.0f / 20 : -1.0f / 20;
        if (g->lid_t >= 1) { g->lid_t = 1; g->lid_anim = 0; } else if (g->lid_t <= 0) { g->lid_t = 0; g->lid_anim = 0; }
    }
    if (g->fly_f) { if (++g->fly_f > FLY_TICKS) { g->fly_f = 0; g->fruit_in = 1; } }
    if (g->fly_m) { if (++g->fly_m > FLY_TICKS) { g->fly_m = 0; g->meat_in = 1; } }
    if (g->state == ST_BLEND) {
        const int loop = 21 * BLEND_TICKS_PER_FRAME, loops = 2;
        g->bt++;
        if (g->bt < loop * loops) g->shown_frame = 2 + (g->bt / BLEND_TICKS_PER_FRAME) % 21;
        else if (g->bt < loop * loops + 30) g->shown_frame = 23 + (g->bt - loop * loops) / 10;
        else {
            g->state = ST_RESULT; g->rt = 0; g->shown_frame = 25;
            char line[80]; snprintf(line, sizeof line, "%s + %s", FRUIT_NAME[g->fruit], MEAT_NAME[g->meat]);
            if (g->found[g->fruit][g->meat]) set_msg(g, line, "You already made that smoothie!");
            else {
                g->found[g->fruit][g->meat] = 1; g->found_n++;
                set_msg(g, line, "Smoothie made! Try another combination.");
            }
        }
    } else if (g->state == ST_RESULT) {
        if (++g->rt > RESULT_TICKS) {
            clear_blender(g);
            if (g->found_n >= TOTAL_COMBOS) { g->state = ST_WIN; g->play_end = 1; }
            else if (g->found_n == CALL1_AT && !g->call_done[0]) { g->call_done[0] = 1; g->play_call = 1; }
            else if (g->found_n == CALL2_AT && !g->call_done[1]) { g->call_done[1] = 1; g->play_call = 2; }
        }
    }
}

// ------------------------------------------------------------------ drawing
static float ease(float t) { return t * t * (3 - 2 * t); }

static void banner(Surf *s, const Game *g, int y) {
    if (g->msg_t <= 0 || !g->msg[0]) return;
    int w = text_w(&g->font, g->msg); int w2 = g->sub[0] ? text_w(&g->font, g->sub) : 0; if (w2 > w) w = w2;
    int h = g->sub[0] ? 42 : 26, x = 200 - (w + 28) / 2;
    fill_rrect(s, x - 1, y - 1, w + 30, h + 2, 8, 26, 35, 100, 255);
    fill_rrect(s, x, y, w + 28, h, 8, 255, 244, 214, 255);
    text_c(s, &g->font, 200, y + 4, g->msg, 26, 35, 100);
    if (g->sub[0]) text_c(s, &g->font, 200, y + 22, g->sub, 190, 70, 50);
}

static void draw_top(Surf *s, const Game *g) {
    memcpy(s->fb, g->backdrop, 400 * 240 * 3);
    char buf[64];
    snprintf(buf, sizeof buf, "Blends %d/%d", g->found_n, TOTAL_COMBOS);
    int tw = text_w(&g->font, buf);
    fill_rrect(s, 8, 8, tw + 16, 24, 7, 255, 244, 214, 255);
    text(s, &g->font, 16, 12, buf, 26, 35, 100);

    int seated = g->lid_on && !g->lid_anim;
    int bidx = seated ? 1 : 0;
    if (g->state == ST_BLEND || g->state == ST_RESULT) bidx = g->shown_frame;
    int shake_x = 0, shake_y = 0;
    if (g->state == ST_BLEND && g->shown_frame <= 22) { shake_x = (g->bt % 4 < 2) ? -1 : 1; shake_y = (g->bt % 6 < 3) ? 0 : 1; }

    // ingredients inside the jar (drawn first, the glass sits on top of them)
    if (g->state == ST_IDLE || g->state == ST_WIN) {
        if (g->fruit >= 0 && g->fruit_in) { const Spr *p = &g->sm[g->fruit];          blit(s, p, 198 - p->w / 2, 148 - p->h / 2); }
        if (g->meat  >= 0 && g->meat_in)  { const Spr *p = &g->sm[FRUIT_N + g->meat]; blit(s, p, 202 - p->w / 2, 130 - p->h / 2); }
    }
    blit(s, &g->blender[bidx], BLENDER_X + shake_x, BLENDER_Y + shake_y);

    // lid
    if (g->state == ST_IDLE && !seated) {
        float t = ease(g->lid_t);
        int lx = LID_REST_X + (int)((LID_ON_X - LID_REST_X) * t);
        int ly = LID_REST_Y + (int)((LID_ON_Y - LID_REST_Y) * t) - (int)(28 * sinf(3.14159f * t));
        blit(s, &g->lid, lx, ly);
    }
    // ingredients flying into the jar
    if (g->fly_f) { float t = (float)g->fly_f / FLY_TICKS; const Spr *p = &g->sm[g->fruit];
        int x = (int)(330 + (198 - 330) * t) - p->w / 2, y = (int)(150 + (110 - 150) * t - 60 * sinf(3.14159f * t)) - p->h / 2; blit(s, p, x, y); }
    if (g->fly_m) { float t = (float)g->fly_m / FLY_TICKS; const Spr *p = &g->sm[FRUIT_N + g->meat];
        int x = (int)(70 + (202 - 70) * t) - p->w / 2, y = (int)(150 + (110 - 150) * t - 60 * sinf(3.14159f * t)) - p->h / 2; blit(s, p, x, y); }

    if (g->state == ST_WIN) {
        fill_rrect(s, 40, 70, 320, 80, 12, 26, 35, 100, 255);
        fill_rrect(s, 43, 73, 314, 74, 10, 255, 244, 214, 255);
        if (g->found_n >= TOTAL_COMBOS) snprintf(buf, sizeof buf, "YOU MADE ALL %d SMOOTHIES!", TOTAL_COMBOS);
        else snprintf(buf, sizeof buf, "YOU MADE %d SMOOTHIES!", g->found_n);
        text_c(s, &g->font, 200, 88, buf, 26, 35, 100);
        text_c(s, &g->font, 200, 112, "Tap or press A to exit.", 190, 70, 50);
    } else if (g->state == ST_ASK) {
        fill_rrect(s, 30, 64, 340, 96, 12, 26, 35, 100, 255);
        fill_rrect(s, 33, 67, 334, 90, 10, 255, 244, 214, 255);
        snprintf(buf, sizeof buf, "You've made %d of %d smoothies!", g->found_n, TOTAL_COMBOS);
        text_c(s, &g->font, 200, 78, buf, 26, 35, 100);
        text_c(s, &g->font, 200, 102, "Keep blending the rest?", 190, 70, 50);
        text_c(s, &g->font, 200, 128, "A = Yes     B = No", 26, 35, 100);
    } else banner(s, g, 192);
}

static void button(Surf *s, const Game *g, int i, const char *label, int dim) {
    int x = BTN_X(i), y = BTN_Y;
    fill_rrect(s, x, y + 3, BTN_W, BTN_H, 8, 90, 35, 10, 255);
    fill_rrect(s, x, y, BTN_W, BTN_H, 8, dim ? 120 : 196, dim ? 80 : 88, dim ? 50 : 26, 255);
    fill_rrect(s, x + 3, y + 3, BTN_W - 6, BTN_H / 2 - 2, 6, dim ? 140 : 222, dim ? 100 : 120, dim ? 70 : 54, 255);
    text_c(s, &g->font, x + BTN_W / 2, y + 11, label, 255, 244, 190);
}

static void cell(Surf *s, const Game *g, int x, int y, int idx, int selected) {
    if (selected) fill_rrect(s, x - 2, y - 2, CELL_W + 4, CELL_H + 4, 9, 255, 212, 70, 255);
    fill_rrect(s, x, y, CELL_W, CELL_H, 8, selected ? 54 : 38, selected ? 70 : 52, selected ? 150 : 122, 255);
    fill_ellipse(s, x + CELL_W / 2, y + 42, 26, 9, 160, 156, 128, 255);
    fill_ellipse(s, x + CELL_W / 2, y + 40, 26, 9, 214, 209, 178, 255);
    fill_ellipse(s, x + CELL_W / 2, y + 40, 19, 6, 196, 191, 160, 255);
    const Spr *p = &g->ing[idx];
    blit(s, p, x + (CELL_W - p->w) / 2, y + 38 - p->h + 3);
}

static void ask_button(Surf *s, const Game *g, int x, const char *label, int r, int gr, int b) {
    fill_rrect(s, x, ASK_Y + 4, ASK_W, ASK_H, 10, 20, 20, 40, 255);
    fill_rrect(s, x, ASK_Y, ASK_W, ASK_H, 10, r, gr, b, 255);
    fill_rrect(s, x + 4, ASK_Y + 4, ASK_W - 8, ASK_H / 2 - 3, 7, r + 30 > 255 ? 255 : r + 30, gr + 30 > 255 ? 255 : gr + 30, b + 30 > 255 ? 255 : b + 30, 255);
    text_c(s, &g->font, x + ASK_W / 2, ASK_Y + ASK_H / 2 - 6, label, 255, 255, 255);
}

static void draw_bottom(Surf *s, const Game *g) {
    fill_rect(s, 0, 0, 320, 240, 26, 35, 100, 255);
    fill_rect(s, 0, 0, 320, 4, 114, 144, 232, 255);
    if (g->state == ST_ASK) {
        fill_rrect(s, 40, 30, 240, 56, 10, 255, 244, 214, 255);
        text_c(s, &g->font, 160, 40, "Keep blending the rest", 26, 35, 100);
        text_c(s, &g->font, 160, 60, "of the smoothies?", 26, 35, 100);
        ask_button(s, g, ASK_YES_X, "YES", 60, 150, 70);
        ask_button(s, g, ASK_NO_X, "NO", 190, 60, 50);
        return;
    }
    fill_rrect(s, 8, 10, 64, 20, 5, 255, 244, 214, 255); text_c(s, &g->font, 40, 12, "FRUIT", 200, 80, 70);
    fill_rrect(s, 8, 88, 64, 20, 5, 255, 244, 214, 255); text_c(s, &g->font, 40, 90, "MEAT", 200, 80, 70);
    for (int i = 0; i < FRUIT_N; i++) cell(s, g, CELL_X(i), FRUIT_Y, i, g->fruit == i);
    for (int i = 0; i < MEAT_N; i++)  cell(s, g, CELL_X(i), MEAT_Y, FRUIT_N + i, g->meat == i);
    int busy = g->state != ST_IDLE;
    button(s, g, 0, g->lid_on ? "LID: ON" : "LID: OFF", busy);
    button(s, g, 1, "BLEND", busy);
    button(s, g, 2, "CLEAR", busy);
    text_c(s, &g->font, 160, 224, "START exits", 150, 170, 235);
}
