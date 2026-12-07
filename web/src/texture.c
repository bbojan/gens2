/* Port of GTexture.pas: BMP loading, mipmaps and the "pre-rendered
 * bilinear" filter from GEffects.pas.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2.
 *
 * As in SetupMipMaps: level 0 gets three filter passes, every mip level is
 * built straight from level 0 with a (2^L+1)-wide box around each sample
 * (GenerateMipMaps) and then filtered once more. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gens.h"

static void alloc_tex(texture_t *t) {
    for (int l = 0; l < MIP_LEVELS; l++) {
        int s = 256 >> l;
        if (!t->lvl[l]) t->lvl[l] = calloc((size_t)s * s, 4);
    }
}

/* Loads a 24bpp BMP into level 0, stored as [row][col] like texbuf[] */
static int load_bmp(const char *name, uint32_t *dst) {
    const char *path = find_file_ci(name);
    if (!path) { printf("Texture not found: %s\n", name); return 0; }
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t hdr[54];
    if (fread(hdr, 1, 54, f) != 54) { fclose(f); return 0; }
    int w = hdr[18] | hdr[19] << 8, h = hdr[22] | hdr[23] << 8, bpp = hdr[28];
    if (bpp != 24 || w != 256 || h != 256) {
        printf("%s: only 256x256 24bpp BMPs are supported (got %dx%dx%d)\n", name, w, h, bpp);
        fclose(f); return 0;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, size - (long)w * h * 3, SEEK_SET);
    uint8_t *buf = malloc((size_t)w * h * 3);
    size_t got = fread(buf, 1, (size_t)w * h * 3, f);
    fclose(f);
    if (got != (size_t)w * h * 3) { free(buf); return 0; }
    const uint8_t *p = buf;
    for (int y = h - 1; y >= 0; y--)
        for (int x = 0; x < w; x++, p += 3)
            dst[y * 256 + x] = rgb2color(p[2], p[1], p[0]);
    free(buf);
    return 1;
}

static void gen_notex(uint32_t *t) {
    uint32_t gray = rgb2color(127, 127, 127);
    for (int i = 0; i < 256 * 256; i++) t[i] = rgb2color(0, 0, 0);
    for (int i = 0; i <= 100; i++)
        for (int j = 0; j <= 100; j++) {
            t[i * 256 + j] = gray;
            t[(255 - i) * 256 + j] = gray;
            t[i * 256 + 255 - j] = gray;
            t[(255 - i) * 256 + 255 - j] = gray;
        }
}

/* GEffects.Filter: each texel becomes the average of itself and the
 * average of its 4 neighbours, in place, column by column. */
static void filter(uint32_t *t, int n) {
    for (int xx = 0; xx < n; xx++)
        for (int yy = 0; yy < n; yy++) {
            uint32_t c5 = t[yy * n + xx];
            uint32_t c1 = xx > 0 ? t[yy * n + xx - 1] : c5;
            uint32_t c2 = xx < n - 1 ? t[yy * n + xx + 1] : c5;
            uint32_t c3 = yy > 0 ? t[(yy - 1) * n + xx] : c5;
            uint32_t c4 = yy < n - 1 ? t[(yy + 1) * n + xx] : c5;
            uint32_t r[5], g[5], b[5];
            color2rgb(c1, &r[0], &g[0], &b[0]); color2rgb(c2, &r[1], &g[1], &b[1]);
            color2rgb(c3, &r[2], &g[2], &b[2]); color2rgb(c4, &r[3], &g[3], &b[3]);
            color2rgb(c5, &r[4], &g[4], &b[4]);
            t[yy * n + xx] = rgb2color((((r[0] + r[1] + r[2] + r[3]) >> 2) + r[4]) >> 1,
                                       (((g[0] + g[1] + g[2] + g[3]) >> 2) + g[4]) >> 1,
                                       (((b[0] + b[1] + b[2] + b[3]) >> 2) + b[4]) >> 1);
        }
}

/* average of the (2*fl+1)^2 box around src[a][b] */
static uint32_t box(const uint32_t *src, int a, int b, int fl) {
    uint32_t sr = 0, sg = 0, sb = 0, r, g, bl;
    for (int x = a - fl; x <= a + fl; x++)
        for (int y = b - fl; y <= b + fl; y++) {
            color2rgb(src[x * 256 + y], &r, &g, &bl);
            sr += r; sg += g; sb += bl;
        }
    uint32_t n = (uint32_t)(2 * fl + 1) * (2 * fl + 1);
    return rgb2color(sr / n, sg / n, sb / n);
}

/* GenerateMipMaps: level L samples level 0 every 2^L texels, working in from
 * all four corners so the result stays symmetric; samples on the first row
 * or column are copied, the rest are box-averaged (block 2^L - 1). */
static void gen_mips(texture_t *t) {
    const uint32_t *src = t->lvl[0];
    for (int l = 1; l < MIP_LEVELS; l++) {
        int s = 256 >> l, step = 1 << l, fl = step - 1, h = s / 2;
        uint32_t *dst = t->lvl[l];
        for (int i = 0; i < h; i++)
            for (int j = 0; j < h; j++) {
                int ii = i * step, jj = j * step, edge = !(ii > 0 && jj > 0);
                dst[i * s + j]                   = edge ? src[ii * 256 + jj]               : box(src, ii, jj, fl);
                dst[i * s + s - 1 - j]           = edge ? src[ii * 256 + 255 - jj]         : box(src, ii, 255 - jj, fl);
                dst[(s - 1 - i) * s + j]         = edge ? src[(255 - ii) * 256 + jj]       : box(src, 255 - ii, jj, fl);
                dst[(s - 1 - i) * s + s - 1 - j] = edge ? src[(255 - ii) * 256 + 255 - jj] : box(src, 255 - ii, 255 - jj, fl);
            }
    }
}

/* LoadTextures, then the GTexture steps in the order Gens2.log lists them */
int load_textures(char texnames[][256]) {
    int ok = 1;
    write2log("Loading Textures...  ", 0);
    for (int i = 1; i <= W.ntex; i++) {
        texture_t *t = &W.tex[i];
        alloc_tex(t);
        if (i <= W.material_count) {
            if (!load_bmp(texnames[i], t->lvl[0])) { gen_notex(t->lvl[0]); ok = 0; }
        } else {
            gen_notex(t->lvl[0]);
        }
        uint32_t sr = 0, sg = 0, sb = 0, r, g, b;
        for (int k = 0; k < 256 * 256; k++) {
            color2rgb(t->lvl[0][k], &r, &g, &b);
            sr += r; sg += g; sb += b;
        }
        t->avg_r = (uint8_t)(sr >> 16);
        t->avg_g = (uint8_t)(sg >> 16);
        t->avg_b = (uint8_t)(sb >> 16);
    }
    write2log("OK", 1);
    write2log("Filtering Detail Textures...  ", 0);
    for (int i = 1; i <= W.ntex; i++)
        for (int pass = 0; pass < 3; pass++) filter(W.tex[i].lvl[0], 256);
    write2log("OK", 1);
    write2log("Generating MipMap Textures...  ", 0);
    for (int i = 1; i <= W.ntex; i++) gen_mips(&W.tex[i]);
    write2log("OK", 1);
    write2log("Filtering MipMap Textures...  ", 0);
    for (int i = 1; i <= W.ntex; i++)
        for (int l = 1; l < MIP_LEVELS; l++) filter(W.tex[i].lvl[l], 256 >> l);
    write2log("OK", 1);
    return ok;
}

/* The lens flare sprite (LoadBMPFree(lightlens, texlight)) */
void load_corona_texture(void) {
    if (!E.corona) E.corona = calloc(256 * 256, 4);
    if (!load_bmp(GENS_DATA_ROOT "/Textures/LightCorona.bmp", E.corona))
        printf("No corona texture; lens flares will be blank\n");
}
