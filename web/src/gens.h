/*
 * GENS 2 3D Engine - C / WebAssembly port
 * Original Pascal engine Copyright 2004-2007 Dimitar (Dime) Vangelovski.
 * Licensed under the GNU General Public License, version 2 (see LICENSE).
 *
 * Shared types and global state. The names follow the original Pascal
 * sources in Source/ so the two can be compared side by side.
 */
#ifndef GENS_H
#define GENS_H

#include <stdint.h>

/* Folder that holds Maps/ and Textures/. Empty in the browser (the files
 * are mounted at /Maps and /Textures); set it when building natively. */
#ifndef GENS_DATA_ROOT
#define GENS_DATA_ROOT ""
#endif

#ifndef PI
#define PI 3.14159265358979323846f
#endif

/* ---- Engine limits (GTypes3D.pas / Globals.pas) ------------------------ */
#define MAX_LIGHTS        100
#define MAX_ROT_OBJECTS   100
#define MAX_ZONES         5000
#define MAX_TEX           300
#define MIP_BIAS          0.5f
#define FAR_Z_CLIP        30000.0f
#define MAX_XRES          1280
#define MAX_YRES          960

#define MIN_NEAR_Z_CLIP   35.0f
#define MAX_NEAR_Z_CLIP   63.0f
#define MIN_FOV           10
#define MAX_FOV           130
#define DEFAULT_FOV       89

/* GPhysics.pas */
#define PLAYER_SPHERE_RADIUS 100.0f
#define FREEFALL_GRAVITY     9.81f
#define GRAVITY_ON_GROUND    3.0f
#define MAX_STEEPNESS        60.0f

typedef struct { float x, y, z; } vec3;
typedef struct { vec3 t[4]; } quad;   /* "lice" - every polygon is a quad */

/* ---- Textures (GTexture.pas) ------------------------------------------- */
/* Mip level 0 = 256x256 ... level 5 = 8x8. Pixels are stored as
 * 0xAABBGGRR so the framebuffer can go straight into a canvas ImageData. */
#define MIP_LEVELS 6
typedef struct {
    uint32_t *lvl[MIP_LEVELS];
    uint8_t avg_r, avg_g, avg_b;  /* SrBoja_R/G/B */
} texture_t;

/* ---- World ------------------------------------------------------------- */
typedef struct {
    int npoly;
    quad *world_raw;    /* MainPolyWorld - as loaded, before FixScene */
    quad *mainpoly;     /* world space (after FixScene / object rotation) */
    quad *poligon;      /* translated to the camera */
    quad *rotpoly;      /* camera space */
    int *pol2tex;
    uint8_t *alphap;
    uint8_t *doublesided;
    uint8_t *cast_shadow, *recv_shadow;
    int ncasters;       /* polygons of objects with PROP_CASTSHADOW 1 */
    int *casters;       /* PolyNoMain */

    int ntex;           /* MaterialCount + 1 (last one = "no texture") */
    int material_count;
    texture_t tex[MAX_TEX + 1];

    /* rotating objects */
    int nrot;
    int rot_count[MAX_ROT_OBJECTS + 1];
    int *rot_polys[MAX_ROT_OBJECTS + 1];
    int rot_center_index[MAX_ROT_OBJECTS + 1];
    vec3 rot_center[MAX_ROT_OBJECTS + 1];
    vec3 rot_angles[MAX_ROT_OBJECTS + 1], rot_angles_add[MAX_ROT_OBJECTS + 1];

    /* sphere zones (space partitioning) */
    int nzones;
    vec3 zone_main[MAX_ZONES + 1], zone_tmp[MAX_ZONES + 1], zone_cam[MAX_ZONES + 1];
    float zone_radius[MAX_ZONES + 1];
} world_t;

typedef struct {
    int litmax;                         /* number of active lights */
    vec3 mainv[MAX_LIGHTS + 2];         /* world space */
    vec3 tmp[MAX_LIGHTS + 2];           /* translated */
    vec3 cam[MAX_LIGHTS + 2];           /* camera space (LightVertex) */
    int r[MAX_LIGHTS + 2], g[MAX_LIGHTS + 2], b[MAX_LIGHTS + 2];
    int intensity[MAX_LIGHTS + 2];
    int shadow[MAX_LIGHTS + 2];
    uint8_t dynamic[MAX_LIGHTS + 2], disabled[MAX_LIGHTS + 2];
    vec3 moving[MAX_LIGHTS + 2], moving_factor[MAX_LIGHTS + 2];
} lights_t;

/* ---- Engine state / toggles (Globals.pas) ------------------------------ */
typedef struct {
    int width, height;                  /* Res_Xend_p1, Res_Yend_p1 */
    int vid_mode;
    uint32_t *fb;
    int16_t *zbuf;

    int fov;
    float fovtan, focus_x, focus_y, near_z;

    vec3 eye;                           /* CameraEye */
    float agolx, agoly, agolz;
    vec3 axis_x, axis_y, axis_z;        /* WorldAxisX/Y/Z */

    float mspeed, kspeed, player_move_speed, dyn_light_speed;
    float mouse_sens, keyb_sens;
    int general_light_r, general_light_g, general_light_b, general_light_intensity;
    int light_tolerance, shadow_tolerance, shadow_type, raytrace_skip;

    int invertm, showtris, displaypolys, lightsoff, mipmap, noclip,
        lighttype, lensfv, prpixel, cast_shadows, old_rendering,
        headlight, animate, m_filter, fsaa;
    int vsync;                          /* V: 1 = draw once per display refresh */
    int refresh_hz;                     /* measured by the page (Screen_Refresh_*) */
    int scrshot, autoscrshot;           /* F9 one shot, Q one per frame */
    int scrshot_no, scrshot_msg_ticks;  /* ScrShotNo; "Writing ScreenShot" timer */

    /* physics */
    float global_time, time_step, gravity;
    int on_ground;
    float headlight_rotate;

    /* stats */
    int screen_poly_count;
    int rays_cast;                      /* RaysCasted */
    int shadow_polys;                   /* casters used this frame, all lights */

    /* lens flare / corona texture (Textures/LightCorona.bmp) */
    uint32_t *corona;
} engine_t;

extern world_t W;
extern lights_t L;
extern engine_t E;

/* ---- Input state, filled from JavaScript ------------------------------ */
typedef struct {
    uint8_t key[256];          /* Windows virtual-key codes, as in the original */
    float mouse_dx, mouse_dy;  /* accumulated since the last tick */
    float old_mouse_x, old_mouse_y;
    int mouse_right;           /* right button = jump */
    float touch_fwd, touch_strafe; /* analog stick, -1..1 */
    int touch_jump;
} input_t;
extern input_t IN;

/* Windows VK codes used by the engine */
#define VK_BACK   0x08
#define VK_SPACE  0x20
#define VK_PRIOR  0x21
#define VK_NEXT   0x22
#define VK_END    0x23
#define VK_HOME   0x24
#define VK_LEFT   0x25
#define VK_UP     0x26
#define VK_RIGHT  0x27
#define VK_DOWN   0x28
#define VK_F1     0x70
#define VK_F2     0x71
#define VK_F3     0x72
#define VK_F4     0x73
#define VK_F5     0x74
#define VK_F6     0x75
#define VK_F7     0x76
#define VK_F8     0x77
#define VK_F9     0x78
#define VK_F11    0x7A
#define VK_F12    0x7B
#define VK_OEM_PLUS   0xBB
#define VK_OEM_COMMA  0xBC
#define VK_OEM_MINUS  0xBD
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_4      0xDB  /* [ */
#define VK_OEM_6      0xDD  /* ] */

/* ---- Helpers ----------------------------------------------------------- */
static inline uint32_t rgb2color(uint32_t r, uint32_t g, uint32_t b) {
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}
static inline void color2rgb(uint32_t c, uint32_t *r, uint32_t *g, uint32_t *b) {
    *r = c & 0xFF; *g = (c >> 8) & 0xFF; *b = (c >> 16) & 0xFF;
}

/* math3d.c */
float safe_sqrt(float v);
void calc_normal(const quad *p, vec3 *n);
void tangent_normal(vec3 c, float r, vec3 point, vec3 *n);
float distance2plane(vec3 m, vec3 n, vec3 p);
void closest_point_on_line(vec3 a, vec3 b, vec3 p, vec3 *out);
int inside_test(const quad *p, vec3 x);
void arbitrary_rotation(vec3 old, vec3 *out, vec3 center, vec3 angle);
void rottoccka(vec3 in, vec3 *out, float cx, float sx, float cy, float sy, float cz, float sz);
float vector_magnitude(vec3 v);

/* ase.c */
int load_world(const char *filename);
void fix_scene(void);
const char *find_file_ci(const char *path);

/* texture.c */
int load_textures(char texnames[][256]);
void load_corona_texture(void);

/* shadow.c (GShOptmz.pas, GRShadow.pas) */
#define MAX_ALPHA_HITS 16
void shadow_world_loaded(void);
void shadow_frame_prepare(void);
int ray_shadow_vertex(vec3 src, vec3 dst, int dbli, int light, int *alpha, int *nalpha);
int ray_shadow_pixel(vec3 src, vec3 dst, int dbli, int light, int *alpha, int *nalpha);

/* render.c */
void render_set_resolution(int w, int h);
void render_scene(void);
void rotate_objects_advance(void);

/* physics.c */
int sphere_polygon_collision(vec3 center, float radius, vec3 *newpos);
void player_physics_update(void);

/* engine.c */
void reset_engine(void);
int load_map(const char *path);

/* log.c (GOut2Log) */
void write2log(const char *note, int newline);
void write_sum_time(void);
const char *log_file_path(void);

/* screenshot.c (GMisc.Take_ScreenShot) */
int take_screenshot(void);
void screenshot_update(void);
void screenshots_cleared(void);
const char *screenshot_dir(void);
const char *screenshot_last_name(void);
void compute_world_axes(void);

#endif
