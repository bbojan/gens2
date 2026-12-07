/* Port of GMath3D.pas. Copyright 2004-2007 Dimitar Vangelovski, GPL v2. */
#include <math.h>
#include "gens.h"

/* Guards SQRT against zero and negative input */
float safe_sqrt(float v) {
    if (v == 0.0f) return 0.0001f;
    return sqrtf(fabsf(v));
}

float vector_magnitude(vec3 v) {
    return safe_sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

void calc_normal(const quad *p, vec3 *n) {
    float xu = p->t[3].x - p->t[0].x, yu = p->t[3].y - p->t[0].y, zu = p->t[3].z - p->t[0].z;
    float xv = p->t[1].x - p->t[0].x, yv = p->t[1].y - p->t[0].y, zv = p->t[1].z - p->t[0].z;
    n->x = yu * zv - zu * yv;
    n->y = zu * xv - xu * zv;
    n->z = xu * yv - yu * xv;
    float rac = safe_sqrt(n->x * n->x + n->y * n->y + n->z * n->z);
    n->x /= rac; n->y /= rac; n->z /= rac;
}

void tangent_normal(vec3 c, float r, vec3 point, vec3 *n) {
    float r2 = r * r;
    n->x = (point.x - c.x) / r2;
    n->y = (point.y - c.y) / r2;
    n->z = (point.z - c.z) / r2;
    float rac = safe_sqrt(n->x * n->x + n->y * n->y + n->z * n->z);
    n->x /= rac; n->y /= rac; n->z /= rac;
}

float distance2plane(vec3 m, vec3 n, vec3 p) {
    return fabsf(n.x * m.x + n.y * m.y + n.z * m.z - n.x * p.x - n.y * p.y - n.z * p.z) /
           safe_sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
}

void closest_point_on_line(vec3 a, vec3 b, vec3 p, vec3 *out) {
    vec3 v1 = { p.x - a.x, p.y - a.y, p.z - a.z };
    vec3 v2 = { b.x - a.x, b.y - a.y, b.z - a.z };
    float rac = safe_sqrt(v2.x * v2.x + v2.y * v2.y + v2.z * v2.z);
    v2.x /= rac; v2.y /= rac; v2.z /= rac;
    float d = safe_sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    float t = v2.x * v1.x + v2.y * v1.y + v2.z * v1.z;
    if (t <= 0) { *out = a; return; }
    if (t >= d) { *out = b; return; }
    out->x = a.x + v2.x * t;
    out->y = a.y + v2.y * t;
    out->z = a.z + v2.z * t;
}

/* Is point x inside quad p (point already lies in the plane) */
#ifdef __wasm_simd128__
/* The __USE_3DNOW__ build of GMath3D.InsideTest used Dot_3DNow (G3DNowFn.pas:
 * pfmul/pfacc on two floats at a time) for the four edge tests. The wasm
 * counterpart is SIMD128: all four edges in one go, one lane per edge. */
#include <wasm_simd128.h>
int inside_test(const quad *p, vec3 x) {
    const vec3 *t = p->t;
    v128_t ax = wasm_f32x4_make(t[0].x, t[1].x, t[2].x, t[3].x);
    v128_t ay = wasm_f32x4_make(t[0].y, t[1].y, t[2].y, t[3].y);
    v128_t az = wasm_f32x4_make(t[0].z, t[1].z, t[2].z, t[3].z);
    v128_t ex = wasm_f32x4_sub(wasm_i32x4_shuffle(ax, ax, 1, 2, 3, 0), ax);
    v128_t ey = wasm_f32x4_sub(wasm_i32x4_shuffle(ay, ay, 1, 2, 3, 0), ay);
    v128_t ez = wasm_f32x4_sub(wasm_i32x4_shuffle(az, az, 1, 2, 3, 0), az);
    v128_t dx = wasm_f32x4_sub(wasm_f32x4_splat(x.x), ax);
    v128_t dy = wasm_f32x4_sub(wasm_f32x4_splat(x.y), ay);
    v128_t dz = wasm_f32x4_sub(wasm_f32x4_splat(x.z), az);
    v128_t dot = wasm_f32x4_add(wasm_f32x4_add(wasm_f32x4_mul(dx, ex), wasm_f32x4_mul(dy, ey)), wasm_f32x4_mul(dz, ez));
    return !wasm_v128_any_true(wasm_f32x4_lt(dot, wasm_f32x4_splat(0)));
}
#else
int inside_test(const quad *p, vec3 x) {
    for (int i = 0; i < 4; i++) {
        const vec3 *a = &p->t[i], *b = &p->t[(i + 1) & 3];
        float dot = (x.x - a->x) * (b->x - a->x) + (x.y - a->y) * (b->y - a->y) + (x.z - a->z) * (b->z - a->z);
        if (dot < 0) return 0;
    }
    return 1;
}
#endif

/* Rotate a point around an arbitrary center */
void arbitrary_rotation(vec3 old, vec3 *out, vec3 center, vec3 angle) {
    vec3 t = { old.x - center.x, old.y - center.y, old.z - center.z };
    float a, b;
    a = t.y * cosf(angle.x) - t.z * sinf(angle.x);
    b = t.z * cosf(angle.x) + t.y * sinf(angle.x);
    t.y = a; t.z = b;
    a = t.z * cosf(angle.y) - t.x * sinf(angle.y);
    b = t.x * cosf(angle.y) + t.z * sinf(angle.y);
    t.z = a; t.x = b;
    a = t.x * cosf(angle.z) - t.y * sinf(angle.z);
    b = t.y * cosf(angle.z) + t.x * sinf(angle.z);
    t.x = a; t.y = b;
    out->x = t.x + center.x;
    out->y = t.y + center.y;
    out->z = t.z + center.z;
}

/* The main rotation. NOTE: callers pass cx = sin(angle), sx = cos(angle),
 * exactly like the original - the engine's angles are defined that way. */
void rottoccka(vec3 in, vec3 *out, float cx, float sx, float cy, float sy, float cz, float sz) {
    vec3 r = in;
    float p1, p2;
    p1 = r.y * cx - r.z * sx;
    p2 = r.z * cx + r.y * sx;
    r.y = p1; r.z = p2;
    p1 = r.z * cy - r.x * sy;
    p2 = r.x * cy + r.z * sy;
    r.z = p1; r.x = p2;
    p1 = r.x * cz - r.y * sz;
    p2 = r.y * cz + r.x * sz;
    r.x = p1; r.y = p2;
    *out = r;
}
