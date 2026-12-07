// GENS 2 browser shell. Copyright 2004-2007 Dimitar Vangelovski (engine), GPL v2.
//
// The engine (C, compiled to WebAssembly) renders every frame in software into
// a 32-bit framebuffer in WASM memory. This file only copies that buffer to a
// 2D canvas with putImageData and forwards keyboard, mouse and touch input.
// No WebGL or WebGPU is used anywhere.
'use strict';

const canvas = document.getElementById('canvas');
const ctx = canvas.getContext('2d', { alpha: false });
const statusEl = document.getElementById('status');
const hud = document.getElementById('hud');
const menu = document.getElementById('menu');
const help = document.getElementById('help');

const TICK_MS = 32;              // the original locked logic to one frame per 32 ms
const INVERT_KEY = 'gens2.invertY';
const MAP_KEY = 'gens2.map';

var Module = {
  canvas,
  print: (t) => console.log(t),
  printErr: (t) => console.warn(t),
  setStatus: (t) => { if (t) statusEl.firstChild.textContent = t; },
  onRuntimeInitialized: start,
};

// ---------------------------------------------------------------- keyboard
// Browser key codes -> Windows virtual-key codes used by the original engine.
function toVK(code) {
  if (code.startsWith('Key')) return code.charCodeAt(3);
  if (code.startsWith('Digit')) return code.charCodeAt(5);
  if (/^F\d+$/.test(code)) return 111 + parseInt(code.slice(1), 10);
  return {
    ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40, Space: 32, Backspace: 8,
    PageUp: 33, PageDown: 34, End: 35, Home: 36, Comma: 188, Period: 190,
    BracketLeft: 219, BracketRight: 221, Minus: 189, Equal: 187,
  }[code] || 0;
}

let E = null;          // wasm exports, set in start()

function keyEvent(e, down) {
  if (!E) return;
  if (e.target instanceof HTMLSelectElement) return;
  if (down && (e.code === 'F1' || (e.key === '?'))) { toggleHelp(); e.preventDefault(); return; }
  if (e.code === 'Escape') { closePanels(); return; }
  if (e.code === 'KeyQ') { if (down && !e.repeat) screenshot(); e.preventDefault(); return; }
  const vk = toVK(e.code);
  if (!vk) return;
  if (e.ctrlKey || e.metaKey || e.altKey) return;   // leave browser shortcuts alone
  e.preventDefault();
  E.gens_key(vk, down ? 1 : 0, e.repeat ? 1 : 0);
  if (down && !e.repeat) syncMenu();
}
addEventListener('keydown', (e) => keyEvent(e, true));
addEventListener('keyup', (e) => keyEvent(e, false));
addEventListener('blur', () => E && E.gens_release_all());

// ---------------------------------------------------------------- mouse
// Click the view to capture the mouse (Pointer Lock): then moving looks around,
// left button fires a light, right button jumps, Esc releases it.
// Where Pointer Lock is not allowed (some embedded frames), hold the left
// button and drag to look instead; a click without dragging fires a light.
let dragLook = false, dragging = false, dragMoved = 0;

canvas.addEventListener('contextmenu', (e) => e.preventDefault());
canvas.addEventListener('mousedown', (e) => {
  if (!E || document.body.classList.contains('touch')) return;
  e.preventDefault();
  canvas.focus();
  if (document.pointerLockElement === canvas) { E.gens_mouse_button(e.button, 1); return; }
  if (dragLook) {
    if (e.button === 0) { dragging = true; dragMoved = 0; }
    else E.gens_mouse_button(e.button, 1);
    return;
  }
  try {
    const p = canvas.requestPointerLock && canvas.requestPointerLock();
    if (p && p.catch) p.catch(() => { dragLook = true; });
    else if (!canvas.requestPointerLock) dragLook = true;
  } catch (_) { dragLook = true; }
});
addEventListener('mouseup', (e) => {
  if (!E) return;
  if (document.pointerLockElement === canvas) { E.gens_mouse_button(e.button, 0); return; }
  if (dragLook) {
    if (e.button === 0 && dragging) {
      dragging = false;
      if (dragMoved < 5) { E.gens_mouse_button(0, 1); E.gens_mouse_button(0, 0); }
    } else E.gens_mouse_button(e.button, 0);
  }
});
addEventListener('mousemove', (e) => {
  if (!E) return;
  if (document.pointerLockElement === canvas || (dragLook && dragging)) {
    E.gens_look(e.movementX, e.movementY);
    dragMoved += Math.abs(e.movementX) + Math.abs(e.movementY);
  }
});
document.addEventListener('pointerlockchange', () => {
  if (document.pointerLockElement !== canvas && E) E.gens_release_all();
  document.getElementById('hint').style.display = document.pointerLockElement === canvas ? 'none' : '';
});

// ---------------------------------------------------------------- touch
// Left half: virtual stick (acts as W/A/S/D). Right half: drag to look.
// Buttons: jump (hold) and fire. Several fingers at once are fine.
const stick = document.getElementById('stick');
const knob = document.getElementById('knob');
const STICK_R = 50;
const touchState = { stickId: null, sx: 0, sy: 0, fwd: 0, strafe: 0, lookId: null, lx: 0, ly: 0, jump: 0 };

function sendTouch() { if (E) E.gens_touch(touchState.fwd, touchState.strafe, touchState.jump); }

function enableTouchUI() { document.body.classList.add('touch'); }
addEventListener('touchstart', enableTouchUI, { once: true, passive: true });

canvas.addEventListener('pointerdown', (e) => {
  if (e.pointerType !== 'touch') return;
  enableTouchUI();
  e.preventDefault();
  canvas.setPointerCapture(e.pointerId);
  const r = canvas.getBoundingClientRect();
  if (e.clientX < r.left + r.width / 2 && touchState.stickId === null) {
    touchState.stickId = e.pointerId;
    touchState.sx = e.clientX; touchState.sy = e.clientY;
    stick.style.left = (e.clientX - 60) + 'px';
    stick.style.top = (e.clientY - 60) + 'px';
    stick.style.display = 'block';
    knob.style.transform = '';
  } else if (touchState.lookId === null) {
    touchState.lookId = e.pointerId;
    touchState.lx = e.clientX; touchState.ly = e.clientY;
  }
});
canvas.addEventListener('pointermove', (e) => {
  if (e.pointerType !== 'touch') return;
  if (e.pointerId === touchState.stickId) {
    let dx = e.clientX - touchState.sx, dy = e.clientY - touchState.sy;
    const len = Math.hypot(dx, dy);
    if (len > STICK_R) { dx *= STICK_R / len; dy *= STICK_R / len; }
    knob.style.transform = `translate(${dx}px, ${dy}px)`;
    const dead = 0.15;
    const nx = dx / STICK_R, ny = dy / STICK_R;
    touchState.strafe = Math.abs(nx) < dead ? 0 : nx;
    touchState.fwd = Math.abs(ny) < dead ? 0 : -ny;
    sendTouch();
  } else if (e.pointerId === touchState.lookId) {
    const k = 1.6;   // touch drags feel slow at mouse speed
    E && E.gens_look((e.clientX - touchState.lx) * k, (e.clientY - touchState.ly) * k);
    touchState.lx = e.clientX; touchState.ly = e.clientY;
  }
});
function endTouch(e) {
  if (e.pointerId === touchState.stickId) {
    touchState.stickId = null; touchState.fwd = touchState.strafe = 0;
    stick.style.display = 'none';
    sendTouch();
  }
  if (e.pointerId === touchState.lookId) touchState.lookId = null;
}
canvas.addEventListener('pointerup', endTouch);
canvas.addEventListener('pointercancel', endTouch);

const tJump = document.getElementById('tJump');
const tFire = document.getElementById('tFire');
function hold(el, on) { el.classList.toggle('on', on); }
tJump.addEventListener('pointerdown', (e) => { e.preventDefault(); touchState.jump = 1; hold(tJump, true); sendTouch(); });
for (const ev of ['pointerup', 'pointercancel', 'pointerleave'])
  tJump.addEventListener(ev, () => { touchState.jump = 0; hold(tJump, false); sendTouch(); });
tFire.addEventListener('pointerdown', (e) => { e.preventDefault(); E && E.gens_fire(); hold(tFire, true); });
for (const ev of ['pointerup', 'pointercancel', 'pointerleave'])
  tFire.addEventListener(ev, () => hold(tFire, false));

// ---------------------------------------------------------------- menu
function closePanels() { menu.classList.remove('open'); help.classList.remove('open'); }
function toggleHelp() { help.classList.toggle('open'); }
document.getElementById('menuBtn').addEventListener('click', () => {
  if (document.pointerLockElement) document.exitPointerLock();
  menu.classList.toggle('open');
  syncMenu();
});
document.getElementById('helpBtn').addEventListener('click', toggleHelp);

function tapKey(vk) { if (E) { E.gens_key(vk, 1, 0); E.gens_key(vk, 0, 0); syncMenu(); } }
for (const b of menu.querySelectorAll('[data-tap]'))
  b.addEventListener('click', () => tapKey(+b.dataset.tap));
for (const cb of menu.querySelectorAll('input[data-key]'))
  cb.addEventListener('change', () => tapKey(+cb.dataset.key));

const optInvert = document.getElementById('optInvert');
optInvert.addEventListener('change', () => {
  E && E.gens_set_invert_y(optInvert.checked ? 1 : 0);
  localStorage.setItem(INVERT_KEY, optInvert.checked ? '1' : '0');
});
const optRes = document.getElementById('optRes');
optRes.addEventListener('change', () => E && E.gens_set_mode(+optRes.value));

// ---------------------------------------------------------------- screenshots
// The original saved BMPs to ScreenShots\ (Q); here the canvas is saved as PNG.
function screenshot() {
  canvas.toBlob((blob) => {
    if (!blob) return;
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = `gens2-${new Date().toISOString().replace(/[:.]/g, '-')}.png`;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  });
}
document.getElementById('shotBtn').addEventListener('click', screenshot);

// ---------------------------------------------------------------- maps
// maps/maps.json (written by build.sh) lists every map. World.ASE is packed
// into gens.data and loaded at start; the others are fetched when chosen and
// written into the in-memory file system, then the engine loads them.
const optMap = document.getElementById('optMap');
let maps = [{ name: 'World (default)', id: 'World', path: '/Maps/World.ASE' }];
let mapBusy = false;

async function loadMapList() {
  try {
    const r = await fetch('maps/maps.json');
    if (r.ok) maps = await r.json();
  } catch (e) { console.warn('No map list:', e); }
  optMap.innerHTML = maps.map((m, i) => `<option value="${i}">${m.name}</option>`).join('');
}

async function loadMap(i) {
  const m = maps[i];
  if (!m || !E || mapBusy) return;
  mapBusy = true;
  statusEl.firstChild.textContent = `Loading ${m.name}…`;
  statusEl.style.display = '';
  try {
    if (m.url && !Module.FS.analyzePath(m.path).exists) {
      const r = await fetch(m.url);
      if (!r.ok) throw new Error(`${m.url}: HTTP ${r.status}`);
      const data = new Uint8Array(await r.arrayBuffer());
      Module.FS.mkdirTree(m.path.slice(0, m.path.lastIndexOf('/')));
      Module.FS.writeFile(m.path, data);
    }
    await new Promise((r) => setTimeout(r, 30));   // let the status text show (rAF would stall in a hidden tab)
    const bytes = new TextEncoder().encode(m.path + '\0');
    Module.HEAPU8.set(bytes, E.gens_path_buffer());
    if (!E.gens_load_map()) console.warn('Some files failed to load for', m.path);
    localStorage.setItem(MAP_KEY, m.id);
    optMap.value = String(i);
  } catch (e) {
    console.error('Map load failed:', e);
    optMap.value = String(Math.max(0, maps.findIndex((x) => x.id === localStorage.getItem(MAP_KEY))));
  }
  statusEl.style.display = 'none';
  mapBusy = false;
  syncMenu();
}
optMap.addEventListener('change', () => { loadMap(+optMap.value); optMap.blur(); });

function syncMenu() {
  if (!E) return;
  for (const cb of menu.querySelectorAll('input[data-stat]')) {
    const v = E.gens_stat(+cb.dataset.stat);
    cb.checked = cb.dataset.invert ? !v : !!v;
  }
  const inv = !!E.gens_stat(4);
  optInvert.checked = inv;
  // the I key toggles invert Y too: remember it either way
  localStorage.setItem(INVERT_KEY, inv ? '1' : '0');
  optRes.value = String(E.gens_stat(9));
}

// ---------------------------------------------------------------- main loop
let image = null, imgW = 0, imgH = 0, imgPtr = 0, imgBuf = null;

function blit() {
  const w = E.gens_width(), h = E.gens_height(), ptr = E.gens_framebuffer();
  const buf = Module.HEAPU8.buffer;
  if (w !== imgW || h !== imgH || ptr !== imgPtr || buf !== imgBuf) {
    canvas.width = w; canvas.height = h;
    image = new ImageData(new Uint8ClampedArray(buf, ptr, w * h * 4), w, h);
    imgW = w; imgH = h; imgPtr = ptr; imgBuf = buf;
  }
  ctx.putImageData(image, 0, 0);
}

let last = 0, acc = 0, frames = 0, fpsT = 0, fps = 0;
function frame(t) {
  requestAnimationFrame(frame);
  if (!last) last = t;
  acc += Math.min(t - last, 250);
  last = t;
  let n = 0;
  while (acc >= TICK_MS && n < 5) { E.gens_tick(); acc -= TICK_MS; n++; }
  if (n === 5) acc = 0;
  E.gens_render();
  blit();
  frames++;
  if (t - fpsT >= 1000) { fps = frames; frames = 0; fpsT = t; }
  let text = `FPS ${fps}  ${imgW}x${imgH}`;
  if (E.gens_stat(10))
    text += `\npolys ${E.gens_stat(0)}/${E.gens_stat(1)}  lights ${E.gens_stat(2)}  FOV ${E.gens_stat(3)}` +
            `\nlight intensity ${E.gens_stat(12)}  ${E.gens_stat(8) ? 'static' : 'rocket'} lights` +
            `\nshadows ${E.gens_stat(26) ? 'on' : 'off'}  casters ${E.gens_stat(33)}/${E.gens_stat(32)}  rays ${E.gens_stat(29)}` +
            `\n${E.gens_stat(25) ? 'per-pixel' : 'per-vertex'} light  ray skip ${E.gens_stat(30)}  tolerance ${E.gens_stat(31)}`;
  hud.textContent = text;
}

function start() {
  E = {};
  for (const name of ['gens_init', 'gens_tick', 'gens_render', 'gens_framebuffer', 'gens_width', 'gens_height',
    'gens_key', 'gens_look', 'gens_mouse_button', 'gens_touch', 'gens_fire', 'gens_release_all',
    'gens_set_invert_y', 'gens_set_mode', 'gens_stat', 'gens_path_buffer', 'gens_load_map'])
    E[name] = Module['_' + name];
  const ok = E.gens_init();
  const saved = localStorage.getItem(INVERT_KEY);
  if (saved !== null) E.gens_set_invert_y(saved === '1' ? 1 : 0);
  syncMenu();
  statusEl.style.display = 'none';
  if (!ok) console.warn('Some files failed to load; see messages above.');
  requestAnimationFrame(frame);
  // the default map is already loaded; switch if the URL or last visit asks for another
  loadMapList().then(() => {
    const want = new URLSearchParams(location.search).get('map') || localStorage.getItem(MAP_KEY) || 'World';
    const i = maps.findIndex((m) => m.id.toLowerCase() === want.toLowerCase());
    if (i > 0) loadMap(i);
    else optMap.value = '0';
  });
}
