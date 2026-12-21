// Tiny software renderer for the 3DS framebuffers (BGR8, column-major, rotated).
// No libctru dependency so it can also be built on a PC for previews.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef WII_APP
extern const char *asset_dir;
extern char asset_error[320];
#ifndef ASSET_DIR
#define ASSET_DIR "sd:/apps/smoothie/romfs/"
#endif
#else
#ifndef ASSET_DIR
#define ASSET_DIR "romfs:/"
#endif
#endif

typedef struct { uint8_t *fb; int w, h; } Surf;      // h is always 240
typedef struct { int w, h; uint8_t *d; } Spr;         // RGBA, column-major
typedef struct { int h; int w[95]; uint8_t *g[95]; } Font;

static inline uint8_t *px(Surf *s, int x, int y) { return s->fb + ((size_t)x * 240 + (239 - y)) * 3; }

static inline void put(Surf *s, int x, int y, int r, int g, int b, int a) {
    if ((unsigned)x >= (unsigned)s->w || (unsigned)y >= (unsigned)s->h || a <= 0) return;
    uint8_t *p = px(s, x, y);
    if (a >= 255) { p[0] = b; p[1] = g; p[2] = r; return; }
    p[0] = (p[0] * (255 - a) + b * a) / 255;
    p[1] = (p[1] * (255 - a) + g * a) / 255;
    p[2] = (p[2] * (255 - a) + r * a) / 255;
}

static void fill_rect(Surf *s, int x, int y, int w, int h, int r, int g, int b, int a) {
    for (int i = 0; i < w; i++) for (int j = 0; j < h; j++) put(s, x + i, y + j, r, g, b, a);
}

static void fill_rrect(Surf *s, int x, int y, int w, int h, int rad, int r, int g, int b, int a) {
    for (int j = 0; j < h; j++) {
        int inset;
        if (j < rad)            { double dy = rad - j - 0.5; inset = rad - (int)(__builtin_sqrt((double)rad * rad - dy * dy) + 0.5); }
        else if (j >= h - rad)  { double dy = j - (h - rad) + 0.5; inset = rad - (int)(__builtin_sqrt((double)rad * rad - dy * dy) + 0.5); }
        else inset = 0;
        for (int i = inset; i < w - inset; i++) put(s, x + i, y + j, r, g, b, a);
    }
}

static void fill_ellipse(Surf *s, int cx, int cy, int rx, int ry, int r, int g, int b, int a) {
    for (int j = -ry; j <= ry; j++) {
        double t = (double)j / ry; int half = (int)(rx * __builtin_sqrt(1.0 - t * t) + 0.5);
        for (int i = -half; i <= half; i++) put(s, cx + i, cy + j, r, g, b, a);
    }
}


static void blit(Surf *s, const Spr *sp, int dx, int dy) {
    for (int sx = 0; sx < sp->w; sx++) {
        int x = dx + sx; if ((unsigned)x >= (unsigned)s->w) continue;
        const uint8_t *src = sp->d + (size_t)sx * sp->h * 4;
        for (int sy = 0; sy < sp->h; sy++, src += 4) {
            int y = dy + sy; if ((unsigned)y >= (unsigned)s->h || src[3] == 0) continue;
            put(s, x, y, src[0], src[1], src[2], src[3]);
        }
    }
}

static int load_spr(Spr *sp, const char *name) {
    char path[256];
#ifdef WII_APP
    snprintf(path, sizeof path, "%s%s.bin", asset_dir, name);
#else
    snprintf(path, sizeof path, ASSET_DIR "%s.bin", name);
#endif
    FILE *f = fopen(path, "rb");
#ifdef WII_APP
    if (!f) { snprintf(asset_error, 320, "Cannot open %s", path); return 0; }
#else
    if (!f) return 0;
#endif
    uint8_t hdr[4];
    if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr) {
#ifdef WII_APP
        snprintf(asset_error, 320, "Invalid sprite header %s", path);
#endif
        fclose(f); return 0;
    }
    sp->w = hdr[0] | ((int)hdr[1] << 8);
    sp->h = hdr[2] | ((int)hdr[3] << 8);
    if (sp->w <= 0 || sp->h <= 0) {
#ifdef WII_APP
        snprintf(asset_error, 320, "Invalid sprite %s", path);
#endif
        fclose(f); return 0;
    }
    size_t n = (size_t)sp->w * sp->h * 4;
    sp->d = malloc(n); size_t got = sp->d ? fread(sp->d, 1, n, f) : 0; fclose(f);
#ifdef WII_APP
    if (!sp->d) { snprintf(asset_error, 320, "Out of memory loading %s", path); return 0; }
    if (got != n) { snprintf(asset_error, 320, "Incomplete asset %s", path); free(sp->d); sp->d = NULL; return 0; }
#endif
    return got == n;
}

static int load_font(Font *ft) {
    char path[256];
#ifdef WII_APP
    snprintf(path, sizeof path, "%sfont.bin", asset_dir);
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(asset_error, 320, "Cannot open %s", path); return 0; }
#else
    snprintf(path, sizeof path, ASSET_DIR "font.bin");
    FILE *f = fopen(path, "rb"); if (!f) return 0;
#endif
    uint8_t h;
    if (fread(&h, 1, 1, f) != 1) {
#ifdef WII_APP
        snprintf(asset_error, 320, "Invalid font header %s", path);
#endif
        fclose(f); return 0;
    }
    ft->h = h;
    uint8_t ws[95];
    if (fread(ws, 1, 95, f) != 95) {
#ifdef WII_APP
        snprintf(asset_error, 320, "Incomplete font %s", path);
#endif
        fclose(f); return 0;
    }
    for (int i = 0; i < 95; i++) {
        ft->w[i] = ws[i]; size_t n = (size_t)ws[i] * h; ft->g[i] = malloc(n);
        if (!ft->g[i] || fread(ft->g[i], 1, n, f) != n) {
#ifdef WII_APP
            snprintf(asset_error, 320, "Incomplete font %s", path);
#endif
            fclose(f); return 0;
        }
    }
    fclose(f); return 1;
}

static int text_w(const Font *ft, const char *t) {
    int w = 0; for (; *t; t++) if (*t >= 32 && *t <= 126) w += ft->w[*t - 32]; return w;
}

static void text(Surf *s, const Font *ft, int x, int y, const char *t, int r, int g, int b) {
    for (; *t; t++) {
        if (*t < 32 || *t > 126) continue;
        int gi = *t - 32; const uint8_t *gl = ft->g[gi];
        for (int gx = 0; gx < ft->w[gi]; gx++)
            for (int gy = 0; gy < ft->h; gy++) { int a = gl[gx * ft->h + gy]; if (a) put(s, x + gx, y + gy, r, g, b, a); }
        x += ft->w[gi];
    }
}
static void text_c(Surf *s, const Font *ft, int cx, int y, const char *t, int r, int g, int b) {
    text(s, ft, cx - text_w(ft, t) / 2, y, t, r, g, b);
}
