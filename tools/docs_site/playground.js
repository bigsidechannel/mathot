(() => {
  'use strict';

  const PRESETS = [
    {
      id: 'orb',
      label: { en: 'Bouncing Orb', tr: 'Zıplayan Küre' },
      code: [
        'let x: int = 80;',
        'let y: int = 60;',
        'let vx: int = 3;',
        'let vy: int = 2;',
        'let bounces: int = 0;',
        'while (true) {',
        '  x = x + vx;',
        '  y = y + vy;',
        '  if (x < 22 || x > canvas_w() - 22) {',
        '    vx = -vx;',
        '    bounces = bounces + 1;',
        '  }',
        '  if (y < 22 || y > canvas_h() - 22) {',
        '    vy = -vy;',
        '    bounces = bounces + 1;',
        '  }',
        '  clear(13, 18, 28);',
        '  rect(10, 10, canvas_w() - 20, canvas_h() - 20, 22, 30, 44);',
        '  line(10, 120, canvas_w() - 10, 120, 38, 52, 74);',
        '  glow(x, y, 38, 40, 180, 170);',
        '  circle(x, y, 14, 133, 218, 207);',
        '  circle(x - 4, y - 4, 4, 238, 252, 250);',
        '  wait_frames(1);',
        '}',
      ].join('\n'),
    },
    {
      id: 'runner',
      label: { en: 'Keyboard Runner', tr: 'Klavye Koşucusu' },
      code: [
        'struct Actor { x: int; y: int; }',
        'fn clamp(v: int, lo: int, hi: int) -> int {',
        '  if (v < lo) { return lo; }',
        '  if (v > hi) { return hi; }',
        '  return v;',
        '}',
        'let hero = Actor { x: 180, y: 120 };',
        'let coin = Actor { x: 280, y: 76 };',
        'let score: int = 0;',
        'while (true) {',
        '  let speed: int = 3;',
        '  if (key_action() == 1) { speed = 6; }',
        '  hero.x = clamp(hero.x + key_x() * speed, 18, 342);',
        '  hero.y = clamp(hero.y + key_y() * speed, 18, 222);',
        '  let dx: int = hero.x - coin.x;',
        '  let dy: int = hero.y - coin.y;',
        '  if (dx < 0) { dx = -dx; }',
        '  if (dy < 0) { dy = -dy; }',
        '  if (dx < 20 && dy < 20) {',
        '    score = score + 10;',
        '    log_int(score);',
        '    coin.x = 40 + ((coin.x + 97) % 280);',
        '    coin.y = 40 + ((coin.y + 61) % 160);',
        '  }',
        '  clear(14, 18, 26);',
        '  rect(0, 212, 360, 28, 28, 38, 52);',
        '  glow(coin.x, coin.y, 24, 245, 190, 65);',
        '  circle(coin.x, coin.y, 9, 255, 214, 92);',
        '  glow(hero.x, hero.y, 26, 65, 165, 240);',
        '  rect(hero.x - 10, hero.y - 10, 20, 20, 120, 210, 255);',
        '  wait_frames(1);',
        '}',
      ].join('\n'),
    },
    {
      id: 'coroutine',
      label: { en: 'Coroutine & Rollback', tr: 'Korutin ve Geri Alma' },
      code: [
        'let x: int = 44;',
        'let bonus: int = 0;',
        'let stage: int = 1;',
        'fn intro() -> int {',
        '  clear(18, 20, 34);',
        '  rect(40, 96, 280, 48, 34, 42, 64);',
        '  glow(180, 120, 48, 255, 155, 70);',
        '  circle(180, 120, 18, 255, 190, 96);',
        '  wait_frames(4);',
        '  wait_seconds(0.15);',
        '  stage = 2;',
        '  let p: int = await_event("pulse");',
        '  log_int(p);',
        '  return p;',
        '}',
        'bonus = intro();',
        'stage = 3;',
        'while (true) {',
        '  x = x + 3;',
        '  if (x > 330) { x = 30; }',
        '  clear(12, 22, 28);',
        '  rect(20, 186, 320, 10, 34, 62, 66);',
        '  glow(x, 120, 36 + bonus, 100, 230, 195);',
        '  circle(x, 120, 15, 133, 218, 207);',
        '  wait_frames(1);',
        '}',
      ].join('\n'),
    },
    {
      id: 'wave',
      label: { en: 'Fixed-Point Bars', tr: 'Sabit Nokta Çubukları' },
      code: [
        'enum Palette { Base = 14, Accent = 215 }',
        'let bars = array<int, 12>(40);',
        'let phase: fixed = 0.0;',
        'let step: fixed = 0.25;',
        'let tick: int = 0;',
        'while (true) {',
        '  phase = phase + step;',
        '  if (phase > 12.0) { phase = 0.0; }',
        '  let i: int = 0;',
        '  clear(Palette.Base, 18, 28);',
        '  while (i < len(bars)) {',
        '    let h: int = 30 + ((i * 19 + int(phase * 14.0)) % 140);',
        '    bars[i] = h;',
        '    let x: int = 24 + i * 26;',
        '    rect(x, 212 - h, 18, h, 70 + i * 12, Palette.Accent, 200);',
        '    glow(x + 9, 212 - h, 14, 120, 220, 210);',
        '    i = i + 1;',
        '  }',
        '  tick = tick + 1;',
        '  if (tick % 60 == 0) { log_int(bars[0]); }',
        '  wait_frames(1);',
        '}',
      ].join('\n'),
    },
  ];

  if (typeof module !== 'undefined' && module.exports) {
    module.exports = { PRESETS };
    return;
  }

  const root = document.getElementById('pg-root');
  if (!root) return;

  const lang = document.documentElement.lang === 'tr' ? 'tr' : 'en';
  const ui = JSON.parse(root.dataset.ui || '{}');
  const $ = (id) => document.getElementById(id);

  const presetSel = $('pg-preset');
  const editor = $('pg-editor');
  const canvas = $('pg-canvas');
  const ctx = canvas.getContext('2d');
  const statusEl = $('pg-status');
  const frameEl = $('pg-frame');
  const stepsEl = $('pg-steps');
  const drawsEl = $('pg-draws');
  const msgEl = $('pg-msg');
  const varsEl = $('pg-vars');
  const logEl = $('pg-log');
  const runBtn = $('pg-run');
  const pauseBtn = $('pg-pause');
  const stepBtn = $('pg-step');
  const resetBtn = $('pg-reset');
  const pulseBtn = $('pg-pulse');
  const snapBtn = $('pg-snap');
  const rollbackBtn = $('pg-rollback');
  const padBtns = root.querySelectorAll('[data-pad]');

  for (const p of PRESETS) {
    const opt = document.createElement('option');
    opt.value = p.id;
    opt.textContent = p.label[lang] || p.label.en;
    presetSel.append(opt);
  }
  editor.value = PRESETS[0].code;

  let mod = null;
  let pg = 0;
  let paused = false;
  let lastTime = 0;
  let accMs = 0;
  let rafId = 0;
  const held = new Set();
  const padState = { x: 0, y: 0, action: false };
  const imageData = ctx.createImageData(360, 240);

  function setMessage(text, isError) {
    msgEl.textContent = text;
    msgEl.classList.toggle('is-error', Boolean(isError));
    msgEl.hidden = !text;
  }

  function formatStatus(code) {
    return (ui.statuses && ui.statuses[String(code)]) || String(code);
  }

  function formatType(code) {
    return (ui.types && ui.types[String(code)]) || String(code);
  }

  function pushInput() {
    if (!mod || !pg) return;
    let x = padState.x;
    let y = padState.y;
    if (held.has('ArrowLeft') || held.has('KeyA')) x -= 1;
    if (held.has('ArrowRight') || held.has('KeyD')) x += 1;
    if (held.has('ArrowUp') || held.has('KeyW')) y -= 1;
    if (held.has('ArrowDown') || held.has('KeyS')) y += 1;
    const act = padState.action || held.has('Space');
    mod._pg_set_input(pg, Math.max(-1, Math.min(1, x)), Math.max(-1, Math.min(1, y)), act ? 1 : 0);
  }

  function renderVars() {
    const count = mod._pg_var_count(pg);
    varsEl.replaceChildren();
    if (!count) {
      const empty = document.createElement('p');
      empty.className = 'pg-muted';
      empty.textContent = ui.no_vars;
      varsEl.append(empty);
      return;
    }
    const table = document.createElement('table');
    const body = document.createElement('tbody');
    for (let i = 0; i < count; ++i) {
      const tr = document.createElement('tr');
      const name = document.createElement('td');
      const kind = document.createElement('td');
      const val = document.createElement('td');
      const t = mod._pg_var_type(pg, i);
      name.textContent = mod.UTF8ToString(mod._pg_var_name(pg, i));
      kind.textContent = formatType(t);
      const raw = mod._pg_var_value(pg, i);
      val.textContent = t === 2 ? (raw / 1000000).toFixed(3) : t === 1 ? (raw ? 'true' : 'false') : String(raw);
      tr.append(name, kind, val);
      body.append(tr);
    }
    table.append(body);
    varsEl.append(table);
  }

  function render() {
    if (!mod || !pg) return;
    const ptr = mod._pg_pixels(pg);
    if (ptr) {
      imageData.data.set(mod.HEAPU8.subarray(ptr, ptr + 360 * 240 * 4));
      ctx.putImageData(imageData, 0, 0);
    }
    const status = mod._pg_status(pg);
    statusEl.textContent = formatStatus(status);
    statusEl.dataset.state = String(status);
    frameEl.textContent = String(mod._pg_frames(pg));
    stepsEl.textContent = String(mod._pg_steps(pg));
    drawsEl.textContent = String(mod._pg_draw_calls(pg));
    const logLen = mod._pg_log_len(pg);
    logEl.textContent = logLen ? mod.UTF8ToString(mod._pg_log_text(pg)) : ui.no_log;
    rollbackBtn.disabled = !mod._pg_has_snapshot(pg);
    pulseBtn.disabled = status !== 4;
    renderVars();
  }

  function showVmError() {
    const line = mod._pg_error_line(pg);
    const col = mod._pg_error_col(pg);
    const msg = mod.UTF8ToString(mod._pg_error_msg(pg));
    const loc = line > 0 ? ` (${ui.line} ${line}, ${ui.col} ${col})` : '';
    setMessage(`${ui.error_prefix}${loc}: ${msg}`, true);
  }

  function compileAndRun() {
    if (!mod || !pg) return;
    const src = editor.value;
    const bytes = mod.lengthBytesUTF8(src) + 1;
    const buf = mod._malloc(bytes);
    mod.stringToUTF8(src, buf, bytes);
    const ok = mod._pg_compile(pg, buf) === 1;
    mod._free(buf);
    if (ok) {
      paused = false;
      pauseBtn.textContent = ui.pause;
      setMessage(ui.compiled, false);
    } else {
      paused = true;
      pauseBtn.textContent = ui.resume;
      showVmError();
    }
    render();
  }

  function stepOnce() {
    if (!mod || !pg) return;
    pushInput();
    const ok = mod._pg_step(pg, 1) === 1;
    if (!ok && mod._pg_status(pg) === 6) {
      paused = true;
      pauseBtn.textContent = ui.resume;
      showVmError();
    }
    render();
  }

  function tick(now) {
    rafId = requestAnimationFrame(tick);
    if (!mod || !pg || paused) {
      lastTime = now;
      return;
    }
    const status = mod._pg_status(pg);
    if (status === 4 || status === 5 || status === 6) {
      lastTime = now;
      return;
    }
    const dt = lastTime ? Math.min(100, now - lastTime) : 16.6667;
    lastTime = now;
    accMs += dt;
    let ran = 0;
    while (accMs >= 16.6667 && ran < 4) {
      accMs -= 16.6667;
      pushInput();
      const ok = mod._pg_step(pg, 1) === 1;
      ran += 1;
      if (!ok) {
        paused = true;
        pauseBtn.textContent = ui.resume;
        showVmError();
        break;
      }
      if (mod._pg_status(pg) >= 4) break;
    }
    if (ran > 0) render();
  }

  function setControlsDisabled(disabled) {
    for (const el of [runBtn, pauseBtn, stepBtn, resetBtn, pulseBtn, snapBtn, rollbackBtn, presetSel]) {
      el.disabled = disabled;
    }
  }

  presetSel.addEventListener('change', () => {
    const selected = PRESETS.find((p) => p.id === presetSel.value);
    if (!selected) return;
    editor.value = selected.code;
    compileAndRun();
  });

  runBtn.addEventListener('click', compileAndRun);
  pauseBtn.addEventListener('click', () => {
    paused = !paused;
    pauseBtn.textContent = paused ? ui.resume : ui.pause;
  });
  stepBtn.addEventListener('click', () => {
    paused = true;
    pauseBtn.textContent = ui.resume;
    stepOnce();
  });
  resetBtn.addEventListener('click', () => {
    if (!mod || !pg) return;
    const ok = mod._pg_reset(pg) === 1;
    setMessage(ok ? ui.compiled : '', false);
    if (!ok) showVmError();
    render();
  });
  pulseBtn.addEventListener('click', () => {
    if (!mod || !pg) return;
    const name = 'pulse';
    const bytes = mod.lengthBytesUTF8(name) + 1;
    const buf = mod._malloc(bytes);
    mod.stringToUTF8(name, buf, bytes);
    mod._pg_signal(pg, buf, 15);
    mod._free(buf);
    render();
  });
  snapBtn.addEventListener('click', () => {
    if (!mod || !pg) return;
    if (mod._pg_snapshot_save(pg) === 1) {
      setMessage(`${ui.snap_saved} ${mod._pg_frames(pg)}`, false);
    }
    render();
  });
  rollbackBtn.addEventListener('click', () => {
    if (!mod || !pg) return;
    if (mod._pg_snapshot_load(pg) === 1) {
      setMessage(`${ui.snap_restored} ${mod._pg_frames(pg)}`, false);
    }
    render();
  });

  editor.addEventListener('keydown', (event) => {
    if ((event.ctrlKey || event.metaKey) && event.key === 'Enter') {
      event.preventDefault();
      compileAndRun();
    }
  });

  document.addEventListener('keydown', (event) => {
    if (event.target.closest('textarea, input, select, [contenteditable]')) return;
    if (['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Space', 'KeyW', 'KeyA', 'KeyS', 'KeyD'].includes(event.code)) {
      if (['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Space'].includes(event.code)) {
        event.preventDefault();
      }
      held.add(event.code);
      pushInput();
    }
  });
  document.addEventListener('keyup', (event) => {
    held.delete(event.code);
    pushInput();
  });

  for (const btn of padBtns) {
    const apply = (active) => {
      const kind = btn.dataset.pad;
      if (kind === 'left') padState.x = active ? -1 : 0;
      else if (kind === 'right') padState.x = active ? 1 : 0;
      else if (kind === 'up') padState.y = active ? -1 : 0;
      else if (kind === 'down') padState.y = active ? 1 : 0;
      else if (kind === 'action') padState.action = active;
      pushInput();
    };
    btn.addEventListener('pointerdown', (e) => { e.preventDefault(); apply(true); });
    btn.addEventListener('pointerup', () => apply(false));
    btn.addEventListener('pointerleave', () => apply(false));
    btn.addEventListener('pointercancel', () => apply(false));
  }

  window.addEventListener('beforeunload', () => {
    cancelAnimationFrame(rafId);
    if (mod && pg) {
      mod._pg_destroy(pg);
      pg = 0;
    }
  });

  setControlsDisabled(true);
  if (typeof window.MathotPlaygroundWasm !== 'function') {
    statusEl.textContent = formatStatus(0);
    setMessage(ui.no_wasm, false);
    return;
  }

  setMessage(ui.loading, false);
  window.MathotPlaygroundWasm().then((instance) => {
    mod = instance;
    pg = mod._pg_create();
    if (!pg) throw new Error('pg_create returned null');
    setControlsDisabled(false);
    compileAndRun();
    rafId = requestAnimationFrame(tick);
  }).catch((err) => {
    setMessage(`${ui.error_prefix}: ${err.message || err}`, true);
  });
})();
