# Work Log

A record of every prompt given to Claude on this project, with what was done
in response. Newest entries go at the bottom.

---

## 2026-12-07 — Put the project under git

**Prompt:**
> lets gitinit here with a good gitignore

**Done:**
- Looked at the project: the GENS 2 software 3D engine (TMT Pascal), with
  old `.svn/` folders and a `COMPILER/` folder meant to hold the licensed
  TMT Pascal compiler.
- Wrote `.gitignore` to exclude OS files (`.DS_Store`), the old SVN metadata,
  everything in `COMPILER/BIN` and `COMPILER/UNITS` except the `Files.txt`
  notes (so the compiler and the `SERIAL.NO` license are never committed),
  TMT/Delphi/FPC build intermediates (`*.fpw`, `*.fsm`, `*.dcu`, ...), logs
  and editor files.
- Kept `Bin/Gens2.exe` tracked on purpose, because without the compiler it's
  the only way to run the engine.
- `git init -b main`.

---

## 2026-12-07 — Publish to GitHub

**Prompt:**
> give me command to add this to github

**Done:**
- Gave the commands: commit, then `gh repo create gens2 --private --source=. --remote=origin --push`,
  or a manual `git remote add` + `git push`.

**Prompt:**
> Yes, do it

**Done:**
- The user's own terminal attempt had added a placeholder remote
  (`git@github.com:YOUR_USER/gens2.git`) and failed because there were no commits yet.
  Removed that remote.
- Commit `6f2ebd6` "Initial import of Gens 2 engine" (66 files).
- Created the private repo https://github.com/bbojan/gens2 and pushed `main`.

---

## 2026-12-07 — README and work log

**Prompt:**
> add a README describing the project
>
> documetn all that we do and log all the prompts

**Prompt (sent while the work was in progress):**
> in this folder there should be an old pascal engine that is software render

**Done:**
- Read the source (unit headers, `Version_Changes.txt`, `Gens2.rc`,
  `GInput.pas`, `GCamera.pas`, `GPhysics.pas`, `Globals.pas`) and wrote
  `README.md`: an overview of the software renderer, its features, the
  repository layout, what each unit does, how to run it, the full key bindings
  and how to build it with TMT Pascal.
- Created this `WORKLOG.md`, filled in with everything done so far.
- Added `CLAUDE.md` with a rule that every future prompt and its outcome is
  added here.

**Prompt:**
> Commit the working tree changes with a sensible message.

**Done:**
- Committed `README.md`, `WORKLOG.md` and `CLAUDE.md` together in one commit,
  "Add README, work log and Claude project notes". Not pushed; the prompt only
  asked for a commit. This entry can't hold its own commit's hash; see
  `git log`.

---

## 2026-12-07 — Project goal: C / WebAssembly port

**Prompt (sent while the commit above was in progress):**
> the general goal is to port it to C wasm to run it in browser with software rendering , we should not use webgl or webgpu

**Done:**
- Recorded the goal in `CLAUDE.md` and `README.md`: port the engine to C,
  compile it to WebAssembly and run it in the browser, still rendering in
  software into a 32-bit framebuffer that gets shown through a 2D canvas.
  **No WebGL or WebGPU.**
- No porting work started yet.

**Prompt:**
> commit

**Done:**
- Committed the goal edits to `CLAUDE.md`, `README.md` and `WORKLOG.md` in
  one commit, "Document C/WebAssembly software-rendering port goal". Not
  pushed.

---

## 2026-12-07 — Input requirements for the browser port

**Prompt:**
> support mouse keyboard and touch controls

**Done:**
- The C/WASM port hasn't been started yet, so there is no code to add
  controls to. Recorded the requirement and an input design in `CLAUDE.md`
  (and a summary in `README.md`):
  - one shared input state in C (key table, mouse delta, buttons) that
    keyboard, mouse and touch all feed;
  - keyboard: original bindings, `preventDefault`, alternative keys for
    F5/F11/F12, which the browser may keep;
  - mouse: Pointer Lock and `movementX/Y`, left button fires a light, right
    button jumps;
  - touch: virtual stick on the left half, drag-to-look on the right half,
    Jump and Fire buttons, a toggle menu for the F-key features, multi-touch,
    `touch-action: none`.
- Not committed.

---

## 2026-12-07 — Initial browser port, Pages pipeline, license, credits

**Prompts:**
> lets start the initial port to browser only no desktop

> prepare gh pages pipeline and licence in root

> support invert y with option if it is in the original source or add it if not

> add credits to the original autor Dimitar Vangelovski
> https://code.google.com/archive/p/gens2/source/default/source
> https://code.google.com/archive/p/gens2/downloads

**Done:**
- `web/src/*.c`: C port of the loader, transforms, near-plane clipping,
  per-vertex lighting (no shadows), the Pascal scanline rasteriser with
  Z-buffer and alpha, mipmaps, collision/gravity/jump, rotating objects,
  rocket/static lights, headlights and key toggles. Built with Emscripten
  (`web/build.sh`), drawn to a 2D canvas with `putImageData`. No WebGL/WebGPU.
- `web/shell/`: keyboard (original bindings), Pointer Lock mouse with a
  drag-to-look fallback, touch stick/look/jump/fire, settings menu, help.
- Invert Y already existed (`I`, `invertm`, default on); added a menu
  checkbox that is remembered in localStorage.
- Bug found while testing: the back-face test was inverted; fixed.
- Verified in the browser: 3475 polygons load, lit textured rooms, 60 FPS,
  walking and falling work.
- Added `LICENSE` (GPL v2 text), `.github/workflows/pages.yml`, credits
  in README and the help panel, `web/dist/` in `.gitignore`.
- Not ported yet: ray-traced shadows, per-pixel lighting, lens flares,
  FSAA, texture blur filter. Not committed.

---

## 2026-12-07 — Test the untested parts of the browser port

**Prompt:**
> continue

**Done:**
- Found the port already committed by the user as `d44e54a`
  ("latest port work added"); the build is still clean, with no warnings.
- Tested in the in-app browser:
  - a fired static light visibly lights the nearby wall and beam;
  - the ☰ settings menu shows the engine's current state, and the Stats
    and Invert Y checkboxes change the engine (Invert Y is saved in
    localStorage);
  - pointer lock is refused inside the preview pane, and the page falls back
    to drag-to-look correctly (the view turned, no console errors);
  - the touch overlay (stick, FIRE, JUMP, ☰) lays out correctly at phone
    size (375×812). Real multi-touch input could not be tested here.
- No code changes. Not pushed; the GitHub Pages workflow has still never run.

**Prompt:**
> yes

**Done:**
- Pushed `main` to GitHub (https://github.com/bbojan/gens2) so the Pages
  workflow runs for the first time; result checked with `gh run`.

---

## 2026-12-07 — What's left from the interrupted turn

**Prompt:**
> is anythinf left from when we were stopped

**Done:**
- Checked: everything left when the earlier turn was cut off is now done
  (testing, commit `d44e54a`, push, first Pages deploy), and
  `.claude/launch.json` is committed.
- Still not done: ray-traced shadows, per-pixel lighting, lens flares, FSAA,
  the original texture blur filter and the original mipmap filtering; touch
  controls not yet tried on a real device.

**Prompt:**
> did we document all and drawn diagram of the architecture and flow diagram and state chart of the game

**Done:**
- Checked: the only docs are `README.md`, `CLAUDE.md` and `WORKLOG.md`.
  No architecture diagram, flow diagram or state chart exists yet, and the C
  port in `web/` has no design document of its own. Asked whether to add them.

**Prompt:**
> yes

**Done:**
- Wrote `docs/ARCHITECTURE.md`: architecture diagram, source file map, the
  JS ↔ WASM interface, frame-flow and start-up diagrams, rendering pipeline
  diagram, state charts (application, player movement, fired lights), input
  flow, data/coordinate notes, differences from the original, build and
  deploy diagram. 9 Mermaid diagrams, all checked to render with Mermaid 11
  in the in-app browser.
- Linked it from a new "Documentation" section in `README.md`.

---

## 2026-12-07 — 128-slide presentation

**Prompt:**
> now prepare a presentation that will be in html format with changing slides exact 128 slides with diagrams screenshots what engine did we had , what did we do to port it to web , what is it now , how was it achieved based on the documentation and the prompts log , and whatever you can that will help you
>
> i want to be able to open it on pc/mobile from a subfolder in gh page under the root https://bbojan.github.io/gens2/presentation
>
> is should be impressive , and some retro futuristic design cyberpunk / silicon graphics os inspired

**Done:**
- Screenshots: made the engine build natively too (`GENS_DATA_ROOT` in
  `gens.h`, used by `ase.c`/`engine.c`; `EMSCRIPTEN_KEEPALIVE` guarded) and
  wrote `web/tools/shot.c`, a script-driven renderer that saves BMPs, plus
  `shots.txt` (camera views) and `shots.sh` (build, render, convert to WebP;
  it also builds the old back-face bug on purpose for the before/after
  slide). 27 WebP images in `web/presentation/img/`, all rendered by the C port.
- `web/presentation/`: `index.html`, `deck.css`, `deck.js`, `slides.js`.
  Exactly 128 slides (the runtime checks the count) in 8 chapters: intro,
  the original engine, project setup, the port, debugging, results, the prompt
  log and roadmap, credits. IRIX-style window chrome over a neon grid, CRT
  scanlines; diagrams and charts are inline SVG drawn by a small helper (no
  libraries, no web fonts). Includes every prompt verbatim, state charts,
  before/after comparisons and a live-demo slide that loads the engine only
  while shown.
- Navigation: arrows/space/PgUp/PgDn/Home/End, swipe, tap, `#N` in the URL,
  O for an overview of all slides, F for fullscreen, progress ticks. Phones in
  portrait get a 720-wide layout whose height follows the screen.
- `web/build.sh` copies the deck to `dist/presentation/`, so Pages serves it
  at https://bbojan.github.io/gens2/presentation/.
- Checked facts on the slides against the source (unit count, key mappings,
  menu items, light code) and fixed the wrong ones.
- Checked in the in-app browser at 1280×800 and 375×812: no slide content
  overflows at either size, diagrams render, the live demo iframe loads and
  unloads, no console errors.
- Not pushed.

---

## 2026-12-07 — What is left to port

**Prompt:**
> did we port everything ? does it say whats left to port

**Done:**
- Checked the C port against the Pascal sources and the docs. Not everything
  is ported. What's left is listed in `docs/ARCHITECTURE.md` §9 ("Differences
  from the original"), on slides 123–124 of the presentation, and in earlier
  WORKLOG entries. `README.md` only links to that table and has no status
  section of its own.
- Not listed anywhere: only `Maps/World.ASE` is packed into the web build, so
  the five worlds in `Maps/Test Maps/` can't be loaded; the original's log
  file and refresh-rate choice aren't ported either (the browser has no
  equivalent).
- No code or doc changes. Not committed.

---

## 2026-12-07 — Missing features, map chooser, presentation update

**Prompt:**
> add the missing features
> have the default map loader
> add a chooser to be able to change from a list of all that we have
> update the presentation if needed
> commit push

**Done:**
- **Ray-traced shadows** (`GShOptmz` + `GRShadow` → new `web/src/shadow.c`):
  only polygons marked "cast shadow" can block light (158 in World.ASE). Each
  frame, every light gets its own list of casters, nearest first. A caster is
  listed only if the light shines on it and it is in view, or its shadow can
  reach the view (`ClipShadowCastingPolygon`). Ray tests try the last
  polygon that blocked the light first (`ShadowOccured` /
  `PotentialShadowPoly`). Transparent polygons tint the light instead of
  blocking it.
- **Per-pixel lighting** (`RayTrace`, key `P`): `render.c` has a per-pixel span
  that gets depth from the polygon plane and casts a shadow ray every
  `raytrace_skip` pixels (PgUp/PgDn). Lights with `shadow == 2` go per pixel;
  the rest stay per vertex, as in the original. `C` toggles shadows and `,` `.`
  change the shadow tolerance; both now take effect.
- **Light coronas** (`GLCorona`, key `K`): `LightCorona.bmp` is drawn
  additively and depth-tested after the alpha polygons. The original skipped
  coronas at 1280×960 (the Build 13 bug); the port draws them at every
  resolution.
- **FSAA** (`GEffects`, key `F`): 5-tap in-place filter before the crosshair.
- **Texture filters** (`GEffects`): 3 blur passes on level 0 at load, and
  `GenerateMipMaps` ported (each level a box filter of level 0, then filtered).
- **Map loader:** `load_map()` in `engine.c` resets the engine and the world
  (`load_world` now clears all old state) and loads a new `.ASE`. World.ASE is
  still packed into `gens.data` and is the default. `build.sh` copies every
  other map in `Maps/` to `dist/maps/` and writes `maps/maps.json`. New exports
  `gens_path_buffer()` and `gens_load_map()`; the build exports `FS` too.
- **Chooser:** ☰ menu → Map select lists World (default) plus the five test
  maps. Choosing one fetches it, writes it to `/Maps/extra/` and loads it. The
  choice is saved in `localStorage`; `?map=World2` in the URL works too. New
  menu checkboxes for shadows, per-pixel, coronas and FSAA; a Screenshot
  button and `Q` save a PNG. The HUD shows casters, rays, ray skip and
  tolerance. `gens_stat` gained 25–33.
- Bug found while testing: the map loader waited on `requestAnimationFrame`,
  which never fires in a hidden tab, so it hung. It now waits with a 30 ms
  timeout.
- Measured at 640×480, one frame: shadows off 2.0 ms native / 1.4 ms in the
  browser; per-vertex shadows 2.9 / 2.85 ms; per-pixel 12.8 / 5.9 ms; FSAA
  adds about 0.7 ms. All 6 maps load natively and in the browser (World2:
  4,236 polygons, 194 casters). No console errors.
- `web/tools/shot.c` gained `map FILE` and `time N`. `shots.txt` dropped the
  rotation frames and added shadows off/vertex/pixel, coronas on/off, FSAA
  off/on and one view per test map. All 35 slide images were re-rendered with
  the new engine.
- Presentation (still exactly 128 slides): updated TL;DR numbers, per-vertex vs
  per-pixel (with images), coronas, architecture (shadow.c), file mapping,
  lines of code (~2,700), textures, lighting. "Objects and zones" became
  "Shadows in C". Also updated: settings menu; Gallery 2 → other maps;
  wireframe + FSAA; rotation → shadows; performance table; download size;
  prompts 11–21; shots.sh → "Round 2"; differences; roadmap; try it. The demo
  iframe's `allow` is now just `fullscreen`, because `pointer-lock` gave a
  console warning. Checked the changed slides at desktop size and at 375×812
  and fixed an overflow on slide 30.
- Docs: `docs/ARCHITECTURE.md` (diagram, file table with `shadow.c`, new
  exports, map loading, §9 differences) and `README.md` (browser version
  status).
- Still not ported: saving a screenshot every frame (Q now saves one PNG),
  vsync and refresh-rate control, `Gens2.log` and the 3DNow! paths (the browser
  version doesn't need them). Touch still hasn't been tested on a real phone.
- Committed as `2bb142e` and pushed to `origin/main`. The Pages workflow
  (run 47762034578) succeeded; `maps/maps.json` is live.

---

## 2026-12-07 — The last missing features, then the presentation

**Prompt:**
> finish all the missinf features before presentation update
> when finished verify that we have the game on the gh page and the presentation under presentation subfolder

**Done:**
- Read the original code for what was left. `Q` toggles `autoscrshot` and F9
  sets `ScrShot` (`GInput`, `GWinMnge`). `Common_Functions_Update` then calls
  `Take_ScreenShot` (`GMisc`), which writes 24-bit BMPs
  `ScreenShots\Gens<N>.bmp`. `V` toggles `vsync`, but nothing reads the flag:
  `Flip` always waits for the vertical blank. The refresh rate is the
  constant `Screen_Refresh_* = 60`. `GOut2Log` writes `Gens2.log`. 3DNow!
  (`G3DNowFn`) is used only by the `__USE_3DNOW__` build of `InsideTest`; its
  other uses are commented out.
- **Screenshots** (new `web/src/screenshot.c`): F9 takes one shot and Q takes
  one every 32 ms tick. Each is a bottom-up 24-bit BMP named
  `ScreenShots/Gens<N>.bmp`, numbered as in the original, written to the
  in-memory file system. The page downloads an F9 shot at once and a Q
  recording as one stored .zip when Q is pressed again; the zip writer with
  CRC32 is in `main.js`. Downloaded files are deleted. Recording stops at
  384 MB. The HUD shows "Writing ScreenShot GensN.bmp" and "● REC". The
  Screenshot menu button is now F9.
- **Vsync** (`V`): now does something. On (the default) renders once per
  display refresh with `requestAnimationFrame`. Off renders as fast as
  possible through a `MessageChannel` loop: about 400 FPS at 640×480. Logic
  stays at 32 ms ticks, and a hidden tab falls back to rAF. It starts on
  because the original's picture was always synced in practice.
- **Refresh rate:** the page measures the display from 60 synced frames,
  skipping gaps over 100 ms, and calls `gens_set_refresh(hz)`. It goes into
  `Gens2.log` and the HUD, and the "Setting display mode" line uses it. Only
  checked with simulated 144 Hz timestamps: the in-app pane throttles rAF to
  about 1 FPS, so it never measured a real rate here.
- **Gens2.log** (new `web/src/log.c`, port of `GOut2Log`): same header, the
  same "step...  OK --- N ms." lines and "Total time for this block". Logged
  steps: engine start, corona texture, world, textures, detail filter, mip
  generation, mip filter, 3-D setup, display mode, map changes.
  `load_textures` now runs in those four passes, like the original. Shown from
  ☰ → Gens2.log, with a Download button. Native tools write it under
  `GENS_LOG_FILE` (`shots.sh` uses its temp dir).
- **3DNow! → WASM SIMD:** `inside_test` in `math3d.c` does the four edge dot
  products in one `f32x4` when built with `-msimd128` (now in `build.sh`).
  Native builds keep the scalar version. Per-pixel lighting at the start view
  went from 9.6 ms to 7.6 ms per frame with the same ray count, so it stays on.
  Needs a browser with WASM SIMD (Chrome 91+, Firefox 89+, Safari 16.4+).
- Exports added: `gens_set_refresh`, `gens_log_path`, `gens_shot_dir`,
  `gens_shot_name`, `gens_shots_cleared`. `UTF8ToString` is now exported.
  `gens_stat` 34–39 added. Menu: Vsync and Record checkboxes, Screenshot (F9)
  and Gens2.log buttons. Help lists F9, Q and V.
- Tested in the in-app browser:
  - an F9 BMP matches the framebuffer pixel for pixel (921,654 bytes);
  - a Q recording downloaded a 5-file zip and the folder was emptied;
  - `unzip -t` accepts a zip from the same writer;
  - V shows 400 FPS with vsync off;
  - the log panel works, World2 loads, no console errors;
  - the native build still works.
- Presentation, still exactly 128 slides: TL;DR (~3,100 lines, 107 KB wasm, 22
  prompts), file mapping (log.c, screenshot.c, SIMD), lines of code, JS↔WASM
  API, frame loop (V), settings menu, performance (SIMD row), download size,
  prompts 11–22, "Rounds 2 and 3" (both prompts), differences (now titled
  "Everything ported, plus a little more"), roadmap, try it. Fixed overflow on
  the API and rounds slides; checked at desktop size and 375×812.
- Docs: `docs/ARCHITECTURE.md` (diagram, file table, exports, stats, §9) and
  `README.md`.
- Committed as `921fef4` and pushed. The Pages workflow (run 47763197397)
  succeeded. Checked the live site:
  - https://bbojan.github.io/gens2/ runs the new build (SIMD on, 6 maps,
    Gens2.log written, no console errors);
  - https://bbojan.github.io/gens2/presentation/ serves all 128 slides with no
    missing images;
  - the test maps under `maps/` are served too.

---

## 2026-12-07 — Leftovers and wrap-up

**Prompt:**
> give me status of anything lefover
> wrap up documentation if needed
> dont update presentation again
>
> wrap up
> thanks

**Done:**
- Checked the repo: the working tree was clean and `main` matched
  `origin/main` at `18a1003`.
- Docs: the frame-flow diagram in `docs/ARCHITECTURE.md` §4 still showed only
  `requestAnimationFrame`. It now shows the vsync choice (rAF or
  `MessageChannel`), the `checkShots` download step and `screenshot_update` in
  the tick. Added the missing `F9` row to the README key table.
- Presentation not touched, as asked.
- Leftovers (nothing from the original is unported):
  - touch controls haven't been tried on a real phone or tablet;
  - the measured refresh rate was only checked with simulated timestamps,
    because the in-app pane throttles rAF;
  - the SIMD build needs Chrome 91+, Firefox 89+ or Safari 16.4+; there is
    no scalar fallback build for older browsers;
  - ideas on the roadmap, not missing features: SIMD in the span loop, Web
    Workers for multi-core rendering.
