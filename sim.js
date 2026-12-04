// Simulation core: terrain, pipe-model fluids (water, lava, mist), sand, sediment, foam.
// Port of the C version in original/src, reworked for mass conservation and walls at the map edge.

// ---------- Perlin noise (Ken Perlin's improved noise) ----------
const P = new Uint8Array(512);
{
  const p = [151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180];
  for (let i = 0; i < 512; i++) P[i] = p[i & 255];
}
const fade = t => t * t * t * (t * (t * 6 - 15) + 10);
const grad = (h, x, y, z) => {
  h &= 15;
  const u = h < 8 ? x : y, v = h < 4 ? y : (h === 12 || h === 14) ? x : z;
  return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
};
export function noise3(x, y, z) {
  const X = Math.floor(x), Y = Math.floor(y), Z = Math.floor(z);
  x -= X; y -= Y; z -= Z;
  const xi = X & 255, yi = Y & 255, zi = Z & 255;
  const u = fade(x), v = fade(y), w = fade(z);
  const A = P[xi] + yi, AA = P[A] + zi, AB = P[A + 1] + zi, B = P[xi + 1] + yi, BA = P[B] + zi, BB = P[B + 1] + zi;
  const l = (a, b, t) => a + (b - a) * t;
  return l(l(l(grad(P[AA], x, y, z), grad(P[BA], x - 1, y, z), u), l(grad(P[AB], x, y - 1, z), grad(P[BB], x - 1, y - 1, z), u), v),
           l(l(grad(P[AA + 1], x, y, z - 1), grad(P[BA + 1], x - 1, y, z - 1), u), l(grad(P[AB + 1], x, y - 1, z - 1), grad(P[BB + 1], x - 1, y - 1, z - 1), u), v), w);
}
function ridge(x, y, lac, gain, offset, oct) {
  let f = 1, amp = 0.5, prev = 1, sum = 0;
  for (let i = 0; i < oct; i++) {
    let r = offset - Math.abs(noise3(x * f, y * f, 0));
    r *= r; sum += r * amp * prev; prev = r; f *= lac; amp *= gain;
  }
  return sum;
}
export function turbulence(x, y, lac, gain, oct) {
  let f = 1, amp = 1, sum = 0;
  for (let i = 0; i < oct; i++) { sum += Math.abs(noise3(x * f, y * f, 0) * amp); f *= lac; amp *= gain; }
  return sum;
}

// ---------- Map ----------
export const B = 2; // wall margin: fluids live in [B, size-B)

function fluid(n) {
  return { d: new Float32Array(n), R: new Float32Array(n), D: new Float32Array(n), L: new Float32Array(n), U: new Float32Array(n), total: 0 };
}

export function createMap(w, h = w) {
  const n = w * h, f = () => new Float32Array(n);
  return {
    w, h, n,
    stone: f(), sand: f(), sandTint: f(), // sandTint holds tint*sand ("tint mass") so it can be moved like sand
    height: f(),
    water: fluid(n), lava: fluid(n), mist: fluid(n),
    vx: f(), vy: f(), lvx: f(), lvy: f(),
    susSed: f(), susTint: f(), foam: f(), lavaFoam: f(), wet: f(),
    tmp: f(), tmp2: f(),
    spawners: [],
  };
}

export const gen = { maxHeight: 100, detail: 1, sand: 0.4, sea: 0.5, x: 0, y: 0 };

export function generateTerrain(m, g = gen) { for (const _ of generateSteps(m, g)); }

// Generator version: yields progress 0..1 so big maps can be built a slice per frame.
export function* generateSteps(m, g = gen) {
  const { w, h } = m;
  for (const k of ['stone', 'sand', 'sandTint', 'susSed', 'susTint', 'foam', 'lavaFoam', 'wet', 'vx', 'vy', 'lvx', 'lvy']) m[k].fill(0);
  for (const fl of [m.water, m.lava, m.mist]) for (const k of 'dRDLU') fl[k].fill(0);
  m.spawners.length = 0;
  const oct = Math.floor(g.detail * 9);
  let min = 0, max = 0;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    let s = 10;
    if (oct > 0) {
      s = 0;
      for (let o = 1, p2 = 1; o <= oct; o++, p2 *= 2) s -= Math.abs(noise3(p2 * (x + g.x * w / 256) / w, p2 * (y + g.y * h / 256) / h, 0) / p2);
    }
    m.stone[x + y * w] = s; min = Math.min(min, s); max = Math.max(max, s);
    if (x === w - 1) yield 0.8 * y / h;
  }
  if (oct === 0) { min = 0; max = 100; }
  const sandH = Math.min(Math.max(g.sand, 0), 1) * g.maxHeight, diff = max - min || 1;
  for (let i = 0; i < w * h; i++) {
    let s = (m.stone[i] - min) / diff * g.maxHeight;
    if (s < sandH - 10) s = s + ((sandH - 10) - s) * (1 - s / g.maxHeight);
    m.stone[i] = s;
  }
  for (let y = 2; y < h - 2; y++) for (let x = 2; x < w - 2; x++) {
    const i = x + y * w;
    if (m.stone[i] < sandH) {
      const xs = (x + g.x * w / 256) / w, ys = (y + g.y * h / 256) / h;
      m.sand[i] = Math.max(0, ridge(xs, ys, 2.5, 2.8, 1, 3) * 10 * (1 - m.stone[i] / sandH));
    }
    if (x === w - 3) yield 0.8 + 0.2 * y / h;
  }
  // Fill low ground with water up to sea level (todo: water in terrain generation)
  const sea = g.sea * g.maxHeight;
  for (let y = B; y < h - B; y++) for (let x = B; x < w - B; x++) {
    const i = x + y * w;
    m.water.d[i] = Math.max(0, sea - m.stone[i] - m.sand[i]);
  }
  updateHeight(m);
}

export function updateHeight(m) {
  const { height, stone, sand, water, lava, mist } = m;
  for (let i = 0; i < m.n; i++) height[i] = stone[i] + sand[i] + lava.d[i] + water.d[i] + mist.d[i];
}

// ---------- sand helpers (keep tint mass in step with sand) ----------
export function addSand(m, i, a, tint) { m.sand[i] += a; m.sandTint[i] += a * tint; }
export function takeSand(m, i, a) { // returns tint mass removed
  const s = m.sand[i]; if (s <= 0) return 0;
  a = Math.min(a, s);
  const t = m.sandTint[i] * a / s;
  m.sand[i] = s - a; m.sandTint[i] -= t;
  if (m.sand[i] <= 1e-6) { m.sand[i] = 0; m.sandTint[i] = 0; }
  return t;
}

// ---------- pipe-model fluid ----------
// carried: scalar mass fields moved along with the fluid volume (exactly mass-conserving).
export function simFluid(m, f, terrain, g, visc, friction, dt, carried) {
  const { w, h } = m, { d, R, D, L, U } = f, t = terrain, k = dt * g;
  const x0 = B, x1 = w - B - 1, y0 = B, y1 = h - B - 1;
  for (let y = y0; y <= y1; y++) for (let x = x0, i = x0 + y * w; x <= x1; x++, i++) {
    const di = d[i];
    if (di > 0.01) {
      const h0 = di + t[i];
      let r = x === x1 ? 0 : Math.max(R[i] * friction + (h0 - d[i + 1] - t[i + 1]) * k, 0);
      let dn = y === y1 ? 0 : Math.max(D[i] * friction + (h0 - d[i + w] - t[i + w]) * k, 0);
      let l = x === x0 ? 0 : Math.max(L[i] * friction + (h0 - d[i - 1] - t[i - 1]) * k, 0);
      let u = y === y0 ? 0 : Math.max(U[i] * friction + (h0 - d[i - w] - t[i - w]) * k, 0);
      if (visc) { const V = di * di / (di * di + 3 * visc * dt); r *= V; dn *= V; l *= V; u *= V; }
      const out = (r + dn + l + u) * dt;
      if (out > di) { const K = di / out; r *= K; dn *= K; l *= K; u *= K; }
      R[i] = r; D[i] = dn; L[i] = l; U[i] = u;
    } else { R[i] = D[i] = L[i] = U[i] = 0; }
  }
  if (carried) for (const q of carried) {
    const nq = m.tmp; nq.set(q);
    for (let y = y0; y <= y1; y++) for (let x = x0, i = x0 + y * w; x <= x1; x++, i++) {
      if (q[i] === 0 || d[i] <= 0) continue;
      const c = q[i] * dt / d[i];
      nq[i] -= c * (R[i] + D[i] + L[i] + U[i]);
      nq[i + 1] += c * R[i]; nq[i - 1] += c * L[i]; nq[i + w] += c * D[i]; nq[i - w] += c * U[i];
    }
    for (let i = 0; i < m.n; i++) q[i] = nq[i] > 0 ? nq[i] : 0;
  }
  let total = 0;
  for (let y = y0; y <= y1; y++) for (let x = x0, i = x0 + y * w; x <= x1; x++, i++) {
    const v = d[i] + (R[i - 1] + L[i + 1] + D[i - w] + U[i + w] - R[i] - D[i] - L[i] - U[i]) * dt;
    d[i] = v > 0 ? v : 0; total += d[i];
  }
  f.total = total;
}

function velocity(m, f, vx, vy, scale) {
  const { w, h } = m, { R, D, L, U } = f;
  for (let y = 1; y < h - 1; y++) for (let x = 1, i = 1 + y * w; x < w - 1; x++, i++) {
    vx[i] = (R[i - 1] - L[i] + R[i] - L[i + 1]) * scale;
    vy[i] = (D[i - w] - U[i] + D[i] - U[i + w]) * scale;
  }
}

// Sand slides down slopes steeper than the talus angle.
function relax(m, dt) {
  const { w, h, sand, stone } = m, maxSlope = 1, rate = 9.81 * dt * 0.2;
  for (let y = B; y < h - B; y++) for (let x = B; x < w - B; x++) {
    const i = x + y * w;
    if (sand[i] <= 0) continue;
    for (let j = -1; j <= 1; j++) for (let k = -1; k <= 1; k++) {
      if (!j && !k) continue;
      const n = i + k + j * w, slope = stone[i] + sand[i] - stone[n] - sand[n];
      if (slope > maxSlope && sand[i] > 0) {
        const a = Math.min(Math.min(slope, sand[i]) * rate, sand[i]);
        const tm = takeSand(m, i, a);
        sand[n] += a; m.sandTint[n] += tm;
      }
    }
  }
}

// Water picks up and drops sand depending on speed and slope.
function erodeAndDeposit(m) {
  const { w, h, sand, stone, susSed, susTint, vx, vy } = m, d = m.water.d;
  const Kc = 0.08, Ks = 0.09, Kd = 0.03;
  for (let y = B + 1; y < h - B - 1; y++) for (let x = B + 1; x < w - B - 1; x++) {
    const i = x + y * w;
    if (d[i] < 0.001) {
      if (susSed[i] > 0) { addSand(m, i, susSed[i], susTint[i] / susSed[i]); susSed[i] = 0; susTint[i] = 0; }
      continue;
    }
    const H = j => stone[j] + sand[j];
    const tx = (H(i + 1) - H(i - 1)) / 2, ty = (H(i + w) - H(i - w)) / 2, t2 = tx * tx + ty * ty;
    const sinT = Math.sqrt(t2 / (1 + t2));
    const C = Kc * sinT * Math.hypot(vx[i], vy[i]);
    if (C <= susSed[i]) {
      let localMax = H(i);
      for (let j = -1; j <= 1; j++) for (let k = -1; k <= 1; k++) localMax = Math.max(localMax, H(i + k + j * w));
      if (localMax - H(i) < 0.001 || susSed[i] <= 0) continue; // don't build peaks
      const a = Kd * (susSed[i] - C), tint = susTint[i] / susSed[i];
      addSand(m, i, a, tint); susSed[i] -= a; susTint[i] -= a * tint;
    } else {
      const a = Math.min(Ks * (C - susSed[i]), sand[i]);
      if (a > 0) { susTint[i] += takeSand(m, i, a); susSed[i] += a; }
    }
  }
}

export const settings = { simSpeed: 4, paused: false };

// One simulation step. dt: fluid time step, dtReal: wall-clock seconds this step stands for.
export function step(m, dt, dtReal) {
  const { w, h, n, water, lava, mist, stone, sand, foam, lavaFoam, vx, vy, wet } = m;

  // Foam spawner particles ride the water and leave foam behind.
  for (let s = m.spawners.length - 1; s >= 0; s--) {
    const p = m.spawners[s], i = (p.x | 0) + (p.y | 0) * w, dep = Math.max(water.d[i], 0.5);
    p.x += vx[i] / dep * dt * 0.5; p.y += vy[i] / dep * dt * 0.5;
    const a = Math.min(p.amount, 40 * dtReal);
    p.amount -= a; foam[i] += a;
    if (p.amount <= 0 || p.x < B || p.y < B || p.x >= w - B || p.y >= h - B || water.d[i] < 0.01) m.spawners.splice(s, 1);
  }

  for (let y = 1; y < h - 1; y++) for (let x = 1, i = 1 + y * w; x < w - 1; x++, i++) {
    const wd = water.d[i], { R, D, L, U } = water;
    // original foam rule: foam where much more water flows in than out (water piling up, waves breaking)
    const inflow = R[i - 1] + D[i - w] + L[i + 1] + U[i + w] - (R[i] + D[i] + L[i] + U[i]);
    if (inflow > 10) {
      const velDiff = vx[i] * 2 - vx[i - 1] - vx[i + 1] + vy[i] * 2 - vy[i - w] - vy[i + w];
      foam[i] += velDiff * 0.1 * dtReal;
      if (velDiff > 20 && m.spawners.length < 300 && Math.random() < 0.01) m.spawners.push({ x: x + 0.5, y: y + 0.5, amount: 2 });
    }
    foam[i] = Math.max(0, Math.min(foam[i], 1000));
    foam[i] -= Math.min(foam[i], 1 * dtReal);

    const ld = lava.d[i];
    if (ld > 0) {
      let c = Math.min(ld, Math.min(Math.max(1 / ld, 0.25), 0.5) * dtReal);
      lava.d[i] -= c; stone[i] += c * 0.5 + sand[i] * 0.75; sand[i] = 0; m.sandTint[i] = 0;
      if (Math.random() < 1e-4) lavaFoam[i] += 500 * dtReal;
      lavaFoam[i] = Math.min(lavaFoam[i], 1000);
      lavaFoam[i] -= Math.min(lavaFoam[i], 0.01 * dtReal);
      if (wd > 0) { // lava meets water: rock + steam
        c = Math.min(lava.d[i], wd, 2 * dtReal);
        lava.d[i] -= c; stone[i] += c; water.d[i] -= c; mist.d[i] += c * 4;
      }
    } else lavaFoam[i] = 0;
    mist.d[i] -= Math.min(mist.d[i], 0.25 * dtReal);
  }

  const height = m.height;
  for (let i = 0; i < n; i++) height[i] = stone[i] + sand[i];
  // Skip fluids that are absent (cheap version of the "only update what is present" todo).
  if (lava.total > 0 || anyPositive(lava.d)) simFluid(m, lava, height, 9.81, 20, 1, dt, [lavaFoam]);
  for (let i = 0; i < n; i++) height[i] += lava.d[i];
  simFluid(m, water, height, 9.81, 0, 0.98, dt, [m.susSed, m.susTint, foam]);
  for (let i = 0; i < n; i++) height[i] += water.d[i];
  if (mist.total > 0 || anyPositive(mist.d)) { simFluid(m, mist, height, 9.81, 1, 0.2, dt); diffuse(m, mist.d, 0.8); }
  for (let i = 0; i < n; i++) height[i] += mist.d[i];

  velocity(m, water, vx, vy, 1);
  velocity(m, lava, m.lvx, m.lvy, 1 / 32);
  relax(m, dt);
  erodeAndDeposit(m);
}

// Mass-conserving smoothing (zero flux through the walls). Steam is born in scattered cells where lava meets
// water; without this the slow, viscous mist keeps those spots as tall spikes.
function diffuse(m, d, a) {
  const { w, h } = m, t = m.tmp; t.set(d);
  for (let y = B; y < h - B; y++) for (let x = B; x < w - B; x++) {
    const i = x + y * w, v = t[i];
    let s = 0;
    if (x > B) s += t[i - 1] - v; if (x < w - B - 1) s += t[i + 1] - v;
    if (y > B) s += t[i - w] - v; if (y < h - B - 1) s += t[i + w] - v;
    d[i] = v + a * 0.25 * s;
  }
}

function anyPositive(a) { for (let i = 0; i < a.length; i++) if (a[i] > 0) return true; return false; }

// ---------- droplet erosion (whole map or a brush area) ----------
const ER = 3, ED = 2 * ER + 1, eW = new Float32Array(ED * ED);
{ const s = 2 * (ER / 4) ** 2; for (let j = -ER; j <= ER; j++) for (let k = -ER; k <= ER; k++) eW[(j + ER) * ED + k + ER] = Math.exp(-(k * k + j * j) / s) / (Math.PI * s); }

export function erode(m, drops, spawn) {
  const { w, h, stone, sand } = m, H = i => stone[i] + sand[i];
  for (let it = 0; it < drops; it++) {
    let [x, y] = spawn ? spawn() : [Math.random() * w, Math.random() * h];
    let dx = 0, dy = 0, water = 10, speed = 1, sed = 0, tintM = 0, cap = 0, early = 0;
    for (let stepN = 0; stepN < 100; stepN++) {
      const ox = x | 0, oy = y | 0, o = ox + oy * w;
      if (ox < 2 || oy < 2 || ox >= w - 2 || oy >= h - 2) break;
      if (cap < 0.1 && sed < 0.1) { if (++early > 1) break; } else early = 0;
      dx = dx * 0.5 - (H(o + 1) - H(o - 1)) * 0.5;
      dy = dy * 0.5 - (H(o + w) - H(o - w)) * 0.5;
      const len = Math.hypot(dx, dy); if (len) { dx /= len; dy /= len; }
      x += dx; y += dy;
      const nx = x | 0, ny = y | 0;
      if (!(nx > 1 && ny > 1 && nx < w - 2 && ny < h - 2)) { if (sed > 0) addSand(m, o, sed, tintM / sed); sed = 0; break; }
      const hd = H(nx + ny * w) - H(o);
      cap = Math.min(Math.max(-hd, 0), 1) * speed * water * 2;
      if (!(sed > cap || hd > 0)) {
        const a = Math.min((cap - sed) * 0.01, -hd);
        for (let j = -ER; j <= ER; j++) for (let k = -ER; k <= ER; k++) {
          const X = ox + k, Y = oy + j; if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
          const i = X + Y * w, ta = a * eW[(j + ER) * ED + k + ER];
          const fromSand = Math.min(sand[i], ta);
          tintM += takeSand(m, i, fromSand) + (ta - fromSand); // eroded rock gives dark (tint 1) sediment
          stone[i] -= ta - fromSand; sed += ta;
        }
      } else {
        let a = hd > 0 ? Math.min(hd, sed) : 0;
        a += (sed - a - cap) * 0.1 > 0 ? (sed - a - cap) * 0.1 : 0;
        if (a > 0 && sed > 0) { const t = tintM / sed; addSand(m, o, a, t); sed -= a; tintM -= a * t; }
      }
      speed = Math.sqrt(speed * speed + Math.abs(hd) * 9.81);
      water *= 0.97;
    }
    const i = (x | 0) + (y | 0) * w;
    if (sed > 0 && x > 1 && y > 1 && x < w - 2 && y < h - 2) addSand(m, i, sed, tintM / sed);
  }
}
