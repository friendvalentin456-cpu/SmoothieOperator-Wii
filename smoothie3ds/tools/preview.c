// PC preview: renders game states to PPM files using the exact same code as the 3DS build.
// Build/run from the project root:  gcc -O2 -o tools/preview tools/preview.c -lm && ./tools/preview
#define ASSET_DIR "romfs/"
#include "../source/game.h"
static void dump(Surf *s, const char *name) {
    FILE *f = fopen(name, "wb"); fprintf(f, "P6\n%d 240\n255\n", s->w);
    for (int y = 0; y < 240; y++) for (int x = 0; x < s->w; x++) { uint8_t *p = px(s, x, y); fputc(p[2], f); fputc(p[1], f); fputc(p[0], f); }
    fclose(f);
}
static Surf top, bot; static Game g;
static void frame(const char *tag) {
    char n[64]; draw_top(&top, &g); draw_bottom(&bot, &g);
    snprintf(n, sizeof n, "preview/%s_top.ppm", tag); dump(&top, n); snprintf(n, sizeof n, "preview/%s_bot.ppm", tag); dump(&bot, n);
}
static void run(int n) { for (int i = 0; i < n; i++) game_update(&g); }
int main(void) {
    top.w = 400; top.h = 240; top.fb = calloc(400 * 240, 3); bot.w = 320; bot.h = 240; bot.fb = calloc(320 * 240, 3);
    if (!game_init(&g)) { fprintf(stderr, "asset load failed\n"); return 1; }
    frame("a_start");
    game_touch(&g, CELL_X(2) + 5, FRUIT_Y + 5); run(10); frame("b_flying");
    run(30); game_touch(&g, CELL_X(0) + 5, MEAT_Y + 5); run(40); frame("c_two_items");
    game_touch(&g, BTN_X(1) + 5, BTN_Y + 5); frame("d_no_lid_msg");
    game_touch(&g, BTN_X(0) + 5, BTN_Y + 5); run(10); frame("e_lid_moving"); run(30); frame("f_lid_on");
    game_touch(&g, BTN_X(1) + 5, BTN_Y + 5); run(60); frame("g_blending"); run(200); frame("h_done");
    run(200); frame("i_reset");
    return 0;
}
