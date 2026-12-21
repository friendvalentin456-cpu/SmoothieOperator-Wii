#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cutscene.h"

#define FRAME_BYTES (400 * 240 * 3)

int cutscene_play(const char *name, int frame_count, int fps)
{
    char path[128];

    // --- audio (optional: silently skipped if the DSP firmware isn't available) ---
    s16 *pcm = NULL; long alen = 0; int audio = 0;
    snprintf(path, sizeof path, "romfs:/cutscenes/%s/audio.bin", name);
    FILE *af = fopen(path, "rb");
    if (af) {
        fseek(af, 0, SEEK_END); alen = ftell(af); fseek(af, 0, SEEK_SET);
        pcm = linearAlloc(alen);
        if (pcm && fread(pcm, 1, alen, af) == (size_t)alen && R_SUCCEEDED(ndspInit())) audio = 1;
        fclose(af);
    }
    ndspWaveBuf wb; memset(&wb, 0, sizeof wb);
    if (audio) {
        DSP_FlushDataCache(pcm, alen);
        ndspSetOutputMode(NDSP_OUTPUT_STEREO);
        ndspChnReset(0);
        ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
        ndspChnSetRate(0, 22050);
        ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
        wb.data_vaddr = pcm;
        wb.nsamples   = alen / 2;
        ndspChnWaveBufAdd(0, &wb);
    }

    // --- video: the frame shown is chosen from the clock so picture and sound stay in sync ---
    int shown = 0, last = -1;
    u64 t0 = svcGetSystemTick();
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & (KEY_A | KEY_B | KEY_TOUCH)) break;

        int f = (int)((svcGetSystemTick() - t0) / ((double)SYSCLOCK_ARM11 / fps));
        if (f >= frame_count) break;
        if (f != last) {
            snprintf(path, sizeof path, "romfs:/cutscenes/%s/f%03d.bin", name, f);
            FILE *ff = fopen(path, "rb");
            if (ff) {
                u8 *fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
                if (fread(fb, 1, FRAME_BYTES, ff) == FRAME_BYTES) shown = 1;
                fclose(ff);
                gfxFlushBuffers(); gfxSwapBuffers();
            }
            last = f;
            if (!shown && f > 2) break;          // no frames at all: give up
        }
        gspWaitForVBlank();
    }

    if (audio) { ndspChnWaveBufClear(0); ndspChnReset(0); ndspExit(); }
    if (pcm) linearFree(pcm);
    return shown;
}
