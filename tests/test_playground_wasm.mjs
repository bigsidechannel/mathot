#!/usr/bin/env node
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';

const require = createRequire(import.meta.url);
const wasmJsPath = process.argv[2];
assert.ok(wasmJsPath && fs.existsSync(wasmJsPath), 'Provide path to playground-wasm.js');

const root = path.resolve(path.dirname(new URL(import.meta.url).pathname), '..');
const { PRESETS } = require(path.join(root, 'tools/docs_site/playground.js'));
assert.ok(Array.isArray(PRESETS) && PRESETS.length === 4, 'Expected 4 presets');

const factory = require(path.resolve(wasmJsPath));
const mod = await factory();

function withCString(text, fn) {
  const bytes = mod.lengthBytesUTF8(text) + 1;
  const ptr = mod._malloc(bytes);
  try {
    mod.stringToUTF8(text, ptr, bytes);
    return fn(ptr);
  } finally {
    mod._free(ptr);
  }
}

function hashFb(pg) {
  const ptr = mod._pg_pixels(pg);
  const w = mod._pg_width(pg);
  const h = mod._pg_height(pg);
  const view = mod.HEAPU8.subarray(ptr, ptr + w * h * 4);
  let hash = 14695981039346656037n;
  for (let i = 0; i < view.length; ++i) {
    hash ^= BigInt(view[i]);
    hash = BigInt.asUintN(64, hash * 1099511628211n);
  }
  return hash;
}

function nonBgPixels(pg) {
  const ptr = mod._pg_pixels(pg);
  const w = mod._pg_width(pg);
  const h = mod._pg_height(pg);
  const view = mod.HEAPU8.subarray(ptr, ptr + w * h * 4);
  let count = 0;
  for (let i = 0; i < view.length; i += 4) {
    if (view[i] > 60 || view[i + 1] > 60 || view[i + 2] > 60) count++;
  }
  return count;
}

const pg = mod._pg_create();
assert.ok(pg !== 0, 'pg_create failed');
assert.equal(mod._pg_width(pg), 360);
assert.equal(mod._pg_height(pg), 240);

for (const preset of PRESETS) {
  const compiled = withCString(preset.code, (ptr) => mod._pg_compile(pg, ptr));
  assert.equal(compiled, 1, `Preset ${preset.id} compile failed: ${mod.UTF8ToString(mod._pg_error_msg(pg))}`);
  if (preset.id === 'coroutine') {
    assert.equal(mod._pg_step(pg, 18), 1);
    assert.equal(mod._pg_status(pg), 4, 'coroutine should wait for pulse');
    assert.equal(withCString('pulse', (ptr) => mod._pg_signal(pg, ptr, 15)), 1);
    assert.ok(mod._pg_step(pg, 10) === 1);
    assert.equal(mod._pg_status(pg), 2);
  } else {
    if (preset.id === 'runner') mod._pg_set_input(pg, 1, 0, 1);
    assert.equal(mod._pg_step(pg, 12), 1, `Preset ${preset.id} step failed`);
    mod._pg_set_input(pg, 0, 0, 0);
  }
  assert.ok(nonBgPixels(pg) > 50, `Preset ${preset.id} rendered blank frame`);
  assert.ok(mod._pg_var_count(pg) > 0, `Preset ${preset.id} exposed no vars`);
  if (preset.id === 'orb') {
    assert.equal(mod._pg_snapshot_save(pg), 1);
    assert.equal(mod._pg_step(pg, 10), 1);
    const h1 = hashFb(pg);
    assert.equal(mod._pg_step(pg, 8), 1);
    assert.equal(mod._pg_snapshot_load(pg), 1);
    assert.equal(mod._pg_step(pg, 10), 1);
    assert.equal(hashFb(pg), h1, 'Orb rollback framebuffer mismatch');
  }
}

assert.equal(withCString('let bad: int = 1.5;', (ptr) => mod._pg_compile(pg, ptr)), 0);
assert.equal(mod._pg_error_line(pg), 1);
assert.ok(mod._pg_error_col(pg) >= 1);
assert.ok(mod.UTF8ToString(mod._pg_error_msg(pg)).length > 0);

assert.equal(withCString('while (true) { let k: int = 1; }', (ptr) => mod._pg_compile(pg, ptr)), 0);
assert.equal(mod._pg_status(pg), 6);
assert.equal(mod._pg_fault(pg), 1);

mod._pg_destroy(pg);
console.log(`PLAYGROUND_WASM_OK presets=${PRESETS.length}`);
