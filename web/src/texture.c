/* Port of GTexture.pas: BMP loading and mipmaps.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2.
 *
 * Simplification for the first port: mipmaps are a plain 2x2 box filter
 * and the original "pre-rendered bilinear" blur passes (GEffects.Filter)
 * are not applied yet. */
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

static void gen_mips(texture_t *t) {
    for (int l = 1; l < MIP_LEVELS; l++) {
        int s = 256 >> l, ps = s * 2;
        uint32_t *src = t->lvl[l - 1], *dst = t->lvl[l];
        for (int y = 0; y < s; y++)
            for (int x = 0; x < s; x++) {
                uint32_t r = 0, g = 0, b = 0, cr, cg, cb;
                const uint32_t *q = &src[(y * 2) * ps + x * 2];
                color2rgb(q[0], &cr, &cg, &cb); r += cr; g += cg; b += cb;
                color2rgb(q[1], &cr, &cg, &cb); r += cr; g += cg; b += cb;
                color2rgb(q[ps], &cr, &cg, &cb); r += cr; g += cg; b += cb;
                color2rgb(q[ps + 1], &cr, &cg, &cb); r += cr; g += cg; b += cb;
                dst[y * s + x] = rgb2color(r >> 2, g >> 2, b >> 2);
            }
    }
}

int load_textures(char texnames[][256]) {
    int ok = 1;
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
        gen_mips(t);
    }
    return ok;
}
