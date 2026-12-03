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
