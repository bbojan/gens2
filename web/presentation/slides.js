// GENS 2 // port log — the 128 slides.
// Each add() call is one slide. Helpers below build the common layouts and the
// SVG diagrams, so no diagram library or web font is needed.
'use strict';
const SLIDES = window.SLIDES = [];
let SEC = '', COL = '#38f6ff', FILE = 'gens2_port';

// ================================================================== helpers
const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
function section(name, color, file) { SEC = name; COL = color; FILE = file; }
function add(title, html, opt) { SLIDES.push(Object.assign({ sec: SEC, color: COL, file: FILE, title, html }, opt || {})); }

const H = (kicker, title, sub) =>
  (kicker ? `<div class="kicker">${kicker}</div>` : '') + `<h2>${title}${sub ? `<small>${sub}</small>` : ''}</h2>`;
const ul = (...items) => `<ul>${items.map(i => `<li>${i}</li>`).join('')}</ul>`;
const fig = (name, cap, tag, tagcls, cls) =>
  `<figure class="${cls || ''}"><img src="img/${name}.webp" alt="${esc(cap || name)}" loading="lazy">` +
  (tag ? `<span class="tag ${tagcls || ''}">${tag}</span>` : '') + (cap ? `<figcaption>${cap}</figcaption>` : '') + `</figure>`;
const split = (a, b, cls) => `<div class="split ${cls || ''}"><div>${a}</div><div>${b}</div></div>`;
const stats = list => `<div class="cols${list.length > 3 ? 4 : list.length}">` +
  list.map(([n, l, c]) => `<div class="stat" style="--c:${c || 'var(--cyan)'}"><div class="n">${n}</div><div class="l">${l}</div></div>`).join('') + `</div>`;
const prompt = (n, text, meta) =>
  `<div class="prompt" data-n="PROMPT ${n}"><q>${esc(text).replace(/\n/g, '<br>')}</q>${meta ? `<div class="meta">${meta}</div>` : ''}</div>`;
const table = (head, rows, cls) =>
  `<table class="${cls || ''}"><tr>${head.map(h => `<th>${h}</th>`).join('')}</tr>` +
  rows.map(r => `<tr>${r.map(c => `<td>${c}</td>`).join('')}</tr>`).join('') + `</table>`;
const tl = items => `<div class="tl">${items.map(([d, t]) => `<div class="it"><div class="d">${d}</div><div class="t">${t}</div></div>`).join('')}</div>`;
const chips = list => `<div class="chips">${list.map(c => Array.isArray(c) ? `<span class="chip ${c[1]}">${c[0]}</span>` : `<span class="chip">${c}</span>`).join('')}</div>`;

// tiny syntax colouring for C / JS / Pascal / shell snippets
const KW = /\b(int|float|void|return|if|else|for|while|static|const|unsigned|uint8_t|uint32_t|int16_t|typedef|struct|function|let|const|new|uses|begin|end|procedure|var|then|do|of|if|emcc|cp|git|gh|on|run|uses|with|steps)\b/;
function code(src, cls) {
  const re = /(\/\*[\s\S]*?\*\/|\/\/[^\n]*|(?:^|\s)#[^\n]*|\{[^}\n]*\}(?=\s*$))|("[^"\n]*")|\b(int|float|void|return|if|else|for|while|static|const|uint8_t|uint32_t|int16_t|typedef|struct|function|let|new|begin|end|procedure|var|then|do|emcc)\b|\b(0x[0-9A-Fa-f]+|\d+(?:\.\d+)?)\b/gm;
  const out = esc(src).replace(re, (m, c, s, k, n) =>
    c ? `<span class="c">${c}</span>` : s ? `<span class="s">${s}</span>` : k ? `<span class="k">${k}</span>` : `<span class="n">${n}</span>`);
  return `<pre class="${cls || ''}">${out}</pre>`;
}
const term = lines => `<pre class="term">${lines.map(l => l.startsWith('$ ') ? `<span class="p">$</span> ${esc(l.slice(2))}` : esc(l)).join('\n')}</pre>`;

// SVG boxes-and-arrows. nodes: id -> [x, y, w, h, label, sub, cls]; edges: [from, to, label, cls, bend]
function dg(w, h, nodes, edges, extra) {
  const C = {};
  let s = `<svg class="dg" viewBox="0 0 ${w} ${h}" role="img">`;
  for (const [id, n] of Object.entries(nodes)) C[id] = { cx: n[0] + n[2] / 2, cy: n[1] + n[3] / 2, hw: n[2] / 2, hh: n[3] / 2, dot: /dot/.test(n[6] || '') };
  const clip = (c, tx, ty) => {
    const dx = tx - c.cx, dy = ty - c.cy;
    if (c.dot) { const l = Math.hypot(dx, dy) || 1; return [c.cx + dx / l * (c.hw + 3), c.cy + dy / l * (c.hw + 3)]; }
    const t = Math.min((c.hw + 4) / Math.abs(dx || 1e-6), (c.hh + 4) / Math.abs(dy || 1e-6));
    return [c.cx + dx * t, c.cy + dy * t];
  };
  for (const [a, b, label, cls, bend] of edges || []) {
    const A = C[a], B = C[b];
    const mx = (A.cx + B.cx) / 2, my = (A.cy + B.cy) / 2;
    const dx = B.cx - A.cx, dy = B.cy - A.cy, l = Math.hypot(dx, dy) || 1;
    const k = bend || 0, qx = mx - dy / l * k, qy = my + dx / l * k;
    const [x1, y1] = clip(A, qx, qy), [x2, y2] = clip(B, qx, qy);
    const mk = /\bm\b/.test(cls || '') ? 'arrm' : /\ba\b/.test(cls || '') ? 'arra' : 'arr';
    s += k ? `<path class="edge ${cls || ''}" marker-end="url(#${mk})" d="M${x1},${y1} Q${qx},${qy} ${x2},${y2}"/>`
           : `<path class="edge ${cls || ''}" marker-end="url(#${mk})" d="M${x1},${y1} L${x2},${y2}"/>`;
    if (label) {
      const lx = k ? (x1 + 2 * qx + x2) / 4 : (x1 + x2) / 2, ly = k ? (y1 + 2 * qy + y2) / 4 : (y1 + y2) / 2;
      s += `<text class="elab" x="${lx}" y="${ly - 6}">${esc(label)}</text>`;
    }
  }
  for (const [id, n] of Object.entries(nodes)) {
    const [x, y, bw, bh, label, sub, cls] = n;
    if (/dot/.test(cls || '')) {
      s += `<circle cx="${x + bw / 2}" cy="${y + bh / 2}" r="${bw / 2}" fill="${/end/.test(cls) ? 'none' : '#e8f4ff'}" stroke="#e8f4ff" stroke-width="3"/>`;
      if (/end/.test(cls)) s += `<circle cx="${x + bw / 2}" cy="${y + bh / 2}" r="${bw / 2 - 5}" fill="#e8f4ff"/>`;
      continue;
    }
    const lines = String(label).split('\n');
    const rx = /st/.test(cls || '') ? 16 : 2;
    const ty = y + bh / 2 - (lines.length - 1) * 10 - (sub ? 9 : 0);
    s += `<g class="box ${cls || ''}"><rect x="${x}" y="${y}" width="${bw}" height="${bh}" rx="${rx}"/>` +
      lines.map((t, i) => `<text x="${x + bw / 2}" y="${ty + i * 20}">${esc(t)}</text>`).join('') +
      (sub ? `<text class="sub" x="${x + bw / 2}" y="${ty + lines.length * 20 - 2}">${esc(sub)}</text>` : '') + `</g>`;
  }
  return s + (extra || '') + `</svg>`;
}
// horizontal bar chart: rows [label, value, color, shown]
function bars(rows, opt) {
  opt = opt || {};
  const w = opt.w || 1100, lw = opt.lw || 200, rh = opt.rh || 30, gap = opt.gap || 8;
  const max = opt.max || Math.max(...rows.map(r => r[1]));
  const h = rows.length * (rh + gap);
  let s = `<svg class="dg" viewBox="0 0 ${w} ${h}" role="img">`;
  rows.forEach(([label, v, c, shown], i) => {
    const y = i * (rh + gap), bw = Math.max(2, (w - lw - 130) * v / max);
    s += `<text class="lbl" x="${lw - 12}" y="${y + rh / 2 + 5}" text-anchor="end">${esc(label)}</text>` +
      `<rect x="${lw}" y="${y}" width="${bw}" height="${rh}" fill="${c || '#38f6ff'}" opacity=".85"/>` +
      `<text class="lbl" x="${lw + bw + 10}" y="${y + rh / 2 + 5}" fill="#ffc23a">${esc(shown ?? v.toLocaleString('en'))}</text>`;
  });
  return s + `</svg>`;
}
const dgw = (svg, cls) => `<div class="dgwrap ${cls || ''}">${svg}</div>`;
const sectionSlide = (num, title, sub, img) =>
  (img ? `<figure class="full">${`<img src="img/${img}.webp" alt="" loading="lazy">`}</figure>` : '') +
  `<div class="over" style="position:relative;z-index:2"><div class="num">${num}</div><h1>${title}</h1><p>${sub}</p></div>`;

// ================================================================== 0. INTRO (8)
section('00 // BOOT', '#38f6ff', 'gens2_port.boot');

add('GENS 2 → WebAssembly', `
<figure class="full"><img src="img/hero_hall.webp" alt="GENS 2 running in the browser"></figure>
<div class="over">
  <div class="kicker">a software 3D engine, 2005 → 2026</div>
  <h1 class="glitch">GENS 2<br>// WASM</h1>
  <p>How a TMT Pascal + x86 assembler software renderer from the DirectDraw 7 era was ported to C and
  WebAssembly, and still draws every pixel on the CPU, now in a browser tab.</p>
  ${chips(['128 slides', ['no WebGL', 'm'], ['no WebGPU', 'm'], ['CPU pixels only', 'a'], 'GPL v2'])}
</div>`, { cls: 'titleslide' });

add('Mission brief', `${H('mission brief', 'What this deck is')}
${split(ul(
  'The story of <b>one port</b>: an old Windows game engine brought to the web.',
  'Built from the project’s own records: <code>README.md</code>, <code>docs/ARCHITECTURE.md</code>, <code>WORKLOG.md</code>, the git history and the source.',
  'Every prompt that drove the work is quoted <b>verbatim</b>, typos included.',
  'Every screenshot was rendered by the <b>ported C engine itself</b>.'),
  ul('<b>→</b> / space / swipe: next', '<b>←</b> / tap left side: back', '<b>O</b>: overview of all 128', '<b>F</b>: fullscreen', '<code>#42</code> in the URL jumps to slide 42'), 'wide-left')}`);

add('TL;DR in numbers', `${H('tl;dr', 'The port in numbers')}
${stats([['11,847', 'lines of TMT Pascal + asm in the original', 'var(--amber)'], ['~3,100', 'lines of C + JS in the port', 'var(--cyan)'], ['107 KB', 'gens.wasm, the whole engine', 'var(--lime)'], ['0', 'WebGL / WebGPU calls', 'var(--mag)']])}
<div style="height:26px"></div>
${stats([['3,475', 'polygons in World.ASE', 'var(--purple)'], ['60 FPS', 'in the in-app browser at 1024×768', 'var(--lime)'], ['22', 'prompts, from git init to every feature', 'var(--amber)'], ['6', 'maps in the in-game chooser', 'var(--cyan)']])}`);

add('Then and now', `${H('before / after', 'Same pixels, new host')}
${dgw(dg(1180, 400, {
  exe: [20, 40, 300, 90, 'Gens2.exe', 'TMT Pascal + x86 asm', 'a'],
  dd: [20, 230, 300, 90, 'DirectDraw 7 surface', 'Windows 98 / XP', 'a'],
  wasm: [600, 40, 260, 90, 'gens.wasm', 'C11 → Emscripten', ''],
  js: [920, 40, 240, 90, 'main.js', 'input + loop', 'p'],
  cv: [760, 230, 300, 90, '<canvas> 2D', 'putImageData', 'l'],
  arrow: [380, 140, 160, 60, 'PORT', '', 'm'],
}, [['exe', 'dd', 'Lock / Flip'], ['wasm', 'cv', 'framebuffer bytes'], ['js', 'wasm', 'ticks, keys'], ['exe', 'arrow', '', 'm'], ['arrow', 'wasm', '', 'm']]))}`);

add('The one hard rule', `${H('constraint', 'Software rendering only', 'from CLAUDE.md, the contract for the whole project')}
${split(`<div class="prompt" data-n="CLAUDE.md"><q style="font-size:23px">The C code rasterises into a 32-bit framebuffer in WASM memory, and the browser only copies that buffer to a &lt;canvas&gt;. Do not use WebGL or WebGPU for anything.</q></div>`,
ul('The GPU only <b>shows</b> the result. It never transforms, lights or fills a triangle.', 'That keeps the port honest: the engine is the same algorithm Dime wrote in 2005, not a re-implementation on shaders.', 'It also means it runs anywhere a canvas works, phones included.'))}`);

add('Agenda', `${H('toolchest', 'Eight chapters')}
<div class="cols2 stack">${table(['#', 'chapter', 'slides'], [
  ['00', 'Boot: what this is', '1–8'], ['01', 'The original engine (2004–2007)', '9–39'], ['02', 'Setting up the project', '40–51'], ['03', 'The port: how it was done', '52–86']])}
${table(['#', 'chapter', 'slides'], [['04', 'Debugging story', '87–97'], ['05', 'Results: what it is now', '98–116'], ['06', 'The prompt log and roadmap', '117–126'], ['07', 'Credits', '127–128']])}</div>`);

add('It runs in a tab', `<figure class="full"><img src="img/hero_room.webp" alt="" loading="lazy"></figure>
<div class="over">${H('live today', 'This is a browser tab', 'bbojan.github.io/gens2')}
${ul('Textured, lit, Z-buffered rooms from the original <code>World.ASE</code>.', 'Walk, jump, fire lights, switch resolution: keyboard, mouse or touch.', 'Every pixel produced by the C rasteriser, then copied to a canvas.')}</div>`);

add('Credits first', `${H('respect', 'Original author: Dimitar Vangelovski')}
${split(ul('<b>GENS 2</b> was written by <b>Dimitar (Dime) Vangelovski</b>, 2004–2007.', 'Released under the <b>GNU GPL v2</b>. The port in <code>web/</code> is derived from his code and keeps that license.', 'Version ported: <b>1.0 Beta 3, Build 200</b>.'),
`<p class="tiny">Original source and downloads (Google Code archive):</p>
<p class="tiny"><a href="https://code.google.com/archive/p/gens2/source/default/source" target="_blank" rel="noopener">code.google.com/archive/p/gens2/source</a></p>
<p class="tiny"><a href="https://code.google.com/archive/p/gens2/downloads" target="_blank" rel="noopener">code.google.com/archive/p/gens2/downloads</a></p>`)}`);

// ================================================================== 1. ORIGINAL ENGINE (32)
section('01 // THE ORIGINAL', '#ffc23a', 'gens2.pas');

add('Chapter 1', sectionSlide('01', 'The original engine', 'GENS 2: TMT Pascal, x86 assembler, DirectDraw 7. A whole 3D renderer on the CPU, at a time when everyone else moved to the GPU.', 'hero_metal'));

add('Who and when', `${H('origin', 'A one-person engine')}
${split(ul('Author: <b>Dimitar (Dime) Vangelovski</b>.', 'Years: <b>2004–2007</b>; the changelog starts in <b>August 2005</b>.', 'Language: <b>TMT Pascal Multi-target 4.0</b> with inline x86 assembler.', 'Platform: <b>Windows</b>, DirectX 7 or later.', 'Kept in SVN; moved to git in December 2026 for this port.'),
stats([['30', 'Pascal units', 'var(--amber)'], ['11,847', 'lines of source', 'var(--cyan)']]))}`);

add('The era', `${H('context', 'Why software rendering in 2005?')}
${ul('By 2005 games ran on GPUs: Direct3D 9 and OpenGL 2 were current.', 'GENS 2 went the other way: <b>everything on the CPU</b>, including <b>ray-traced shadows</b>.', 'DirectDraw 7 was used only to get a raw framebuffer and flip it to the screen.', 'The changelog shows the goal: learn how it all works, optimise inner loops by hand, try 3DNow!.')}`);

add('Build timeline', `${H('Version_Changes.txt', 'From Build 3 to Build 200')}
${split(tl([['Aug 11 2005 · Build 3–8', 'early fixes, debug log, monitor refresh rate'], ['Aug 12 · Build 10', 'clip-plane tweak against affine texture distortion'], ['Aug 16 · Build 13', 'multiple resolutions, 320×200 to 1280×960'], ['Aug 16 · Build 15', 'rotating headlights above the player'], ['Aug 22 · Build 17', 'objects that rotate, driven from 3DS Max']]),
tl([['Aug 23 · Build 18', 'drops extra units, moves to DirectDraw 7'], ['Sep 1 · RC 1 (50)', 'DirectDraw 7 working, code split into units'], ['Sep 4–6 · RC 2–3', 'DDERR_SURFACELOST fix, new input system'], ['Sep 11 · RC 4 (64)', 'Pascal-only rasteriser, ray-trace speedups'], ['later · Beta 2–3', 'Maps folder, log file, icon, Build 200']]))}`);

add('Build 13: resolutions', `${H('build 13 · 16.08.2005', 'Multiple resolutions')}
${split(ul('320×200, 512×384, 640×480, 1024×768, 1280×960, all 32 bpp.', 'Switchable while running with <b>F11 / F12</b>.', 'The changelog admits a bug at 1280×960 in the light sprites; coronas were simply disabled there.'),
fig('res_320', '320×200 in the port, scaled up with nearest-neighbour', '320×200', '', 'pix'))}`);

add('Build 17: rotating objects', `${H('build 17 · 22.08.2005', 'Rotating objects from 3DS Max')}
${split(ul('Marked "major feature" in the changelog.', 'Objects in the .ASE are tagged by name; the engine reads their pivot and spin speed.', 'Every tick the polygons are rotated around that pivot: fans, frames, beams.', 'World.ASE has <b>21</b> of them.'),
fig('hero_hframe', 'Frames like this one turn in place'))}`);

add('RC 4: the Pascal rasteriser', `${H('rc 4 · 11.09.2005', 'Two rasterisers, one switch')}
${split(ul('Dime wrote a <b>Pascal-only</b> version of the polygon filler for teaching and testing.', 'His note: more than <b>70% slower</b> than the assembler version at 1280×960.', 'Chosen at compile time with <code>{$define __PASCAL_DRAW__}</code>.', '<b>This decision made the port possible:</b> we ported the Pascal one.'),
bars([['Draw_asm.pas', 1530, '#ff3ccf'], ['Draw_pas.pas', 614, '#ffc23a'], ['render.c (port)', 584, '#38f6ff']], { w: 560, lw: 170 }))}`);

add('RC 4: no ambient hacks', `${H('rc 4 · design note', 'No fake ambient light')}
${ul('The "light scattering" hack was removed: it only brightened the scene like an ambient term.', 'The note compares this to Doom 3 at the time: one light in the room means <b>black shadows</b>.', 'Real radiosity would be the right answer, but too slow.', 'You can see the result in the port: unlit corners are truly dark.')}`);

add('Tech stack', `${H('stack', 'What GENS 2 was made of')}
${table(['layer', 'technology'], [
  ['language', 'TMT Pascal Multi-target 4.0 / 4.01'], ['hot loops', 'inline x86 assembler, optional 3DNow! maths'],
  ['display', 'DirectDraw 7: one 32-bit back surface, Lock → draw → Flip'], ['window / input', 'Win32: WndProc, WM_KEYDOWN, GetAsyncKeyState'],
  ['text / HUD', 'Windows GDI on the surface DC'], ['content', '3DS Max ASCII export (.ASE), BMP textures'], ['build', '<code>Build Gens 2.BAT</code> → <code>Bin/Gens2.exe</code>']])}`);

add('Source size by unit', `${H('Source/*.pas', '30 units, 11,847 lines', 'largest units, lines of code')}
${dgw(bars([['Draw_asm', 1530, '#ff3ccf'], ['GDDraw7M', 909], ['RayTrace', 901, '#8a6bff'], ['GTexture', 898], ['GPolDraw', 851], ['GShOptmz', 652, '#8a6bff'], ['GLoadASE', 648], ['Draw_pas', 614, '#ffc23a'], ['GEffects', 504], ['GMath3D', 378], ['GLCorona', 362, '#8a6bff']], { rh: 26, gap: 7 }))}`);

add('Unit map', `${H('architecture', 'What each unit does')}
<div class="tiny">${table(['units', 'job'], [
  ['GMain', 'entry point and main loop'], ['Globals, GTypes3D', 'global state, types, limits (100,000 polygons)'],
  ['GInit, GWinMnge, GDDraw7M', 'start-up, window, DirectDraw surfaces, video modes'], ['GLoadASE', '.ASE world loader'],
  ['GTransfr, GMath3D', 'transforms and 3D maths'], ['GPolDraw, Draw_asm/_pas, GDrwPrim', 'polygon set-up, scanline fill, primitives'],
  ['GTexture, GEffects', 'textures, mipmaps, filters, FSAA'], ['RayTrace, GRShadow, GShOptmz, GSpcPart', 'ray-traced shadows and space partitioning'],
  ['GVxLight, GLCorona', 'lights, coronas, lens flares'], ['GCamera, GPhysics', 'camera, collision, gravity, jumping'],
  ['GInput, GKeysDef, GFunCont', 'keys, mouse, function toggles'], ['GDrawHUD, GMisc, GOut2Log', 'HUD, screenshots, log file']])}</div>`);

add('Original architecture', `${H('2005', 'Original architecture')}
${dgw(dg(1180, 470, {
  win: [20, 20, 230, 70, 'Win32 window', 'GWinMnge', 'a'],
  main: [470, 20, 240, 70, 'GMain loop', '', 'a'],
  inp: [20, 160, 230, 70, 'GInput', 'GetAsyncKeyState', ''],
  cam: [290, 160, 200, 70, 'GCamera', 'GPhysics', ''],
  tr: [530, 160, 200, 70, 'GTransfr', 'zones, clip', ''],
  lt: [770, 160, 190, 70, 'GVxLight', 'RayTrace', 'p'],
  ase: [1000, 160, 170, 70, 'GLoadASE', 'World.ASE', 'l'],
  pol: [470, 300, 240, 70, 'GPolDraw', 'Draw_asm', 'm'],
  fx: [770, 300, 190, 70, 'GEffects', 'GLCorona', 'p'],
  dd: [470, 400, 240, 60, 'DirectDraw 7', 'Flip', 'a'],
}, [['win', 'inp', 'WM_*'], ['main', 'inp'], ['main', 'cam'], ['main', 'tr'], ['main', 'lt'], ['ase', 'lt', '', 'd'], ['tr', 'pol'], ['lt', 'pol'], ['pol', 'fx'], ['pol', 'dd']]))}`);

add('Main loop', `${H('GMain', 'One frame in the original')}
${dgw(dg(1180, 300, {
  a: [10, 110, 150, 80, 'messages', 'PeekMessage', 'a'], b: [200, 110, 150, 80, 'input', 'keys, mouse', ''],
  c: [390, 110, 150, 80, 'camera', 'physics', ''], d: [580, 110, 150, 80, 'transform', 'clip, zones', ''],
  e: [770, 110, 150, 80, 'light', 'shadows', 'p'], f: [960, 110, 200, 80, 'rasterise', 'Lock surface', 'm'],
  g: [960, 230, 200, 60, 'HUD + Flip', '', 'a'],
}, [['a', 'b'], ['b', 'c'], ['c', 'd'], ['d', 'e'], ['e', 'f'], ['f', 'g'], ['g', 'a', 'next frame', 'd', -120]]))}
<p class="tiny" style="text-align:center">Game logic was locked to one step every 32 ms (about 31 per second); drawing ran as fast as it could.</p>`);

add('Everything is a quad', `${H('data model', 'Everything is a quad')}
${split(ul('The world is an array of <b>quads</b> (<code>lice</code>, Macedonian for "face"): four vertices each.', 'A triangle is a quad with a repeated vertex; the .ASE loader pairs triangles from 3DS Max.', 'Per polygon: texture index, alpha, double-sided, shadow flags.', 'Up to <b>100,000</b> polygons per world.'),
code(`type lice = record
  t : array[0..3] of Vertex;
end;

// C port, gens.h
typedef struct { vec3 t[4]; } quad;
// "lice" - every polygon is a quad`))}`);

add('The .ASE format', `${H('GLoadASE', '3DS Max ASCII export')}
${split(code(`*MATERIAL_LIST {
  *MATERIAL 0 {
    *MAP_DIFFUSE {
      *BITMAP "Textures\\CeilingDarkTile.BMP"
...
*GEOMOBJECT {
  *NODE_NAME "Line11 RotObject RotCenter2 0 0 -20"
  *NODE_TM { *TM_POS ... }
  *MESH { *MESH_VERTEX_LIST ...`),
ul('Plain text: materials, meshes, vertices, UVs.', 'Object <b>names carry meaning</b>: <code>RotObject</code>, its pivot and spin speed, lights and zones are all read from <code>NODE_NAME</code>.', '<code>TM_POS</code> gives a pivot or a light position.', 'Paths are Windows paths with any upper/lower case.'), 'wide-right')}`);

add('Coordinates', `${H('space', 'A strange coordinate system')}
${split(ul('In GENS 2, <b>+x is up</b>: gravity lowers <code>eye.x</code>.', 'Loading swaps axes (x, −z, y), then <code>FixScene</code> rotates the world 90° and 90°.', 'Its rotation helper <code>rottoccka</code> takes <b>sin as "cos"</b> and the other way round.', 'All of it was ported as is, so numbers can be compared one to one.'),
dg(520, 420, { o: [210, 330, 100, 50, 'eye', '', 'a'], x: [210, 30, 100, 50, '+x  up', '', 'm'], y: [20, 330, 100, 50, '+y', '', ''], z: [400, 200, 100, 50, '+z', '', 'l'] },
  [['o', 'x', 'gravity −', 'm'], ['o', 'y'], ['o', 'z']]))}`);

add('Transform pipeline', `${H('GTransfr', 'World → screen')}
${dgw(dg(1180, 260, {
  a: [10, 80, 170, 90, 'world quads', 'mainpoly', 'l'], b: [220, 80, 170, 90, 'translate', '− eye', ''],
  c: [430, 80, 170, 90, 'rotate', 'camera axes', ''], d: [640, 80, 170, 90, 'zone test', 'sphere vs view', 'p'],
  e: [850, 80, 150, 90, 'near clip', 'z ≥ 35..63', 'm'], f: [1040, 80, 130, 90, 'project', 'x/z, y/z', 'a'],
}, [['a', 'b'], ['b', 'c'], ['c', 'd'], ['d', 'e'], ['e', 'f']]))}
<p class="tiny" style="text-align:center">The near clip distance depends on the field of view: Dime’s Build 10 trick against affine texture warping.</p>`);

add('Scanline rasteriser', `${H('Draw_pas / Draw_asm', 'Scanline polygon fill')}
${split(ul('Walk the polygon edges, store left/right x, u, v, z and light per screen row.', 'Fill each row left to right: <b>affine</b> texture mapping (no per-pixel divide).', 'Fixed-point maths with shifts instead of floating-point multiplies (RC 4: +20%).', 'Gouraud light: the vertex colours are interpolated along the span.'),
dg(520, 420, { p: [40, 40, 440, 340, '', '', 'ghost'] }, [],
  `<polygon points="120,80 420,140 360,360 80,300" fill="rgba(56,246,255,.08)" stroke="#38f6ff" stroke-width="2"/>` +
  Array.from({ length: 12 }, (_, i) => { const y = 100 + i * 21; return `<line x1="${110 - i * 2}" y1="${y}" x2="${420 - i * 5}" y2="${y}" stroke="#ff3ccf" stroke-width="2" opacity="${0.4 + i * 0.05}"/>`; }).join('') +
  `<text class="lbl" x="250" y="400" text-anchor="middle">one horizontal span per row</text>`))}`);

add('Z-buffer and alpha', `${H('depth', '16-bit Z-buffer, alpha polygons')}
${ul('A 16-bit depth value per pixel, tested in the inner loop before the texel is read.', 'Glass and grates: <b>alpha</b> polygons blend with what is behind them.', 'Double-sided polygons skip the back-face test.', 'Three span variants: normal, alpha, and the "old renderer" (additive light, <b>R</b> key).')}`);

add('Mipmaps', `${H('GTexture', '6 mip levels, 256 → 8')}
${split(ul('Every texture: 256×256, 128, 64, 32, 16, 8.', 'Level chosen per polygon from its size on screen, with a bias.', 'The original also had a blur filter and bilinear filtering.', 'Turn mipmaps off with <b>M</b> to see the shimmer they remove.'),
dg(520, 300, {}, [], [256, 128, 64, 32, 16, 8].map((s, i) => { const x = [0, 270, 405, 475, 512, 533][i] * 0.9 + 10, z = s * 0.9; return `<rect x="${x}" y="${280 - z}" width="${z}" height="${z}" fill="rgba(255,194,58,${0.18 + i * 0.1})" stroke="#ffc23a" stroke-width="2"/><text class="lbl" x="${x + z / 2}" y="${270 - z}" text-anchor="middle">${s}</text>`; }).join('')))}`);

add('Lighting formula', `${H('GVxLight', 'Light = intensity · colour · cos θ / d²')}
${split(code(`for each vertex v, each light L:
  d     = |L.pos - v|
  cos   = dot(normal, (L.pos - v) / d)
  if cos > 0:
    add   = L.intensity * L.color * cos / d^2
    v.rgb += add
clamp, then interpolate across the polygon`),
ul('Per-vertex by default; per-pixel lighting with <b>P</b>.', 'Static lights from the map plus lights you fire.', '"Rocket" lights move and bounce; static ones stay where they land.', 'Up to <b>100</b> lights.'))}`);

add('Per-vertex vs per-pixel', `${H('quality switch', 'Per-vertex or per-pixel')}
${table(['', 'per-vertex', 'per-pixel (P)'], [['computed', 'at 4 corners per quad', 'at every pixel'], ['shadows', 'per vertex, blocky', 'per pixel, sharp'], ['cost', 'cheap', 'very expensive in software'], ['in the port', '<b>yes</b>', '<b>yes</b> (P)']])}
<div class="cols3 short" style="margin-top:16px">${fig('shadow_off', 'C: shadows off')}${fig('shadow_vertex', 'shadows per vertex (default)')}${fig('shadow_pixel', 'P: per pixel, sharp edges')}</div>`);

add('Ray-traced shadows', `${H('RayTrace · GRShadow · GShOptmz', 'Real ray-traced shadows')}
${split(ul('For each lit point, cast a ray to each light and test it against the world polygons.', 'Hit something on the way = in shadow.', '<b>PgUp/PgDn</b>: quality (ray skip). <b>, .</b>: shadow tolerance. <b>C</b>: on/off.', '~1,800 lines across three units, the heaviest part of the engine. Ported in round 2: <code>shadow.c</code>.'),
dg(520, 380, { l: [380, 20, 110, 50, 'light', '', 'a'], b: [180, 150, 160, 40, 'blocker', '', 'm'], p1: [40, 320, 140, 44, 'shadow', '', 'p'], p2: [360, 320, 140, 44, 'lit', '', 'l'] },
  [['p1', 'l', 'blocked', 'd'], ['p2', 'l', 'clear', 'a']]))}`);

add('Coronas and flares', `${H('GLCorona', 'Light coronas and lens flares')}
${split(ul('A glowing 256×256 sprite (<code>LightCorona.bmp</code>) drawn additively at each light, toggled with <b>K</b>.', 'Depth-tested against the Z-buffer, so walls hide it.', 'The Build 13 bug at 1280×960 lived here: the original simply skipped coronas at that size.', 'Ported in round 2; the port draws them at every resolution.'),
`<div class="cols2">${fig('corona_off', 'K off')}${fig('corona_on', 'K on: corona behind the glass', 'K')}</div>`, 'wide-left')}`);

add('Sphere zones', `${H('GSpcPart', 'Visibility with sphere zones')}
${split(ul('The map defines <b>zones</b>: spheres around groups of polygons.', 'A zone outside the view is skipped whole.', 'World.ASE has <b>2</b> zones, of radius about 1,569 and 1,400.', 'Also used to speed up shadow rays.'),
dg(520, 380, {}, [], `<circle cx="190" cy="190" r="140" fill="rgba(56,246,255,.07)" stroke="#38f6ff" stroke-width="2" stroke-dasharray="8 6"/><circle cx="380" cy="230" r="110" fill="rgba(255,60,207,.07)" stroke="#ff3ccf" stroke-width="2" stroke-dasharray="8 6"/><text class="lbl" x="190" y="190" text-anchor="middle">zone 1</text><text class="lbl" x="380" y="230" text-anchor="middle">zone 2</text><polygon points="60,360 20,20 140,20" fill="rgba(255,194,58,.15)" stroke="#ffc23a"/><text class="lbl" x="40" y="376">eye</text>`))}`);

add('Physics', `${H('GPhysics', 'A sphere that walks')}
${split(ul('The player is a sphere of radius <b>100</b>.', 'Sphere vs polygon tests push it out of walls.', 'Gravity <b>9.81</b> in free fall, <b>3</b> on the ground.', 'Slopes up to <b>60°</b> can be climbed.', 'Right mouse / Space: jump. <b>Y</b>: no-clip flying.'),
code(`#define PLAYER_SPHERE_RADIUS 100.0f
#define FREEFALL_GRAVITY     9.81f
#define GRAVITY_ON_GROUND    3.0f
#define MAX_STEEPNESS        60.0f`))}`);

add('Fixed logic rate', `${H('timing', '32 ms per logic step')}
${split(ul('Game logic runs at a fixed step of <b>32 ms</b> (~31 Hz).', 'Drawing runs as fast as the CPU allows.', 'So physics behaves the same on fast and slow machines.', 'The port keeps exactly this, with a JS accumulator.'),
dg(520, 260, {}, [], Array.from({ length: 9 }, (_, i) => `<rect x="${20 + i * 55}" y="60" width="50" height="40" fill="rgba(255,194,58,.3)" stroke="#ffc23a"/>`).join('') +
  Array.from({ length: 24 }, (_, i) => `<rect x="${20 + i * 20.5}" y="160" width="16" height="40" fill="rgba(56,246,255,.3)" stroke="#38f6ff"/>`).join('') +
  `<text class="lbl" x="20" y="45">logic ticks · 32 ms</text><text class="lbl" x="20" y="230">rendered frames · as fast as possible</text>`))}`);

add('Controls', `${H('GInput / GKeysDef', 'Original controls')}
<div class="cols2 tiny">${table(['key', 'action'], [['W A S D', 'move'], ['mouse / arrows', 'look'], ['Space / RMB', 'jump'], ['LMB', 'fire a light'], ['Backspace', 'remove last static light'], ['T', 'static or rocket lights'], ['End / Home', 'level view / reset']])}
${table(['key', 'action'], [['3 / 4 · O', 'FOV down / up · reset'], ['5 / 6', 'rocket light speed'], ['7 / 8', 'keyboard speed'], ['9 / 0', 'light intensity'], ['[ / ]', 'mouse speed'], ['I', 'invert mouse'], ['Y', 'no-clip']])}</div>`);

add('Function keys', `${H('GFunCont', 'Function toggles')}
<div class="cols2 tiny">${table(['key', 'feature'], [['F1', 'help'], ['F2', 'polygon counter'], ['F3', 'polygon outlines'], ['F4', 'headlights'], ['F5–F8', 'light colour: white, red, green, blue'], ['F11 / F12', 'resolution down / up']])}
${table(['key', 'feature'], [['P', 'per-pixel lighting'], ['C', 'shadows'], ['L', 'static lights'], ['K', 'lens flares'], ['M', 'mipmaps'], ['F', 'FSAA'], ['R', 'old renderer'], ['N', 'animation']])}</div>`);

add('Building it', `${H('Build Gens 2.BAT', 'Building needs a licensed compiler')}
${split(ul('Only <b>TMT Pascal 4.0 / 4.01</b> builds it. It is proprietary and long out of sale.', 'You copy <code>TMTPC.EXE</code>, <b><code>SERIAL.NO</code></b> and the Win32 units into <code>COMPILER/</code>.', 'That serial is a <b>license key</b>: it must never land in git.', 'So <code>Bin/Gens2.exe</code> stays tracked: without the compiler it is the only runnable build.'),
term(['C:\\gens2> Build Gens 2.BAT', 'copy Source\\*.* COMPILER\\BIN', 'TMTPC.EXE GMain.pas', 'ren GMain.exe Gens2.exe', 'move Gens2.exe ..\\Bin']))}`);

add('What we inherited', `${H('the box', 'What was in the folder')}
${stats([['30', 'units in Source/', 'var(--amber)'], ['1', 'prebuilt Gens2.exe', 'var(--cyan)'], ['1 + tests', 'World.ASE and test maps', 'var(--lime)'], ['BMP', 'textures, 19 materials', 'var(--mag)']])}
<div style="height:24px"></div>
${ul('Plus old <code>.svn/</code> folders, a changelog, an icon, and empty compiler slots.', 'No tests, no docs beyond the changelog, no build that runs on a Mac.')}`);

// ================================================================== 2. SETUP (12)
section('02 // SETUP', '#7dff6a', 'repo.setup');

add('Chapter 2', sectionSlide('02', 'Setting up the project', 'Before porting a line: git, a safe .gitignore, GitHub, a README, a work log and a contract for the AI.', 'hero_corridor'));

add('Prompt: git init', `${H('', 'It started with one line')}
${prompt(1, 'lets gitinit here with a good gitignore', 'Everything in this deck follows from 19 short prompts like this one.')}`);

add('.gitignore', `${H('.gitignore', 'Ignore the right things')}
${split(code(`# --- Legacy SVN metadata ---
.svn/

# --- TMT Pascal compiler (proprietary) ---
# Never commit TMTPC.EXE, SERIAL.NO
COMPILER/BIN/*
!COMPILER/BIN/Files.txt
COMPILER/UNITS/*
!COMPILER/UNITS/Files.txt

# --- Web build output ---
web/dist/`),
ul('Old SVN folders out.', 'Compiler folders out, <b>except</b> the <code>Files.txt</code> notes that say what to put there.', 'Build intermediates (<code>*.fpw</code>, <code>*.dcu</code>, ...) out.', '<code>Bin/Gens2.exe</code> kept on purpose.'), 'wide-left')}`);

add('Protecting the serial', `${H('security', 'Keep the license out of git')}
${dgw(dg(1180, 360, {
  dir: [20, 140, 230, 80, 'COMPILER/BIN/', '', 'a'],
  ser: [380, 30, 260, 70, 'SERIAL.NO', 'license key', 'r'], exe: [380, 140, 260, 70, 'TMTPC.EXE', 'proprietary', 'r'], txt: [380, 250, 260, 70, 'Files.txt', 'what goes here', 'l'],
  ign: [800, 80, 340, 70, 'ignored, never pushed', '', 'r'], trk: [800, 250, 340, 70, 'tracked', '', 'l'],
}, [['dir', 'ser'], ['dir', 'exe'], ['dir', 'txt'], ['ser', 'ign', '', 'm'], ['exe', 'ign', '', 'm'], ['txt', 'trk']]))}`);

add('Prompt: to GitHub', `${H('', 'Publishing the repo')}
<div class="cols2 stack">${prompt(2, 'give me command to add this to github')}${prompt(3, 'Yes, do it')}</div>
${term(['$ gh repo create gens2 --private --source=. --remote=origin --push', '✓ Created repository bbojan/gens2 on GitHub', '✓ Pushed commits to https://github.com/bbojan/gens2.git'])}`);

add('A small mishap', `${H('first snag', 'The placeholder remote')}
${split(term(['$ git remote -v', 'origin  git@github.com:YOUR_USER/gens2.git (fetch)', '$ git push -u origin main', 'error: src refspec main does not match any', '$ git remote remove origin', '$ git commit -m "Initial import of Gens 2 engine"', '[main (root-commit) 6f2ebd6] 66 files changed']),
ul('(Terminal reconstructed from the log.)', 'A first try in the terminal had added a remote with <code>YOUR_USER</code> still in it.', 'And there were no commits yet.', 'Fix: remove the remote, make commit <code>6f2ebd6</code>, then let <code>gh</code> create a <b>private</b> repo and push.'))}`);

add('Prompt: README and log', `${H('', 'Document everything')}
${prompt(4, 'add a README describing the project\n\ndocumetn all that we do and log all the prompts')}
<div style="height:18px"></div>${prompt(5, 'in this folder there should be an old pascal engine that is software render', 'sent while the README was being written')}`);

add('WORKLOG.md', `${H('WORKLOG.md', 'Every prompt, verbatim')}
${split(code(`## 2026-12-07 — Put the project under git

**Prompt:**
> lets gitinit here with a good gitignore

**Done:**
- Wrote .gitignore ...
- git init -b main.`),
ul('One entry per prompt: dated heading, the prompt <b>word for word</b> (typos kept), then what was done.', 'Append only: old entries are never edited.', 'Committed together with the change it describes.', 'This deck was written from it.'))}`);

add('CLAUDE.md', `${H('CLAUDE.md', 'A contract for the AI')}
${ul('<b>Goal:</b> C → WebAssembly, software rendering, no WebGL/WebGPU.', '<b>Reference:</b> the Pascal sources; port <code>Draw_pas.pas</code>, not the assembler.', '<b>Input:</b> keyboard, mouse and touch feed one shared state in C.', '<b>Work log:</b> required for every prompt.', '<b>Repo rules:</b> never commit the compiler; <code>Gens2.exe</code> stays.')}
<p class="small" style="margin-top:16px">Loaded at the start of every session, so decisions survive across conversations.</p>`);

add('Prompt: the goal', `${H('', 'The goal is set')}
${prompt(7, 'the general goal is to port it to C wasm to run it in browser with software rendering , we should not use webgl or webgpu', 'Commit 440c780 · "Document C/WebAssembly software-rendering port goal"')}`);

add('Prompt: input', `${H('', 'Then the controls')}
${split(prompt(9, 'support mouse keyboard and touch controls'),
ul('No port existed yet, so this became a <b>design</b> in <code>CLAUDE.md</code> first.', 'One input state in C: key table, mouse delta, buttons.', 'Keyboard, mouse and touch all write into it.', 'The engine never knows which device was used.'))}`);

add('Commit history', `${H('git log', 'Nine commits in one night')}
${split(tl([['00:53 · 6f2ebd6', 'Initial import of Gens 2 engine'], ['00:55 · ea8ec64', 'README, work log, Claude notes'], ['00:57 · 440c780', 'Port goal documented'], ['01:13 · d44e54a', 'latest port work added (the port itself)'], ['06:18 · 34081e9', 'Browser testing logged']]),
tl([['06:33 · 268f604', 'Push logged'], ['06:34 · 4add73e', 'Status check logged'], ['06:35 · 721b65d', 'Docs check logged'], ['06:37 · 9429299', 'Architecture doc, 9 diagrams'], ['next', 'this presentation']]))}`);

// ================================================================== 3. THE PORT (33)
section('03 // THE PORT', '#8a6bff', 'port.c');

add('Chapter 3', sectionSlide('03', 'The port', 'Pascal → C11 → Emscripten → WebAssembly. A thin JavaScript shell for input and display. The engine stays a CPU renderer.', 'hero_glass'));

add('Prompt: start', `${H('', 'Go')}
${prompt(10, 'lets start the initial port to browser only no desktop', 'browser only: no SDL, no native window, one platform layer')}`);

add('Why C + Emscripten', `${H('decision', 'Why C, why Emscripten')}
${table(['option', 'verdict'], [['C + Emscripten', '<b>chosen</b>: Pascal maps almost line for line to C; pointers and fixed-point stay the same; tiny output'], ['Free Pascal → wasm', 'experimental back end, TMT dialect differences, no DirectDraw anyway'], ['Rust', 'safe but a rewrite, harder to compare with the Pascal side by side'], ['plain JavaScript', 'slower inner loops, no integer control'], ['WebGL shaders', 'forbidden by the rule, and not the same engine any more']])}`);

add('Port from Pascal, not asm', `${H('rule', 'Port the Pascal, not the assembler')}
${split(ul('<code>Draw_asm.pas</code>: 1,530 lines of x86, tuned for Pentium-era pipelines.', '<code>Draw_pas.pas</code>: 614 lines, same algorithm, readable.', 'A modern compiler (clang at <code>-O3</code>) makes good wasm from clean C.', 'Dime wrote the Pascal version "for educational purposes". It taught the port.'),
bars([['x86 asm', 1530, '#ff3ccf'], ['Pascal ref', 614, '#ffc23a'], ['C port', 584, '#38f6ff']], { w: 560, lw: 120 }))}`);

add('New architecture', `${H('2026', 'Architecture of the port')}
${dgw(dg(1180, 460, {
  html: [20, 20, 260, 70, 'index.html', 'canvas, HUD, menu', 'l'],
  js: [20, 190, 260, 90, 'main.js', 'input · loop · blit', 'p'],
  api: [380, 190, 220, 90, 'exports', 'gens_* API', ''],
  eng: [700, 30, 210, 70, 'engine.c', 'state, keys, lights', ''],
  ren: [960, 30, 200, 70, 'render.c', 'raster, light', 'm'],
  ase: [700, 160, 210, 70, 'ase.c', '.ASE loader', ''],
  tex: [960, 160, 200, 70, 'texture.c', 'BMP, mipmaps', ''],
  phy: [700, 290, 210, 70, 'physics.c', 'collision', ''],
  m3: [960, 290, 200, 70, 'math3d.c', 'vectors', ''],
  sh: [960, 390, 200, 60, 'shadow.c', 'shadow rays', 'm'],
  fs: [380, 370, 220, 70, 'MEMFS', 'gens.data', 'a'],
}, [['html', 'js'], ['js', 'api', 'calls'], ['api', 'eng'], ['eng', 'ren'], ['eng', 'ase'], ['ase', 'tex'], ['eng', 'phy'], ['phy', 'm3'], ['ren', 'sh', '', 'm', -120], ['fs', 'ase', 'fopen', 'a'], ['ren', 'js', 'framebuffer', 'm', 160]]))}`);

add('File mapping', `${H('Pascal → C', 'Where each unit went')}
<div class="tiny">${table(['Pascal units', 'C file', 'lines'], [
  ['GLoadASE', 'ase.c', '332'], ['GPolDraw, Draw_pas, GTransfr, GVxLight, GSpcPart, RayTrace, GLCorona, FSAA', 'render.c', '804'], ['GTexture, GEffects (filter, mips)', 'texture.c', '152'],
  ['GPhysics', 'physics.c', '81'], ['GMath3D', 'math3d.c', '96'], ['GMain, GInput, GCamera, GFunCont, GInit, Globals', 'engine.c + gens.h', '403 + 248'],
  ['GWinMnge, GDDraw7M, GDrawHUD', 'shell/index.html + main.js', '~600'], ['GRShadow, GShOptmz', 'shadow.c', '208'], ['GOut2Log, GMisc (screenshots)', 'log.c + screenshot.c', '81 + 90'], ['G3DNowFn (3DNow!)', 'math3d.c, WASM SIMD', '117']])}</div>`);

add('Lines of code', `${H('size', '11,847 → about 3,100 lines')}
${dgw(bars([['Pascal + asm (original)', 11847, '#ffc23a'], ['  x86 asm rasteriser', 1530, '#5d6f96', '1,530 · replaced by Draw_pas port'], ['  shadows, flares, FX', 2680, '#5d6f96', '2,680 · now ~600 lines of C'], ['  DirectDraw, window, HUD, log', 1784, '#5d6f96', '1,784 · browser + log.c'], ['C engine (port)', 2516, '#38f6ff'], ['JS + HTML shell', 592, '#8a6bff']], { lw: 280 }))}
<p class="tiny" style="text-align:center">The asm rasteriser and the 3DNow! paths have no counterpart: one clean C version replaces them.</p>`);

add('Globals → structs', `${H('gens.h', 'Global state, grouped')}
${split(code(`extern world_t  W;  // polygons, textures,
                    // zones, rotating objects
extern lights_t L;  // positions, colours,
                    // intensity, dynamic
extern engine_t E;  // camera, framebuffer,
                    // toggles, physics
extern input_t  IN; // keys[256], mouse dx/dy,
                    // touch stick`),
ul('Pascal had hundreds of globals in <code>Globals.pas</code>.', 'The port groups them into four structs.', 'Field names follow the Pascal ones (<code>agolx</code>, <code>invertm</code>, <code>lighttype</code>) so both can be read side by side.'))}`);

add('build.sh', `${H('web/build.sh', 'One command builds it')}
${code(`emcc src/*.c -O3 -flto -std=gnu11 -Wall \\
  -o dist/gens.js \\
  -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 \\
  -sINITIAL_MEMORY=64MB \\
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 -sINVOKE_RUN=0 \\
  --preload-file ../Maps/World.ASE@/Maps/World.ASE \\
  --preload-file ../Textures@/Textures -lm
cp shell/index.html shell/main.js dist/`)}
<p class="small" style="margin-top:16px">No bundler, no npm, no framework. Output: <code>gens.wasm</code>, <code>gens.js</code>, <code>gens.data</code>.</p>`);

add('Files in the browser', `${H('--preload-file', 'A file system in memory')}
${split(ul('The map and textures are packed into <code>gens.data</code> (4.8 MB).', 'At start-up Emscripten mounts it as <code>/Maps</code> and <code>/Textures</code>.', 'So the loader keeps plain <code>fopen</code>/<code>fgets</code>, like the Pascal one.', 'Native builds point <code>GENS_DATA_ROOT</code> at the repo instead.'),
dg(520, 360, { d: [20, 30, 200, 70, 'gens.data', '4.8 MB', 'a'], fs: [300, 30, 200, 70, 'MEMFS', '', ''], m: [300, 160, 200, 60, '/Maps', '', 'l'], t: [300, 260, 200, 60, '/Textures', '', 'l'], c: [20, 200, 200, 70, 'ase.c', 'fopen()', 'p'] },
  [['d', 'fs', 'fetch'], ['fs', 'm'], ['fs', 't'], ['c', 'm'], ['c', 't']]))}`);

add('The ASE loader in C', `${H('ase.c', 'A line-by-line parser')}
${split(ul('Reads the file a line at a time and tracks which block it is in.', 'Collects vertices, faces, UVs, materials, then joins triangle pairs into quads.', 'Spots lights, rotating objects and zones by <code>NODE_NAME</code>.', 'First version mixed up <code>NODE_NAME</code> and <code>TM_POS</code> order; fixed with <code>got_name</code>/<code>got_pos</code> flags.'),
code(`static const char *find_ci(const char *hay,
                           const char *needle) {
  size_t n = strlen(needle);
  for (; *hay; hay++)
    if (strncasecmp(hay, needle, n) == 0)
      return hay;
  return NULL;
}`), 'wide-left')}`);

add('Case-insensitive files', `${H('Windows → web', 'Files that do not match')}
${split(ul('The map writes Windows paths: <code>Textures\\Name.bmp</code>.', 'On disk the case may differ: <code>CeilingDarkTile.BMP</code>, <code>FloorConcreteGrayTile.bmp</code>.', 'Windows does not care. MEMFS, Linux and macOS do.', '<code>find_file_ci()</code> lists the folder and compares names without case, and turns <code>\\</code> into <code>/</code>.'),
term(['map:   Textures\\ceilingdarktile.bmp   (any case)', 'path:  /Textures/ceilingdarktile.bmp  ✗ not found', 'scan:  /Textures/ ... CeilingDarkTile.BMP', 'open:  /Textures/CeilingDarkTile.BMP  ✓']))}`);

add('fix_scene', `${H('ase.c', 'Rotating the world into place')}
${split(code(`void fix_scene(void) {
  float ax = 90 * PI / 180, ay = 90 * PI / 180;
  float cx = sinf(ax), sx = cosf(ax);
  float cy = sinf(ay), sy = cosf(ay);
  for (int i = 0; i < W.npoly; i++)
    for (int k = 0; k < 4; k++)
      rottoccka(W.mainpoly[i].t[k],
                &W.mainpoly[i].t[k],
                cx, sx, cy, sy, 0, 1);
  /* lights, zones, pivots too */
}`),
ul('Axis swap at load: <b>(x, −z, y)</b>.', 'Then 90° and 90°, as <code>FixScene</code> does.', 'Note <code>cx = sin</code>, <code>sx = cos</code>: the original calls it that way.', 'Change one sign and the world ends up on its side.'), 'wide-left')}`);

add('The rottoccka quirk', `${H('math3d.c', 'rottoccka: kept exactly as written')}
${split(code(`void rottoccka(vec3 in, vec3 *out,
  float cx, float sx, float cy, float sy,
  float cz, float sz) {
  vec3 r = in; float p1, p2;
  p1 = r.y * cx - r.z * sx;
  p2 = r.z * cx + r.y * sx;
  r.y = p1; r.z = p2;
  /* ... same for y, then z ... */
  *out = r;
}`),
ul('Probably "rotate point" (<i>točka</i> = point).', 'Callers pass <b>sin</b> where the name says cos.', 'Cleaning this up would mean touching every caller and every angle.', 'The port keeps it, with a comment, so results match the original bit for bit.'), 'wide-left')}`);

add('Textures', `${H('texture.c', 'BMP → 6 mip levels')}
${split(ul('Read 24-bit BMP, scale to 256×256.', 'Build levels 128 … 8 by averaging 2×2 blocks.', 'Store each texel as <code>0xAABBGGRR</code> (see next slide).', 'Keep the average colour too, for distant polygons.', 'GEffects ported: 3 blur passes on level 0, each mip a box filter of level 0, filtered again.'),
code(`typedef struct {
  uint32_t *lvl[MIP_LEVELS]; /* 256..8 */
  uint8_t avg_r, avg_g, avg_b;
} texture_t;`))}`);

add('The byte-order trick', `${H('zero-copy display', 'Pixels already in canvas order')}
${dgw(dg(1180, 330, {
  c: [20, 30, 300, 80, 'rgb2color(r,g,b)', '0xFF·BB·GG·RR', 'm'],
  mem: [430, 30, 320, 80, 'WASM memory', 'bytes: R G B A', ''],
  img: [860, 30, 300, 80, 'ImageData', 'RGBA, no conversion', 'l'],
  cv: [860, 200, 300, 80, '<canvas>', 'putImageData', 'l'],
  ddr: [20, 200, 300, 80, 'DirectDraw 2005', '0x00RRGGBB', 'a'],
}, [['c', 'mem', 'little-endian store'], ['mem', 'img', 'same buffer'], ['img', 'cv'], ['ddr', 'c', 'swapped', 'd']]))}
<p class="tiny" style="text-align:center">A 32-bit word stored little-endian puts R first in memory, which is the order ImageData expects.</p>`);

add('blit()', `${H('main.js', 'The whole display path')}
${code(`function blit() {
  const w = E.gens_width(), h = E.gens_height();
  const ptr = E.gens_framebuffer();
  const buf = Module.HEAPU8.buffer;
  if (w !== imgW || h !== imgH || ptr !== imgPtr || buf !== imgBuf) {
    canvas.width = w; canvas.height = h;
    image = new ImageData(
      new Uint8ClampedArray(buf, ptr, w * h * 4), w, h);
  }
  ctx.putImageData(image, 0, 0);  // the only "GPU" step
}`)}
<p class="small" style="margin-top:14px">The ImageData is a <b>view</b> on WASM memory. It is rebuilt only when the size or the memory changes.</p>`);

add('Render pipeline in C', `${H('render.c', 'render_scene()')}
${dgw(dg(1180, 330, {
  a: [10, 30, 200, 70, 'clear', 'fb + zbuf', ''], b: [250, 30, 200, 70, 'rotate objects', '21 objects', ''],
  c: [490, 30, 200, 70, 'camera space', 'translate, rotate', ''], d: [730, 30, 200, 70, 'zones', 'cull spheres', 'p'],
  e: [970, 30, 200, 70, 'per polygon', '', 'a'],
  f: [970, 180, 200, 60, 'back-face', '', 'r'], g: [730, 180, 200, 60, 'vertex light', '', 'a'],
  h: [490, 180, 200, 60, 'near clip', '', ''], i: [250, 180, 200, 60, 'project + mip', '', ''],
  j: [10, 180, 200, 60, 'scanline fill', '', 'm'],
}, [['a', 'b'], ['b', 'c'], ['c', 'd'], ['d', 'e'], ['e', 'f'], ['f', 'g'], ['g', 'h'], ['h', 'i'], ['i', 'j']]))}`);

add('Near-plane clipping', `${H('clip', 'Cutting polygons at the near plane')}
${split(ul('Vertices behind the eye would divide by zero or flip.', 'Each quad is clipped against <code>z = near</code>; a quad can become a 3- to 5-sided polygon.', 'Texture coords and light are cut at the same point.', 'Near distance 35…63, set from the FOV (Dime’s Build 10 trick).'),
dg(520, 380, {}, [], `<line x1="20" y1="170" x2="500" y2="170" stroke="#ff3ccf" stroke-width="3" stroke-dasharray="10 6"/><text class="lbl" x="400" y="160">near plane</text>
<polygon points="120,60 380,90 420,300 90,280" fill="none" stroke="#5d6f96" stroke-width="2" stroke-dasharray="6 5"/>
<polygon points="102,170 395,170 420,300 90,280" fill="rgba(56,246,255,.15)" stroke="#38f6ff" stroke-width="3"/>
<text class="lbl" x="200" y="120" fill="#8fa3c8">dropped</text><text class="lbl" x="220" y="240">kept</text>`))}`);

add('Fixed-point spans', `${H('render.c', 'The inner loop, 16.16 fixed point')}
${code(`for (; x <= xend; x++) {
  int zk = z >> 16;
  if (zk < zrow[x]) {                       /* Z test */
    uint32_t tc = mip_tex[(((u >> 16) & tmask) << mip_shift)
                          + ((v >> 16) & tmask)];
    color2rgb(tc, &tr, &tg, &tb);
    zrow[x] = (int16_t)zk;
    tr = ((uint32_t)(cr >> 16) * tr) >> 8;  /* light */
    /* ... g, b, clamp ... */
    row[x] = rgb2color(tr, tg, tb);
  }
  cr += dr; cg += dg; cb += db; u += du; v += dv; z += dz;
}`)}`);

add('Lighting in C', `${H('render.c', 'Vertex lighting, ported')}
${split(code(`/* per vertex k, per light l (render.c) */
float rx = p->t[k].x - L.cam[l].x,
      ry = p->t[k].y - L.cam[l].y,
      rz = p->t[k].z - L.cam[l].z;
float mag  = rx*rx + ry*ry + rz*rz;
float teta = (n.x*rx + n.y*ry + n.z*rz)
             / (safe_sqrt(mag) * mag);
if (W.doublesided[dbli]) teta = fabsf(teta);
if (teta > 0) {
  vc[k][0] += iround(L.intensity[l] * L.r[l] * teta);
  /* ... g, b ... */
}`),
ul('Same formula as <code>GVxLight</code>: intensity · colour · cos / d².', 'Lights too weak to matter for the polygon are skipped first (<code>light_tolerance</code>).', 'Clamped to fit the 16.16 maths (<code>LIGHT_CLAMP 8191</code>).', 'Each light is tested for shadow on the way (next slide); glass tints the light.'), 'wide-left')}`);

add('Shadows in C', `${H('shadow.c', 'Ray-traced shadows, ported')}
${split(ul('Only polygons marked <i>cast shadow</i> in 3DS Max can block light: <b>158</b> of 3,475 in World.ASE.', 'Every frame each light gets its own list of casters it shines on, out-of-view ones dropped, <b>nearest first</b>.', 'The last polygon that blocked a light is tried first on the next ray.', 'Per vertex: rays in world space. Per pixel (<b>P</b>): camera space, one ray every <b>PgUp/PgDn</b> pixels.', 'Transparent polygons tint the light instead of blocking it.'),
code(`int ray_shadow(src, dst, dbli, l, ...) {
  if (shadow_hit[l]) {        /* cache */
    h = ray_hits(..., hit_poly[l]);
    if (h == 1) return 1;
  }
  for (k = 0; k < ray_count[l]; k++) {
    ii = ray_list[l][k];      /* sorted */
    h = ray_hits(src, ray, dist2, ii, ...);
    if (h == 1) { hit_poly[l] = ii; return 1; }
    if (h == 2) alpha[n++] = ii; /* glass */
  }
  return 0;
}`), 'wide-left')}`);

add('Physics in C', `${H('physics.c', 'Collision in 81 lines')}
${split(ul('<code>sphere_polygon_collision()</code>: distance to the plane, inside test, then edge and corner tests.', 'Pushes the sphere out along the normal.', 'Floors flatter than 60° set <code>on_ground</code>.', 'Jump: an upward speed, then gravity takes over.'),
dg(520, 360, { s: [190, 80, 140, 140, 'player', 'r = 100', 'dot'] }, [], `<line x1="20" y1="300" x2="500" y2="260" stroke="#7dff6a" stroke-width="4"/><text class="lbl" x="30" y="330">floor ≤ 60°</text><text class="lbl" x="200" y="70" text-anchor="middle">player sphere r = 100</text><line x1="260" y1="220" x2="262" y2="275" stroke="#ff3ccf" stroke-width="3" marker-end="url(#arrm)"/><text class="lbl" x="275" y="255">push out</text>`))}`);

add('JS ↔ WASM API', `${H('exports', 'The whole interface')}
<div class="tiny">${table(['function', 'job'], [['gens_init()', 'load map, textures, build mipmaps'], ['gens_tick()', 'one 32 ms logic step'], ['gens_render()', 'draw a frame into the framebuffer'], ['gens_framebuffer() / _width / _height', 'where the pixels are'], ['gens_key(vk, down, repeat)', 'keyboard, as Windows VK codes'], ['gens_look(dx, dy)', 'mouse or touch look'], ['gens_mouse_button(b, down)', 'fire / jump'], ['gens_touch(fwd, strafe, jump)', 'virtual stick'], ['gens_set_mode / _set_invert_y / _load_map', 'menu settings, map chooser'], ['gens_set_refresh / _log_path / _shot_dir', 'refresh rate, Gens2.log, screenshot files'], ['gens_stat(n)', 'read state for HUD and menu']])}</div>`);

add('Frame loop', `${H('main.js', 'Fixed tick, free render, V for vsync')}
${split(code(`const TICK_MS = 32;  // as the original
function schedule() {      // V: vsync on/off
  if (E.gens_stat(34)) requestAnimationFrame(onFrame);
  else chan.port2.postMessage(0);  // as fast as possible
}
function step(t) {
  acc += Math.min(t - last, 250);
  last = t;
  let n = 0;
  while (acc >= TICK_MS && n < 5) {
    E.gens_tick(); acc -= TICK_MS; n++;
  }
  if (n === 5) acc = 0;  // tab was asleep
  E.gens_render();
  blit();
}`),
ul('Logic: exactly every 32 ms, like 2005.', 'Vsync on (default): one frame per display refresh; the rate is measured and written to Gens2.log.', 'Vsync off (<b>V</b>): a MessageChannel loop renders flat out; the FPS counter shows ~400 at 640×480.', 'At most 5 catch-up ticks, so a background tab does not explode on return.'), 'wide-left')}`);

add('Prompt: invert Y', `${H('', 'Was invert Y in the original?')}
${split(prompt(12, 'support invert y with option if it is in the original source or add it if not'),
ul('Checked first: yes, it was. Key <b>I</b>, variable <code>invertm</code>, <b>on</b> by default.', 'Kept the key and added a menu checkbox.', 'The choice is saved in <code>localStorage</code> as <code>gens2.invertY</code>.'))}`);

add('Input design', `${H('one state, three devices', 'Input flow')}
${dgw(dg(1180, 400, {
  kb: [20, 20, 230, 70, 'keyboard', 'keydown / keyup', ''], ms: [20, 160, 230, 70, 'mouse', 'pointer lock / drag', ''], tc: [20, 300, 230, 70, 'touch', 'pointer events', ''],
  vk: [360, 20, 240, 70, 'toVK(e.code)', 'Windows VK codes', 'p'], lk: [360, 160, 240, 70, 'look dx, dy', '', 'p'], st: [360, 300, 240, 70, 'stick → fwd/strafe', '', 'p'],
  IN: [720, 140, 200, 110, 'IN', 'key[256], dx, dy', 'm'], cam: [990, 80, 170, 70, 'camera', '', ''], phy: [990, 220, 170, 70, 'physics', '', ''],
}, [['kb', 'vk'], ['ms', 'lk'], ['tc', 'st'], ['tc', 'lk', 'right half', 'd'], ['vk', 'IN'], ['lk', 'IN'], ['st', 'IN'], ['IN', 'cam'], ['IN', 'phy']]))}`);

add('VK codes', `${H('main.js', 'Speaking Win32 to the engine')}
${split(code(`function toVK(code) {
  if (code.startsWith('Key')) return code.charCodeAt(3);
  if (code.startsWith('Digit')) return code.charCodeAt(5);
  if (/^F\\d+$/.test(code))
    return 111 + parseInt(code.slice(1), 10);
  return {
    ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39,
    ArrowDown: 40, Space: 32, Backspace: 8,
    PageUp: 33, PageDown: 34, End: 35, Home: 36,
    BracketLeft: 219, BracketRight: 221,
    Minus: 189, Equal: 187, /* ... */
  }[code] || 0;
}`),
ul('The engine keeps the original <code>GetAsyncKeyState</code> style: a table of 256 key states.', 'JS converts <code>KeyboardEvent.code</code> (layout independent) to Windows VK codes.', 'So the ported <code>GInput</code> logic barely changed.'), 'wide-left')}`);

add('Browser-reserved keys', `${H('keyboard', 'Keys the browser wants')}
${table(['original', 'browser does', 'port'], [['F5–F8', 'F5 = reload', 'captured with <code>preventDefault()</code>; also White/Red/Green/Blue buttons in ☰'], ['F11', 'fullscreen', '<b>-</b> key, or the resolution select'], ['F12', 'devtools', '<b>=</b> key, or the resolution select'], ['Space, arrows, Backspace', 'scroll / go back', '<code>preventDefault()</code>'], ['Ctrl / Cmd + key', 'shortcuts', 'left alone'], ['Esc', 'leaves pointer lock', 'also closes the menu']])}`);

add('Pointer lock', `${H('mouse', 'Pointer lock, with a fallback')}
${dgw(dg(1180, 360, {
  s: [20, 160, 40, 40, '', '', 'dot'],
  free: [130, 140, 220, 80, 'free cursor', '', 'st'],
  lock: [520, 30, 240, 80, 'locked', 'movementX/Y → look', 'st l'],
  drag: [520, 250, 240, 80, 'drag to look', 'fallback', 'st a'],
  m: [920, 140, 220, 80, 'menu open', '', 'st p'],
}, [['s', 'free'], ['free', 'lock', 'click canvas'], ['lock', 'free', 'Esc', '', 40], ['free', 'drag', 'lock refused'], ['drag', 'free', 'release', '', -40], ['free', 'm', '☰', '', -60], ['m', 'free', 'close', '', -60]]))}`);

add('Touch layout', `${H('touch', 'Two thumbs, multi-touch')}
${split(ul('<b>Left half:</b> virtual stick, acts as W A S D (analog).', '<b>Right half:</b> drag to look, acts as mouse delta.', '<b>FIRE</b> and <b>JUMP</b> buttons, <b>☰</b> menu for the F-key features.', 'Pointer Events: each finger tracked by <code>pointerId</code>, so moving and looking work together.', 'Overlay appears only after the first touch.'),
dg(520, 330, {}, [], `<rect x="10" y="10" width="500" height="300" rx="26" fill="rgba(14,24,48,.9)" stroke="#8fa3c8" stroke-width="3"/>
<line x1="260" y1="20" x2="260" y2="300" stroke="#5d6f96" stroke-dasharray="6 6"/>
<circle cx="110" cy="220" r="60" fill="rgba(56,246,255,.12)" stroke="#38f6ff" stroke-width="2"/><circle cx="130" cy="205" r="24" fill="#38f6ff" opacity=".7"/>
<text class="lbl" x="110" y="130" text-anchor="middle">move stick</text><text class="lbl" x="380" y="110" text-anchor="middle">drag to look</text>
<circle cx="440" cy="240" r="30" fill="rgba(255,60,207,.25)" stroke="#ff3ccf" stroke-width="2"/><text class="lbl" x="440" y="245" text-anchor="middle">FIRE</text>
<circle cx="370" cy="265" r="26" fill="rgba(125,255,106,.2)" stroke="#7dff6a" stroke-width="2"/><text class="lbl" x="370" y="270" text-anchor="middle">JUMP</text>
<rect x="455" y="25" width="40" height="32" fill="rgba(255,194,58,.2)" stroke="#ffc23a"/><text class="lbl" x="475" y="47" text-anchor="middle">☰</text>`))}`);

add('Settings menu', `${H('index.html', 'The ☰ menu')}
${split(ul('<b>Map</b> select: the default World plus every test map, fetched on demand.', 'Checkboxes: stats, outlines, headlights, mipmaps, lights, <b>shadows, per-pixel, coronas, FSAA</b>, static/rocket, old renderer, no-clip.', 'Resolution select: 320×200 … 1280×960. Vsync (V) and record-every-frame (Q) switches; Screenshot (F9) and <b>Gens2.log</b> buttons.', 'Light colour buttons (F5–F8), remove last light, level view, reset, help.', '<b>Invert Y</b>, saved between visits.', 'The menu reads back the engine state with <code>gens_stat(n)</code>, so keys and menu never disagree.'),
table(['n', 'gens_stat(n)'], [['0 / 1', 'polygons drawn / total'], ['2', 'lights'], ['3', 'FOV'], ['4', 'invert Y'], ['6', 'mipmap'], ['9', 'video mode'], ['20–22', 'eye x y z'], ['25–28', 'per-pixel, shadows, coronas, FSAA'], ['29 / 32', 'rays / casters']]), 'wide-left')}`);

add('Resolutions', `${H('set_mode', 'Original resolutions, scaled by CSS')}
${split(ul('The engine renders at the original sizes: 320×200, 512×384, 640×480, 1024×768, 1280×960.', 'The canvas is stretched to the window by CSS, with <code>image-rendering: pixelated</code> for a crisp retro look.', 'Framebuffer and Z-buffer are sized for 1280×960 once.'),
fig('res_640', '640×480', '640×480', '', 'pix'))}`);

add('Prompt: Pages + license', `${H('', 'Ship it')}
${split(prompt(11, 'prepare gh pages pipeline and licence in root'),
ul('<code>LICENSE</code>: the full GPL v2 text, matching the original source headers.', '<code>.github/workflows/pages.yml</code>: build with Emscripten in CI, deploy <code>web/dist</code>.', 'No secrets needed: Pages uses the workflow’s own token.'))}`);

add('pages.yml', `${H('.github/workflows/pages.yml', 'The CI pipeline')}
${split(code(`on:
  push: { branches: [main] }
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: mymindstorm/setup-emsdk@v14
      - run: ./web/build.sh
      - uses: actions/upload-pages-artifact@v3
        with: { path: web/dist }
  deploy:
    needs: build
    steps:
      - uses: actions/deploy-pages@v4`),
dg(520, 420, { p: [140, 10, 240, 56, 'git push main', '', 'l'], b: [140, 110, 240, 56, 'emsdk + build.sh', '', ''], a: [140, 210, 240, 56, 'pages artifact', '', 'p'], d: [140, 310, 240, 56, 'deploy-pages', '', 'm'] },
  [['p', 'b'], ['b', 'a'], ['a', 'd']]), 'wide-left')}`);

// ================================================================== 4. DEBUGGING (11)
section('04 // DEBUG', '#ff4b5c', 'debug.log');

add('Chapter 4', sectionSlide('04', 'The debugging story', 'It compiled, it loaded 3,475 polygons, it ran at 60 FPS. And the floor was missing.', 'bug_backface'));

add('First light', `${H('first run', 'It worked. Sort of.')}
${split(fig('bug_backface', 'First render: walls only, floors and ceilings gone, mostly black', 'BUG', 'bad'),
ul('Map loaded, textures loaded, the frame rate was fine.', 'But the room was <b>dark and half empty</b>.', 'Easy to blame the lighting port. That was the wrong lead.'))}`);

add('Suspects', `${H('hypotheses', 'Who did it?')}
${table(['stage', 'could it drop floors?'], [['loader', 'polygon count was right: 3,475'], ['lighting', 'would make them dark, not missing'], ['near clipping', 'only near the eye'], ['Z-buffer', 'would hide them behind walls, not everywhere'], ['back-face test', '<b>would drop every polygon facing the eye</b>']])}
<p class="small" style="margin-top:18px">Rather than guess, the next step was to follow one missing polygon through the pipeline.</p>`);

add('Tracing one polygon', `${H('trace', 'Following polygon #1740')}
${split(term(['trace polygon 1740 (a floor in view)', '  transform    ok, in front of the eye', '  lighting     lit', '  backvis      0   <-- culled', '  normal       faces the eye']),
ul('A floor polygon right in front of the camera.', 'Transformed: fine. Lit: brightly.', 'Then thrown away as a back face, even though its normal faced the eye.', 'So the test was <b>upside down</b>.'))}`);

add('The bug', `${H('render.c', 'One inverted comparison')}
${split(code(`/* BackFace_Cull returns FALSE (= draw it)
   when the cosine to (0,0,-100) is > 0 */
float c = (n.z * -100) /
  safe_sqrt((n.x*n.x + n.y*n.y + n.z*n.z) * 10000);

return !(c > 0);   /* before: wrong   */
return   c > 0;    /* after:  correct */`),
ul('The Pascal function is called <code>BackFace_Cull</code> but returns <b>FALSE</b> for "visible".', 'The C port read the name, not the return value.', 'One <code>!</code> removed.'), 'wide-left')}`);

add('Before / after', `${H('fixed', 'Before and after')}
<div class="cols2">${fig('bug_backface', 'before: inverted back-face test', 'BEFORE', 'bad')}${fig('start_view', 'after: the start view as it should be', 'AFTER', 'good')}</div>`);

add('Lesson: names lie', `${H('lesson', 'Port the behaviour, not the name')}
${ul('In old code a function name says what it was <b>meant</b> to do years ago.', 'The return value and the call sites say what it <b>does</b>.', 'Tracing one concrete polygon with real numbers beat guessing at the whole frame.', 'The screenshot tool can still build this bug on purpose (<code>shots.sh</code> flips the test with <code>sed</code>) for this slide.')}`);

add('Pointer lock in an iframe', `${H('bug 2', 'Pointer lock refused')}
${split(ul('In the app’s preview pane (an iframe) <code>requestPointerLock()</code> fails.', 'Result: clicking did nothing, the view never turned.', 'Fix: on <code>pointerlockerror</code>, switch to <b>drag to look</b>.', 'Same input path, so the engine notices nothing.'),
term(['canvas.requestPointerLock()', '  → pointerlockerror  (inside an iframe)', '  → dragLook = true', 'mousedown + mousemove', '  → gens_look(dx, dy)   ✓ view turned']))}`);

add('strcasestr', `${H('bug 3', 'A missing libc function')}
${split(term(['$ ./build.sh', "error: call to undeclared function 'strcasestr'"]),
ul('<code>strcasestr</code> is a GNU extension; Emscripten’s libc headers did not declare it even with <code>gnu11</code>.', 'Replaced with a 6-line <code>find_ci()</code> on top of <code>strncasecmp</code>.', 'Build: zero warnings since.'))}`);

add('Parser order', `${H('bug 4', 'NODE_NAME before TM_POS?')}
${ul('Lights and rotating objects need their name <b>and</b> their position.', 'The first parser acted on them in a fixed order and got it wrong.', 'Fix: set <code>got_name</code> and <code>got_pos</code> flags and act when both have been seen.', 'Then the counts were right: 4 lights, 21 rotating objects, 2 zones.')}`);

add('Verified', `${H('checklist', 'Verified in the browser')}
${split(stats([['3,475', 'polygons', 'var(--cyan)'], ['19', 'materials', 'var(--amber)'], ['4 · 2 · 21', 'lights · zones · rotating', 'var(--mag)']]).replace('cols3', 'cols1'),
ul('✓ lit, textured rooms; 60 FPS', '✓ walking, falling, jumping', '✓ fired lights light the walls', '✓ menu toggles change the engine', '✓ drag-look fallback, no console errors', '✓ touch overlay at 375×812', '✗ real multi-touch on a real phone: not yet'))}`);

// ================================================================== 5. RESULTS (19)
section('05 // RESULTS', '#ff3ccf', 'results.img');

add('Chapter 5', sectionSlide('05', 'What it is now', 'Screenshots rendered by the C port itself. Same map, same textures, same light maths as 2005.', 'hero_redroom'));

add('Hero: the room', `<figure class="full"><img src="img/hero_room.webp" alt="" loading="lazy"></figure>
<div class="over">${H('zone 1', 'The first room')}<p>Per-vertex light from the map’s four lights, mipmapped textures, alpha grates.</p></div>`);

add('Gallery 1', `${H('gallery', 'Around the map')}
<div class="gal">${fig('hero_corridor', 'corridor')}${fig('hero_glass', 'glass and grates')}${fig('hero_metal', 'metal room')}${fig('hero_redroom', 'red room, zone 2')}</div>`);

add('Other maps', `${H('☰ map', 'Every test map, one click away')}
<div class="gal">${fig('map_world1', 'World1')}${fig('map_world2', 'World2: 4,236 polygons, 38 rotating objects')}${fig('map_world_', 'World_')}${fig('map_world__', 'World__')}</div>`);

add('Fired lights', `${H('LMB · F5–F8', 'Lights you fire')}
<div class="cols2">${fig('light_red', 'one red static light on the wall')}${fig('light_red_blue', 'red and blue together: the colours add')}</div>`);

add('Headlights', `${H('F4', 'Rotating headlights')}
${split(fig('light_headlights', 'headlights on (F4)'), ul('Two lights circle above the player’s head and move with them.', 'From Build 15 (16 August 2005).', 'Useful in the dark corners, since there is no ambient light.'), 'wide-left')}`);

add('Wireframe and FSAA', `${H('F3 · F', 'Polygon outlines and FSAA')}
<div class="cols3">${fig('feat_wireframe', 'F3: polygon outlines', 'F3')}${fig('fsaa_off', '320×200, FSAA off', '', '', 'pix')}${fig('fsaa_on', 'F: 5-tap FSAA', 'F', '', 'pix')}</div>`);

add('Lights off', `${H('L', 'Static lights off')}
<div class="cols2">${fig('hero_room', 'map lights on')}${fig('feat_lightsoff', 'L: only the general light is left', 'L')}</div>`);

add('Mipmaps', `${H('M', 'Mipmaps on / off')}
<div class="cols2">${fig('hero_room', 'mipmaps on')}${fig('feat_nomip', 'M: always level 0, distant floors shimmer', 'M')}</div>`);

add('Old renderer', `${H('R', 'The old renderer')}
<div class="cols2">${fig('hero_room', 'new renderer: light multiplies the texture')}${fig('feat_oldrender', 'R: old renderer, light is added on top', 'R')}</div>`);

add('Field of view', `${H('3 / 4', 'Field of view: 40° and 130°')}
<div class="cols2">${fig('feat_fov40', 'FOV 40°', '40°')}${fig('feat_fov130', 'FOV 130°, the maximum', '130°')}</div>`);

add('Resolutions', `${H('F11 / F12', 'Same view, three resolutions')}
<div class="cols3">${fig('res_320', '320×200', '', '', 'pix')}${fig('res_640', '640×480', '', '', 'pix')}${fig('res_1280', '1280×960')}</div>
<p class="small" style="margin-top:18px">At 320×200 the engine fills 64,000 pixels; at 1280×960 it fills 1.2 million, still on one CPU core.</p>`);

add('Shadows', `${H('C · P', 'Shadows off, per vertex, per pixel')}
<div class="cols3">${fig('shadow_off', 'C: off')}${fig('shadow_vertex', 'per vertex: soft')}${fig('shadow_pixel', 'P: per pixel, sharp')}</div>
<p class="small" style="margin-top:18px">Same view, same lights. Per-vertex shadows blend across each quad; per-pixel shadows follow the blocker’s edge.</p>`);

add('Performance', `${H('speed', 'Fast enough, on one core')}
${stats([['60 FPS', 'in the in-app browser, display-limited', 'var(--lime)'], ['3,475', 'polygons in the world', 'var(--cyan)'], ['1 core', 'no threads; SIMD where 3DNow! was', 'var(--amber)']])}
<div style="height:20px"></div>
${table(['640×480, one frame', 'native (clang)', 'browser (wasm)'], [['shadows off', '2.0 ms', '1.4 ms'], ['shadows per vertex (default)', '2.9 ms', '2.85 ms'], ['shadows per pixel (P)', '12.8 ms', '5.9 ms'], ['+ FSAA (F)', '', '+0.7 ms'], ['per pixel, start view: scalar → SIMD', '', '9.6 → 7.6 ms']])}`);

add('Download size', `${H('bytes', 'What a visitor downloads')}
${dgw(bars([['gens.data (map + textures)', 4843619, '#ffc23a', '4.84 MB'], ['gens.wasm (engine)', 107284, '#38f6ff', '107 KB'], ['gens.js (Emscripten glue)', 65348, '#8a6bff', '65.3 KB'], ['main.js + index.html', 28470, '#7dff6a', '28.5 KB']], { lw: 300 }))}
<p class="small" style="text-align:center">The engine is <b>2.2%</b> of the download. The rest is 2005 BMP textures. Test maps (0.5–1.5 MB each) load only when chosen.</p>`);

add('App state chart', `${H('state chart', 'Application states')}
${dgw(dg(1180, 380, {
  s: [20, 165, 40, 40, '', '', 'dot'],
  load: [110, 150, 200, 70, 'loading', 'gens.data', 'st a'],
  init: [380, 150, 200, 70, 'gens_init', 'parse, mipmaps', 'st'],
  run: [660, 150, 200, 70, 'running', 'tick + render', 'st l'],
  menu: [940, 40, 200, 70, 'menu open', '', 'st p'],
  help: [940, 260, 200, 70, 'help shown', '', 'st p'],
  err: [380, 290, 200, 60, 'load error', '', 'st r'],
}, [['s', 'load'], ['load', 'init'], ['init', 'run', 'ok'], ['init', 'err', 'missing files'], ['run', 'menu', '☰', '', -30], ['menu', 'run', 'close', '', -30], ['run', 'help', 'F1', '', 30], ['help', 'run', 'F1', '', 30]]))}`);

add('Movement state chart', `${H('state chart', 'Player movement')}
${dgw(dg(1180, 380, {
  s: [20, 60, 40, 40, '', '', 'dot'],
  fall: [130, 40, 220, 80, 'falling', 'gravity 9.81', 'st a'],
  gnd: [520, 40, 220, 80, 'on ground', 'gravity 3', 'st l'],
  jump: [520, 250, 220, 80, 'jumping', 'up speed', 'st m'],
  nc: [930, 140, 220, 80, 'no-clip', 'fly, no collision', 'st p'],
}, [['s', 'fall', 'spawn'], ['fall', 'gnd', 'hit floor ≤ 60°', '', -40], ['gnd', 'fall', 'walk off edge', '', -40], ['gnd', 'jump', 'Space / RMB'], ['jump', 'fall', 'speed ≤ 0'], ['gnd', 'nc', 'Y', '', -30], ['nc', 'gnd', 'Y', '', -30]]))}`);

add('Fired light state chart', `${H('state chart', 'A fired light')}
${dgw(dg(1180, 380, {
  s: [20, 165, 40, 40, '', '', 'dot'],
  fire: [110, 150, 200, 70, 'fired', 'LMB / FIRE', 'st'],
  rk: [420, 40, 220, 80, 'rocket', 'moves, bounces', 'st m'],
  st: [420, 250, 220, 80, 'static', 'stays put', 'st a'],
  gone: [800, 250, 200, 70, 'removed', '', 'st r'],
  e: [1100, 270, 34, 34, '', '', 'dot end'],
}, [['s', 'fire'], ['fire', 'rk', 'T = rocket'], ['fire', 'st', 'T = static'], ['rk', 'st', 'hits a wall'], ['st', 'gone', 'Backspace'], ['gone', 'e']]))}`);

add('Live demo', `<div class="live">${H('live', 'Try it right here', 'the real engine, running in this frame · click it to look around, WASD to move')}
<iframe data-src="../" title="GENS 2 live" allow="fullscreen" loading="lazy"></iframe>
<p class="note">Loads 4.9 MB the first time. Or open it full screen: <a href="../" target="_blank" rel="noopener">bbojan.github.io/gens2</a></p></div>`);

// ================================================================== 6. LOG + ROADMAP (11)
section('06 // THE LOG', '#7dff6a', 'WORKLOG.md');

add('Chapter 6', sectionSlide('06', 'The prompt log', 'How it was achieved: short prompts, a written contract, a log of every step, and checking every claim in a real browser.', 'hero_beams'));

add('All prompts 1', `${H('WORKLOG.md · verbatim', 'Prompts 1–10')}
<div class="tiny">${table(['#', 'prompt'], [['1', 'lets gitinit here with a good gitignore'], ['2', 'give me command to add this to github'], ['3', 'Yes, do it'], ['4', 'add a README describing the project / documetn all that we do and log all the prompts'], ['5', 'in this folder there should be an old pascal engine that is software render'], ['6', 'Commit the working tree changes with a sensible message.'], ['7', 'the general goal is to port it to C wasm to run it in browser with software rendering , we should not use webgl or webgpu'], ['8', 'commit'], ['9', 'support mouse keyboard and touch controls'], ['10', 'lets start the initial port to browser only no desktop']].map(r => [r[0], esc(r[1])]))}</div>`);

add('All prompts 2', `${H('WORKLOG.md · verbatim', 'Prompts 11–22')}
<div class="tiny">${table(['#', 'prompt'], [['11', 'prepare gh pages pipeline and licence in root'], ['12', 'support invert y with option if it is in the original source or add it if not'], ['13', 'add credits to the original autor Dimitar Vangelovski (+ two archive links)'], ['14', 'continue'], ['15', 'yes'], ['16', 'is anythinf left from when we were stopped'], ['17', 'did we document all and drawn diagram of the architecture and flow diagram and state chart of the game'], ['18', 'yes'], ['19', 'now prepare a presentation that will be in html format with changing slides exact 128 slides …'], ['20', 'did we port everything ? does it say whats left to port'], ['21', 'add the missing features / have the default map loader / add a chooser … / commit push'], ['22', 'finish all the missinf features before presentation update / when finished verify …']].map(r => [r[0], esc(r[1])]))}</div>`);

add('Process', `${H('method', 'How it was achieved')}
${dgw(dg(1180, 330, {
  p: [20, 120, 180, 80, 'prompt', 'a few words', 'm'], r: [250, 120, 180, 80, 'read', 'Pascal source', 'a'],
  w: [480, 120, 180, 80, 'write C', 'same names', ''], b: [710, 120, 180, 80, 'build', 'emcc -Wall', 'p'],
  t: [940, 120, 200, 80, 'test in browser', 'pane, screenshots', 'l'], l: [480, 250, 180, 60, 'WORKLOG', '', 'l'],
}, [['p', 'r'], ['r', 'w'], ['w', 'b'], ['b', 't'], ['t', 'w', 'bug found', 'm', -80], ['t', 'l', 'log it', 'd']]))}`);

add('Screenshot tool', `${H('web/tools/shot.c', 'How these screenshots were made')}
${split(code(`# tools/shots.txt
mode 3            # 1024x768
reset
eye 500 -600 900  # +x is up
look 90 270
tick 40           # fall to the floor
look 90 275
shot hero_room
key 114           # F3: outlines
shot feat_wireframe`),
ul('The same engine C files, built <b>natively</b> with clang, no browser.', 'A tiny script language: place the camera, press keys, run ticks, save a BMP.', 'A 64-thumbnail contact sheet was used to find good views.', 'No faked images: every picture in this deck is the port’s own output.'), 'wide-left')}`);

add('Rounds 2 and 3', `${H('rounds 2 + 3', 'The missing features, all of them')}
${split(prompt(21, 'add the missing features\nhave the default map loader\nadd a chooser to be able to change from a list of all that we have\nupdate the presentation if needed\ncommit push', 'round 2') +
chips(['shadow.c', 'per-pixel lighting', 'coronas', 'FSAA', 'blur + mip filters', 'map chooser']),
prompt(22, 'finish all the missinf features before presentation update\nwhen finished verify that we have the game on the gh page and the presentation under presentation subfolder', 'round 3') +
chips(['F9 / Q: BMP screenshots, .zip', 'V: vsync', 'refresh rate', 'Gens2.log', '3DNow! → WASM SIMD']), 'duo')}`);

add('Docs produced', `${H('artifacts', 'Documentation produced')}
${table(['file', 'what'], [['README.md', 'project, features, units, controls, build, credits'], ['CLAUDE.md', 'goal, input design, log rule, repo rules'], ['WORKLOG.md', 'every prompt verbatim, what was done'], ['docs/ARCHITECTURE.md', '9 Mermaid diagrams: architecture, flows, state charts, API'], ['LICENSE', 'GPL v2'], ['web/presentation/', 'this deck: 128 slides, plain HTML/CSS/JS']])}`);

add('Differences', `${H('honest list', 'Everything ported, plus a little more')}
${table(['feature', 'original', 'port'], [['ray-traced shadows (C)', '✓', '✓ round 2'], ['per-pixel lighting (P)', '✓', '✓ round 2'], ['coronas (K)', '✓, off at 1280×960', '✓ at every size'], ['FSAA (F), blur filter', '✓', '✓ round 2'], ['map choice', 'edit the source', '✓ ☰ menu, <code>?map=</code>'], ['vsync (V), refresh rate', 'flag never read; 60 Hz', '✓ V works; rate measured'], ['screenshots F9 / Q', 'BMP files', '✓ same BMPs, downloaded'], ['Gens2.log', '✓', '✓ ☰ → Gens2.log'], ['3DNow! (InsideTest)', '✓', '✓ WASM SIMD, −20%'], ['touch, phones', '—', '✓ new']])}`);

add('Roadmap', `${H('next', 'Roadmap')}
${split(ul('<s>Ray-traced shadows, per-pixel light</s> ✓', '<s>Coronas, FSAA, filters</s> ✓', '<s>Map chooser</s> ✓', '<s>Screenshots F9 / Q, vsync, Gens2.log</s> ✓', '<s>3DNow! → SIMD</s> ✓', 'Test touch on <b>real phones</b>.'),
ul('Still software only, but wasm can do more:', 'SIMD in the <b>span loop</b> too, not only the ray tests.', '<b>Web Workers</b>: split the screen into strips, render on several cores; per-pixel shadows would gain most.'))}`);

add('Try it', `${H('links', 'Try it yourself')}
${split(ul('<b>Play:</b> <a href="../" target="_blank" rel="noopener">bbojan.github.io/gens2</a>', '<b>This deck:</b> bbojan.github.io/gens2/presentation', 'Desktop: click to capture the mouse, <b>W A S D</b>, <b>Space</b>, left click fires.', 'Phone: left thumb moves, right thumb looks, FIRE / JUMP / ☰.'),
table(['key', 'action'], [['F1', 'help'], ['F3 / F4', 'outlines / headlights'], ['C / P', 'shadows / per-pixel'], ['K / F', 'coronas / FSAA'], ['M / L / R', 'mipmaps / lights / old renderer'], ['F9 / Q / V', 'shot / record / vsync'], ['☰ → Map', 'change map']]))}`);

// ================================================================== 7. OUTRO (2)
section('07 // EOF', '#38f6ff', 'credits.txt');

add('Credits', `${H('credits', 'Thank you, Dime')}
${split(ul('<b>GENS 2</b> © 2004–2007 <b>Dimitar (Dime) Vangelovski</b>, GNU GPL v2.', 'Browser port, docs and this deck: GPL v2 as well, in the same repo.', 'Built with Emscripten, a 2D canvas, and no GPU drawing at all.'),
`<p class="tiny"><a href="https://code.google.com/archive/p/gens2/source/default/source" target="_blank" rel="noopener">Original source (Google Code archive)</a></p>
<p class="tiny"><a href="https://code.google.com/archive/p/gens2/downloads" target="_blank" rel="noopener">Original downloads</a></p>
<p class="tiny"><a href="https://github.com/bbojan/gens2" target="_blank" rel="noopener">github.com/bbojan/gens2</a></p>`)}`);

add('EOF', `<figure class="full"><img src="img/hero_portrait.webp" alt="" loading="lazy"></figure>
<div class="over"><div class="kicker">end of file · 128 / 128</div><h1 class="glitch">EVERY PIXEL<br>BY HAND</h1>
<p>2005: Pascal and assembler on a Pentium. 2026: C and WebAssembly in a browser tab. Same engine, no GPU drawing.</p>
${chips(['press Home to restart', ['O for all slides', 'm'], ['play the demo', 'a']])}</div>`, { cls: 'titleslide' });
