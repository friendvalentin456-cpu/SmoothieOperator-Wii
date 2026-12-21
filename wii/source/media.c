#include <gccore.h>
#include <wiiuse/wpad.h>
#include <asndlib.h>
#include <malloc.h>
#include <ogc/lwp_watchdog.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "display.h"
#include "media.h"

#define ASSET_DIR "sd:/apps/smoothie/romfs/"
#define FRAME_BYTES (400 * 240 * 3)
#define AUDIO_RATE 22050

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "../../smoothie3ds/source/stb_image.h"

static uint32_t read_u32le(FILE *file, int *ok)
{
    uint8_t b[4];
    if (fread(b, 1, sizeof b, file) != sizeof b) {
        *ok = 0;
        return 0;
    }
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static void *start_audio(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    size_t padded = ((size_t)length + 31) & ~(size_t)31;
    void *pcm = memalign(32, padded);
    if (!pcm) {
        fclose(file);
        return NULL;
    }
    memset(pcm, 0, padded);
    if (fread(pcm, 1, (size_t)length, file) != (size_t)length) {
        free(pcm);
        fclose(file);
        return NULL;
    }
    fclose(file);

    DCFlushRange(pcm, padded);
    ASND_Init();
    if (ASND_SetVoice(0, VOICE_MONO_16BIT_LE, AUDIO_RATE, 0, pcm,
                      (s32)padded, 255, 255, NULL) != SND_OK) {
        ASND_End();
        free(pcm);
        return NULL;
    }
    ASND_Pause(0);
    *size = (size_t)length;
    return pcm;
}

static void stop_audio(void *pcm)
{
    if (!pcm) return;
    ASND_StopVoice(0);
    ASND_End();
    free(pcm);
}

static int skipped(void)
{
    WPAD_ScanPads();
    return (WPAD_ButtonsDown(0) & (WPAD_BUTTON_A | WPAD_BUTTON_B |
                                    WPAD_BUTTON_1 | WPAD_BUTTON_2 |
                                    WPAD_BUTTON_HOME)) != 0;
}

static uint8_t *convert_cutscene_frame(const uint8_t *source)
{
    uint8_t *rgb = malloc(FRAME_BYTES);
    if (!rgb) return NULL;
    for (int x = 0; x < 400; x++) {
        for (int y = 0; y < 240; y++) {
            const uint8_t *src = source + ((size_t)x * 240 + (239 - y)) * 3;
            uint8_t *dst = rgb + ((size_t)y * 400 + x) * 3;
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
        }
    }
    return rgb;
}

int wii_play_cutscene(const char *name, int frame_count, int fps)
{
    char path[256];
    snprintf(path, sizeof path, ASSET_DIR "cutscenes/%s/audio.bin", name);
    size_t audio_size = 0;
    void *pcm = start_audio(path, &audio_size);

    uint8_t *frame = malloc(FRAME_BYTES);
    if (!frame) {
        stop_audio(pcm);
        return 0;
    }

    int shown = 0;
    u64 start = gettime();
    for (int i = 0; i < frame_count && SYS_MainLoop(); i++) {
        if (skipped()) break;
        u64 elapsed_ms = ticks_to_millisecs(gettime() - start);
        int target = (int)(elapsed_ms * fps / 1000);
        if (i < target) {
            i = target - 1;
            continue;
        }

        snprintf(path, sizeof path, ASSET_DIR "cutscenes/%s/f%03d.bin", name, i);
        FILE *file = fopen(path, "rb");
        if (!file) break;
        int read_ok = fread(frame, 1, FRAME_BYTES, file) == FRAME_BYTES;
        fclose(file);
        if (!read_ok) break;

        uint8_t *rgb = convert_cutscene_frame(frame);
        if (!rgb) break;
        wii_display_rgb(rgb, 400, 240);
        free(rgb);
        shown = 1;
    }

    free(frame);
    stop_audio(pcm);
    return shown;
}

int wii_play_movie(const char *name, int fps)
{
    char path[256];
    snprintf(path, sizeof path, ASSET_DIR "movies/%s/video.pak", name);
    FILE *video = fopen(path, "rb");
    if (!video) return 0;

    int ok = 1;
    uint32_t count = read_u32le(video, &ok);
    if (!ok || count == 0 || count > 20000) {
        fclose(video);
        return 0;
    }

    uint32_t *offsets = malloc(((size_t)count + 1) * sizeof(*offsets));
    if (!offsets) {
        fclose(video);
        return 0;
    }
    for (uint32_t i = 0; i <= count; i++) offsets[i] = read_u32le(video, &ok);

    if (fseek(video, 0, SEEK_END) != 0) ok = 0;
    long file_size = ftell(video);
    long data_start = 4 + (long)(count + 1) * 4;
    if (!ok || file_size < data_start || offsets[0] < data_start ||
        offsets[count] > (uint32_t)file_size) {
        free(offsets);
        fclose(video);
        return 0;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (offsets[i] > offsets[i + 1] || offsets[i + 1] > (uint32_t)file_size) {
            free(offsets);
            fclose(video);
            return 0;
        }
    }

    snprintf(path, sizeof path, ASSET_DIR "movies/%s/audio.bin", name);
    size_t audio_size = 0;
    void *pcm = start_audio(path, &audio_size);

    int shown = 0;
    u64 start = gettime();
    for (uint32_t i = 0; i < count && SYS_MainLoop(); i++) {
        if (skipped()) break;
        u64 elapsed_ms = ticks_to_millisecs(gettime() - start);
        uint32_t target = (uint32_t)(elapsed_ms * fps / 1000);
        if (i < target) {
            i = target - 1;
            continue;
        }

        uint32_t len = offsets[i + 1] - offsets[i];
        if (len == 0 || fseek(video, offsets[i], SEEK_SET) != 0) break;
        uint8_t *jpg = malloc(len);
        if (!jpg) break;
        int read_ok = fread(jpg, 1, len, video) == len;
        int width = 0, height = 0, channels = 0;
        uint8_t *rgb = read_ok ? stbi_load_from_memory(jpg, (int)len, &width,
                                                        &height, &channels, 3) : NULL;
        free(jpg);
        if (!rgb) break;
        wii_display_rgb(rgb, width, height);
        stbi_image_free(rgb);
        shown = 1;
    }

    free(offsets);
    fclose(video);
    stop_audio(pcm);
    return shown;
}
