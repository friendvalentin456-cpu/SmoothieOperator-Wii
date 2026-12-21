#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "movie.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "stb_image.h"

#define FRAME_BYTES (400 * 240 * 3)

// draw a decoded RGB image centred on the top screen (BGR8, column-major, y flipped - same as gfx.h)
static void draw_rgb(u8 *fb, const u8 *img, int w, int h)
{
    memset(fb, 0, FRAME_BYTES);
    int ox = (400 - w) / 2, oy = (240 - h) / 2;
    if (ox < 0 || oy < 0) return;
    for (int x = 0; x < w; x++) {
        u8 *dst = fb + (size_t)(x + ox) * 240 * 3;
        const u8 *src = img + (size_t)x * 3;
        for (int y = 0; y < h; y++, src += (size_t)w * 3) {
            u8 *d = dst + (239 - (y + oy)) * 3;
            d[0] = src[2]; d[1] = src[1]; d[2] = src[0];
        }
    }
}

int movie_play(const char *name, int fps)
{
    char path[128];
    snprintf(path, sizeof path, "romfs:/movies/%s/video.pak", name);
    FILE *vf = fopen(path, "rb");
    if (!vf) return 0;
    u32 count = 0;
    if (fread(&count, 4, 1, vf) != 1 || count == 0 || count > 20000) { fclose(vf); return 0; }
    u32 *offs = malloc((count + 1) * 4);
    u8 *jpg = malloc(64 * 1024);
    if (!offs || !jpg || fread(offs, 4, count + 1, vf) != count + 1) { free(offs); free(jpg); fclose(vf); return 0; }
    u32 jpg_cap = 64 * 1024;

    // audio (optional: silently skipped if the DSP firmware isn't available)
    s16 *pcm = NULL; long alen = 0; int audio = 0;
    snprintf(path, sizeof path, "romfs:/movies/%s/audio.bin", name);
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

    int shown = 0, last = -1;
    u64 t0 = svcGetSystemTick();
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & (KEY_A | KEY_B | KEY_TOUCH)) break;
        u32 f = (u32)((svcGetSystemTick() - t0) / ((double)SYSCLOCK_ARM11 / fps));
        if (f >= count) break;
        if ((int)f != last) {                      // clock-driven: slow decodes just skip frames
            u32 len = offs[f + 1] - offs[f];
            if (len > jpg_cap) { u8 *n = realloc(jpg, len); if (n) { jpg = n; jpg_cap = len; } }
            if (len <= jpg_cap && fseek(vf, offs[f], SEEK_SET) == 0 && fread(jpg, 1, len, vf) == len) {
                int w, h, c;
                u8 *img = stbi_load_from_memory(jpg, (int)len, &w, &h, &c, 3);
                if (img) {
                    draw_rgb(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), img, w, h);
                    stbi_image_free(img);
                    gfxFlushBuffers(); gfxSwapBuffers();
                    shown = 1;
                }
            }
            last = (int)f;
            if (!shown && f > 2) break;            // nothing decodes: give up
        }
        gspWaitForVBlank();
    }

    if (audio) { ndspChnWaveBufClear(0); ndspChnReset(0); ndspExit(); }
    if (pcm) linearFree(pcm);
    free(jpg); free(offs); fclose(vf);
    return shown;
}
