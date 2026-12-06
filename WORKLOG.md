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
