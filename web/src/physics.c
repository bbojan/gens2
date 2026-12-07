/* Port of GPhysics.pas: sphere-vs-polygon collision, gravity and jumping.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2. */
#include <math.h>
#include "gens.h"

static int check_if_on_ground(vec3 n) {
    /* the engine's "up" axis is -x */
    return (-1.0f * n.x) > cosf(MAX_STEEPNESS * PI / 180);
}

/* 0 = intersecting the plane, 1 = in front, 2 = behind */
static int sphere_intersection_point(int poly, vec3 c, float r, vec3 *ip) {
    vec3 n;
    calc_normal(&W.mainpoly[poly], &n);
    float d = distance2plane(c, n, W.mainpoly[poly].t[0]);
    if (fabsf(d) < r) {
        ip->x = c.x - n.x * d;
        ip->y = c.y - n.y * d;
        ip->z = c.z - n.z * d;
        return 0;
    }
    return d >= r ? 1 : 2;
}

static int edge_sphere_collision(vec3 c, float r, int poly, vec3 *ip) {
    const quad *q = &W.mainpoly[poly];
    for (int i = 0; i < 4; i++) {
        closest_point_on_line(q->t[i], q->t[(i + 1) & 3], c, ip);
        float d = safe_sqrt((ip->x - c.x) * (ip->x - c.x) + (ip->y - c.y) * (ip->y - c.y) + (ip->z - c.z) * (ip->z - c.z));
        if (d < r) return 1;
    }
    return 0;
}

/* Tests the sphere against every polygon and returns the pushed-out center.
 * Also sets E.on_ground, like the original. */
int sphere_polygon_collision(vec3 c, float r, vec3 *newpos) {
    int hit = 0;
    E.on_ground = 0;
    for (int p = 0; p < W.npoly; p++) {
        const quad *q = &W.mainpoly[p];
        vec3 ip, n;
        if (sphere_intersection_point(p, c, r, &ip) == 0) {
            if (inside_test(q, ip)) {
                calc_normal(q, &n);
                if (check_if_on_ground(n)) E.on_ground = 1;
                float d = distance2plane(c, n, q->t[0]);
                float f = r - d;
                c.x -= n.x * f; c.y -= n.y * f; c.z -= n.z * f;
                hit = 1;
            } else if (edge_sphere_collision(c, r, p, &ip)) {
                tangent_normal(c, r, ip, &n);
                if (check_if_on_ground(n)) E.on_ground = 1;
                float d = distance2plane(c, n, ip);
                float f = r - d;
                c.x -= n.x * f; c.y -= n.y * f; c.z -= n.z * f;
                hit = 1;
            }
        }
    }
    *newpos = c;
    return hit;
}

void player_physics_update(void) {
    /* jump - "temporary improvisation" in the original, kept as is */
    if (IN.key[VK_SPACE] || IN.mouse_right || IN.touch_jump)
        E.eye.x += E.player_move_speed;

    if (!E.noclip) {
        sphere_polygon_collision(E.eye, PLAYER_SPHERE_RADIUS, &E.eye);
        if (E.on_ground) {
            E.global_time = E.time_step;
            E.gravity = GRAVITY_ON_GROUND;
        } else {
            E.global_time += E.time_step;
            E.gravity = FREEFALL_GRAVITY;
        }
        E.eye.x -= E.gravity * E.global_time;
    }
}
