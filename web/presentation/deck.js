// GENS 2 // port log — slide runtime.
// Slides come from slides.js (window.SLIDES). This file builds them, scales the
// 1280x720 stage (720x1180 on portrait phones) and handles navigation:
// keys, swipe, tap, #N in the URL, overview grid (O) and fullscreen (F).
(function () {
  'use strict';
  const EXPECTED = 128;
  const SL = window.SLIDES;
  const stage = document.getElementById('stage');
  const counter = document.getElementById('counter');
  const secEl = document.getElementById('secname');
  const prog = document.getElementById('progress');
  const ov = document.getElementById('overview');
  const hint = document.getElementById('hint');

  if (SL.length !== EXPECTED) console.error(`deck: expected ${EXPECTED} slides, got ${SL.length}`);
  const pad = n => String(n).padStart(3, '0');

  // ---------------------------------------------------------------- build
  // arrow markers shared by all diagrams (kept outside the hidden slides so they always render)
  document.body.insertAdjacentHTML('afterbegin',
    '<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs>' +
    [['arr', '#8fb6ff'], ['arrm', '#ff3ccf'], ['arra', '#ffc23a']].map(([id, c]) =>
      `<marker id="${id}" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">` +
      `<path d="M0,0 L10,5 L0,10 z" fill="${c}"/></marker>`).join('') + '</defs></svg>');
  const els = SL.map((s, i) => {
    const d = document.createElement('section');
    d.className = 'slide' + (s.cls ? ' ' + s.cls : '');
    d.style.setProperty('--c', s.color);
    const chrome = s.bare ? s.html :
      `<div class="win"><div class="tb"><span class="ico"></span>` +
      `<span class="name">${s.file || 'gens2_port'} — slide ${pad(i + 1)}</span>` +
      `<span class="btn"></span><span class="btn"></span></div>` +
      `<div class="body">${s.html}<div class="foot">${pad(i + 1)} / ${EXPECTED}</div></div></div>`;
    d.innerHTML = chrome;
    stage.appendChild(d);
    const tick = document.createElement('i');
    tick.style.setProperty('--c', s.color);
    tick.title = `${i + 1}. ${s.title}`;
    tick.onclick = e => { e.stopPropagation(); go(i); };
    prog.appendChild(tick);
    const b = document.createElement('button');
    b.style.setProperty('--c', s.color);
    b.innerHTML = `<b>${pad(i + 1)} · ${s.sec}</b>${s.title}`;
    b.onclick = () => { toggleOverview(false); go(i); };
    ov.appendChild(b);
    return d;
  });
  const ticks = [...prog.children], obtns = [...ov.children];

  // ---------------------------------------------------------------- scale
  function fit() {
    const vp = document.getElementById('viewport');
    const w = vp.clientWidth, h = vp.clientHeight;
    const portrait = w / h < 0.85;
    document.body.classList.toggle('portrait', portrait);
    // portrait: fixed 720 width, height follows the screen so phones use all of it
    const sw = portrait ? 720 : 1280, sh = portrait ? Math.max(1000, Math.min(1600, Math.round(720 * h / w))) : 720;
    stage.style.height = sh + 'px';
    const k = Math.min(w / sw, h / sh);
    stage.style.transform = `scale(${k})`;
  }
  addEventListener('resize', fit);
  fit();

  // ---------------------------------------------------------------- navigation
  let cur = -1;
  function go(n, back) {
    n = Math.max(0, Math.min(SL.length - 1, n));
    if (n === cur) return;
    back = back ?? n < cur;
    if (cur >= 0) { els[cur].classList.remove('active', 'back'); leave(els[cur]); }
    cur = n;
    const el = els[n];
    el.classList.toggle('back', !!back);
    el.classList.add('active');
    enter(el);
    counter.textContent = `${pad(n + 1)}/${EXPECTED}`;
    secEl.textContent = SL[n].sec;
    ticks.forEach((t, i) => { t.className = i < n ? 'done' : i === n ? 'cur' : ''; });
    obtns.forEach((b, i) => b.classList.toggle('cur', i === n));
    const h = '#' + (n + 1);
    if (location.hash !== h) history.replaceState(null, '', h);
    // preload the next slide's images
    const nx = els[n + 1];
    if (nx) nx.querySelectorAll('img[loading=lazy]').forEach(img => { img.loading = 'eager'; });
  }
  // live demo iframes run only while their slide is shown
  function enter(el) { el.querySelectorAll('iframe[data-src]').forEach(f => { f.src = f.dataset.src; }); }
  function leave(el) { el.querySelectorAll('iframe[data-src]').forEach(f => { f.src = 'about:blank'; }); }
  const next = () => go(cur + 1, false), prev = () => go(cur - 1, true);

  function fromHash() {
    const n = parseInt(location.hash.slice(1), 10);
    go(Number.isFinite(n) ? n - 1 : 0);
  }
  addEventListener('hashchange', fromHash);
  fromHash();

  function toggleOverview(on) {
    on = on ?? !ov.classList.contains('open');
    ov.classList.toggle('open', on);
    if (on) obtns[cur].scrollIntoView({ block: 'center' });
  }
  function fullscreen() {
    if (document.fullscreenElement) document.exitFullscreen();
    else document.documentElement.requestFullscreen?.().catch(() => {});
  }
  document.getElementById('btn-ov').onclick = e => { e.stopPropagation(); toggleOverview(); };
  document.getElementById('btn-fs').onclick = e => { e.stopPropagation(); fullscreen(); };
  document.getElementById('btn-prev').onclick = e => { e.stopPropagation(); prev(); };
  document.getElementById('btn-next').onclick = e => { e.stopPropagation(); next(); };

  addEventListener('keydown', e => {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const k = e.key;
    if (['ArrowRight', 'ArrowDown', 'PageDown', ' ', 'Enter', 'l', 'j'].includes(k)) { next(); }
    else if (['ArrowLeft', 'ArrowUp', 'PageUp', 'Backspace', 'h', 'k'].includes(k)) { prev(); }
    else if (k === 'Home') go(0);
    else if (k === 'End') go(SL.length - 1);
    else if (k === 'o' || k === 'O' || k === 'Escape' && ov.classList.contains('open')) toggleOverview(k === 'Escape' ? false : undefined);
    else if (k === 'f' || k === 'F') fullscreen();
    else return;
    e.preventDefault();
    hideHint();
  });

  // tap: right 65% = next, left 35% = back. Swipe left/right too.
  const vp = document.getElementById('viewport');
  let sx = 0, sy = 0, st = 0, tracking = false;
  vp.addEventListener('pointerdown', e => {
    if (e.target.closest('a, button, iframe, input, select')) return;
    sx = e.clientX; sy = e.clientY; st = performance.now(); tracking = true;
  });
  vp.addEventListener('pointerup', e => {
    if (!tracking) return;
    tracking = false;
    const dx = e.clientX - sx, dy = e.clientY - sy;
    if (Math.abs(dx) > 50 && Math.abs(dx) > Math.abs(dy) * 1.3) { dx < 0 ? next() : prev(); hideHint(); return; }
    if (Math.abs(dx) < 10 && Math.abs(dy) < 10 && performance.now() - st < 500) {
      e.clientX > innerWidth * 0.35 ? next() : prev();
      hideHint();
    }
  });
  vp.addEventListener('pointercancel', () => { tracking = false; });

  function hideHint() { hint.classList.add('gone'); }
  setTimeout(hideHint, 7000);
})();
