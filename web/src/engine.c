/* Engine state, simulation tick, input handling and the functions exported
 * to JavaScript. Ports GInit.pas (Reset_Engine), GCamera.pas, GInput.pas,
 * GFunCont.pas, GVxLight.pas and the start-up steps of GInit.pas that write
 * Gens2.log.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE   /* native builds (tools/) */
#endif
#include "gens.h"

world_t W;
lights_t L;
engine_t E;
input_t IN;

static const int vid_modes[5][2] = { {320, 200}, {512, 384}, {640, 480}, {1024, 768}, {1280, 960} };

/* Reset_Engine: default settings (Home key) */
void reset_engine(void) {
    E.showtris = 0; E.invertm = 1; E.lightsoff = 0; E.displaypolys = 0;
    E.fsaa = 0; E.animate = 0; E.mipmap = 1;
    E.agolx = 270 * PI / 180; E.agoly = 270 * PI / 180; E.agolz = 0;
    E.mspeed = 0.005f; E.kspeed = 0.05f;
    E.prpixel = 0; E.cast_shadows = 1; E.lensfv = 1; E.noclip = 0;
    E.general_light_intensity = 200; E.fov = DEFAULT_FOV;
    E.player_move_speed = 20; E.dyn_light_speed = 30; E.lighttype = 0;
    E.general_light_r = E.general_light_g = E.general_light_b = 200;
    E.eye = (vec3){0, 0, 0};
    E.old_rendering = 0;
    E.light_tolerance = 3; E.shadow_tolerance = 3; E.shadow_type = 2;
    E.time_step = 3 / FREEFALL_GRAVITY; E.global_time = E.time_step;
    E.raytrace_skip = 4;
    E.m_filter = 1; E.mouse_sens = 2; E.keyb_sens = 2;
    /* The original reset vsync to false, but that flag was never read: Flip
     * always waited for the vertical blank (DDFLIP_WAIT), so the picture was
     * synced. The port makes V real and starts synced. */
    E.vsync = 1;
    E.autoscrshot = 0;
}

/* The world axes as seen from the camera; used to turn "forward" into a
 * world-space movement vector (RotateWorld does this in the original). */
void compute_world_axes(void) {
    float cx = sinf(E.agolx), sx = cosf(E.agolx), cy = sinf(E.agoly), sy = cosf(E.agoly),
          cz = sinf(E.agolz), sz = cosf(E.agolz);
    rottoccka((vec3){1, 0, 0}, &E.axis_x, cx, sx, cy, sy, cz, sz);
    rottoccka((vec3){0, 1, 0}, &E.axis_y, cx, sx, cy, sy, cz, sz);
    rottoccka((vec3){0, 0, 1}, &E.axis_z, cx, sx, cy, sy, cz, sz);
}

static vec3 to_world(vec3 v) {
    vec3 r = {
        E.axis_x.x * v.x + E.axis_x.y * v.y + E.axis_x.z * v.z,
        E.axis_y.x * v.x + E.axis_y.y * v.y + E.axis_y.z * v.z,
        E.axis_z.x * v.x + E.axis_z.y * v.y + E.axis_z.z * v.z,
    };
    return r;
}

static void clamp_pitch(void) {
    if (E.agoly < PI + 0.001f) E.agoly = PI + 0.001f;
    if (E.agoly > 2 * PI - 0.001f) E.agoly = 2 * PI - 0.001f;
}

/* ---- GCamera.pas -------------------------------------------------------- */
static void camera_update(void) {
    /* keyboard look */
    int xpos = 0, ypos = 0;
    if (IN.key[VK_LEFT]) xpos--;
    if (IN.key[VK_RIGHT]) xpos++;
    if (IN.key[VK_UP]) ypos--;
    if (IN.key[VK_DOWN]) ypos++;
    xpos = (int)lrintf(xpos * E.keyb_sens);
    ypos = (int)lrintf(ypos * E.keyb_sens);
    E.agolx -= xpos * E.kspeed;
    E.agoly += (E.invertm ? -1 : 1) * ypos * E.kspeed;
    clamp_pitch();

    /* mouse / touch look (deltas accumulated since the last tick) */
    float dx = IN.mouse_dx, dy = IN.mouse_dy, mx, my;
    IN.mouse_dx = IN.mouse_dy = 0;
    if (E.m_filter) { mx = (dx + IN.old_mouse_x) * 0.5f; my = (dy + IN.old_mouse_y) * 0.5f; }
    else { mx = dx; my = dy; }
    IN.old_mouse_x = dx; IN.old_mouse_y = dy;
    mx *= E.mouse_sens; my *= E.mouse_sens;
    E.agolx -= mx * E.mspeed;
    E.agoly += (E.invertm ? -1 : 1) * my * E.mspeed;
    clamp_pitch();

    /* Key_Move */
    compute_world_axes();
    vec3 vmove = { 0, E.noclip ? 0 : (E.agoly > 3 * PI / 2 ? -0.9f : 0.9f), 1 };
    vec3 vstrafe = { 1, 0, 0 };
    vec3 move = to_world(vmove), strafe = to_world(vstrafe);
    float fwd = (IN.key['W'] ? 1.f : 0.f) - (IN.key['S'] ? 1.f : 0.f) + IN.touch_fwd;
    float side = (IN.key['D'] ? 1.f : 0.f) - (IN.key['A'] ? 1.f : 0.f) + IN.touch_strafe;
    if (fwd > 1) fwd = 1; if (fwd < -1) fwd = -1;
    if (side > 1) side = 1; if (side < -1) side = -1;
    float sp = E.player_move_speed;
    /* outside no-clip mode the vertical (x) axis is left to physics */
    if (E.noclip) E.eye.x += (move.x * fwd + strafe.x * side) * sp;
    E.eye.y += (move.y * fwd + strafe.y * side) * sp;
    E.eye.z += (move.z * fwd + strafe.z * side) * sp;
}

/* ---- GVxLight.pas ------------------------------------------------------- */
static vec3 dynamic_light_velocity(void) {
    vec3 d = to_world((vec3){0, 0, 1});
    return (vec3){ d.x * E.dyn_light_speed, d.y * E.dyn_light_speed, d.z * E.dyn_light_speed };
}

static void add_static_light(void) {
    if (L.litmax >= MAX_LIGHTS) return;
    int i = ++L.litmax;
    L.mainv[i] = E.eye;
    L.r[i] = E.general_light_r; L.g[i] = E.general_light_g; L.b[i] = E.general_light_b;
    L.intensity[i] = E.general_light_intensity * 1500;
    L.shadow[i] = E.shadow_type;
    L.dynamic[i] = 0;
    L.disabled[i] = 0;
}

static void fire_light(void) {
    if (L.litmax >= MAX_LIGHTS) return;
    add_static_light();
    if (!E.lighttype) {          /* "rocket": a moving light that bounces */
        int i = L.litmax;
        L.moving[i] = E.eye;
        L.moving_factor[i] = dynamic_light_velocity();
        L.dynamic[i] = 1;
    }
}

static void dynamic_light_movement(void) {
    for (int i = 1; i <= L.litmax; i++)
        if (L.dynamic[i]) {
            L.moving[i].x += L.moving_factor[i].x;
            L.moving[i].y += L.moving_factor[i].y;
            L.moving[i].z += L.moving_factor[i].z;
            L.mainv[i] = L.moving[i];
        }
    int ground = E.on_ground;   /* the collision test overwrites it */
    for (int i = 1; i <= L.litmax; i++) {
        vec3 np;
        if (L.dynamic[i] && sphere_polygon_collision(L.mainv[i], 50, &np)) {
            vec3 f = { np.x - L.mainv[i].x + L.moving_factor[i].x,
                       np.y - L.mainv[i].y + L.moving_factor[i].y,
                       np.z - L.mainv[i].z + L.moving_factor[i].z };
            float m = vector_magnitude(f);
            L.moving_factor[i] = (vec3){ f.x / m * E.dyn_light_speed, f.y / m * E.dyn_light_speed,
                                         f.z / m * E.dyn_light_speed };
        }
    }
    E.on_ground = ground;
}

static void rotating_head_light(void) {
    if (L.litmax < 2) { E.headlight = 0; return; }
    int a = L.litmax, b = L.litmax - 1;
    float rot = E.headlight_rotate;
    L.mainv[a] = (vec3){ E.eye.x + 200, E.eye.y + 200 * sinf(rot), E.eye.z + 200 * cosf(rot) };
    L.r[a] = E.general_light_r; L.g[a] = E.general_light_g; L.b[a] = E.general_light_b;
    L.mainv[b] = (vec3){ E.eye.x + 200, E.eye.y + 200 * sinf(rot + PI), E.eye.z + 200 * cosf(rot + PI) };
    L.r[b] = E.general_light_b; L.g[b] = E.general_light_r; L.b[b] = E.general_light_g;
    L.intensity[a] = L.intensity[b] = E.general_light_intensity * 1500;
    L.shadow[a] = L.shadow[b] = E.shadow_type;
    L.dynamic[a] = L.dynamic[b] = 0;
    L.disabled[a] = L.disabled[b] = 0;
    E.headlight_rotate += 0.2f;
}

/* ---- GInput.pas --------------------------------------------------------- */
static void key_autorepeat(void) {
    if (IN.key[VK_OEM_4] && E.mspeed > 0.0001f) E.mspeed -= 0.0005f;
    if (IN.key[VK_OEM_6] && E.mspeed < 1) E.mspeed += 0.0005f;
    if (IN.key['7'] && E.kspeed > 0.001f) E.kspeed -= 0.005f;
    if (IN.key['8'] && E.kspeed < 1) E.kspeed += 0.005f;
    if (IN.key['3'] && E.fov > MIN_FOV) E.fov -= 2;
    if (IN.key['4'] && E.fov < MAX_FOV) E.fov += 2;
    if (IN.key['5'] && E.dyn_light_speed > 1) E.dyn_light_speed -= 0.5f;
    if (IN.key['6'] && E.dyn_light_speed < 50) E.dyn_light_speed += 0.5f;
    if (IN.key[VK_OEM_COMMA] && E.shadow_tolerance > 0) E.shadow_tolerance--;
    if (IN.key[VK_OEM_PERIOD] && E.shadow_tolerance < 300) E.shadow_tolerance++;
    if (IN.key['9'] && E.general_light_intensity > 0) E.general_light_intensity -= 50;
    if (IN.key['0'] && E.general_light_intensity < 10000) E.general_light_intensity += 50;
}

static void set_mode(int m) {
    if (m < 0) m = 4;
    if (m > 4) m = 0;
    E.vid_mode = m;
    char msg[96];
    snprintf(msg, sizeof msg, "Setting display mode %dx%dx32 @ %d Hz ...  ", vid_modes[m][0], vid_modes[m][1],
             E.refresh_hz > 0 ? E.refresh_hz : 60);
    write2log(msg, 0);
    render_set_resolution(vid_modes[m][0], vid_modes[m][1]);
    write2log("OK", 1);
}

/* Non-repeating key presses (WM_KEYDOWN in the original) */
static void key_input(int k) {
    switch (k) {
    case VK_F5: E.general_light_r = 200; E.general_light_g = 200; E.general_light_b = 200; break;
    case VK_F6: E.general_light_r = 200; E.general_light_g = 0;   E.general_light_b = 0;   break;
    case VK_F7: E.general_light_r = 0;   E.general_light_g = 200; E.general_light_b = 0;   break;
    case VK_F8: E.general_light_r = 0;   E.general_light_g = 0;   E.general_light_b = 200; break;
    case VK_BACK:
        if (L.litmax > 0) { L.dynamic[L.litmax] = 0; L.shadow[L.litmax] = 0; L.litmax--; }
        break;
    case VK_F3: E.showtris = !E.showtris; break;
    case VK_F2: E.displaypolys = !E.displaypolys; break;
    case 'Y': E.noclip = !E.noclip; break;
    case 'I': E.invertm = !E.invertm; break;
    case 'F': E.fsaa = !E.fsaa; break;
    case 'M': E.mipmap = !E.mipmap; break;
    case VK_F11: case VK_OEM_MINUS: set_mode(E.vid_mode - 1); break;
    case VK_F12: case VK_OEM_PLUS:  set_mode(E.vid_mode + 1); break;
    case 'T': E.lighttype = !E.lighttype; break;
    case 'K': E.lensfv = !E.lensfv; break;
    case VK_F4:
        if (E.headlight) { if (L.litmax > 1) { E.headlight = 0; L.litmax -= 2; } }
        else if (L.litmax < MAX_LIGHTS - 1) { E.headlight = 1; L.litmax += 2; rotating_head_light(); }
        break;
    case 'P': E.prpixel = !E.prpixel; break;
    case 'C': E.cast_shadows = !E.cast_shadows; break;
    case VK_PRIOR: if (E.raytrace_skip > 1) E.raytrace_skip--; break;
    case VK_NEXT:  if (E.raytrace_skip < 16) E.raytrace_skip++; break;
    case 'R': E.old_rendering = !E.old_rendering; break;
    case VK_END: E.agoly = 270 * PI / 180; break;
    case 'O': E.fov = DEFAULT_FOV; break;
    case 'L': E.lightsoff = !E.lightsoff; break;
    case 'N': E.animate = !E.animate; break;
    case 'Q': E.autoscrshot = !E.autoscrshot; break;   /* auto screenshots */
    case VK_F9: E.scrshot = 1; break;                  /* one screenshot */
    case 'V': E.vsync = !E.vsync; break;
    case VK_HOME: {
        int invert = E.invertm;   /* keep the player's invert-Y choice */
        reset_engine();
        E.invertm = invert;
        break;
    }
    default: break;
    }
}

/* Load a world (.ASE) and start over in it: default settings, eye at the
 * origin, as when Gens2.exe starts. The player's invert-Y choice is kept. */
int load_map(const char *path) {
    int invert = E.invertm, vsync = E.vsync;
    reset_engine();
    E.invertm = invert;
    E.vsync = vsync;
    E.headlight = 0;
    E.on_ground = 0;
    const char *name = strrchr(path, '/');
    char msg[320];
    snprintf(msg, sizeof msg, "Loading 3-D World %s...  ", name ? name + 1 : path);
    write2log(msg, 0);
    int ok = load_world(path);        /* writes "OK", then the texture steps */
    write2log("Setup 3-D Data...  ", 0);
    fix_scene();
    shadow_world_loaded();
    compute_world_axes();
    write2log("OK", 1);
    return ok;
}

/* ---- Exports ------------------------------------------------------------ */
EMSCRIPTEN_KEEPALIVE int gens_init(void) {
    memset(&IN, 0, sizeof IN);
    write2log("///////////////////////////////////////////////////////////////////", 1);
    write2log("Initializing Engine...", 1);
    reset_engine();
    write2log("Loading Light Corona Texture...  ", 0);
    load_corona_texture();
    write2log("OK", 1);
    int ok = load_map(GENS_DATA_ROOT "/Maps/World.ASE");   /* the default map */
    set_mode(2);   /* 640x480 */
    write_sum_time();
    write2log("///////////////////////////////////////////////////////////////////", 1);
    return ok;
}

/* JS writes a file path here (UTF-8, 0-terminated), then calls gens_load_map */
static char map_path[512];
EMSCRIPTEN_KEEPALIVE char *gens_path_buffer(void) { return map_path; }
EMSCRIPTEN_KEEPALIVE int gens_load_map(void) {
    map_path[sizeof map_path - 1] = 0;
    write2log("///////////////////////////////////////////////////////////////////", 1);
    write2log("Changing map ...", 1);
    int ok = load_map(map_path);
    write_sum_time();
    write2log("///////////////////////////////////////////////////////////////////", 1);
    return ok;
}

/* One simulation step. The original ran logic once per frame, locked to
 * ~31 FPS; the browser calls this at that fixed rate. */
EMSCRIPTEN_KEEPALIVE void gens_tick(void) {
    camera_update();
    player_physics_update();
    key_autorepeat();
    dynamic_light_movement();
    if (E.headlight) rotating_head_light();
    if (E.animate) E.agolx += 0.01f;
    rotate_objects_advance();
    screenshot_update();   /* F9 / Q, saves the last frame drawn */
}

EMSCRIPTEN_KEEPALIVE void gens_render(void) { render_scene(); }
EMSCRIPTEN_KEEPALIVE uint32_t *gens_framebuffer(void) { return E.fb; }
EMSCRIPTEN_KEEPALIVE int gens_width(void) { return E.width; }
EMSCRIPTEN_KEEPALIVE int gens_height(void) { return E.height; }

EMSCRIPTEN_KEEPALIVE void gens_key(int vk, int down, int repeat) {
    if (vk < 0 || vk > 255) return;
    IN.key[vk] = (uint8_t)(down != 0);
    if (down && !repeat) key_input(vk);
}

EMSCRIPTEN_KEEPALIVE void gens_look(float dx, float dy) { IN.mouse_dx += dx; IN.mouse_dy += dy; }

EMSCRIPTEN_KEEPALIVE void gens_mouse_button(int button, int down) {
    if (button == 0 && down) fire_light();
    if (button == 2) IN.mouse_right = down;
}

EMSCRIPTEN_KEEPALIVE void gens_touch(float fwd, float strafe, int jump) {
    IN.touch_fwd = fwd; IN.touch_strafe = strafe; IN.touch_jump = jump;
}

EMSCRIPTEN_KEEPALIVE void gens_fire(void) { fire_light(); }
EMSCRIPTEN_KEEPALIVE void gens_release_all(void) { memset(IN.key, 0, sizeof IN.key); IN.mouse_right = 0; }
EMSCRIPTEN_KEEPALIVE void gens_set_invert_y(int on) { E.invertm = on != 0; }
EMSCRIPTEN_KEEPALIVE void gens_set_mode(int m) { set_mode(m); }

/* the page measures the display's refresh rate (Screen_Refresh_* in the
 * original, where it was a constant per mode) */
EMSCRIPTEN_KEEPALIVE void gens_set_refresh(int hz) {
    E.refresh_hz = hz;
    char msg[64];
    snprintf(msg, sizeof msg, "Monitor refresh rate : %d Hz", hz);
    write2log(msg, 1);
}

/* file names for the page: the log, the screenshot folder, the last shot */
EMSCRIPTEN_KEEPALIVE const char *gens_log_path(void) { return log_file_path(); }
EMSCRIPTEN_KEEPALIVE const char *gens_shot_dir(void) { return screenshot_dir(); }
EMSCRIPTEN_KEEPALIVE const char *gens_shot_name(void) { return screenshot_last_name(); }
EMSCRIPTEN_KEEPALIVE void gens_shots_cleared(void) { screenshots_cleared(); }

/* Values for the HTML HUD */
EMSCRIPTEN_KEEPALIVE int gens_stat(int what) {
    switch (what) {
    case 0: return E.screen_poly_count;
    case 1: return W.npoly;
    case 2: return L.litmax;
    case 3: return E.fov;
    case 4: return E.invertm;
    case 5: return E.noclip;
    case 6: return E.mipmap;
    case 7: return E.lightsoff;
    case 8: return E.lighttype;   /* 1 = static lights, 0 = rockets */
    case 9: return E.vid_mode;
    case 10: return E.displaypolys;
    case 11: return E.headlight;
    case 12: return E.general_light_intensity;
    case 13: return E.old_rendering;
    case 14: return E.showtris;
    case 20: return (int)E.eye.x;
    case 21: return (int)E.eye.y;
    case 22: return (int)E.eye.z;
    case 23: return E.on_ground;
    case 24: return W.nzones;
    case 25: return E.prpixel;
    case 26: return E.cast_shadows;
    case 27: return E.lensfv;
    case 28: return E.fsaa;
    case 29: return E.rays_cast;
    case 30: return E.raytrace_skip;
    case 31: return E.shadow_tolerance;
    case 32: return W.ncasters;
    case 33: return E.shadow_polys;
    case 34: return E.vsync;
    case 35: return E.autoscrshot;
    case 36: return E.scrshot_no;
    case 37: return E.scrshot_msg_ticks;
    case 38: return E.refresh_hz;
    case 39:
#ifdef __wasm_simd128__
        return 1;   /* SIMD build (the 3DNow! paths) */
#else
        return 0;
#endif
    default: return 0;
    }
}

