/* Ray-traced shadows: port of GShOptmz.pas (choosing which polygons can
 * shadow what, per light and per frame) and GRShadow.pas (the ray tests).
 * Copyright 2005 Dimitar Vangelovski, GPL v2.
 *
 * Only polygons of objects marked "cast shadow" in 3DS Max (W.casters) can
 * block light. Every frame each light gets its own list of those, nearest
 * first, so a ray test can stop at the first hit. The last polygon that
 * blocked a light is tried first on the next ray (ShadowOccured /
 * PotentialShadowPoly), because neighbouring pixels and vertices are
 * usually shadowed by the same polygon. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "gens.h"

static int *ray_list[MAX_LIGHTS + 2];   /* PolyNo[light][..] */
static int ray_count[MAX_LIGHTS + 2];   /* RayPolys[light] */
static int shadow_hit[MAX_LIGHTS + 2];  /* ShadowOccured */
static int hit_poly[MAX_LIGHTS + 2];    /* PotentialShadowPoly */
static vec3 *n_cam, *n_world;           /* NormalLookup, plus world-space normals */
static float *sort_key;
static int list_cap;

void shadow_world_loaded(void) {
    int cap = W.ncasters > 0 ? W.ncasters : 1;
    if (cap > list_cap) {
        for (int l = 0; l < MAX_LIGHTS + 2; l++) ray_list[l] = realloc(ray_list[l], sizeof(int) * cap);
        list_cap = cap;
    }
    n_cam = realloc(n_cam, sizeof(vec3) * (W.npoly + 1));
    n_world = realloc(n_world, sizeof(vec3) * (W.npoly + 1));
    sort_key = realloc(sort_key, sizeof(float) * (W.npoly + 1));
    memset(ray_count, 0, sizeof ray_count);
    memset(shadow_hit, 0, sizeof shadow_hit);
    memset(hit_poly, 0, sizeof hit_poly);
}

/* ---- ClipShadowCastingPolygon ------------------------------------------ */
/* TRUE when the polygon can be ignored for this light: it is out of view and
 * neither the light nor its shadow can reach the view. Camera space. */
static int outside_view(vec3 v) {
    float f = E.fovtan * v.z;
    return v.x < -f || v.x > f || v.y < -f || v.y > f || v.z < E.near_z || v.z > FAR_Z_CLIP;
}
static int inside_view(vec3 v) {
    float f = E.fovtan * v.z;
    return v.x > -f && v.x < f && v.y > -f && v.y < f && v.z > E.near_z && v.z < FAR_Z_CLIP;
}

/* walk 5000 units from p, away from the light, in 50 steps */
static int shadow_ray_reaches_view(vec3 p, vec3 light) {
    float lv = p.x - light.x, mv = p.y - light.y, nv = p.z - light.z;
    float tf = (5000.0f / 50) / safe_sqrt(lv * lv + mv * mv + nv * nv);
    for (int i = 0; i <= 50; i++) {
        if (inside_view(p)) return 1;
        p.x += lv * tf; p.y += mv * tf; p.z += nv * tf;
    }
    return 0;
}

/* calls fn on a (n+1)x(n+1) grid over the quad; stops when fn returns 1 */
static int grid_any(const quad *q, int n, vec3 light, int (*fn)(vec3, vec3)) {
    vec3 f1 = { (q->t[1].x - q->t[0].x) / n, (q->t[1].y - q->t[0].y) / n, (q->t[1].z - q->t[0].z) / n };
    vec3 f2 = { (q->t[2].x - q->t[3].x) / n, (q->t[2].y - q->t[3].y) / n, (q->t[2].z - q->t[3].z) / n };
    vec3 s = q->t[0], e = q->t[3];
    for (int y = 0; y <= n; y++) {
        if (y > 0) { s.x += f1.x; s.y += f1.y; s.z += f1.z; e.x += f2.x; e.y += f2.y; e.z += f2.z; }
        vec3 fu = { (e.x - s.x) / n, (e.y - s.y) / n, (e.z - s.z) / n }, v = s;
        for (int x = 0; x <= n; x++) {
            if (x > 0) { v.x += fu.x; v.y += fu.y; v.z += fu.z; }
            if (fn(v, light)) return 1;
        }
    }
    return 0;
}
static int visible_point(vec3 v, vec3 light) { (void)light; return !outside_view(v); }

static int clip_shadow_casting_polygon(const quad *q, vec3 light) {
    vec3 mid = { (q->t[0].x + q->t[2].x) / 2, (q->t[0].y + q->t[2].y) / 2, (q->t[0].z + q->t[2].z) / 2 };
    float a = safe_sqrt((q->t[1].x - q->t[0].x) * (q->t[1].x - q->t[0].x) + (q->t[1].y - q->t[0].y) * (q->t[1].y - q->t[0].y) +
                        (q->t[1].z - q->t[0].z) * (q->t[1].z - q->t[0].z));
    float b = safe_sqrt((q->t[3].x - q->t[0].x) * (q->t[3].x - q->t[0].x) + (q->t[3].y - q->t[0].y) * (q->t[3].y - q->t[0].y) +
                        (q->t[3].z - q->t[0].z) * (q->t[3].z - q->t[0].z));
    float side = (a + b) / 2;
    int big = side > 100, n = big ? (int)lrintf(side / 40) : 0;

    /* is any part of the polygon in view? then keep it */
    int outside;
    if (big) outside = !grid_any(q, n, light, visible_point);
    else outside = outside_view(q->t[0]) && outside_view(q->t[1]) && outside_view(q->t[2]) &&
                   outside_view(q->t[3]) && outside_view(mid);
    if (!outside) return 0;

    /* out of view: drop it if the light is in view (as the original does),
     * otherwise keep it only if its shadow can fall into the view */
    if (inside_view(light)) return 1;
    if (big) return !grid_any(q, n, light, shadow_ray_reaches_view);
    for (int k = 0; k < 4; k++) if (shadow_ray_reaches_view(q->t[k], light)) return 0;
    return !shadow_ray_reaches_view(mid, light);
}

/* ---- Optimize_Shadow_Casting_Objects + Sort + ComputeNormals ----------- */
static int vertex_in_player_zone_cam(vec3 v);
static int polygon_in_player_zone_cam(const quad *p);

static int cmp_key(const void *a, const void *b) {
    float ka = sort_key[*(const int *)a], kb = sort_key[*(const int *)b];
    return (ka > kb) - (ka < kb);
}

static float min_distance(int l, int ii) {
    const quad *p = &W.rotpoly[ii];
    vec3 lv = L.cam[l];
    vec3 pts[5] = { p->t[0], p->t[1], p->t[2], p->t[3],
                    { (p->t[0].x + p->t[2].x) / 2, (p->t[0].y + p->t[2].y) / 2, (p->t[0].z + p->t[2].z) / 2 } };
    float m = 1e30f;
    for (int k = 0; k < 5; k++) {
        float d = (pts[k].x - lv.x) * (pts[k].x - lv.x) + (pts[k].y - lv.y) * (pts[k].y - lv.y) + (pts[k].z - lv.z) * (pts[k].z - lv.z);
        if (d < m) m = d;
    }
    return m;
}

void shadow_frame_prepare(void) {
    E.shadow_polys = 0;
    for (int l = 1; l <= L.litmax; l++) ray_count[l] = 0;
    for (int c = 0; c < W.ncasters; c++) {
        int ii = W.casters[c];
        const quad *p = &W.rotpoly[ii];
        vec3 mid = { (p->t[0].x + p->t[2].x) / 2, (p->t[0].y + p->t[2].y) / 2, (p->t[0].z + p->t[2].z) / 2 };
        vec3 n;
        calc_normal(p, &n);
        n_cam[ii] = n;
        calc_normal(&W.mainpoly[ii], &n_world[ii]);
        int in_zone = polygon_in_player_zone_cam(p);
        for (int l = 1; l <= L.litmax; l++) {
            if (L.disabled[l]) continue;
            /* only polygons the light shines on can cast its shadow: the same
             * cos > 0 test the lighting uses (RayAgol > 0) */
            vec3 r = { mid.x - L.cam[l].x, mid.y - L.cam[l].y, mid.z - L.cam[l].z };
            float c2 = r.x * n.x + r.y * n.y + r.z * n.z;
            if (W.doublesided[ii]) c2 = fabsf(c2);
            if (c2 <= 0) continue;
            if (in_zone && vertex_in_player_zone_cam(L.cam[l]) && !clip_shadow_casting_polygon(p, L.cam[l]))
                ray_list[l][ray_count[l]++] = ii;
        }
    }
    /* nearest first, so most rays stop early */
    for (int l = 1; l <= L.litmax; l++) {
        for (int k = 0; k < ray_count[l]; k++) sort_key[ray_list[l][k]] = min_distance(l, ray_list[l][k]);
        qsort(ray_list[l], ray_count[l], sizeof(int), cmp_key);
        E.shadow_polys += ray_count[l];
    }
}

/* ---- RayShadow / RayShadowVertex --------------------------------------- */
/* Does the segment src -> dst cross polygon ii (with normal pn) before dst?
 * Returns 0 no, 1 opaque hit, 2 hit on a transparent polygon. */
static int ray_hits(vec3 src, vec3 ray, float dist2, int ii, const quad *q, vec3 pn) {
    float den = pn.x * ray.x + pn.y * ray.y + pn.z * ray.z;
    if (den == 0) return 0;
    float tt = (pn.x * (q->t[0].x - src.x) + pn.y * (q->t[0].y - src.y) + pn.z * (q->t[0].z - src.z)) / den;
    if (tt <= 0) return 0;
    vec3 toc = { src.x + ray.x * tt, src.y + ray.y * tt, src.z + ray.z * tt };
    float d2 = (toc.x - src.x) * (toc.x - src.x) + (toc.y - src.y) * (toc.y - src.y) + (toc.z - src.z) * (toc.z - src.z);
    if (d2 >= dist2 || !inside_test(q, toc)) return 0;
    return W.alphap[ii] > 0 ? 2 : 1;
}

static int ray_shadow(vec3 src, vec3 dst, int dbli, int l, int *alpha, int *nalpha, const quad *polys, const vec3 *normals) {
    vec3 ray = { dst.x - src.x, dst.y - src.y, dst.z - src.z };
    float dist2 = ray.x * ray.x + ray.y * ray.y + ray.z * ray.z;
    *nalpha = 0;
    E.rays_cast++;
    if (shadow_hit[l]) {
        int ii = hit_poly[l];
        if (ii != dbli) {
            int h = ray_hits(src, ray, dist2, ii, &polys[ii], normals[ii]);
            if (h == 1) return 1;
            if (h == 2 && *nalpha < MAX_ALPHA_HITS) alpha[(*nalpha)++] = ii;
        }
    }
    shadow_hit[l] = 0;
    for (int k = 0; k < ray_count[l]; k++) {
        int ii = ray_list[l][k];
        if (ii == dbli) continue;
        int h = ray_hits(src, ray, dist2, ii, &polys[ii], normals[ii]);
        if (h == 1) { shadow_hit[l] = 1; hit_poly[l] = ii; return 1; }
        if (h == 2 && *nalpha < MAX_ALPHA_HITS) alpha[(*nalpha)++] = ii;
    }
    return 0;
}

/* per-vertex: world space (mainlightv, mainpoly) */
int ray_shadow_vertex(vec3 src, vec3 dst, int dbli, int l, int *alpha, int *nalpha) {
    return ray_shadow(src, dst, dbli, l, alpha, nalpha, W.mainpoly, n_world);
}

/* per-pixel: camera space (LightVertex, RotPoly) */
int ray_shadow_pixel(vec3 src, vec3 dst, int dbli, int l, int *alpha, int *nalpha) {
    return ray_shadow(src, dst, dbli, l, alpha, nalpha, W.rotpoly, n_cam);
}

/* ---- zone tests in camera space (same as render.c's) -------------------- */
extern int render_vertex_in_player_zone(vec3 v);
extern int render_polygon_in_player_zone(const quad *p);
static int vertex_in_player_zone_cam(vec3 v) { return render_vertex_in_player_zone(v); }
static int polygon_in_player_zone_cam(const quad *p) { return render_polygon_in_player_zone(p); }
