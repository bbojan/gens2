/* Port of GLoadASE.pas: loads the 3D world from a 3D Studio Max .ASE file.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2.
 *
 * Every polygon is a quad built from two consecutive triangles of the mesh,
 * exactly as the original loader does. Coordinates are remapped the same
 * way (x = x, z = y, y = -z) and then rotated by fix_scene(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <dirent.h>
#include "gens.h"

static char texnames[MAX_TEX + 1][256];

static const char *find_ci(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    for (; *hay; hay++)
        if (strncasecmp(hay, needle, n) == 0) return hay;
    return NULL;
}

/* Case-insensitive file lookup: the map references "Textures\Foo.bmp" while
 * the file on disk may be "Foo.BMP". Returns a static buffer or NULL. */
const char *find_file_ci(const char *path) {
    static char out[512];
    char dir[512];
    const char *slash = strrchr(path, '/');
    if (!slash) return NULL;
    size_t dl = (size_t)(slash - path);
    memcpy(dir, path, dl);
    dir[dl] = 0;
    DIR *d = opendir(dir);
    if (!d) return NULL;
    struct dirent *e;
    const char *res = NULL;
    while ((e = readdir(d))) {
        if (strcasecmp(e->d_name, slash + 1) == 0) {
            snprintf(out, sizeof out, "%s/%s", dir, e->d_name);
            res = out;
            break;
        }
    }
    closedir(d);
    return res;
}

/* Read three floats after a keyword and remap them to engine axes */
static vec3 read_pos(const char *s) {
    float a = 0, b = 0, c = 0;
    sscanf(s, "%f %f %f", &a, &b, &c);
    vec3 v = { a, -c, b };
    return v;
}

static const char *after(const char *line, const char *key) {
    const char *p = strstr(line, key);
    return p ? p + strlen(key) : NULL;
}

/* Dynamic arrays */
static int poly_cap;
static void ensure_poly(int n) {
    if (n < poly_cap) return;
    poly_cap = poly_cap ? poly_cap * 2 : 4096;
    while (poly_cap <= n) poly_cap *= 2;
    W.world_raw   = realloc(W.world_raw,   sizeof(quad) * poly_cap);
    W.mainpoly    = realloc(W.mainpoly,    sizeof(quad) * poly_cap);
    W.poligon     = realloc(W.poligon,     sizeof(quad) * poly_cap);
    W.rotpoly     = realloc(W.rotpoly,     sizeof(quad) * poly_cap);
    W.pol2tex     = realloc(W.pol2tex,     sizeof(int) * poly_cap);
    W.alphap      = realloc(W.alphap,      poly_cap);
    W.doublesided = realloc(W.doublesided, poly_cap);
    W.cast_shadow = realloc(W.cast_shadow, poly_cap);
    W.recv_shadow = realloc(W.recv_shadow, poly_cap);
}

static int face_abc(const char *line, int *a, int *b, int *c) {
    const char *pa = strstr(line, "A:"), *pb = strstr(line, "B:"), *pc = strstr(line, "C:");
    if (!pa || !pb || !pc) return 0;
    *a = atoi(pa + 2); *b = atoi(pb + 2); *c = atoi(pc + 2);
    return 1;
}

enum { ST_NONE, ST_MATERIALS, ST_GEOM, ST_VERTS, ST_FACES, ST_GEOM_TAIL, ST_LIGHT };

int load_world(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) { printf("Cannot open %s\n", filename); write2log("FAILED !!!", 1); return 0; }

    char line[1024];
    int state = ST_NONE;
    int transp = 0;
    uint8_t alpha_value[MAX_TEX + 2] = {0};

    vec3 *verts = NULL; int vcap = 0, nverts = 0;
    int mask[4] = {1, 2, 3, 4};
    int obj_start = 0, rot_object = 0, rot_center_index = 0;
    int pending_face = 0, fa[3] = {0};
    int got_name = 0, got_pos = 0;

    /* light-object parsing */
    enum { LT_NONE, LT_LIGHT, LT_ROTCENTER, LT_ZONE } lt = LT_NONE;
    int lt_index = 0;

    /* start from a clean world, so a map can be loaded over another one */
    W.npoly = 0; W.material_count = 0; W.nrot = 0; W.nzones = 0; W.ncasters = 0;
    memset(W.rot_count, 0, sizeof W.rot_count);
    memset(W.rot_center_index, 0, sizeof W.rot_center_index);
    memset(W.rot_center, 0, sizeof W.rot_center);
    memset(W.rot_angles, 0, sizeof W.rot_angles);
    memset(W.rot_angles_add, 0, sizeof W.rot_angles_add);
    memset(&L, 0, sizeof L);

    while (fgets(line, sizeof line, f)) {
        /* ---- section starts ---- */
        if (strstr(line, "*MATERIAL_LIST {")) { state = ST_MATERIALS; continue; }
        if (strstr(line, "*GEOMOBJECT {")) {
            state = ST_GEOM;
            mask[0] = 1; mask[1] = 2; mask[2] = 3; mask[3] = 4;
            rot_object = 0;
            obj_start = W.npoly;
            nverts = 0;
            got_name = 0;
            continue;
        }
        if (strstr(line, "*LIGHTOBJECT {")) { state = ST_LIGHT; lt = LT_NONE; got_pos = 0; continue; }

        switch (state) {
        case ST_MATERIALS: {
            const char *p;
            if ((p = after(line, "*MATERIAL_TRANSPARENCY"))) {
                transp++;
                if (transp <= MAX_TEX + 1) alpha_value[transp] = (uint8_t)lrintf(strtof(p, NULL) * 255);
            } else if ((p = strstr(line, "*BITMAP \""))) {
                if (W.material_count >= MAX_TEX) break;
                W.material_count++;
                const char *t = find_ci(line, "textures");
                const char *end = strchr(p + 9, '"');
                char name[256] = "";
                if (t && end && end > t) {
                    size_t n = (size_t)(end - t);
                    if (n > 250) n = 250;
                    memcpy(name, t, n); name[n] = 0;
                    for (char *c = name; *c; c++) if (*c == '\\') *c = '/';
                    /* normalise the folder name */
                    memcpy(name, "Textures", 8);
                }
                snprintf(texnames[W.material_count], 256, "%s/%s", GENS_DATA_ROOT, name);
            }
            break;
        }
        case ST_GEOM: {
            const char *p;
            if (!got_name && (p = after(line, "*NODE_NAME \""))) {
                got_name = 1;
                if ((strstr(line, "\"Torus") || strstr(line, "\"Cylinder") || strstr(line, "\"Cone") ||
                     strstr(line, "\"Tube")) && !strstr(line, "Knot")) {
                    mask[0] = 1; mask[1] = 3; mask[2] = 4; mask[3] = 2;
                }
                if (strstr(line, "\"Plane")) { mask[0] = 4; mask[1] = 1; mask[2] = 3; mask[3] = 2; }
                if (strstr(line, "RotObject") && W.nrot < MAX_ROT_OBJECTS) {
                    const char *rc = strstr(line, "RotCenter");
                    int idx = 0; float ax = 0, ay = 0, az = 0;
                    if (rc) sscanf(rc + 9, "%d %f %f %f", &idx, &ax, &ay, &az);
                    W.nrot++;
                    rot_object = 1;
                    rot_center_index = idx;
                    W.rot_angles_add[W.nrot].x = ax * PI / 180;
                    W.rot_angles_add[W.nrot].y = -az * PI / 180;
                    W.rot_angles_add[W.nrot].z = ay * PI / 180;
                    W.rot_angles[W.nrot] = (vec3){0, 0, 0};
                    W.rot_count[W.nrot] = 0;
                    W.rot_center_index[W.nrot] = idx;
                }
            } else if (strstr(line, "*MESH_VERTEX_LIST {")) {
                state = ST_VERTS;
            } else if (strstr(line, "*MESH_FACE_LIST {")) {
                state = ST_FACES; pending_face = 0;
            }
            break;
        }
        case ST_VERTS: {
            if (strchr(line, '}')) { state = ST_GEOM; break; }
            const char *p = after(line, "*MESH_VERTEX");
            if (!p) break;
            int idx; float a, b, c;
            if (sscanf(p, "%d %f %f %f", &idx, &a, &b, &c) == 4) {
                if (nverts >= vcap) { vcap = vcap ? vcap * 2 : 1024; verts = realloc(verts, sizeof(vec3) * vcap); }
                verts[nverts++] = (vec3){ a, -c, b };
            }
            break;
        }
        case ST_FACES: {
            if (strchr(line, '}')) { state = ST_GEOM_TAIL; break; }
            if (!strstr(line, "*MESH_FACE ")) break;
            int a, b, c;
            if (!face_abc(line, &a, &b, &c)) break;
            if (!pending_face) { fa[0] = a; fa[1] = b; fa[2] = c; pending_face = 1; break; }
            pending_face = 0;
            /* the 4th vertex is the one in the second triangle not in the first */
            int d = fa[0];
            if (a != fa[0] && a != fa[1] && a != fa[2]) d = a;
            else if (b != fa[0] && b != fa[1] && b != fa[2]) d = b;
            else if (c != fa[0] && c != fa[1] && c != fa[2]) d = c;
            int vx[5];
            int src[4] = { fa[0], fa[1], fa[2], d };
            for (int i = 0; i < 4; i++) vx[mask[i]] = src[i];

            ensure_poly(W.npoly + 1);
            int pi = W.npoly++;
            quad q;
            for (int i = 0; i < 4; i++) {
                int vi = vx[i + 1];
                q.t[i] = (vi >= 0 && vi < nverts) ? verts[vi] : (vec3){0, 0, 0};
            }
            W.world_raw[pi] = q;
            W.mainpoly[pi] = q;
            W.poligon[pi] = q;
            W.rotpoly[pi] = q;
            W.pol2tex[pi] = 0;           /* assigned at MATERIAL_REF / object end */
            W.alphap[pi] = 0;
            W.doublesided[pi] = 0;
            W.cast_shadow[pi] = 0;
            W.recv_shadow[pi] = 0;
            if (rot_object) {
                int r = W.nrot;
                W.rot_polys[r] = realloc(W.rot_polys[r], sizeof(int) * (W.rot_count[r] + 1));
                W.rot_polys[r][W.rot_count[r]++] = pi;
                W.rot_center_index[r] = rot_center_index;
            }
            break;
        }
        case ST_GEOM_TAIL: {
            const char *p;
            if ((p = after(line, "*PROP_CASTSHADOW"))) {
                if (atoi(p) == 1)
                    for (int i = obj_start; i < W.npoly; i++) W.cast_shadow[i] = 1;
            } else if ((p = after(line, "*PROP_RECVSHADOW"))) {
                if (atoi(p) == 1)
                    for (int i = obj_start; i < W.npoly; i++) W.recv_shadow[i] = 1;
            } else if ((p = after(line, "*MATERIAL_REF"))) {
                int id = atoi(p) + 1;
                for (int i = obj_start; i < W.npoly; i++) {
                    W.pol2tex[i] = id;
                    W.alphap[i] = (id <= MAX_TEX + 1) ? alpha_value[id] : 0;
                    if (W.alphap[i] > 0) W.doublesided[i] = 1;
                }
                state = ST_NONE;
            } else if (line[0] == '}') {
                state = ST_NONE;
            }
            break;
        }
        case ST_LIGHT: {
            const char *p;
            if (lt == LT_NONE && (p = after(line, "*NODE_NAME \""))) {
                if (strstr(line, "\"mr Area Omni")) {
                    if (W.nzones < MAX_ZONES) { lt = LT_ZONE; lt_index = ++W.nzones; W.zone_radius[lt_index] = 0; }
                } else if (strstr(line, "\"RotCenter")) {
                    lt = LT_ROTCENTER; lt_index = atoi(p + 9);
                    if (lt_index < 1 || lt_index > MAX_ROT_OBJECTS) lt = LT_NONE;
                } else if (L.litmax < MAX_LIGHTS - 2) {
                    lt = LT_LIGHT; lt_index = ++L.litmax;
                    L.r[lt_index] = L.g[lt_index] = L.b[lt_index] = 0;
                    L.intensity[lt_index] = 0;
                    L.shadow[lt_index] = 0;
                    L.dynamic[lt_index] = 0;
                    L.disabled[lt_index] = 0;
                }
                break;
            }
            if (!got_pos && (p = after(line, "*TM_POS"))) {
                got_pos = 1;
                vec3 v = read_pos(p);
                if (lt == LT_ZONE) W.zone_main[lt_index] = v;
                else if (lt == LT_ROTCENTER) W.rot_center[lt_index] = v;
                else if (lt == LT_LIGHT) L.mainv[lt_index] = v;
            } else if (lt == LT_LIGHT && (p = after(line, "*LIGHT_SHADOWS"))) {
                if (strstr(p, "Off")) L.shadow[lt_index] = 0;
                else if (strstr(p, "Mapped")) L.shadow[lt_index] = 1;
                else if (strstr(p, "Raytraced")) L.shadow[lt_index] = 2;
            } else if (lt == LT_LIGHT && (p = after(line, "*LIGHT_COLOR"))) {
                float r = 0, g = 0, b = 0;
                sscanf(p, "%f %f %f", &r, &g, &b);
                L.r[lt_index] = (int)lrintf(r * 255);
                L.g[lt_index] = (int)lrintf(g * 255);
                L.b[lt_index] = (int)lrintf(b * 255);
            } else if (lt == LT_LIGHT && (p = after(line, "*LIGHT_INTENS"))) {
                L.intensity[lt_index] = (int)lrintf(strtof(p, NULL)) * 1500;
            } else if (lt == LT_ZONE && (p = after(line, "*LIGHT_ATTNEND"))) {
                W.zone_radius[lt_index] = strtof(p, NULL);
            }
            break;
        }
        default: break;
        }
    }
    fclose(f);
    free(verts);

    for (int i = 0; i < W.npoly; i++)
        if (W.pol2tex[i] == 0) W.pol2tex[i] = W.material_count + 1;

    /* PolyNoMain: the shadow-casting polygons, in load order */
    free(W.casters);
    W.casters = malloc(sizeof(int) * (W.npoly + 1));
    for (int i = 0; i < W.npoly; i++)
        if (W.cast_shadow[i]) W.casters[W.ncasters++] = i;

    W.ntex = W.material_count + 1;
    printf("World: %d polygons, %d materials, %d lights, %d zones, %d rotating objects, %d shadow casters\n",
           W.npoly, W.material_count, L.litmax, W.nzones, W.nrot, W.ncasters);

    write2log("OK", 1);
    return load_textures(texnames);
}

/* FixScene: rotate the world so its axes match the engine's. The original
 * swaps sin/cos when building the rotation; that is kept on purpose. */
void fix_scene(void) {
    float ax = 90 * PI / 180, ay = 90 * PI / 180, az = 0;
    float cx = sinf(ax), sx = cosf(ax), cy = sinf(ay), sy = cosf(ay), cz = sinf(az), sz = cosf(az);
    for (int i = 0; i < W.npoly; i++)
        for (int k = 0; k < 4; k++)
            rottoccka(W.mainpoly[i].t[k], &W.mainpoly[i].t[k], cx, sx, cy, sy, cz, sz);
    for (int i = 1; i <= L.litmax; i++)
        rottoccka(L.mainv[i], &L.mainv[i], cx, sx, cy, sy, cz, sz);
    for (int i = 1; i <= W.nzones; i++)
        rottoccka(W.zone_main[i], &W.zone_main[i], cx, sx, cy, sy, cz, sz);
}
