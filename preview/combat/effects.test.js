'use strict';

const assert = require('node:assert/strict');
const { addHit, prune, opacity, tone } = require('./effects');
const state = { hits: [], log: [] };
const hit = { id: 5, damage: 34, critical: false };
addHit(state, hit, 2);
const frame = state.hits[0];
assert.equal(frame.particles.length, 12);
assert.deepEqual(frame.particles, state.log[0].particles);
for (const effect of ['damage', 'marker', 'tracer', 'ghost', 'particles']) {
  assert.equal(opacity(frame, 1, effect), 0);
  assert.equal(opacity(frame, 2, effect), 1);
  assert.ok(opacity(frame, 2.10, effect) > 0);
  assert.equal(opacity(frame, 3, effect), 0);
}
assert.equal(opacity(frame, 2.25, 'marker'), 0);
assert.ok(opacity(frame, 2.25, 'damage') > 0);
prune(state, 3);
assert.equal(state.hits.length, 0);
assert.equal(state.log.length, 1);

for (let id = 0; id < 40; id++) addHit(state, { ...hit, id }, 4);
assert.equal(state.hits.length, 32);
assert.equal(state.log.length, 8);
assert.equal(state.log[0].id, 39);
assert.equal(state.log[7].id, 32);

for (const sampleRate of [44100, 48000]) {
  const normal = tone(sampleRate, false);
  const critical = tone(sampleRate, true);
  assert.equal(normal.length, sampleRate / 10);
  assert.ok(normal[0] === 0 && normal.at(-1) === 0);
  assert.ok(normal.every(sample => Number.isFinite(sample) && Math.abs(sample) <= 0.20));
  assert.ok(normal.some(sample => Math.abs(sample) > 0.1));
  assert.notDeepEqual(normal, critical);
}
console.log('combat preview tests passed');
