'use strict';

const combatEffects = (() => {
  const lifetime = { damage: 0.85, marker: 0.24, tracer: 0.19, ghost: 0.47, particles: 0.58 };

  function addHit(state, hit, now) {
    const effect = {
      ...hit,
      time: now,
      particles: Array.from({ length: 12 }, (_, index) => {
        const angle = (index * 2.39996 + hit.id) % (2 * Math.PI);
        const speed = 0.05 + (index % 4) * 0.055;
        return { x: Math.cos(angle) * speed, y: Math.sin(angle) * speed };
      }),
    };
    state.hits.push(effect);
    state.log.unshift(effect);
    if (state.hits.length > 32) state.hits.shift();
    if (state.log.length > 8) state.log.pop();
  }

  function prune(state, now) {
    state.hits = state.hits.filter(hit => opacity(hit, now, 'damage') > 0);
  }

  function opacity(hit, now, effect) {
    const age = now - hit.time;
    return age < 0 ? 0 : Math.max(0, 1 - age / lifetime[effect]);
  }

  function tone(sampleRate, critical) {
    const duration = 0.10;
    const frequency = critical ? 1040 : 735;
    const samples = new Float32Array(Math.floor(sampleRate * duration));
    for (let i = 0; i < samples.length; i++) {
      const time = i / sampleRate;
      const progress = i / (samples.length - 1);
      const envelope = Math.min(time / 0.004, 1) * (1 - progress) ** 3;
      samples[i] = Math.sin(2 * Math.PI * frequency * time) * envelope * 0.20;
    }
    return samples;
  }

  return { addHit, prune, opacity, tone };
})();

if (typeof module !== 'undefined') module.exports = combatEffects;
