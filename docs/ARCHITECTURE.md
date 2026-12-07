# GENS 2 browser port — architecture

This document describes the C / WebAssembly port in `web/`. The original
Pascal engine in `Source/` is the reference implementation; each C file
names the Pascal units it was ported from.

The diagrams are written in [Mermaid](https://mermaid.js.org/), which GitHub
renders as pictures.

## Contents

1. [Architecture](#1-architecture)
2. [Source files](#2-source-files)
3. [The JavaScript ↔ WebAssembly interface](#3-the-javascript--webassembly-interface)
4. [Frame flow](#4-frame-flow)
5. [Rendering pipeline](#5-rendering-pipeline)
6. [Game state chart](#6-game-state-chart)
7. [Input](#7-input)
8. [Data and coordinates](#8-data-and-coordinates)
9. [Differences from the original](#9-differences-from-the-original)
10. [Build and deploy](#10-build-and-deploy)

---

## 1. Architecture

Everything visible is computed on the CPU inside WebAssembly. The browser
only copies the finished 32-bit framebuffer onto a 2D `<canvas>` with
`putImageData`. No WebGL or WebGPU is used.

```mermaid
flowchart TB
    subgraph Browser["Browser page (web/shell)"]
        HTML["index.html<br/>canvas, HUD, ☰ menu, help, touch overlay"]
        JS["main.js<br/>main loop, input, blit"]
        Canvas["2D canvas<br/>putImageData"]
        LS[("localStorage<br/>invert Y, last map")]
    end

    subgraph WASM["Engine (web/src, C → WebAssembly)"]
        Engine["engine.c<br/>state, tick, input, light firing, exports"]
        Render["render.c<br/>transform, culling, lighting, rasteriser,<br/>coronas, FSAA"]
        Shadow["shadow.c<br/>shadow casters, shadow rays"]
        LogC["log.c<br/>Gens2.log"]
        Shot["screenshot.c<br/>F9 / Q BMPs"]
        Physics["physics.c<br/>collision, gravity, jump"]
        ASE["ase.c<br/>.ASE world loader"]
        Tex["texture.c<br/>BMP loader, filter, mipmaps"]
        Math["math3d.c<br/>vector maths, rotations"]
        FB[("framebuffer + Z-buffer<br/>in WASM memory")]
    end

    subgraph Data["Preloaded files (gens.data)"]
        Map[("Maps/World.ASE")]
        Bmp[("Textures/*.bmp")]
    end

    Extra[("maps/*.ASE + maps.json<br/>fetched when chosen")]

    HTML --> JS
    JS -- "gens_key / gens_look / gens_touch / ..." --> Engine
    JS -- "gens_tick, gens_render" --> Engine
    Engine --> Render
    Engine --> Physics
    Engine --> ASE
    ASE --> Tex
    Render --> Math
    Render --> Shadow
    Engine --> LogC
    Engine --> Shot
    Shot -- "ScreenShots/*.bmp → download / .zip" --> JS
    JS -- "fetch, FS.writeFile, gens_load_map" --> Extra
    Physics --> Math
    ASE --> Map
    Tex --> Bmp
    Render --> FB
    FB -- "Uint8ClampedArray view" --> JS
    JS --> Canvas
    JS <--> LS
```

Emscripten builds three files: `gens.wasm` (the engine), `gens.js` (the
loader and runtime) and `gens.data` (the map and textures, mounted in a
virtual file system at `/Maps` and `/Textures`). `build.sh` also copies the
other maps from `Maps/` to `dist/maps/` with a `maps.json` list; the ☰ menu's
Map select (or `?map=World2` in the URL) fetches one, writes it to
`/Maps/extra/` in the virtual file system and calls `gens_load_map()`. The last
choice is kept in `localStorage`.

## 2. Source files

| File | Ported from | Responsibility |
|------|-------------|----------------|
| `web/src/gens.h` | `GTypes3D`, `Globals` | Types (`vec3`, `quad`), limits, global state structs `W` (world), `L` (lights), `E` (engine), `IN` (input) |
| `web/src/engine.c` | `GInit`, `GCamera`, `GInput`, `GFunCont`, `GVxLight` | Defaults/reset, camera look and movement, key handling, fired and head lights, simulation tick, functions exported to JS |
| `web/src/render.c` | `GPolDraw`, `Draw_pas`, `GTransfr`, `GSpcPart`, `RayTrace`, `GLCorona`, `GEffects` (FSAA) | World transform, zone visibility, frustum and back-face culling, near-plane clipping, per-vertex and per-pixel lighting with shadow rays, scanline rasteriser, Z-buffer, alpha blending, light coronas, FSAA |
| `web/src/shadow.c` | `GShOptmz`, `GRShadow` | Per light and frame: list of shadow-casting polygons the light shines on, clipped to the view, nearest first; ray tests with the last-hit cache; glass tints instead of blocking |
| `web/src/physics.c` | `GPhysics` | Sphere-vs-polygon collision, gravity, jumping |
| `web/src/ase.c` | `GLoadASE` | Clears the old world, then parses an `.ASE` map: materials, quads, lights, sphere zones, rotating objects; `fix_scene` axis rotation |
| `web/src/log.c` | `GOut2Log` | `Gens2.log`: the same header and timed "step ... OK --- N ms." lines; in the browser it is `/Gens2.log` in memory, shown from ☰ → Gens2.log |
| `web/src/screenshot.c` | `GMisc` (`Take_ScreenShot`), `GFunCont` | F9 / Q: 24-bit BMPs `ScreenShots/Gens<N>.bmp`, taken in the tick; recording stops at 384 MB |
| `web/src/texture.c` | `GTexture`, `GEffects` | 24-bit BMP loading, "no texture" pattern, 3-pass blur filter, `GenerateMipMaps` port, average colours, corona sprite |
| `web/src/math3d.c` | `GMath3D`, `G3DNowFn` | Normals, distances, point-in-quad, rotations. The `__USE_3DNOW__` `InsideTest` becomes WASM SIMD128 (four edge tests in one vector) when built with `-msimd128` |
| `web/shell/index.html` | — | Page layout, settings menu, help, touch overlay |
| `web/shell/main.js` | `GWinMnge`, `GDDraw7M` (replaced) | Main loop, keyboard/mouse/touch forwarding, menu, HUD, canvas blit |
| `web/build.sh` | `Build Gens 2.BAT` | Emscripten build into `web/dist/` |

## 3. The JavaScript ↔ WebAssembly interface

| Export | Called by JS when | Does |
|--------|-------------------|------|
| `gens_init()` | runtime ready | Reset settings, load world and textures, set 640×480 |
| `gens_tick()` | every 32 ms of real time | One simulation step (see §4) |
| `gens_render()` | every animation frame | Draw the scene into the framebuffer |
| `gens_framebuffer()`, `gens_width()`, `gens_height()` | every frame | Where the pixels are and how many |
| `gens_key(vk, down, repeat)` | `keydown` / `keyup` / menu buttons | Updates the key table; a fresh press runs the key's action |
| `gens_look(dx, dy)` | mouse move (captured or dragging), touch look drag | Adds to the look delta |
| `gens_mouse_button(button, down)` | mouse buttons | Left press fires a light, right button = jump |
| `gens_touch(fwd, strafe, jump)` | touch stick / jump button | Analog movement and jump |
| `gens_fire()` | touch FIRE button | Fires a light |
| `gens_release_all()` | window blur, pointer lock lost | Clears held keys and buttons |
| `gens_set_invert_y(on)` | Invert Y checkbox, saved preference | Sets `invertm` |
| `gens_set_mode(m)` | resolution menu | 0–4 → 320×200 … 1280×960 |
| `gens_stat(n)` | HUD and menu | Reads counters and toggle states (25 per-pixel, 26 shadows, 27 coronas, 28 FSAA, 29 rays, 30 ray skip, 31 shadow tolerance, 32 casters, 33 caster polygons in use, 34 vsync, 35 recording, 36 last screenshot number, 37 "Writing ScreenShot" timer, 38 refresh Hz, 39 SIMD build) |
| `gens_path_buffer()` | before `gens_load_map` | A 512-byte buffer JS writes the map path into |
| `gens_load_map()` | Map select | Resets the engine and loads the map at that path |
| `gens_set_refresh(hz)` | after 60 synced frames | Stores and logs the measured display refresh rate |
| `gens_log_path()`, `gens_shot_dir()`, `gens_shot_name()` | log panel, screenshot downloads | Paths in the in-memory file system |
| `gens_shots_cleared()` | after the page downloads and deletes the shots | Resets the screenshot memory counter |

Keys travel as Windows virtual-key codes (`'W'`, `VK_F3`, ...) so the C code
matches the original `GInput.pas` one for one.

## 4. Frame flow

The original ran its logic once per rendered frame and locked the frame rate
to one frame per 32 ms. The port keeps that logic rate with a fixed-step
loop. With vsync on (the default) it renders once per display refresh; with
vsync off (`V`) a `MessageChannel` loop renders as fast as the CPU allows.

```mermaid
flowchart TD
    A([next frame]) --> B["acc += elapsed time<br/>(capped at 250 ms)"]
    B --> C{"acc ≥ 32 ms<br/>and fewer than 5 ticks?"}
    C -- yes --> T["gens_tick()"]
    T --> C
    C -- no --> S["checkShots: download new F9 BMPs,<br/>or the .zip when a Q recording ends"]
    S --> R["gens_render()"]
    R --> P["putImageData:<br/>framebuffer → canvas"]
    P --> H["update HUD text<br/>(FPS, vsync, REC, stats)"]
    H --> V{"vsync on<br/>(gens_stat 34)?"}
    V -- yes --> A1["requestAnimationFrame"] --> A
    V -- no --> A2["MessageChannel.postMessage<br/>(rAF while the tab is hidden)"] --> A

    subgraph Tick["gens_tick() — one simulation step"]
        direction TB
        T1["camera_update:<br/>arrow keys + mouse/touch look,<br/>W/A/S/D + touch stick movement"]
        T2["player_physics_update:<br/>jump, collision, gravity"]
        T3["key_autorepeat:<br/>held keys 3–0, [ ], , ."]
        T4["dynamic_light_movement:<br/>move and bounce rocket lights"]
        T5["rotating_head_light<br/>(if headlights on)"]
        T6["animate view (N)<br/>rotate_objects_advance"]
        T7["screenshot_update:<br/>F9 one BMP, Q one per tick"]
        T1 --> T2 --> T3 --> T4 --> T5 --> T6 --> T7
    end
    T -.-> Tick
```

Start-up:

```mermaid
sequenceDiagram
    participant Page as index.html / main.js
    participant Em as gens.js (Emscripten)
    participant C as engine (WASM)
    Page->>Em: load gens.js
    Em->>Em: fetch gens.wasm and gens.data
    Em->>Page: onRuntimeInitialized
    Page->>C: gens_init()
    C->>C: reset_engine()
    C->>C: load_world("/Maps/World.ASE")
    C->>C: load_textures() + mipmaps
    C->>C: fix_scene(), set 640×480
    C-->>Page: ok
    Page->>C: gens_set_invert_y(saved value)
    Page->>Page: hide "Loading", start main loop
```

## 5. Rendering pipeline

`render_scene()` follows `Render_Scene` in `GPolDraw.pas`.

```mermaid
flowchart TD
    S([render_scene]) --> C1["Clear framebuffer to black,<br/>Z-buffer to 32767"]
    C1 --> V["adjust_view_params:<br/>FOV → focus, near clip plane"]
    V --> RO["rotate_objects:<br/>spin rotating objects around their centers"]
    RO --> TW["translate_world:<br/>world − camera position"]
    TW --> RW["rotate_world:<br/>apply camera angles → camera space"]
    RW --> Z["determine_zone_locality:<br/>which sphere zones the player is in"]
    Z --> SO["Sort polygons by depth<br/>(sum of the 4 vertex z values)"]
    SO --> O["Pass 1: opaque polygons,<br/>front to back"]
    O --> T["Pass 2: transparent polygons,<br/>back to front"]
    T --> X["Draw crosshair"]
    X --> E([done])

    O -.-> RP
    T -.-> RP

    subgraph RP["render_polygon — per polygon"]
        direction TB
        F1{"In a player zone?<br/>Not a shadow-only caster?"}
        F1 -- no --> SK([skip])
        F1 -- yes --> F2{"In view frustum?"}
        F2 -- no --> SK
        F2 -- yes --> PR["Project 4 corners,<br/>pick mipmap level from screen area"]
        PR --> NC{"Crosses the near plane?"}
        NC -- yes --> L1["Light it"] --> CL["Clip against near plane<br/>(up to 8 vertices)"] --> D["draw_poly"]
        NC -- no --> BF{"Facing the camera<br/>or double-sided?"}
        BF -- no --> SK
        BF -- yes --> L2["Light it"] --> D
        D --> SE["scan_edge for each edge:<br/>x, colour, u/v, z per row"]
        SE --> SP["textured_polygon: spans<br/>Z-test, texel × light colour"]
    end
```

**Lighting** (per polygon, per vertex, from `GShOptmz` + `RayTrace`):

1. `optimize_polygon_lighting` keeps only lights that are inside a player
   zone and bright enough on this polygon (above `light_tolerance`).
2. `vertex_lighting` adds, for each kept light and each of the 4 corners,
   `intensity × colour × cosθ / distance²`.
3. The rasteriser interpolates those colours (Gouraud) and multiplies them
   with the texel: `(light × texel) >> 8`, clamped to 255.

**Span modes:** normal (writes Z), alpha (blends, no Z write) and the "old
Gens 1" renderer (`R`), which adds light instead of multiplying.

## 6. Game state chart

### Application

```mermaid
stateDiagram-v2
    [*] --> Loading
    Loading --> Playing: gens_init() done
    state Playing {
        [*] --> Free
        Free --> MouseCaptured: click view (pointer lock granted)
        Free --> DragLook: click view (pointer lock refused)
        MouseCaptured --> Free: Esc / lose focus
        DragLook --> DragLook: drag = look, click = fire
        Free --> Touch: first touch
        DragLook --> Touch: first touch
        Touch --> Touch: stick / look / jump / fire
    }
    Playing --> MenuOpen: ☰ (leaves pointer lock)
    MenuOpen --> Playing: ☰ or Esc
    Playing --> HelpOpen: F1 or ?
    HelpOpen --> Playing: F1, ? or Esc
    MenuOpen --> HelpOpen: Help button
```

The menu and help are HTML panels over the canvas; the engine keeps running
underneath them.

### Player movement

```mermaid
stateDiagram-v2
    [*] --> Falling
    Falling --> OnGround: touching a floor no steeper than 60°
    OnGround --> Falling: walked off an edge
    OnGround --> Jumping: Space / right button / JUMP held
    Jumping --> Falling: released
    Falling --> Jumping: Space held (it lifts every tick)
    OnGround --> NoClip: Y
    Falling --> NoClip: Y
    NoClip --> Falling: Y
    note right of OnGround: gravity reset to 3 per tick
    note right of Falling: gravity 9.81, falling time grows every tick
    note right of NoClip: no collision or gravity, W/S also move vertically
```

The jump is the original's "temporary improvisation": while the button is
held, the player rises by the move speed every tick, and gravity pulls back.

### Fired lights

```mermaid
stateDiagram-v2
    [*] --> Ready
    Ready --> Rocket: fire, light type = rocket (default)
    Ready --> Static: fire, light type = static (T)
    Rocket --> Rocket: moves every tick, bounces off walls
    Rocket --> [*]: Backspace (removes the newest light)
    Static --> [*]: Backspace
    note right of Ready: up to 100 lights in total, colour F5–F8, intensity 9 / 0
```

## 7. Input

All three input methods feed the same state in `IN` (see `CLAUDE.md`); the
engine doesn't know which device was used.

```mermaid
flowchart LR
    K["Keyboard<br/>keydown / keyup"] --> M1["code → Windows VK"]
    M1 --> GK["gens_key"]
    Mo["Mouse<br/>pointer lock or drag"] --> GL["gens_look"]
    Mo --> GB["gens_mouse_button"]
    T["Touch<br/>pointer events"] --> St["left half: stick"] --> GT["gens_touch"]
    T --> Lk["right half: drag"] --> GL
    T --> Bt["FIRE / JUMP buttons"] --> GF["gens_fire / gens_touch"]
    Me["☰ menu"] --> GK
    Me --> GI["gens_set_invert_y / gens_set_mode"]
    GK --> IN[("IN.key[256]")]
    GL --> IN2[("IN.mouse_dx / dy")]
    GB --> IN3[("IN.mouse_right")]
    GT --> IN4[("IN.touch_fwd / strafe / jump")]
```

Key presses that toggle something run once on the first `keydown` (like
`WM_KEYDOWN` in the original); held keys (movement, look, `3`–`0`, `[ ]`,
`, .`) are read from the key table every tick (like `GetAsyncKeyState`).
`F11`/`F12` (resolution) also have `-`/`=`, because browsers may keep those
keys for themselves. See the README for the full key list.

## 8. Data and coordinates

- **Polygons are quads.** The loader joins each pair of consecutive mesh
  triangles into one quad. Each quad uses its whole texture: corners 1–4 map
  to texture corners (0,0), (max,0), (max,max), (0,max). There are no UV
  coordinates in the file format the engine reads.
- **Axes.** 3ds Max `(x, y, z)` becomes `(x, −z, y)`, then `fix_scene`
  rotates the world by 90° twice, as the original does. In the result the
  engine's "up" is `+x`: gravity lowers `eye.x`, jumping raises it.
- **Sphere zones** ("mr Area Omni" lights in the map) are the space
  partitioning: only polygons and lights inside a zone the player stands in
  are drawn and lit.
- **Rotating objects** are named `... RotObject RotCenterN ax ay az`; they
  spin around the matching `RotCenterN` light by those degrees per tick.
- **Pixels** are stored as `0xAABBGGRR`, which is canvas `ImageData` byte
  order, so the framebuffer can be shown without conversion.
- **Fixed point.** The rasteriser uses 16.16 fixed point for x, z, colour
  and texture coordinates, like the Pascal version. Vertex light is clamped
  to 8191 so `light << 16` fits in 32 bits.

## 9. Differences from the original

| Area | Original | Port |
|------|----------|------|
| Ray-traced shadows (`C`, PgUp/PgDn, `,` `.`) | Yes | Yes (`shadow.c`) |
| Per-pixel lighting (`P`) | Yes | Yes |
| Light coronas (`K`) | Yes, but skipped at 1280×960 (Build 13 bug) | Yes, at every resolution |
| FSAA (`F`) | Yes | Yes |
| Texture blur filter at load | 3 passes | Same |
| Mipmaps | `GenerateMipMaps` sampled filter | Same |
| Choosing a map | Edit the source | ☰ menu Map select or `?map=` |
| Screenshots (`F9`, `Q`) | BMPs in `ScreenShots\` | Same BMPs, in memory; F9 downloads at once, a Q recording downloads as one .zip |
| Vsync (`V`) | Flag toggled but never read; `Flip` always waited for the vertical blank | Works: on = once per display refresh, off = render as fast as possible. Starts on |
| Refresh rate | Constant 60 Hz per mode (`Screen_Refresh_*`) | Measured from the display, written to `Gens2.log`, shown in the HUD |
| `Gens2.log` | File next to the exe | In memory; ☰ → Gens2.log shows and downloads it |
| 3DNow! (`G3DNowFn`) | Compile-time option for `InsideTest` | WASM SIMD128, on by default; per-pixel shadows ~20% faster |
| On-screen help / HUD | Drawn with GDI | HTML panels over the canvas |
| Depth sort | Off-by-one range (sorts 0..n−1 of a 1-based array) | Sorts all polygons |
| Not in any zone | Nothing drawn | Same (kept) |
| Rocket hitting a wall | Overwrites the player's "on ground" flag | Flag saved and restored |
| Frame rate | Logic and drawing locked to ~31 FPS | Logic at ~31 ticks/s, drawing at display rate |

## 10. Build and deploy

```mermaid
flowchart LR
    Src["web/src/*.c"] --> EM["emcc -O3 -flto<br/>(web/build.sh)"]
    Data["Maps/World.ASE<br/>Textures/"] --> EM
    EM --> Out["web/dist/<br/>gens.js, gens.wasm, gens.data"]
    Shell["web/shell/<br/>index.html, main.js"] --> Out
    Out --> Local["local: python3 -m http.server -d web/dist"]
    Push["push to main"] --> GA["GitHub Actions<br/>.github/workflows/pages.yml"]
    GA --> EM
    Out --> Pages["GitHub Pages<br/>bbojan.github.io/gens2"]
```
