// Smoothie Operator - blending stage (Nintendo 3DS)
#include <3ds.h>
#include "game.h"
#include "cutscene.h"
#include "movie.h"

static Game game;

int main(void) {
    gfxInitDefault();
    romfsInit();

    if (!game_init(&game)) {
        consoleInit(GFX_TOP, NULL);
        printf("Could not load the game assets (romfs).\n\nPress START to exit.\n");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
        }
        romfsExit(); gfxExit();
        return 0;
    }

    Surf top = { NULL, 400, 240 }, bot = { NULL, 320, 240 };

    movie_play("intro", 15);          // Ruff's intro (A / B / touch skips); the phone calls play later, after smoothie #4 and #9

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        if (down & KEY_START) break;
        if (down & KEY_A && game.state == ST_WIN) game.quit = 1;
        if (game.state == ST_ASK) {  // "keep blending?" menu: A / touch YES, B / touch NO
            if (down & KEY_A) game_answer(&game, 1);
            else if (down & KEY_B) game_answer(&game, 0);
        }
        if (down & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); game_touch(&game, t.px, t.py); }
        if (game.cutscene) {         // lid was off when Blend was pressed: splatter -> Ruff -> "use that lid"
            game.cutscene = 0;
            cutscene_play("dry_cleaned", 81, 15);
            clear_blender(&game);
            set_msg(&game, "Don't forget to put the lid on!", NULL);
            continue;
        }

        game_update(&game);          // logic runs at 60 ticks per second,
        game_update(&game);          // drawing at 30 frames per second
        if (game.quit) break;
        if (game.play_call) {        // phone calls after smoothie #4 and #9
            int call = game.play_call; game.play_call = 0;
            movie_play(call == 1 ? "call1" : "call2", 15);
            if (call == 2) game.state = ST_ASK;      // after the 2nd call: keep blending, or go to the ending?
        }
        if (game.play_end) { game.play_end = 0; movie_play("ending", 15); }   // blending montage, "2 days later", finale

        top.fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
        bot.fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
        draw_top(&top, &game);
        draw_bottom(&bot, &game);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
        gspWaitForVBlank();
    }

    romfsExit();
    gfxExit();
    return 0;
}
