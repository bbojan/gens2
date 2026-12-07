/* Port of GPolDraw.pas, Draw_pas.pas, GTransfr.pas, GSpcPart.pas,
 * RayTrace.pas (per-vertex and per-pixel lighting with ray-traced shadows),
 * the lighting part of GShOptmz.pas, GLCorona.pas (light coronas) and the
 * FSAA filter from GEffects.pas.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2.
 *
 * Everything here renders on the CPU into E.fb (32-bit pixels). The scanline
 * rasteriser is ported from the plain-Pascal reference (Draw_pas.pas): affine
 * texture mapping, Gouraud-interpolated light, a 16-bit Z-buffer, all in
 * 16.16 fixed point. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "gens.h"

#define LIGHT_CLAMP 8191   /* keeps (color << 16) inside a 32-bit int */

/* ---- scanline edge tables (Globals.pas: poly, colR/G/B, tex, ztmp) ---- */
static int ed_x[MAX_YRES + 1][2];
static int ed_c[MAX_YRES + 1][2][3];
static int ed_t[MAX_YRES + 1][4];
static int ed_z[MAX_YRES + 1][2];

/* current mip level */
static const uint32_t *mip_tex;
static int mip_shift, texres;

/* per-vertex light colours (c1R .. c4B) */
static int vc[4][3];

/* lights that affect the current polygon: per vertex (ShadowMap_LightCull)
 * and, with per-pixel lighting on, per pixel (RayTrace_LightCull) */
static int sm_lights, sm_cull[MAX_LIGHTS + 2];
static int rt_lights, rt_cull[MAX_LIGHTS + 2];
static int disable_light_system;

/* zones the player is in */
static int in_zone_count;
static int *in_zone;

static int *zsort_key, *zsort_idx;
static int zsort_cap;

static int xcenter, ycenter;

/* ------------------------------------------------------------------------ */
void render_set_resolution(int w, int h) {
    E.width = w;
    E.height = h;
    free(E.fb);
    free(E.zbuf);
    E.fb = calloc((size_t)w * h, 4);
    E.zbuf = malloc((size_t)w * h * 2);
    xcenter = w / 2;
    ycenter = h / 2;
}

static inline int iround(float f) { return (int)lrintf(f); }

/* ---- Transform (GTransfr.pas) ------------------------------------------ */
static void fix_angles(float *cx, float *sx, float *cy, float *sy, float *cz, float *sz,
                       float ax, float ay, float az) {
    *cx = sinf(ax); *sx = cosf(ax);
    *cy = sinf(ay); *sy = cosf(ay);
    *cz = sinf(az); *sz = cosf(az);
}

static void rotate_objects(void) {
    float cx, sx, cy, sy, cz, sz;
    fix_angles(&cx, &sx, &cy, &sy, &cz, &sz, 90 * PI / 180, 90 * PI / 180, 0);
    for (int r = 1; r <= W.nrot; r++) {
        int ci = W.rot_center_index[r];
        if (ci < 1 || ci > MAX_ROT_OBJECTS) continue;
        for (int k = 0; k < W.rot_count[r]; k++) {
            int p = W.rot_polys[r][k];
            for (int v = 0; v < 4; v++) {
                arbitrary_rotation(W.world_raw[p].t[v], &W.mainpoly[p].t[v], W.rot_center[ci], W.rot_angles[r]);
                rottoccka(W.mainpoly[p].t[v], &W.mainpoly[p].t[v], cx, sx, cy, sy, cz, sz);
            }
        }
    }
}

/* Advance the rotating objects (done per simulation tick) */
void rotate_objects_advance(void) {
    for (int r = 1; r <= W.nrot; r++) {
        W.rot_angles[r].x += W.rot_angles_add[r].x;
        W.rot_angles[r].y += W.rot_angles_add[r].y;
        W.rot_angles[r].z += W.rot_angles_add[r].z;
    }
}

static void translate_world(vec3 eye) {
    for (int i = 0; i < W.npoly; i++)
        for (int k = 0; k < 4; k++) {
            W.poligon[i].t[k].x = W.mainpoly[i].t[k].x - eye.x;
            W.poligon[i].t[k].y = W.mainpoly[i].t[k].y - eye.y;
            W.poligon[i].t[k].z = W.mainpoly[i].t[k].z - eye.z;
        }
    for (int i = 1; i <= L.litmax; i++) {
        L.tmp[i].x = L.mainv[i].x - eye.x;
        L.tmp[i].y = L.mainv[i].y - eye.y;
        L.tmp[i].z = L.mainv[i].z - eye.z;
    }
    for (int i = 1; i <= W.nzones; i++) {
        W.zone_tmp[i].x = W.zone_main[i].x - eye.x;
        W.zone_tmp[i].y = W.zone_main[i].y - eye.y;
        W.zone_tmp[i].z = W.zone_main[i].z - eye.z;
    }
}

static void rotate_world(float ax, float ay, float az) {
    float cx, sx, cy, sy, cz, sz;
    fix_angles(&cx, &sx, &cy, &sy, &cz, &sz, ax, ay, az);
    for (int i = 0; i < W.npoly; i++)
        for (int k = 0; k < 4; k++)
            rottoccka(W.poligon[i].t[k], &W.rotpoly[i].t[k], cx, sx, cy, sy, cz, sz);
    for (int i = 1; i <= L.litmax; i++)
        rottoccka(L.tmp[i], &L.cam[i], cx, sx, cy, sy, cz, sz);
    for (int i = 1; i <= W.nzones; i++)
        rottoccka(W.zone_tmp[i], &W.zone_cam[i], cx, sx, cy, sy, cz, sz);
}

/* ---- Space partitioning (GSpcPart.pas) --------------------------------- */
static void determine_zone_locality(void) {
    if (!in_zone) in_zone = malloc(sizeof(int) * (MAX_ZONES + 1));
    in_zone_count = 0;
    for (int z = 1; z <= W.nzones; z++) {
        float d = safe_sqrt((E.eye.x - W.zone_main[z].x) * (E.eye.x - W.zone_main[z].x) +
                            (E.eye.y - W.zone_main[z].y) * (E.eye.y - W.zone_main[z].y) +
                            (E.eye.z - W.zone_main[z].z) * (E.eye.z - W.zone_main[z].z));
        if (d <= W.zone_radius[z]) in_zone[++in_zone_count] = z;
    }
}

static int vertex_in_player_zone(vec3 v) {
    if (W.nzones == 0) return 1;
    for (int n = 1; n <= in_zone_count; n++) {
        int z = in_zone[n];
        float d = safe_sqrt((v.x - W.zone_cam[z].x) * (v.x - W.zone_cam[z].x) +
                            (v.y - W.zone_cam[z].y) * (v.y - W.zone_cam[z].y) +
                            (v.z - W.zone_cam[z].z) * (v.z - W.zone_cam[z].z));
        if (d <= W.zone_radius[z]) return 1;
    }
    return 0;
}

static int polygon_in_player_zone(const quad *p) {
    if (W.nzones == 0) return 1;
    for (int n = 1; n <= in_zone_count; n++) {
        int z = in_zone[n];
        for (int k = 0; k < 4; k++) {
            float d = safe_sqrt((p->t[k].x - W.zone_cam[z].x) * (p->t[k].x - W.zone_cam[z].x) +
                                (p->t[k].y - W.zone_cam[z].y) * (p->t[k].y - W.zone_cam[z].y) +
                                (p->t[k].z - W.zone_cam[z].z) * (p->t[k].z - W.zone_cam[z].z));
            if (d <= W.zone_radius[z]) return 1;
        }
    }
    return 0;
}

int render_vertex_in_player_zone(vec3 v) { return vertex_in_player_zone(v); }
int render_polygon_in_player_zone(const quad *p) { return polygon_in_player_zone(p); }

/* ---- Lighting (GShOptmz.Optimize_Viewable_Polygons_Lighting) ----------- */
static void optimize_polygon_lighting(int ii) {
    const quad *p = &W.rotpoly[ii];
    vec3 mid = { (p->t[0].x + p->t[2].x) / 2, (p->t[0].y + p->t[2].y) / 2, (p->t[0].z + p->t[2].z) / 2 };
    vec3 n;
    calc_normal(p, &n);
    const texture_t *t = &W.tex[W.pol2tex[ii]];
    float rr = t->avg_r / 256.0f, rg = t->avg_g / 256.0f, rb = t->avg_b / 256.0f;

    int sumr = 0, sumg = 0, sumb = 0;
    sm_lights = 0;
    rt_lights = 0;
    disable_light_system = 0;
    if (!E.lightsoff)
        for (int l = 1; l <= L.litmax; l++) {
            if (L.disabled[l]) continue;
            float lx = mid.x - L.cam[l].x, ly = mid.y - L.cam[l].y, lz = mid.z - L.cam[l].z;
            float dist = lx * lx + ly * ly + lz * lz;
            float teta = (lx * n.x + ly * n.y + lz * n.z) / (safe_sqrt(dist) * dist);
            if (W.doublesided[ii]) teta = fabsf(teta);
            if (teta > 0) {
                int pr = iround(L.intensity[l] * (float)L.r[l] * teta);
                int pg = iround(L.intensity[l] * (float)L.g[l] * teta);
                int pb = iround(L.intensity[l] * (float)L.b[l] * teta);
                int surlit = iround(rr * pr + rg * pg + rb * pb);
                if (surlit >= E.light_tolerance && vertex_in_player_zone(L.cam[l])) {
                    /* ray-traced lights go per pixel when P is on */
                    if (L.shadow[l] == 0 || L.shadow[l] == 1 || !E.prpixel) sm_cull[++sm_lights] = l;
                    else rt_cull[++rt_lights] = l;
                    sumr += pr; sumg += pg; sumb += pb;
                }
            }
        }
    if (sumr == 0 && sumg == 0 && sumb == 0) { disable_light_system = 1; return; }
    if (iround(rr * sumr + rg * sumg + rb * sumb) < E.light_tolerance) disable_light_system = 1;
}

/* Light that passes through transparent polygons takes on their colour */
static inline void tint_through_alpha(int *r, int *g, int *b, const int *alpha, int n) {
    for (int a = 0; a < n; a++) {
        int ai = alpha[a];
        const texture_t *t = &W.tex[W.pol2tex[ai]];
        int al = W.alphap[ai];
        int pr = ((t->avg_r + al) * al) >> 8, pg = ((t->avg_g + al) * al) >> 8, pb = ((t->avg_b + al) * al) >> 8;
        if (pr > 255) pr = 255;
        if (pg > 255) pg = 255;
        if (pb > 255) pb = 255;
        *r = (*r * pr) >> 8; *g = (*g * pg) >> 8; *b = (*b * pb) >> 8;
    }
}

/* RayTrace.Vertex_Ray_Tracing: light at the 4 corners, with a shadow ray
 * from each light to each corner (in world space) */
static void vertex_lighting(const quad *p, int dbli) {
    vec3 n;
    calc_normal(p, &n);
    memset(vc, 0, sizeof vc);
    if (E.lightsoff || disable_light_system) return;
    int alpha[MAX_ALPHA_HITS], nalpha;
    for (int i = 1; i <= sm_lights; i++) {
        int l = sm_cull[i];
        for (int k = 0; k < 4; k++) {
            float rx = p->t[k].x - L.cam[l].x, ry = p->t[k].y - L.cam[l].y, rz = p->t[k].z - L.cam[l].z;
            float mag = rx * rx + ry * ry + rz * rz;
            float teta = (n.x * rx + n.y * ry + n.z * rz) / (safe_sqrt(mag) * mag);
            if (W.doublesided[dbli]) teta = fabsf(teta);
            if (teta > 0) {
                int r = iround(L.intensity[l] * (float)L.r[l] * teta);
                int g = iround(L.intensity[l] * (float)L.g[l] * teta);
                int b = iround(L.intensity[l] * (float)L.b[l] * teta);
                int shadow = 0;
                nalpha = 0;
                if (E.cast_shadows && L.shadow[l] != 0)
                    shadow = ray_shadow_vertex(L.mainv[l], W.mainpoly[dbli].t[k], dbli, l, alpha, &nalpha);
                tint_through_alpha(&r, &g, &b, alpha, nalpha);
                if (!shadow) { vc[k][0] += r; vc[k][1] += g; vc[k][2] += b; }
            }
        }
    }
    for (int k = 0; k < 4; k++)
        for (int c = 0; c < 3; c++)
            if (vc[k][c] > LIGHT_CLAMP) vc[k][c] = LIGHT_CLAMP;
}

/* ---- Rasteriser (Draw_pas.pas) ----------------------------------------- */
static void scan_edge(int x1, int y1, int x2, int y2, const int *c1, const int *c2,
                      int z1, int z2, int u1, int v1, int u2, int v2) {
    if (y1 > y2) {
        int t;
        t = y1; y1 = y2; y2 = t;
        t = x1; x1 = x2; x2 = t;
        t = z1; z1 = z2; z2 = t;
        t = u1; u1 = u2; u2 = t;
        t = v1; v1 = v2; v2 = t;
        const int *tc = c1; c1 = c2; c2 = tc;
    }
    int dy = y2 - y1;
    int xc = (x2 - x1) * 65536, zc = (z2 - z1) * 65536;
    int cr = (c2[0] - c1[0]) * 65536, cg = (c2[1] - c1[1]) * 65536, cb = (c2[2] - c1[2]) * 65536;
    int uc = (u2 - u1) * 65536, vcc = (v2 - v1) * 65536;
    if (dy != 0) { xc /= dy; zc /= dy; cr /= dy; cg /= dy; cb /= dy; uc /= dy; vcc /= dy; }
    int x = x1 * 65536, z = z1 * 65536, r = c1[0] * 65536, g = c1[1] * 65536, b = c1[2] * 65536;
    int u = u1 * 65536, v = v1 * 65536;

    /* skip the part above the screen in one step */
    int y = y1;
    if (y < 0) {
        int skip = (y2 < 0 ? y2 + 1 : 0) - y1;
        x += xc * skip; z += zc * skip; r += cr * skip; g += cg * skip; b += cb * skip;
        u += uc * skip; v += vcc * skip;
        y += skip;
    }
    int ymax = y2 < E.height - 1 ? y2 : E.height - 1;
    for (; y <= ymax; y++) {
        int xk = x >> 16, zk = z >> 16;
        if (xk < ed_x[y][0]) {
            ed_x[y][0] = xk;
            ed_c[y][0][0] = r >> 16; ed_c[y][0][1] = g >> 16; ed_c[y][0][2] = b >> 16;
            ed_t[y][0] = u >> 16; ed_t[y][1] = v >> 16;
            ed_z[y][0] = zk;
        }
        if (xk > ed_x[y][1]) {
            ed_x[y][1] = xk;
            ed_c[y][1][0] = r >> 16; ed_c[y][1][1] = g >> 16; ed_c[y][1][2] = b >> 16;
            ed_t[y][2] = u >> 16; ed_t[y][3] = v >> 16;
            ed_z[y][1] = zk;
        }
        x += xc; z += zc; r += cr; g += cg; b += cb; u += uc; v += vcc;
    }
}

enum { SPAN_NORMAL, SPAN_ALPHA, SPAN_OLD };

static void textured_polygon(int y1, int y2, int mode, int transi) {
    const int W1 = E.width - 1;
    const int tmask = texres;
    for (int y = y1; y <= y2; y++) {
        int x1 = ed_x[y][0], x2 = ed_x[y][1];
        if (x1 < 0 && x2 < 0) continue;
        if (x1 > W1 && x2 > W1) continue;
        int c1r = ed_c[y][0][0], c1g = ed_c[y][0][1], c1b = ed_c[y][0][2];
        int c2r = ed_c[y][1][0], c2g = ed_c[y][1][1], c2b = ed_c[y][1][2];
        int u1 = ed_t[y][0], v1 = ed_t[y][1], u2 = ed_t[y][2], v2 = ed_t[y][3];
        int z1 = ed_z[y][0], z2 = ed_z[y][1];
        if (x1 > x2) {
            int t;
            t = x1; x1 = x2; x2 = t; t = z1; z1 = z2; z2 = t;
            t = c1r; c1r = c2r; c2r = t; t = c1g; c1g = c2g; c2g = t; t = c1b; c1b = c2b; c2b = t;
            t = u1; u1 = u2; u2 = t; t = v1; v1 = v2; v2 = t;
        }
        int dr = (c2r - c1r) * 65536, dg = (c2g - c1g) * 65536, db = (c2b - c1b) * 65536;
        int du = (u2 - u1) * 65536, dv = (v2 - v1) * 65536, dz = (z2 - z1) * 65536;
        int len = x2 - x1;
        if (len != 0) { dr /= len; dg /= len; db /= len; du /= len; dv /= len; dz /= len; }
        int cr = c1r * 65536, cg = c1g * 65536, cb = c1b * 65536;
        int u = u1 * 65536, v = v1 * 65536, z = z1 * 65536;
        int x = x1;
        if (x < 0) {
            int s = -x;
            cr += dr * s; cg += dg * s; cb += db * s; u += du * s; v += dv * s; z += dz * s;
            x = 0;
        }
        int xend = x2 - 1 < W1 ? x2 - 1 : W1;
        uint32_t *row = E.fb + y * E.width;
        int16_t *zrow = E.zbuf + y * E.width;
        for (; x <= xend; x++) {
            int zk = z >> 16;
            if (zk < zrow[x]) {
                uint32_t tc = mip_tex[(((u >> 16) & tmask) << mip_shift) + ((v >> 16) & tmask)];
                uint32_t tr, tg, tb;
                color2rgb(tc, &tr, &tg, &tb);
                if (mode == SPAN_NORMAL) {
                    zrow[x] = (int16_t)zk;
                    tr = ((uint32_t)(cr >> 16) * tr) >> 8;
                    tg = ((uint32_t)(cg >> 16) * tg) >> 8;
                    tb = ((uint32_t)(cb >> 16) * tb) >> 8;
                    if (tr > 255) tr = 255;
                    if (tg > 255) tg = 255;
                    if (tb > 255) tb = 255;
                    row[x] = rgb2color(tr, tg, tb);
                } else if (mode == SPAN_OLD) {
                    zrow[x] = (int16_t)zk;
                    tr += (uint32_t)(cr >> 18);
                    tg += (uint32_t)(cg >> 18);
                    tb += (uint32_t)(cb >> 18);
                    if (tr > 255) tr = 255;
                    if (tg > 255) tg = 255;
                    if (tb > 255) tb = 255;
                    row[x] = rgb2color(tr, tg, tb);
                } else {
                    /* alpha: no Z write, blend with what is already there */
                    uint32_t r1 = ((((uint32_t)(cr >> 16) * tr) >> 8) * (255 - transi)) >> 8;
                    uint32_t g1 = ((((uint32_t)(cg >> 16) * tg) >> 8) * (255 - transi)) >> 8;
                    uint32_t b1 = ((((uint32_t)(cb >> 16) * tb) >> 8) * (255 - transi)) >> 8;
                    if (r1 > 255) r1 = 255;
                    if (g1 > 255) g1 = 255;
                    if (b1 > 255) b1 = 255;
                    uint32_t r2, g2, b2;
                    color2rgb(row[x], &r2, &g2, &b2);
                    uint32_t rf = ((r1 * (256 - transi)) >> 8) + ((r2 * transi) >> 8);
                    uint32_t gf = ((g1 * (256 - transi)) >> 8) + ((g2 * transi) >> 8);
                    uint32_t bf = ((b1 * (256 - transi)) >> 8) + ((b2 * transi) >> 8);
                    row[x] = rgb2color(rf > 255 ? 255 : rf, gf > 255 ? 255 : gf, bf > 255 ? 255 : bf);
                }
            }
            z += dz; cr += dr; cg += dg; cb += db; u += du; v += dv;
        }
    }
}

/* RayTrace.Textured_Polygon_per_pixel(_Alpha): the depth of every pixel is
 * found from the polygon's plane, the pixel is moved back to camera space and
 * lit by each ray-traced light, with a shadow ray every E.raytrace_skip
 * pixels (always at the ends of the span). The vertex-lit part (lights that
 * aren't ray traced) still comes from the Gouraud colours. */
static void textured_polygon_pp(int y1, int y2, int transi, int dbli) {
    const int W1 = E.width - 1, tmask = texres, skip = E.raytrace_skip;
    const quad *p = &W.rotpoly[dbli];
    vec3 n;
    calc_normal(p, &n);
    float fokx = 1 / E.focus_x, foky = 1 / E.focus_y;
    float broitel = n.x * p->t[0].x + n.y * p->t[0].y + n.z * p->t[0].z;
    float imdel1 = n.x * fokx;
    int transadj = 255 - transi;
    int lit = !E.lightsoff && !disable_light_system;
    static int sh_tmp[MAX_LIGHTS + 2], na_tmp[MAX_LIGHTS + 2], al_tmp[MAX_LIGHTS + 2][MAX_ALPHA_HITS];

    for (int y = y1; y <= y2; y++) {
        int x1 = ed_x[y][0], x2 = ed_x[y][1];
        if (x1 < 0 && x2 < 0) continue;
        if (x1 > W1 && x2 > W1) continue;
        int c1r = ed_c[y][0][0], c1g = ed_c[y][0][1], c1b = ed_c[y][0][2];
        int c2r = ed_c[y][1][0], c2g = ed_c[y][1][1], c2b = ed_c[y][1][2];
        int u1 = ed_t[y][0], v1 = ed_t[y][1], u2 = ed_t[y][2], v2 = ed_t[y][3];
        if (x1 > x2) {
            int t;
            t = x1; x1 = x2; x2 = t;
            t = c1r; c1r = c2r; c2r = t; t = c1g; c1g = c2g; c2g = t; t = c1b; c1b = c2b; c2b = t;
            t = u1; u1 = u2; u2 = t; t = v1; v1 = v2; v2 = t;
        }
        int dr = (c2r - c1r) * 65536, dg = (c2g - c1g) * 65536, db = (c2b - c1b) * 65536;
        int du = (u2 - u1) * 65536, dv = (v2 - v1) * 65536;
        int len = x2 - x1;
        if (len != 0) { dr /= len; dg /= len; db /= len; du /= len; dv /= len; }
        int cr = c1r * 65536, cg = c1g * 65536, cb = c1b * 65536, u = u1 * 65536, v = v1 * 65536;
        int x = x1;
        if (x < 0) { int s = -x; cr += dr * s; cg += dg * s; cb += db * s; u += du * s; v += dv * s; x = 0; }
        int xend = x2 - 1 < W1 ? x2 - 1 : W1;
        float imdel2 = n.y * (y - ycenter) * foky + n.z;
        for (int i = 1; i <= rt_lights; i++) { sh_tmp[rt_cull[i]] = E.cast_shadows; na_tmp[rt_cull[i]] = 0; }
        uint32_t *row = E.fb + y * E.width;
        int16_t *zrow = E.zbuf + y * E.width;
        for (; x <= xend; x++, cr += dr, cg += dg, cb += db, u += du, v += dv) {
            float zok = broitel / ((x - xcenter) * imdel1 + imdel2);
            if (transi == 0) { int kz = iround(zok); if (!(kz < zrow[x])) continue; zrow[x] = (int16_t)kz; }
            else if (!(zok < zrow[x])) continue;
            uint32_t tr, tg, tb;
            color2rgb(mip_tex[(((u >> 16) & tmask) << mip_shift) + ((v >> 16) & tmask)], &tr, &tg, &tb);
            vec3 vert = { zok * (x - xcenter) * fokx, zok * (y - ycenter) * foky, zok };
            int sr = 0, sg = 0, sb = 0;
            if (lit)
                for (int i = 1; i <= rt_lights; i++) {
                    int l = rt_cull[i];
                    float lx = vert.x - L.cam[l].x, ly = vert.y - L.cam[l].y, lz = vert.z - L.cam[l].z;
                    float d = lx * lx + ly * ly + lz * lz;
                    float teta = (lx * n.x + ly * n.y + lz * n.z) / (safe_sqrt(d) * d);
                    if (transi) teta = fabsf(teta);
                    else if (!(teta > 0)) continue;
                    int pr = iround(L.intensity[l] * (float)L.r[l] * teta);
                    int pg = iround(L.intensity[l] * (float)L.g[l] * teta);
                    int pb = iround(L.intensity[l] * (float)L.b[l] * teta);
                    long long surlit = ((long long)tr * pr + (long long)tg * pg + (long long)tb * pb) >> 8;
                    if (transi) surlit = (surlit * transadj) >> 8;
                    if (E.cast_shadows && surlit >= E.shadow_tolerance &&
                        (skip <= 1 || x % skip == 0 || x == x1 || x == x2 - 1 || x == 0 || x == W1)) {
                        int na;
                        sh_tmp[l] = ray_shadow_pixel(L.cam[l], vert, dbli, l, al_tmp[l], &na);
                        na_tmp[l] = na;
                    }
                    tint_through_alpha(&pr, &pg, &pb, al_tmp[l], na_tmp[l]);
                    if (!sh_tmp[l]) { sr += pr; sg += pg; sb += pb; }
                }
            sr += cr >> 16; sg += cg >> 16; sb += cb >> 16;
            uint32_t fr = (uint32_t)(((long long)tr * sr) >> 8), fg = (uint32_t)(((long long)tg * sg) >> 8),
                     fb = (uint32_t)(((long long)tb * sb) >> 8);
            if (transi) {
                fr = (fr * transadj) >> 8; fg = (fg * transadj) >> 8; fb = (fb * transadj) >> 8;
                if (fr > 255) fr = 255;
                if (fg > 255) fg = 255;
                if (fb > 255) fb = 255;
                uint32_t r2, g2, b2;
                color2rgb(row[x], &r2, &g2, &b2);
                fr = ((fr * (256 - transi)) >> 8) + ((r2 * transi) >> 8);
                fg = ((fg * (256 - transi)) >> 8) + ((g2 * transi) >> 8);
                fb = ((fb * (256 - transi)) >> 8) + ((b2 * transi) >> 8);
            }
            row[x] = rgb2color(fr > 255 ? 255 : fr, fg > 255 ? 255 : fg, fb > 255 ? 255 : fb);
        }
    }
}

static void line32(int x1, int y1, int x2, int y2, uint32_t col) {
    int dx = abs(x2 - x1), sx = x1 < x2 ? 1 : -1;
    int dy = -abs(y2 - y1), sy = y1 < y2 ? 1 : -1;
    int err = dx + dy, guard = 0;
    for (;;) {
        if (x1 >= 0 && x1 < E.width && y1 >= 0 && y1 < E.height) E.fb[y1 * E.width + x1] = col;
        if ((x1 == x2 && y1 == y2) || ++guard > 8000) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x1 += sx; }
        if (e2 <= dx) { err += dx; y1 += sy; }
    }
}

static void draw_poly(int n, const int *xs, const int *ys, const int *zs,
                      int (*cols)[3], const int *us, const int *vs, int alpha, int dbli) {
    int mny = ys[0], mxy = ys[0];
    for (int i = 1; i < n; i++) {
        if (ys[i] < mny) mny = ys[i];
        if (ys[i] > mxy) mxy = ys[i];
    }
    if (mny < 0) mny = 0;
    if (mxy > E.height - 1) mxy = E.height - 1;
    if (mxy < 0 || mny > E.height - 1) return;

    for (int y = mny; y <= mxy; y++) { ed_x[y][0] = E.width; ed_x[y][1] = -1; }
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        scan_edge(xs[i], ys[i], xs[j], ys[j], cols[i], cols[j], zs[i], zs[j], us[i], vs[i], us[j], vs[j]);
    }
    if (E.prpixel) textured_polygon_pp(mny, mxy, alpha, dbli);
    else if (alpha > 0) textured_polygon(mny, mxy, SPAN_ALPHA, alpha);
    else textured_polygon(mny, mxy, E.old_rendering ? SPAN_OLD : SPAN_NORMAL, 0);
}

/* ---- Polygon setup (GPolDraw.pas) -------------------------------------- */
static void adjust_view_params(void) {
    float fovan = (E.fov / 2.0f) * PI / 180;
    E.fovtan = sinf(fovan) / cosf(fovan);
    E.focus_x = E.width / 2.0f / E.fovtan;
    E.focus_y = (E.width == 320) ? E.focus_x / 1.2f : E.focus_x;
    float fovfac = (MAX_NEAR_Z_CLIP - MIN_NEAR_Z_CLIP) / (float)(MAX_FOV - DEFAULT_FOV);
    if (E.fov >= DEFAULT_FOV) E.near_z = MAX_NEAR_Z_CLIP - (E.fov % DEFAULT_FOV) * fovfac;
    else E.near_z = MAX_NEAR_Z_CLIP;
}

static int in_frustum(const quad *p) {
    float tz[4];
    for (int k = 0; k < 4; k++) tz[k] = p->t[k].z * E.fovtan;
    int all;
    all = 1; for (int k = 0; k < 4; k++) if (!(p->t[k].x <= -tz[k])) { all = 0; break; } if (all) return 0;
    all = 1; for (int k = 0; k < 4; k++) if (!(p->t[k].x >=  tz[k])) { all = 0; break; } if (all) return 0;
    all = 1; for (int k = 0; k < 4; k++) if (!(p->t[k].y <= -tz[k])) { all = 0; break; } if (all) return 0;
    all = 1; for (int k = 0; k < 4; k++) if (!(p->t[k].y >=  tz[k])) { all = 0; break; } if (all) return 0;
    float maxz = p->t[0].z;
    for (int k = 1; k < 4; k++) if (p->t[k].z > maxz) maxz = p->t[k].z;
    if (maxz <= E.near_z || maxz >= FAR_Z_CLIP) return 0;
    return 1;
}

static void calc_perspective_unclipped(const quad *p, float *sx, float *sy) {
    float minfac = 0;
    if (p->t[0].z <= E.near_z || p->t[1].z <= E.near_z || p->t[2].z <= E.near_z || p->t[3].z <= E.near_z) {
        float minz = p->t[0].z;
        for (int k = 1; k < 4; k++) if (p->t[k].z < minz) minz = p->t[k].z;
        minfac = fabsf(minz) + 1;
    }
    for (int k = 0; k < 4; k++) {
        sx[k] = p->t[k].x * E.focus_x / (p->t[k].z + minfac) + xcenter;
        sy[k] = p->t[k].y * E.focus_y / (p->t[k].z + minfac) + ycenter;
    }
}

static int backface_visible(const float *sx, const float *sy, const quad *p) {
    float xu = sx[1] - sx[0], yu = sy[1] - sy[0], zu = p->t[1].z - p->t[0].z;
    float xv = sx[3] - sx[0], yv = sy[3] - sy[0], zv = p->t[3].z - p->t[0].z;
    vec3 n = { yu * zv - zu * yv, zu * xv - xu * zv, xu * yv - yu * xv };
    /* BackFace_Cull returns FALSE (= draw it) when the cosine to (0,0,-100) is > 0 */
    float c = (n.z * -100) / safe_sqrt((n.x * n.x + n.y * n.y + n.z * n.z) * 10000);
    return c > 0;
}

/* MipMap_Calculation + MipMapDetermine */
static int cur_level = 0;
static void mipmap_select(const float *x, const float *y, int ip) {
    int level = 0;
    if (E.mipmap) {
#define SIDE(a, b) safe_sqrt((x[b] - x[a]) * (x[b] - x[a]) + (y[b] - y[a]) * (y[b] - y[a]))
        float aa = SIDE(0, 1), bb = SIDE(1, 2), cc = SIDE(2, 3), dd = SIDE(0, 3), ee = SIDE(0, 2);
#undef SIDE
        float s1 = (aa + bb + ee) / 2, s2 = (cc + dd + ee) / 2;
        float pp = safe_sqrt(s1 * (s1 - aa) * (s1 - bb) * (s1 - ee)) +
                   safe_sqrt(s2 * (s2 - cc) * (s2 - dd) * (s2 - ee));
        float mipp = safe_sqrt(pp);
        level = cur_level;
        if (mipp < 8 * MIP_BIAS) level = 5;
        else if (mipp > 8 * MIP_BIAS && mipp < 16 * MIP_BIAS) level = 4;
        else if (mipp > 16 * MIP_BIAS && mipp < 32 * MIP_BIAS) level = 3;
        else if (mipp > 32 * MIP_BIAS && mipp < 64 * MIP_BIAS) level = 2;
        else if (mipp > 64 * MIP_BIAS && mipp < 128 * MIP_BIAS) level = 1;
        else if (mipp > 128 * MIP_BIAS) level = 0;
    }
    cur_level = level;
    mip_tex = W.tex[ip].lvl[level];
    mip_shift = 8 - level;
    texres = (256 >> level) - 1;
}

/* PolyClip: clip against the near Z plane (Sutherland-Hodgman, one plane) */
static int poly_clip(const quad *in, vec3 *out, int *us, int *vs, int (*cols)[3]) {
    int tu[4] = { 0, texres, texres, 0 };
    int tv[4] = { 0, 0, texres, texres };
    float nz = E.near_z;
    int n = 0;
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        const vec3 *a = &in->t[i], *b = &in->t[j];
        if (a->z > nz) {
            out[n] = *a; us[n] = tu[i]; vs[n] = tv[i];
            cols[n][0] = vc[i][0]; cols[n][1] = vc[i][1]; cols[n][2] = vc[i][2];
            n++;
        }
        if ((a->z < nz && b->z > nz) || (a->z > nz && b->z < nz)) {
            float dz = b->z - a->z;
            if (dz == 0) dz = 0.001f;
            float f = (nz - a->z) / dz;
            out[n].x = f * (b->x - a->x) + a->x;
            out[n].y = f * (b->y - a->y) + a->y;
            out[n].z = nz;
            int u = iround(f * (tu[j] - tu[i]) + tu[i]);
            int v = iround(f * (tv[j] - tv[i]) + tv[i]);
            us[n] = u < 0 ? 0 : (u > texres ? texres : u);
            vs[n] = v < 0 ? 0 : (v > texres ? texres : v);
            for (int c = 0; c < 3; c++) {
                int g = iround(f * (vc[j][c] - vc[i][c]) + vc[i][c]);
                cols[n][c] = g < 0 ? 0 : g;
            }
            n++;
        }
    }
    return n;
}

static void render_polygon(int idx) {
    const quad *p = &W.rotpoly[idx];
    int ip = W.pol2tex[idx], alpha = W.alphap[idx];
    if (!in_frustum(p)) return;

    float sx[4], sy[4];
    calc_perspective_unclipped(p, sx, sy);
    mipmap_select(sx, sy, ip);

    if (p->t[0].z <= E.near_z || p->t[1].z <= E.near_z || p->t[2].z <= E.near_z || p->t[3].z <= E.near_z) {
        optimize_polygon_lighting(idx);
        vertex_lighting(p, idx);
        vec3 cv[8];
        int us[8], vs[8], cols[8][3], xs[8], ys[8], zs[8];
        int n = poly_clip(p, cv, us, vs, cols);
        if (n < 3) return;
        for (int i = 0; i < n; i++) {
            xs[i] = iround(cv[i].x * E.focus_x / cv[i].z + xcenter);
            ys[i] = iround(cv[i].y * E.focus_y / cv[i].z + ycenter);
            zs[i] = iround(cv[i].z);
        }
        draw_poly(n, xs, ys, zs, cols, us, vs, alpha, idx);
        E.screen_poly_count++;
        if (E.showtris)
            for (int i = 0; i < n; i++)
                line32(xs[i], ys[i], xs[(i + 1) % n], ys[(i + 1) % n], rgb2color(200, 200, 200));
        return;
    }

    if (backface_visible(sx, sy, p) || W.doublesided[idx]) {
        optimize_polygon_lighting(idx);
        vertex_lighting(p, idx);
        int xs[4], ys[4], zs[4];
        int us[4] = { 0, texres, texres, 0 }, vs[4] = { 0, 0, texres, texres };
        for (int k = 0; k < 4; k++) { xs[k] = iround(sx[k]); ys[k] = iround(sy[k]); zs[k] = iround(p->t[k].z); }
        draw_poly(4, xs, ys, zs, vc, us, vs, alpha, idx);
        E.screen_poly_count++;
    }
    if (E.showtris)
        for (int k = 0; k < 4; k++)
            line32(iround(sx[k]), iround(sy[k]), iround(sx[(k + 1) & 3]), iround(sy[(k + 1) & 3]),
                   rgb2color(200, 200, 200));
}

static int cmp_front_to_back(const void *a, const void *b) {
    int ka = zsort_key[*(const int *)a], kb = zsort_key[*(const int *)b];
    return (ka > kb) - (ka < kb);
}

/* ---- Light coronas (GLCorona.pas) -------------------------------------- */
/* Textured_Light: the sprite is tinted towards the light colour, scaled by
 * the light's intensity and added to the screen */
static void textured_light(int x1, int x2, int y, int R, int G, int B, int u1, int v1, int u2, int v2, int intens) {
    const int W1 = E.width - 1;
    if (y < 0 || y > E.height - 1) return;
    if ((x1 > W1 && x2 > W1) || (x1 < 0 && x2 < 0)) return;
    if (x1 > x2) { int t; t = x1; x1 = x2; x2 = t; t = u1; u1 = u2; u2 = t; t = v1; v1 = v2; v2 = t; }
    int len = x2 - x1, du = 0, dv = 0;
    if (len) { du = ((u2 - u1) * 65536) / len; dv = ((v2 - v1) * 65536) / len; }
    int u = u1 * 65536, v = v1 * 65536;
    uint32_t *row = E.fb + y * E.width;
    for (int x = x1; x <= x2 - 1; x++, u += du, v += dv) {
        if (x < 0 || x > W1) continue;
        int tu = u >> 16, tv = v >> 16;
        if (tu < 0) tu = 0; if (tu > 255) tu = 255;
        if (tv < 0) tv = 0; if (tv > 255) tv = 255;
        uint32_t r1, g1, b1, r2, g2, b2;
        color2rgb(E.corona[tu * 256 + tv], &r1, &g1, &b1);
        int ar = R - (255 - (int)r1), ag = G - (255 - (int)g1), ab = B - (255 - (int)b1);
        r1 += ar > 0 ? ar : 0; g1 += ag > 0 ? ag : 0; b1 += ab > 0 ? ab : 0;
        r1 = (r1 * intens) >> 8; g1 = (g1 * intens) >> 8; b1 = (b1 * intens) >> 8;
        if (r1 > 255) r1 = 255;
        if (g1 > 255) g1 = 255;
        if (b1 > 255) b1 = 255;
        color2rgb(row[x], &r2, &g2, &b2);
        r2 += r1; g2 += g1; b2 += b1;
        row[x] = rgb2color(r2 > 255 ? 255 : r2, g2 > 255 ? 255 : g2, b2 > 255 ? 255 : b2);
    }
}

/* DrawLightSprite. The original skipped coronas at 1280x960 because of a bug
 * it never tracked down; this port draws them at every resolution. */
static void draw_light_sprite(int l) {
    vec3 lp = L.cam[l];
    if (lp.z < 3 || !E.corona) return;
    int tx = iround(lp.x * E.focus_x / lp.z + xcenter), ty = iround(lp.y * E.focus_y / lp.z + ycenter);
    if (tx < 0 || tx > E.width - 1 || ty < 0 || ty > E.height - 1) return;
    if (lp.z > E.zbuf[ty * E.width + tx]) return;          /* hidden behind something */
    float sc = safe_sqrt(lp.x * lp.x + lp.y * lp.y + lp.z * lp.z) / 7;
    if (sc < 100) sc = 100;
    if (L.dynamic[l]) sc = 100;
    int xs[4] = { iround((lp.x - sc) * E.focus_x / lp.z + xcenter), iround((lp.x - sc) * E.focus_x / lp.z + xcenter),
                  iround((lp.x + sc) * E.focus_x / lp.z + xcenter), iround((lp.x + sc) * E.focus_x / lp.z + xcenter) };
    int ys[4] = { iround((lp.y - sc) * E.focus_y / lp.z + ycenter), iround((lp.y + sc) * E.focus_y / lp.z + ycenter),
                  iround((lp.y + sc) * E.focus_y / lp.z + ycenter), iround((lp.y - sc) * E.focus_y / lp.z + ycenter) };
    int us[4] = { 0, 255, 255, 0 }, vs[4] = { 0, 0, 255, 255 }, zero[3] = { 0, 0, 0 };
    int mny = ys[0], mxy = ys[0];
    for (int i = 1; i < 4; i++) { if (ys[i] < mny) mny = ys[i]; if (ys[i] > mxy) mxy = ys[i]; }
    if (mny < 0) mny = 0;
    if (mxy > E.height - 1) mxy = E.height - 1;
    if (mxy < 0 || mny > E.height - 1) return;
    for (int y = mny; y <= mxy; y++) { ed_x[y][0] = E.width; ed_x[y][1] = -1; }
    int z = iround(lp.z);
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        scan_edge(xs[i], ys[i], xs[j], ys[j], zero, zero, z, z, us[i], vs[i], us[j], vs[j]);
    }
    if (E.showtris)
        for (int i = 0; i < 4; i++) line32(xs[i], ys[i], xs[(i + 1) & 3], ys[(i + 1) & 3], rgb2color(200, 200, 200));
    int intens = L.intensity[l] / 1500;
    if (intens > 300) intens = 300;
    for (int y = mny; y <= mxy; y++)
        textured_light(ed_x[y][0], ed_x[y][1], y, L.r[l], L.g[l], L.b[l], ed_t[y][0], ed_t[y][1], ed_t[y][2], ed_t[y][3], intens);
}

/* ---- FSAA (GEffects.fsa32bpp) ------------------------------------------- */
/* Each inner pixel becomes the average of itself and the average of its four
 * neighbours, in place, unless all five are equal. Same order as the asm. */
static void fsaa(void) {
    const int w = E.width, h = E.height;
    uint32_t *fb = E.fb;
    for (int x = w - 2; x >= 1; x--)
        for (int y = h - 2; y >= 1; y--) {
            int o = y * w + x;
            uint32_t p1 = fb[o - 1], p2 = fb[o + 1], p3 = fb[o - w], p4 = fb[o + w], p5 = fb[o];
            if (p1 == p2 && p2 == p3 && p3 == p4 && p4 == p5) continue;
            uint32_t r[5], g[5], b[5];
            color2rgb(p1, &r[0], &g[0], &b[0]); color2rgb(p2, &r[1], &g[1], &b[1]);
            color2rgb(p3, &r[2], &g[2], &b[2]); color2rgb(p4, &r[3], &g[3], &b[3]);
            color2rgb(p5, &r[4], &g[4], &b[4]);
            fb[o] = rgb2color((((r[0] + r[1] + r[2] + r[3]) >> 2) + r[4]) >> 1,
                              (((g[0] + g[1] + g[2] + g[3]) >> 2) + g[4]) >> 1,
                              (((b[0] + b[1] + b[2] + b[3]) >> 2) + b[4]) >> 1);
        }
}

static void draw_crosshair(void) {
    uint32_t c = rgb2color(255, 255, 255);
    for (int i = -4; i <= 4; i++) {
        int x = xcenter + i, y = ycenter + i;
        if (x >= 0 && x < E.width) E.fb[ycenter * E.width + x] = c;
        if (y >= 0 && y < E.height) E.fb[y * E.width + xcenter] = c;
    }
}

/* Render_Scene */
void render_scene(void) {
    E.screen_poly_count = 0;
    E.rays_cast = 0;

    for (int i = 0, n = E.width * E.height; i < n; i++) { E.fb[i] = 0xFF000000u; E.zbuf[i] = 32767; }

    adjust_view_params();
    rotate_objects();
    translate_world(E.eye);
    rotate_world(E.agolx, E.agoly, E.agolz);
    determine_zone_locality();

    if (W.npoly > zsort_cap) {
        zsort_cap = W.npoly;
        zsort_key = realloc(zsort_key, sizeof(int) * zsort_cap);
        zsort_idx = realloc(zsort_idx, sizeof(int) * zsort_cap);
    }
    for (int i = 0; i < W.npoly; i++) {
        const quad *p = &W.rotpoly[i];
        zsort_key[i] = iround(p->t[0].z + p->t[1].z + p->t[2].z + p->t[3].z);
        zsort_idx[i] = i;
    }
    qsort(zsort_idx, W.npoly, sizeof(int), cmp_front_to_back);

    /* pick, per light, the polygons that can shadow what is in view */
    if (E.cast_shadows) shadow_frame_prepare();
    else E.shadow_polys = 0;

    /* Opaque polygons, front to back. Polygons that only cast shadows
     * (cast but don't receive) are invisible, as in the original. */
    for (int k = 0; k < W.npoly; k++) {
        int i = zsort_idx[k];
        if (W.alphap[i] == 0 && !(!W.recv_shadow[i] && W.cast_shadow[i]) && polygon_in_player_zone(&W.rotpoly[i]))
            render_polygon(i);
    }
    /* Transparent polygons, back to front */
    for (int k = W.npoly - 1; k >= 0; k--) {
        int i = zsort_idx[k];
        if (W.alphap[i] > 0 && !(!W.recv_shadow[i] && W.cast_shadow[i]) && polygon_in_player_zone(&W.rotpoly[i]))
            render_polygon(i);
    }
    /* light coronas, after everything else (as in the original, where they
     * sit past the end of the sorted range) */
    if (!E.lightsoff && E.lensfv)
        for (int l = 1; l <= L.litmax; l++)
            if (!L.disabled[l] && vertex_in_player_zone(L.cam[l])) draw_light_sprite(l);

    if (E.fsaa) fsaa();
    draw_crosshair();
}

