# GENS 2 — Software 3D Engine

GENS 2 is a real-time **software-rendered 3D engine** for Windows, written in
**TMT Pascal** with hand-written x86 assembler inner loops. It renders through
**DirectDraw 7**, but the DirectDraw surface is only used as a framebuffer. All
transformation, rasterisation, texturing, lighting and **ray-traced shadows**
happen on the CPU.

- **Author:** Dimitar (Dime) Vangelovski, 2004–2007
- **Version:** 1.0 Beta 3 (Build 200)
- **License:** GNU General Public License v2 (see the header of each source file)

## Goal: C / WebAssembly port

This repository is being ported to **C compiled to WebAssembly**, so the
engine runs in a web browser. Rendering stays **software only**: the CPU
draws into a framebuffer that is copied to a 2D `<canvas>`. No WebGL or WebGPU
is used. The original Pascal code in `Source/` is the reference.

The browser version will support **keyboard, mouse (pointer lock) and touch**:
on-screen stick to move, drag to look, buttons to jump, fire and change
settings.

## Credits

GENS 2 was written by **Dimitar (Dime) Vangelovski** (2004–2007) and released
under the GPL v2. Original source and downloads:
- https://code.google.com/archive/p/gens2/source/default/source
- https://code.google.com/archive/p/gens2/downloads

The C/WebAssembly port in `web/` is derived from his Pascal code.

## Browser version

`web/build.sh` (needs Emscripten) builds `web/dist/`. Serve it with any static
server, e.g. `python3 -m http.server -d web/dist`. A GitHub Actions workflow
(`.github/workflows/pages.yml`) builds and deploys it to GitHub Pages on every
push to `main`.

The browser version has every rendering feature of the original: ray-traced
shadows per vertex and per pixel (`C`, `P`, PgUp/PgDn, `,` `.`), light coronas
(`K`), FSAA (`F`) and the original texture filters. `Maps/World.ASE` loads by
default; the ☰ menu's **Map** select switches to any other map in `Maps/`
(also `?map=World2` in the URL). `F9` saves a BMP screenshot and `Q` records
one every frame (downloaded as a .zip), `V` toggles vsync, the display's
refresh rate is measured, `Gens2.log` is written and shown from the ☰ menu,
and the 3DNow! code path is ported as WebAssembly SIMD. Every feature of the
original is ported; touch controls are new.

## Documentation

- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md): how the browser port is
  built, with an architecture diagram, frame and rendering flow diagrams,
  state charts of the game and a list of differences from the original.
- [`WORKLOG.md`](WORKLOG.md): every request made while porting, and what was
  done for it.

## Features

- **World loading** from 3D Studio Max ASCII exports (`.ASE`), including
  textures and objects that rotate, animated from 3DS Max.
- **Texture-mapped polygon rasteriser** in two versions: an optimised assembler
  version (`Draw_asm.pas`) and a slower Pascal-only version for teaching and
  reference (`Draw_pas.pas`), chosen with `{$define __PASCAL_DRAW__}`.
- **Per-vertex and per-pixel lighting** with static lights and moving
  "rocket" lights.
- **Ray-traced shadows** with tuneable quality and optimisation (space
  partitioning, shadow tolerance, ray skip factor).
- **Mipmapping**, bilinear filtering and full-screen anti-aliasing (FSAA).
- **Lens flares and light coronas**, plus rotating headlights attached to the
  player.
- **Sphere-based collision detection**, gravity, jumping and climbing slopes
  up to 60°. No-clip mode is available.
- **Several resolutions** in 32 bpp (320×200 up to 1280×960), switchable while
  running, with a choice of refresh rate and vsync.
- Optional **3DNow!** maths routines (`{$define __USE_3DNOW__}`).
- An on-screen HUD and help, an FPS counter, screenshots, and a log file
  (`Gens2.log`).

## Repository layout

| Path | Contents |
|------|----------|
| `Source/` | Engine source: `GMain.pas` (main program), the `G*.pas` units, `Gdefines.inc` (compile switches), `GMain.cfg` (compiler options), `Gens2.rc`/`.RES`/`.ico` (icon and version info), `Version_Changes.txt` (original changelog) |
| `Bin/Gens2.exe` | Pre-built executable (kept in git because the compiler is not included) |
| `Maps/World.ASE` | The default world the engine loads (`Maps\World.ase`) |
| `Maps/Test Maps/` | Other test worlds |
| `Textures/` | BMP textures that the maps refer to |
| `COMPILER/` | Empty slots for the TMT Pascal compiler; see the `Files.txt` in each folder |
| `Build Gens 2.BAT` | Windows build script |

### Source units

| Unit | Responsibility |
|------|----------------|
| `GMain` | Program entry and main loop |
| `Globals`, `GTypes3D`, `Gdefines.inc` | Global state, 3D types and limits (e.g. 100,000 polygons per world), compile switches |
| `GInit`, `GWinMnge`, `GDDraw7M` | Start-up, window management, DirectDraw 7 surfaces and video modes |
| `GLoadASE` | `.ASE` world loader and world setup |
| `GTransfr`, `GMath3D`, `G3DNowFn` | World transforms and 3D maths (optionally 3DNow!) |
| `GPolDraw`, `Draw_asm`, `Draw_pas`, `GDrwPrim` | Polygon rendering, scanline rasterisers, drawing primitives |
| `GTexture`, `GEffects` | Texture loading, mipmapping, filtering, FSAA and other effects |
| `RayTrace`, `GRShadow`, `GShOptmz`, `GSpcPart` | Per-pixel and per-vertex ray tracing, shadows, shadow optimisation, space partitioning |
| `GVxLight`, `GLCorona` | Lights, lens flares and coronas |
| `GCamera`, `GPhysics` | Camera, collision, gravity and jumping |
| `GInput`, `GKeysDef`, `GFunCont` | Keyboard and mouse input, key bindings, engine function toggles |
| `GDrawHUD`, `GMisc`, `GOut2Log` | HUD and help text, screenshots and helpers, log file |

## Running

Run `Bin\Gens2.exe` on Windows with the repository root as the working
directory, so the relative paths `Maps\World.ase` and `Textures\` resolve.
The engine needs DirectX 7 or later. On macOS or Linux it may run under Wine,
but this hasn't been tested.

Screenshots are saved to `ScreenShots\` and the log is written to `Gens2.log`.

## Controls

| Key | Action |
|-----|--------|
| `W` `A` `S` `D` | Move |
| Mouse / arrow keys | Look around |
| `Space` / right mouse button | Jump |
| Left mouse button | Fire a light (static or moving "rocket" light, depending on the `T` setting) |
| `Backspace` | Remove the most recently placed static light |
| `F1` | On-screen help |
| `F2` | Polygon count display |
| `F3` | Polygon outlines |
| `F4` | Headlights |
| `F5` `F6` `F7` `F8` | Rocket light colour: white / red / green / blue |
| `F11` / `F12` | Previous / next resolution |
| `T` | Fire static or dynamic lights |
| `P` | Per-pixel lighting |
| `C` | Shadow casting |
| `L` | Static lights on/off |
| `K` | Lens flares |
| `M` | Mipmapping |
| `F` | Full-screen anti-aliasing |
| `V` | Vsync |
| `Y` | No-clip mode |
| `I` | Invert mouse |
| `N` | Rotating-object animation |
| `R` | Old / new renderer |
| `Q` | Automatic screenshots |
| `F9` | One screenshot |
| `PgUp` / `PgDn` | Shadow quality up / down |
| `,` / `.` | Shadow tolerance down / up |
| `3` / `4` | Field of view down / up (`O` resets it to 90°) |
| `5` / `6` | Rocket light speed down / up |
| `7` / `8` | Keyboard speed down / up |
| `9` / `0` | General light intensity down / up |
| `[` / `]` | Mouse speed down / up |
| `End` | Level the view |
| `Home` | Reset the engine |

## Building

The engine builds only with **TMT Pascal Multi-target 4.0 / 4.01**, which is
proprietary and **not included** in this repository.

1. Copy `TMTPC.EXE` and `SERIAL.NO` into `COMPILER/BIN/`.
2. Copy the TMT Pascal Win32 unit files (`*.FPW`, listed in
   `COMPILER/UNITS/Files.txt`) into `COMPILER/UNITS/`.
3. Run `Build Gens 2.BAT` on Windows. It copies the sources into
   `COMPILER/BIN`, compiles `GMain.pas`, renames the result to `Gens2.exe` and
   moves it into `Bin/`.

`.gitignore` keeps all compiler files, including your license serial, out of
git.

## History

See [`Source/Version_Changes.txt`](Source/Version_Changes.txt) for the
original development changelog (August 2005 onwards). The project moved from
SVN to git in December 2026. See [`WORKLOG.md`](WORKLOG.md) for the work
done since then.
