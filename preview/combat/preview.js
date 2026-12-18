'use strict';

const byId = id => document.getElementById(id);
const enabled = id => byId(id).checked;
const canvas = byId('scene');
const ctx = canvas.getContext('2d');
const { width, height } = canvas;
const state = { hits: [], log: [] };
let nextId = 0;
let audio;
let frameId = 0;

function line(x1, y1, x2, y2) {
  ctx.beginPath();
  ctx.moveTo(x1, y1);
  ctx.lineTo(x2, y2);
  ctx.stroke();
}

function target(outlineOnly) {
  ctx.beginPath();
  ctx.arc(width * 0.66, height * 0.32, 23, 0, Math.PI * 2);
  if (outlineOnly) ctx.stroke();
  else ctx.fill();
  ctx.beginPath();
  ctx.roundRect(width * 0.60, height * 0.38, width * 0.12, height * 0.29, 22);
  if (outlineOnly) ctx.stroke();
  else ctx.fill();
}

function draw(now) {
  combatEffects.prune(state, now);
  ctx.fillStyle = '#192839';
  ctx.fillRect(0, 0, width, height);
  ctx.strokeStyle = '#293d53';
  ctx.lineWidth = 1;
  for (let x = 0; x < width; x += 48) line(x, 0, x, height);
  for (let y = 0; y < height; y += 48) line(0, y, width, y);
  ctx.fillStyle = '#55718e';
  target(false);

  for (const hit of state.hits) {
    const x = hit.x * width;
    const y = hit.y * height;
    const age = now - hit.time;
    const color = hit.critical ? '#ffbf83' : '#82eed5';
    const alpha = effect => enabled(effect) ? combatEffects.opacity(hit, now, effect) : 0;
    ctx.save();
    ctx.fillStyle = color;
    ctx.strokeStyle = color;
    ctx.lineWidth = 3;

    ctx.globalAlpha = alpha('ghost') * 0.7;
    target(true);

    ctx.globalAlpha = alpha('tracer');
    line(width * 0.16, height * 0.88, x, y);

    ctx.globalAlpha = alpha('particles');
    for (const particle of hit.particles) {
      const px = x + particle.x * width * age;
      const py = y + height * (particle.y * age + 0.24 * age * age);
      ctx.fillRect(px - 2, py - 2, 4, 4);
    }

    ctx.globalAlpha = alpha('marker');
    for (const dx of [-1, 1]) {
      for (const dy of [-1, 1]) line(x + dx * 8, y + dy * 8, x + dx * 18, y + dy * 18);
    }

    ctx.globalAlpha = alpha('damage');
    ctx.font = 'bold 30px system-ui';
    ctx.fillText(String(hit.damage), x + 19, y - 13 - age * 65);
    ctx.restore();
  }
}

function animate() {
  frameId = 0;
  draw(performance.now() / 1000);
  if (state.hits.length) frameId = requestAnimationFrame(animate);
}

function updateLog() {
  byId('history').hidden = !enabled('show-log');
  byId('log').replaceChildren(...state.log.map(hit => {
    const entry = document.createElement('li');
    entry.textContent = hit.label;
    return entry;
  }));
}

async function playTone(critical) {
  audio ??= new AudioContext();
  if (audio.state !== 'running') await audio.resume();
  const samples = combatEffects.tone(audio.sampleRate, critical);
  const buffer = audio.createBuffer(1, samples.length, audio.sampleRate);
  buffer.copyToChannel(samples, 0);
  const sound = audio.createBufferSource();
  sound.buffer = buffer;
  sound.connect(audio.destination);
  sound.start();
}

function trigger(critical) {
  const damage = critical ? 100 : 34;
  const label = critical ? 'В голову · 100 урона' : 'В корпус · 34 урона';
  combatEffects.addHit(state, { id: nextId++, x: 0.66, y: critical ? 0.32 : 0.49, damage, critical, label }, performance.now() / 1000);
  byId('status').textContent = label;
  updateLog();
  if (!frameId) frameId = requestAnimationFrame(animate);
  if (enabled('sound')) {
    const eventId = nextId;
    playTone(critical).catch(() => {
      if (nextId === eventId && state.hits.length) byId('status').textContent = `${label}. Звук недоступен.`;
    });
  }
}

byId('normal').onclick = () => trigger(false);
byId('critical').onclick = () => trigger(true);
byId('show-log').onchange = updateLog;
byId('reset').onclick = () => {
  state.hits = [];
  state.log = [];
  updateLog();
  byId('status').textContent = 'Выберите тип попадания, чтобы запустить эффект.';
  draw(performance.now() / 1000);
};
draw(performance.now() / 1000);
