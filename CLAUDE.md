# GENS 2 — notes for Claude

GENS 2 is a TMT Pascal software-rendered 3D engine (2004–2007). See README.md.

## Project goal

Port the engine to **C**, compiled to **WebAssembly**, running in the browser.
Rendering stays **software only**: the C code rasterises into a 32-bit
framebuffer in WASM memory, and the browser only copies that buffer to a
`<canvas>` (2D context `putImageData` or similar). **Do not use WebGL or
WebGPU** for anything. The Pascal sources in `Source/` are the reference
implementation. Replace DirectDraw, Win32 input and window code with a thin
browser platform layer. Port the x86 assembler rasteriser (`Draw_asm.pas`)
from the Pascal reference version (`Draw_pas.pas`), not from the assembler.

## Input (browser port): mouse, keyboard and touch are all required

- **Engine side (C):** keep a key-state table plus mouse delta and button
  state, so the code ported from `GInput`/`GCamera`/`GPhysics` stays close to
  the original `GetAsyncKeyState` style. JS forwards events into WASM
  (key down/up, mouse dx/dy, buttons). All three input methods feed this same
  state; the engine never knows which device the input came from.
- **Keyboard:** the original bindings (see README Controls). Call
  `preventDefault` on keys the game uses (Space, arrows, Backspace, F-keys).
  The browser may keep F5, F11 and F12 (reload, fullscreen, devtools) for
  itself, so give those actions an alternative key too.
- **Mouse:** click the canvas to enter Pointer Lock and use `movementX/Y` for
  looking; Esc releases it. Left button fires a light, right button jumps.
  Suppress the context menu on the canvas.
- **Touch:** left half of the screen is a virtual stick for moving (acts as
  W/A/S/D); drag on the right half to look (acts as mouse delta); on-screen
  buttons for Jump and Fire light; a small toggle menu for the function-key
  features (help, lights, shadows, resolution, ...). Supports multiple
  touches at once (move and look together). Set `touch-action: none` on the
  canvas. Show the touch overlay only after the first touch event.
- Use Pointer Events where they fit, so mouse, pen and touch share one code
  path.

## Work log (required)

For **every** user prompt in this project, add an entry to `WORKLOG.md`
before finishing the turn:

- A dated heading (`## YYYY-MM-DD — short title`). Several related prompts
  can share one heading.
- `**Prompt:**` followed by the user's message **verbatim**, as a blockquote,
  typos included. Log messages sent mid-task too.
- `**Done:**` followed by bullets saying what was actually done: files changed,
  commands run, commits/pushes (with hashes), decisions made and why, and
  anything left unfinished or that failed.

Append only. Never rewrite or delete earlier entries. Commit `WORKLOG.md`
together with the change it describes.

## Repo rules

- Never commit anything from `COMPILER/BIN` or `COMPILER/UNITS` except
  `Files.txt`. It's a proprietary compiler and includes a license serial.
- `Bin/Gens2.exe` is tracked on purpose.
- Remote: https://github.com/bbojan/gens2 (private), branch `main`.
