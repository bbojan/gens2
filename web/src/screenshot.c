/* Screenshots: port of GMisc.Take_ScreenShot and the F9 / Q handling of
 * GFunCont.Common_Functions_Update.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2.
 *
 * Each shot is a 24-bit bottom-up BMP, ScreenShots/Gens<N>.bmp, numbered from
 * 1 as in the original. F9 takes one; Q takes one every frame (32 ms tick)
 * until pressed again. In the browser the folder is in the in-memory file
 * system; the page downloads the files (see shell/main.js). */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "gens.h"

#ifndef GENS_SHOT_DIR
#ifdef __EMSCRIPTEN__
#define GENS_SHOT_DIR "/ScreenShots"
#else
#define GENS_SHOT_DIR "ScreenShots"
#endif
#endif

/* the in-memory file system lives in the page's memory: stop recording at
 * this much so a long Q recording cannot exhaust it */
#define MAX_SHOT_BYTES (384u << 20)

static unsigned shot_bytes;
static char last_name[64];

const char *screenshot_dir(void) { return GENS_SHOT_DIR; }
const char *screenshot_last_name(void) { return last_name; }

static void put16(uint8_t *p, unsigned v) { p[0] = v & 255; p[1] = (v >> 8) & 255; }
static void put32(uint8_t *p, unsigned v) { put16(p, v & 0xffff); put16(p + 2, v >> 16); }

int take_screenshot(void) {
    int w = E.width, h = E.height, row = (w * 3 + 3) & ~3;
    unsigned size = 54u + (unsigned)row * h;
    if (shot_bytes + size > MAX_SHOT_BYTES) {
        E.autoscrshot = 0;
        write2log("ScreenShots: memory limit reached, recording stopped", 1);
        return 0;
    }
    mkdir(GENS_SHOT_DIR, 0777);   /* "if there isn't a ScreenShots directory, create it" */
    E.scrshot_no++;
    snprintf(last_name, sizeof last_name, "Gens%d.bmp", E.scrshot_no);
    char path[256];
    snprintf(path, sizeof path, "%s/%s", GENS_SHOT_DIR, last_name);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;

    uint8_t hdr[54] = { 'B', 'M' };
    put32(hdr + 2, size);
    put32(hdr + 10, 54);
    put32(hdr + 14, 40);
    put32(hdr + 18, (unsigned)w);
    put32(hdr + 22, (unsigned)h);
    put16(hdr + 26, 1);
    put16(hdr + 28, 24);
    put32(hdr + 34, (unsigned)row * h);
    fwrite(hdr, 1, 54, f);

    static uint8_t line[1280 * 3 + 4];
    memset(line, 0, sizeof line);
    for (int y = h - 1; y >= 0; y--) {          /* bottom-up, B G R */
        const uint32_t *src = E.fb + (size_t)y * w;
        for (int x = 0; x < w; x++) {
            uint32_t c = src[x];                /* 0xAABBGGRR */
            line[x * 3 + 0] = (uint8_t)(c >> 16);
            line[x * 3 + 1] = (uint8_t)(c >> 8);
            line[x * 3 + 2] = (uint8_t)c;
        }
        fwrite(line, 1, (size_t)row, f);
    }
    fclose(f);
    shot_bytes += size;
    E.scrshot_msg_ticks = 31;                   /* "Writing ScreenShot GensN.bmp", ~1 s */
    return 1;
}

/* the page deleted the files after downloading them */
void screenshots_cleared(void) { shot_bytes = 0; }

/* Common_Functions_Update: F9 (scrshot) or Q (autoscrshot) */
void screenshot_update(void) {
    if (E.scrshot_msg_ticks > 0) E.scrshot_msg_ticks--;
    if (E.scrshot || E.autoscrshot) {
        take_screenshot();
        E.scrshot = 0;
    }
}
