// Self-check: node test.mjs  — fluids and carried scalars must conserve mass.
import assert from 'node:assert';
import { createMap, generateTerrain, simFluid, step, gen, erode } from './sim.js';
const m = createMap(128);
generateTerrain(m, { ...gen, sea: 0.45 });
const sum = a => a.reduce((s, v) => s + v, 0);
m.foam.fill(0); for (let i = 0; i < m.n; i++) if (m.water.d[i] > 0) m.foam[i] = 1;
const w0 = sum(m.water.d), f0 = sum(m.foam);
for (let i = 0; i < 300; i++) simFluid(m, m.water, m.height, 9.81, 0, 0.98, 0.13, [m.foam]);
assert(Math.abs(sum(m.water.d) - w0) / w0 < 1e-3, 'water mass drifted');
assert(Math.abs(sum(m.foam) - f0) / f0 < 1e-3, 'foam mass drifted');
const s0 = sum(m.stone) + sum(m.sand);
erode(m, 500);
assert(Math.abs(sum(m.stone) + sum(m.sand) - s0) / s0 < 1e-3, 'erosion changed total material');
const t = performance.now();
const big = createMap(256); generateTerrain(big);
for (let y = 100; y < 110; y++) for (let x = 100; x < 110; x++) big.water.d[x + y * 256] += 50;
for (let i = 0; i < 100; i++) step(big, 0.13, 0.013);
let vmax = 0, fmax = 0; for (let i = 0; i < big.n; i++) { vmax = Math.max(vmax, Math.hypot(big.vx[i], big.vy[i])); fmax = Math.max(fmax, big.foam[i]); }
console.log('ok; 256² step ms', ((performance.now() - t) / 100).toFixed(2), 'vmax', vmax.toFixed(2), 'foam max', fmax.toFixed(2), 'spawners', big.spawners.length, 'water', sum(big.water.d).toFixed(0));
{ // mist smoothing must keep the total amount of mist
  const { createMap, step } = await import('./sim.js');
  const k = createMap(32); k.stone.fill(5); for (let i = 0; i < k.n; i++) if (i % 3 === 0 && i % 32 > 2 && i % 32 < 29 && i > 96 && i < 32 * 29) k.mist.d[i] = 3;
  const before = k.mist.d.reduce((a, b) => a + b, 0); step(k, 0.05, 0); const after = k.mist.d.reduce((a, b) => a + b, 0);
  assert(Math.abs(after - before) / before < 1e-3, 'mist mass changed');
}
{ // water must stay smooth (no checkerboard spikes) at the fixed step size the page uses (SIM_DT in main.js)
  const { createMap, generateTerrain, step } = await import('./sim.js');
  const k = createMap(128); generateTerrain(k); let worst = 0;
  for (let s = 0; s < 300; s++) step(k, 0.065, 0.016);
  for (let i = 6 * 128; i < k.n - 6 * 128; i++) if (k.water.d[i] > 2 && k.water.d[i + 1] > 2) worst = Math.max(worst, Math.abs(k.height[i] - k.height[i + 1]));
  assert(worst < 1, 'water surface became spiky: ' + worst);
}
