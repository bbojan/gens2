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
