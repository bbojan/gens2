/* Native screenshot tool for the GENS 2 C port.
 *
 * Builds the same engine sources natively (no browser) and renders camera
 * views to BMP files, driven by a small script on stdin. Used to make the
 * screenshots in the presentation.
 *
 *   see tools/shots.sh for the build command
 *   ./shot < views.txt
 *
 * Script commands (one per line, # starts a comment):
 *   mode N            resolution 0..4 (320x200 .. 1280x960)
 *   eye X Y Z         camera position (engine axes: +x is up)
 *   look YAW PITCH    camera angles in degrees (agolx, agoly; 270 270 = start)
 *   key VK            press and release a key (toggles, like the game)
 *   fov N             field of view in degrees (10..130)
 *   fire              fire a light from the camera
 *   tick N            run N simulation ticks (physics, rockets, rotation)
 *   shot FILE         render and save a 24-bit BMP
 *   sheet COLS        start a contact sheet of 320x200 thumbnails
 *   thumb             render the current view into the next sheet cell
 *   savesheet FILE    save the contact sheet
 *   reset             default settings and position
 *   map FILE          load a map (path under the data root)
 *   time N            render N times and print the average time
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gens.h"

int gens_init(void);
void gens_tick(void);
void gens_key(int vk, int down, int repeat);
void gens_fire(void);
void gens_set_mode(int m);

static void write_bmp(const char *file, const uint32_t *px, int w, int h) {
    FILE *f = fopen(file, "wb");
    if (!f) { perror(file); return; }
    int row = (w * 3 + 3) & ~3, size = 54 + row * h;
    uint8_t hdr[54] = { 'B', 'M' };
    *(uint32_t *)(hdr + 2) = size;
    *(uint32_t *)(hdr + 10) = 54;
    *(uint32_t *)(hdr + 14) = 40;
    *(int32_t *)(hdr + 18) = w;
    *(int32_t *)(hdr + 22) = h;
    *(uint16_t *)(hdr + 26) = 1;
    *(uint16_t *)(hdr + 28) = 24;
    fwrite(hdr, 1, 54, f);
    uint8_t *line = calloc(row, 1);
    for (int y = h - 1; y >= 0; y--) {
        for (int x = 0; x < w; x++) {
            uint32_t c = px[y * w + x];
            line[x * 3] = (c >> 16) & 0xFF;   /* B */
            line[x * 3 + 1] = (c >> 8) & 0xFF;
            line[x * 3 + 2] = c & 0xFF;       /* R */
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
}

int main(void) {
    if (!gens_init()) fprintf(stderr, "warning: some files failed to load\n");
    char line[512];
    uint32_t *sheet = NULL;
    int sheet_cols = 0, sheet_n = 0, sheet_cap = 64;
    while (fgets(line, sizeof line, stdin)) {
        char cmd[32] = "", arg[400] = "";
        if (line[0] == '#' || sscanf(line, "%31s", cmd) != 1) continue;
        char *rest = line + strlen(cmd);
        while (*rest == ' ') rest++;
        rest[strcspn(rest, "\r\n")] = 0;
        if (!strcmp(cmd, "mode")) gens_set_mode(atoi(rest));
        else if (!strcmp(cmd, "eye")) sscanf(rest, "%f %f %f", &E.eye.x, &E.eye.y, &E.eye.z);
        else if (!strcmp(cmd, "look")) {
            float a = 270, b = 270;
            sscanf(rest, "%f %f", &a, &b);
            E.agolx = a * PI / 180; E.agoly = b * PI / 180;
            compute_world_axes();
        }
        else if (!strcmp(cmd, "key")) { int vk = atoi(rest); gens_key(vk, 1, 0); gens_key(vk, 0, 0); }
        else if (!strcmp(cmd, "fov")) E.fov = atoi(rest);
        else if (!strcmp(cmd, "fire")) { compute_world_axes(); gens_fire(); }
        else if (!strcmp(cmd, "tick")) { int n = atoi(rest); while (n-- > 0) gens_tick(); }
        else if (!strcmp(cmd, "info")) {
            for (int i = 1; i <= W.nzones; i++)
                printf("zone %d %.0f %.0f %.0f r=%.0f\n", i, W.zone_main[i].x, W.zone_main[i].y, W.zone_main[i].z, W.zone_radius[i]);
            for (int i = 1; i <= L.litmax; i++)
                printf("light %d %.0f %.0f %.0f\n", i, L.mainv[i].x, L.mainv[i].y, L.mainv[i].z);
            vec3 mn = W.mainpoly[0].t[0], mx = mn;
            for (int p = 0; p < W.npoly; p++) for (int k = 0; k < 4; k++) {
                vec3 v = W.mainpoly[p].t[k];
                if (v.x < mn.x) mn.x = v.x; if (v.y < mn.y) mn.y = v.y; if (v.z < mn.z) mn.z = v.z;
                if (v.x > mx.x) mx.x = v.x; if (v.y > mx.y) mx.y = v.y; if (v.z > mx.z) mx.z = v.z;
            }
            printf("bounds %.0f..%.0f  %.0f..%.0f  %.0f..%.0f\n", mn.x, mx.x, mn.y, mx.y, mn.z, mx.z);
        }
        else if (!strcmp(cmd, "map")) {
            char path[600];
            snprintf(path, sizeof path, "%s/%s", GENS_DATA_ROOT, rest);
            int m = E.vid_mode;
            if (!load_map(path)) fprintf(stderr, "map %s: some files failed to load\n", rest);
            gens_set_mode(m);
        }
        else if (!strcmp(cmd, "time")) {   /* time N renders of the current view */
            int n = atoi(rest); if (n < 1) n = 1;
            clock_t t0 = clock();
            for (int i = 0; i < n; i++) render_scene();
            double ms = (double)(clock() - t0) * 1000 / CLOCKS_PER_SEC / n;
            printf("render %.2f ms  polys=%d rays=%d shadowpolys=%d\n", ms, E.screen_poly_count, E.rays_cast, E.shadow_polys);
        }
        else if (!strcmp(cmd, "reset")) { int inv = E.invertm; reset_engine(); E.invertm = inv; compute_world_axes(); }
        else if (!strcmp(cmd, "shot")) {
            sscanf(rest, "%399s", arg);
            render_scene();
            write_bmp(arg, E.fb, E.width, E.height);
            printf("%s polys=%d eye=%.0f,%.0f,%.0f\n", arg, E.screen_poly_count, E.eye.x, E.eye.y, E.eye.z);
        }
        else if (!strcmp(cmd, "sheet")) {
            sheet_cols = atoi(rest); sheet_n = 0;
            free(sheet);
            sheet = calloc((size_t)320 * 200 * sheet_cap, 4);
        }
        else if (!strcmp(cmd, "thumb") && sheet && sheet_n < sheet_cap) {
            int mode = E.vid_mode;
            gens_set_mode(0);
            render_scene();
            int cx = sheet_n % sheet_cols, cy = sheet_n / sheet_cols, sw = sheet_cols * 320;
            for (int y = 0; y < 200; y++)
                memcpy(&sheet[(cy * 200 + y) * sw + cx * 320], &E.fb[y * 320], 320 * 4);
            /* cell number in the corner: a white block per unit of 10 is enough to spot cells */
            for (int y = 2; y < 6; y++)
                for (int x = 2; x < 2 + (sheet_n % 10 + 1) * 4; x++)
                    sheet[(cy * 200 + y) * sw + cx * 320 + x] = 0xFFFFFFFF;
            sheet_n++;
            gens_set_mode(mode);
        }
        else if (!strcmp(cmd, "savesheet") && sheet) {
            sscanf(rest, "%399s", arg);
            int rows = (sheet_n + sheet_cols - 1) / sheet_cols;
            write_bmp(arg, sheet, sheet_cols * 320, rows * 200);
            printf("%s %d thumbs\n", arg, sheet_n);
        }
    }
    return 0;
}
