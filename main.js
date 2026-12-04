import { createMap, generateTerrain, generateSteps, step, erode, gen, settings, B, turbulence, addSand, updateHeight } from './sim.js';

const $ = id => document.getElementById(id);
const canvas = $('canvas'), ctx = canvas.getContext('2d');
let W = 0, H = 0, img, buf, pick; // render size, ImageData, Uint32 view, picked cell per pixel

// ---------- palette ----------
const C = {
  // original palette (original/src/globals.c); sandDark is new: colour of sediment eroded from rock
  white: [255, 255, 255], black: [0, 0, 0], stone: [96, 84, 78], waterDark: [64, 96, 99], water: [76, 138, 133],
  foam: [210, 210, 210], mist: [207, 209, 212], sand: [186, 165, 136], sandDark: [110, 96, 86], lava: [254, 62, 10], lavaBright: [254, 162, 3],
  tool: { stone: [255, 255, 255], sand: [255, 255, 0], water: [0, 0, 255], lava: [255, 165, 0], mist: [207, 209, 212], foam: [0, 255, 0], wind: [255, 0, 0], erode: [0, 0, 0] },
};

// ---------- state ----------
let m;
const cam = { x: 0, y: 0, rot: 0, zoom: 0.3 };
const cursor = { tool: 'water', radius: 15, amount: 10, sx: -1, sy: -1, cell: -1, wx: 0, wy: 0, pwx: 0, pwy: 0, paint: 0 };
let stoneCol, sedCol, colR, colG, colB, packed, glowSrc, glow, blurR, blurG, blurB, shadow;

// Map building runs a slice per frame (see frame()) so big maps don't freeze the page; progress bar + cancel.
let job = null;
function* buildMap(size) {
  const nm = createMap(size), n = nm.n;
  nm.stoneCol = new Float32Array(n * 3); nm.sedCol = new Float32Array(n * 3);
  for (let y = 0; y < size; y++) {
    for (let x = 0; x < size; x++) {
      const r = turbulence(x / size, y / size, 20, 0.5, 4), v = (0.5 + r / 2) * 50 - 50, i = (x + y * size) * 3;
      nm.stoneCol[i] = C.stone[0] + v; nm.stoneCol[i + 1] = C.stone[1] + v; nm.stoneCol[i + 2] = C.stone[2] + v;
      nm.sedCol[i] = C.sand[0] - 4 + Math.floor(Math.random() * 8); nm.sedCol[i + 1] = C.sand[1]; nm.sedCol[i + 2] = C.sand[2] - 4 + Math.floor(Math.random() * 8);
    }
    yield 0.3 * y / size;
  }
  for (const p of generateSteps(nm)) yield 0.3 + 0.7 * p;
  return nm;
}
function useMap(nm) {
  const resized = !m || m.w !== nm.w;
  m = nm; ({ stoneCol, sedCol } = nm);
  if (resized) { [colR, colG, colB, blurR, blurG, blurB, shadow, glowSrc, glow] = Array.from({ length: 9 }, () => new Float32Array(nm.n)); packed = new Uint32Array(nm.n); }
  resetDroplets();
  if (resized) fitCamera();
}
function newMap(size) {
  job = { it: buildMap(size) };
  $('genBox').hidden = false; $('genBar').value = 0;
}
function cancelMap() { job = null; $('genBox').hidden = true; $('size').value = m.w; }
function runJob() {
  const t = performance.now();
  while (performance.now() - t < 12) { // small slices keep the page responsive on phones
    const r = job.it.next();
    if (r.done) { useMap(r.value); job = null; $('genBox').hidden = true; return; }
    $('genBar').value = r.value; $('genPct').textContent = Math.floor(r.value * 100) + '%';
  }
}

// ---------- camera (same projection as the C version) ----------
const S2 = Math.SQRT2, S6 = Math.sqrt(6);
function w2s(x, y) {
  const c = Math.cos(cam.rot), s = Math.sin(cam.rot), zx = x / cam.zoom, zy = y / cam.zoom;
  const tx = c * zx + s * zy - cam.x, ty = -s * zx + c * zy - cam.y;
  return [(tx - ty) / S2, (tx + ty) / S6];
}
function s2w(sx, sy) {
  const c = Math.cos(cam.rot), s = Math.sin(cam.rot);
  const tx = (S2 * sx + S6 * sy) / 2 + cam.x, ty = (S6 * sy - S2 * sx) / 2 + cam.y;
  return [(c * tx - s * ty) * cam.zoom, (s * tx + c * ty) * cam.zoom];
}
function pan(dx, dy) { cam.x -= (S2 * dx + S6 * dy) / 2; cam.y -= (S6 * dy - S2 * dx) / 2; }
function keepPoint(sx, sy, change) { const p = s2w(sx, sy); change(); const q = w2s(p[0], p[1]); pan(sx - q[0], sy - q[1]); }
const zoomLimits = () => [m.w / (W * 4), m.w * 3 / W];
function zoomAt(sx, sy, f) { keepPoint(sx, sy, () => { const [a, b] = zoomLimits(); cam.zoom = Math.min(Math.max(cam.zoom * f, a), b); }); }
function rotAt(sx, sy, a) { keepPoint(sx, sy, () => { cam.rot = ((cam.rot + a) % (2 * Math.PI) + 2 * Math.PI) % (2 * Math.PI); }); }
function fitCamera() {
  if (!W || !m) return;
  cam.rot = 0;
  // like the original: the map fills the shorter side of the screen, centred slightly low
  cam.zoom = m.w / Math.min(W, H * 1.15);
  const [x, y] = w2s(m.w / 2, m.h / 2);
  pan(W / 2 - x, H / 2 + H * 0.06 - y);
}

// ---------- canvas size ----------
function resize() {
  const r = canvas.getBoundingClientRect(), dpr = window.devicePixelRatio || 1;
  const scale = Math.min(dpr, Math.sqrt(1600000 / Math.max(1, r.width * r.height))); // cap pixel count for speed
  const nw = Math.max(1, Math.round(r.width * scale)), nh = Math.max(1, Math.round(r.height * scale));
  if (nw === W && nh === H) return;
  const first = !W, cx = W / 2, cy = H / 2, f = W ? nw / W : 1;
  W = canvas.width = nw; H = canvas.height = nh;
  img = ctx.createImageData(W, H); buf = new Uint32Array(img.data.buffer); pick = new Int32Array(W * H);
  if (first) fitCamera();
  else { const p = s2w(cx, cy); cam.zoom /= f; const q = w2s(p[0], p[1]); pan(W / 2 - q[0], H / 2 - q[1]); }
}
new ResizeObserver(resize).observe(canvas);

// ---------- colour map (same steps and colours as generateColorMap in original/src/application.c) ----------
const pack = (r, g, b) => (255 << 24 | Math.max(0, Math.min(255, b)) << 16 | Math.max(0, Math.min(255, g)) << 8 | Math.max(0, Math.min(255, r))) >>> 0;
const BG_TOP = [25, 47, 56], BG_BOT = [222, 245, 254]; // original background gradient
let lastBlur = 0, lastGlow = 0, glowOn = false;
const fxOn = () => $('fx').checked;
$('fx').onchange = () => document.body.classList.toggle('fx', fxOn()); document.body.classList.toggle('fx', fxOn()); // enhanced graphics: lava glow, ambient occlusion, haze
const LIGHT = 1.18; // overall exposure: the original's palette looked too dark on phone screens

function shadowMap() {
  const { w, h, height } = m, sunA = sun.angle;
  const sx = Math.cos(sunA);
  const sy = sunA < Math.PI / 2 ? Math.tan(sunA) : sunA < 1.5 * Math.PI ? 1 / Math.tan(sunA - Math.PI / 2) : Math.tan(sunA);
  const f = 0.8 + Math.min(Math.max(sy / (2 * Math.PI), -0.4), 0.2), base = 0.8 * f + Math.min(1, 0.2 * f);
  shadow.fill(base);
  for (let dg = 1; dg <= w + h - 1; dg++) {
    const items = -Math.abs(dg - w) + w;
    let peak = 1;
    const st = sx >= 0 ? 0 : items - 1, en = sx >= 0 ? items - 1 : 0, inc = sx >= 0 ? 1 : -1;
    for (let it = st; it !== en; it += inc) {
      const y = it + (dg > w ? dg - w : 0), x = (dg > w ? w - 1 : dg - 1) - it;
      if (x <= 0 || y <= 0 || x >= w - 1 || y >= h - 1) continue;
      const i = x + y * w, hi = height[i];
      peak -= sy;
      if (peak > hi) shadow[i] -= (peak - hi > 2 ? 0.1 : 0.05 * (peak - hi)) * f;
      else peak = hi;
      shadow[i] += Math.min(Math.max((height[i - 1 + w] - height[i + 1 - w]) * (sx / (2 * Math.PI)), -0.3 * f), 0.2 * f); // > 0: slopes facing the sun get lit
    }
  }
}

function colorMap(now) {
  const { w, h, height, water, lava, mist, sand, sandTint, susSed, susTint, foam, lavaFoam } = m;
  const a = s2w(0, 0), b = s2w(0, H); let ux = a[0] - b[0], uy = a[1] - b[1]; const ul = Math.hypot(ux, uy); ux /= ul; uy /= ul;
  const glareAt = (i, x, y) => {
    if (x === 3 || y === 3 || x === w - 3 || y === h - 3 || x < 1 || y < 1 || x > w - 2 || y > h - 2) return 0;
    let gx = height[i + 1] - height[i - 1] + 1e-9, gy = height[i + w] - height[i - w] + 1e-9; const l = Math.hypot(gx, gy); gx /= l; gy /= l;
    return Math.min(((gx - ux) ** 2 + (gy - uy) ** 2) * 0.05, 1);
  };
  const tc = C.tool[cursor.tool], ta = 0.1 + 0.02 * cursor.amount, R4 = cursor.radius / 4;
  let hasMist = false;
  const fx = fxOn();
  if (fx && now - lastGlow > 100) { // lava light: blurred lava amount, refreshed 10x per second
    lastGlow = now; glowOn = false;
    for (let i = 0; i < m.n; i++) { const v = Math.min(lava.d[i], 4) / 4; glowSrc[i] = v; if (v) glowOn = true; }
    if (glowOn) blur(glowSrc, glow);
  }
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const i = x + y * w;
    // sediment colour: original sand (with per-cell noise), darkened by the tint of eroded rock it came from
    const t = sand[i] > 0 ? Math.min(sandTint[i] / sand[i], 1) : 0;
    const sr = sedCol[i * 3] + (C.sandDark[0] - sedCol[i * 3]) * t, sg = sedCol[i * 3 + 1] + (C.sandDark[1] - sedCol[i * 3 + 1]) * t, sb = sedCol[i * 3 + 2] + (C.sandDark[2] - sedCol[i * 3 + 2]) * t;
    const k = Math.min(sand[i] / 2, 1);
    let r = stoneCol[i * 3] + (sr - stoneCol[i * 3]) * k, g = stoneCol[i * 3 + 1] + (sg - stoneCol[i * 3 + 1]) * k, bl = stoneCol[i * 3 + 2] + (sb - stoneCol[i * 3 + 2]) * k;
    const mix = (c, f) => { r += (c[0] - r) * f; g += (c[1] - g) * f; bl += (c[2] - bl) * f; };
    const isLava = lava.d[i] > 0.01;
    if (isLava) {
      const ld = lava.d[i], q = Math.min(ld / 10, 1);
      r = C.lava[0] + (C.lavaBright[0] - C.lava[0]) * q; g = C.lava[1] + (C.lavaBright[1] - C.lava[1]) * q; bl = C.lava[2] + (C.lavaBright[2] - C.lava[2]) * q;
      mix(C.white, glareAt(i, x, y));
      if (lavaFoam[i] > 0) mix(C.stone, Math.min(lavaFoam[i] / 10, 1));
      const sc = Math.min(1 / ld, 1);
      r += (stoneCol[i * 3] - r) * sc; g += (stoneCol[i * 3 + 1] - g) * sc; bl += (stoneCol[i * 3 + 2] - bl) * sc;
    } else if (water.d[i] > 0.01) {
      const d = water.d[i];
      mix(C.water, Math.min(d * 0.1, 1));
      mix(C.waterDark, Math.min(d * 0.05, 1));
      if (susSed[i] > 0) {
        const st = Math.min(susTint[i] / susSed[i], 1), q = Math.min(susSed[i], 0.75);
        mix([C.sand[0] + (C.sandDark[0] - C.sand[0]) * st, C.sand[1] + (C.sandDark[1] - C.sand[1]) * st, C.sand[2] + (C.sandDark[2] - C.sand[2]) * st], q);
      }
      mix(C.white, glareAt(i, x, y));
    }
    if (foam[i] > 0) mix(C.foam, Math.min(foam[i] / 10, 1));
    if (cursor.cell >= 0 && x > 2 && y > 2 && x < w - 2 && y < h - 2) { // brush marker
      const dx = x + 0.5 - cursor.wx, dy = y + 0.5 - cursor.wy;
      if (dx * dx + dy * dy <= R4 * R4) mix(tc, ta);
    }
    colR[i] = r; colG[i] = g; colB[i] = bl;
    if (mist.d[i] > 0) hasMist = true;
    const s = isLava ? 1 : shadow[i];
    let f = s * LIGHT;
    if (fx) {
      if (!isLava && x > 1 && y > 1 && x < w - 2 && y < h - 2) { // ambient occlusion: cells below their surroundings get less light
        const ao = (height[i - 2] + height[i + 2] + height[i - 2 * w] + height[i + 2 * w]) / 4 - height[i];
        if (ao > 0) f *= 1 - Math.min(ao * 0.04, 0.3);
      }
      r *= f; g *= f; bl *= f;
      if (glowOn && !isLava) { const q = Math.min(glow[i] * 2.5, 1); r += 190 * q; g += 70 * q; bl += 15 * q; }
      packed[i] = pack(r, g, bl);
    } else packed[i] = pack(r * f, g * f, bl * f);
  }
  if (!hasMist) return;
  if (now - lastBlur > 100) { lastBlur = now; blur(colR, blurR); blur(colG, blurG); blur(colB, blurB); }
  // Mist, as getTileColorMist in the original: march a ray away from the viewer from the mist surface; it counts
  // the mist it passes and stops once it has sunk through this cell's mist, showing what is there (blurred by depth).
  const k = 1 / (S2 * cam.zoom);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const i = x + y * w; if (mist.d[i] <= 0) continue;
    const ground = height[i] - mist.d[i]; let md = 0, r = 255, g = 0, bl = 0;
    for (let d = 0; d < 300; d += 0.99) {
      const X = (x + ux * d) | 0, Y = (y + uy * d) | 0, ray = height[i] - d * 0.79;
      if (X < 0 || Y < 0 || X >= w || Y >= h) { // left the map: background behind it
        const q = Math.min(Math.max((w2s(X, Y)[1] - ray * k) / H, 0), 1);
        r = BG_TOP[0] + (BG_BOT[0] - BG_TOP[0]) * q; g = BG_TOP[1] + (BG_BOT[1] - BG_TOP[1]) * q; bl = BG_TOP[2] + (BG_BOT[2] - BG_TOP[2]) * q; break;
      }
      const j = X + Y * w;
      if (ground + mist.d[j] > ray) md += 0.99;
      if (ground > ray) {
        const q = Math.min(Math.max(md / 20, 0.1), 1);
        r = colR[j] + (blurR[j] - colR[j]) * q; g = colG[j] + (blurG[j] - colG[j]) * q; bl = colB[j] + (blurB[j] - colB[j]) * q; break;
      }
    }
    const q = Math.min(Math.max(md / 50, 0.1), 1);
    r += (C.mist[0] - r) * q; g += (C.mist[1] - g) * q; bl += (C.mist[2] - bl) * q;
    const s = lava.d[i] > 0.01 ? 1 : shadow[i];
    packed[i] = pack(r * s * LIGHT, g * s * LIGHT, bl * s * LIGHT);
  }
}

// Gaussian blur, radius 20 / sigma 6.7 like the original shader, as 3 box passes per axis, then brightened 5%.
function blur(src, dst) {
  const { w, h } = m, t = m.tmp2;
  dst.set(src);
  const box = (a, out, len, count, stride, step) => {
    const R = 6; // 3 boxes of width 13 ≈ gaussian sigma 6.5
    for (let c = 0; c < count; c++) {
      const o = c * stride; let s = 0;
      for (let x = -R; x <= R; x++) s += a[o + Math.min(Math.max(x, 0), len - 1) * step];
      for (let x = 0; x < len; x++) { out[o + x * step] = s / (2 * R + 1); s += a[o + Math.min(x + R + 1, len - 1) * step] - a[o + Math.max(x - R, 0) * step]; }
    }
  };
  for (let p = 0; p < 3; p++) { box(dst, t, w, h, w, 1); box(t, dst, h, w, 1, w); }
  for (let i = 0; i < dst.length; i++) dst[i] *= 1.05;
}

// ---------- isometric height-field renderer ----------
// For each screen column, walk the ground plane from the front of the screen to the back and draw the terrain
// lifted by its height, painting only what is above everything drawn so far (one colour per cell, like the original).
function render(now) {
  buf.fill(0); pick.fill(-1);
  const { w, h, height } = m;
  let maxH = 0; for (let i = 0; i < m.n; i++) if (height[i] > maxH) maxH = height[i];
  const k = 1 / (S2 * cam.zoom), extra = Math.ceil(maxH * k) + 2, sy0 = H + extra;
  const o = s2w(0, sy0), e = s2w(0, sy0 - 1), dx = e[0] - o[0], dy = e[1] - o[1], col = s2w(1, sy0), cx = col[0] - o[0], cy = col[1] - o[1];
  const haze = fxOn(), gridOn = cam.zoom < 0.3, gf = 1 - 1 / (cam.zoom * 255); // original darkens the first pixel of each tile when zoomed in
  for (let sx = 0; sx < W; sx++) {
    const px = o[0] + cx * sx, py = o[1] + cy * sx;
    let t0 = 0, t1 = sy0;
    for (const [p, d, hi] of [[px, dx, w], [py, dy, h]]) {
      if (Math.abs(d) < 1e-12) { if (p < 0 || p >= hi) { t0 = 1; t1 = 0; } continue; }
      let a = (0 - p) / d, b = (hi - 1e-4 - p) / d; if (a > b) [a, b] = [b, a];
      t0 = Math.max(t0, a); t1 = Math.min(t1, b);
    }
    if (t0 > t1) continue;
    let ybuf = Math.min(H, Math.ceil(sy0 - t0)), prev = -1;
    for (let t = Math.ceil(t0); t <= t1; t++) {
      const i = ((px + dx * t) | 0) + ((py + dy * t) | 0) * w;
      let ys = (sy0 - t - height[i] * k) | 0;
      if (ys < ybuf) {
        if (ys < 0) ys = 0;
        let c = packed[i];
        if (gridOn && i !== prev) { const v = c; c = pack((v & 255) * gf, (v >> 8 & 255) * gf, (v >> 16 & 255) * gf); }
        if (haze) { // distant terrain fades a little toward the sky colour
          const a = 0.3 * (t / sy0) ** 2, q = ys / H, v = c;
          c = pack((v & 255) + (BG_TOP[0] + (BG_BOT[0] - BG_TOP[0]) * q - (v & 255)) * a, (v >> 8 & 255) + (BG_TOP[1] + (BG_BOT[1] - BG_TOP[1]) * q - (v >> 8 & 255)) * a, (v >> 16 & 255) + (BG_TOP[2] + (BG_BOT[2] - BG_TOP[2]) * q - (v >> 16 & 255)) * a);
        }
        let p = ys * W + sx;
        for (let Y = ys; Y < ybuf; Y++, p += W) { buf[p] = c; pick[p] = i; }
        ybuf = ys;
        if (ybuf <= 0) break;
      }
      prev = i;
    }
  }
  drawDroplets();
  ctx.putImageData(img, 0, 0);
}

// ---------- droplets ("bouncy balls" from the original), simulated in a worker on another core ----------
const dropWorker = new Worker('droplets.js');
let dropBusy = false, dropReset = true, hits = null, spare = null;
dropWorker.onmessage = ({ data }) => {
  dropBusy = false;
  if (data.W === W && data.H === H) { spare = hits; hits = new Uint8Array(data.hits); }
};
function resetDroplets() { dropReset = true; }
function updateDroplets(dt) {
  if (!$('balls').checked) { hits = null; return; }
  if (dropBusy || !W) return;
  const [ox, oy] = w2s(0, 0), [ax, ay] = w2s(1, 0), [bx, by] = w2s(0, 1);
  const out = spare && spare.length === W * H ? spare : new Uint8Array(W * H); spare = null;
  dropBusy = true;
  dropWorker.postMessage({ w: m.w, h: m.h, height: m.height.slice(), W, H, dt, reset: dropReset, hits: out.buffer,
    P: [ox, oy, ax - ox, ay - oy, bx - ox, by - oy, 1 / (S2 * cam.zoom)] }, [out.buffer]);
  dropReset = false;
}
function drawDroplets() {
  if (!hits || hits.length !== W * H) return;
  for (let p = 0; p < hits.length; p++) {
    const c = hits[p]; if (!c) continue;
    const a = Math.min(255, 50 * c) / 255, v = buf[p];
    if (!v) { buf[p] = (Math.round(a * 255) << 24 | 0xffffff) >>> 0; continue; } // over the background
    const r = v & 255, g = v >> 8 & 255, b = v >> 16 & 255;
    buf[p] = pack(r + (255 - r) * a, g + (255 - g) * a, b + (255 - b) * a);
  }
}

// ---------- tools ----------
function applyTool(dt) {
  if (!cursor.paint || cursor.cell < 0) return;
  const { w, h } = m, add = cursor.paint, R = cursor.radius, s = 2 * (R / 4) ** 2;
  const base = R * R * cursor.amount / (Math.PI * s) * dt, fluidTool = ['water', 'lava', 'mist'].includes(cursor.tool);
  const vx = (cursor.wx - cursor.pwx) / Math.max(dt, 1e-3), vy = (cursor.wy - cursor.pwy) / Math.max(dt, 1e-3);
  if (cursor.tool === 'erode') { // erosion brush: droplets start inside the brush
    erode(m, Math.round(cursor.amount * 4), () => { const a = Math.random() * 2 * Math.PI, r = Math.sqrt(Math.random()) * R; return [cursor.wx + Math.cos(a) * r, cursor.wy + Math.sin(a) * r]; });
    return;
  }
  for (let y = Math.floor(cursor.wy - R); y <= cursor.wy + R; y++) for (let x = Math.floor(cursor.wx - R); x <= cursor.wx + R; x++) {
    if (x < B || y < B || x >= w - B || y >= h - B) continue;
    const r2 = (x - cursor.wx) ** 2 + (y - cursor.wy) ** 2;
    if (r2 > R * R || (fluidTool && r2 > R * R / 16)) continue;
    const i = x + y * w, a = add * base * Math.exp(-r2 / s);
    switch (cursor.tool) {
      case 'water': m.water.d[i] = Math.max(m.water.d[i] + a, 0); break;
      case 'lava': m.lava.d[i] = Math.max(m.lava.d[i] + a, 0); break;
      case 'mist': m.mist.d[i] = Math.max(m.mist.d[i] + a, 0); break;
      case 'stone': m.stone[i] = Math.max(m.stone[i] + a, 0); break;
      case 'sand': if (a > 0) addSand(m, i, a, 0.1); else { const s0 = m.sand[i]; m.sand[i] = Math.max(s0 + a, 0); m.sandTint[i] *= s0 ? m.sand[i] / s0 : 0; } break;
      case 'foam': { const f = m.lava.d[i] > 0.01 ? m.lavaFoam : m.foam; f[i] = Math.max(f[i] + a, 0); break; }
      case 'wind': { // push mist (and a little water) the way the pointer moves
        const g = Math.exp(-r2 / s) * cursor.amount * 0.02 * add;
        for (const [f, k] of [[m.mist, 1], [m.water, 0.15]]) {
          f.R[i] = Math.max(0, f.R[i] + g * k * vx); f.L[i] = Math.max(0, f.L[i] - g * k * vx);
          f.D[i] = Math.max(0, f.D[i] + g * k * vy); f.U[i] = Math.max(0, f.U[i] - g * k * vy);
        }
        break;
      }
    }
  }
  updateHeight(m);
}

// ---------- input ----------
const pointers = new Map();
let mode = 'add', moveMode = false, gesture = null, drag = null;
const toCanvas = e => { const r = canvas.getBoundingClientRect(); return [(e.clientX - r.left) * W / r.width, (e.clientY - r.top) * H / r.height]; };

canvas.addEventListener('contextmenu', e => e.preventDefault());
canvas.addEventListener('pointerdown', e => {
  canvas.setPointerCapture(e.pointerId);
  const p = toCanvas(e); pointers.set(e.pointerId, p);
  cursor.sx = p[0]; cursor.sy = p[1];
  if (pointers.size === 2) { cursor.paint = 0; drag = null; gesture = twoFinger(); return; }
  if (pointers.size > 2) return;
  if (e.pointerType === 'mouse' && e.button === 1) { drag = e.shiftKey ? 'rotate' : 'pan'; e.preventDefault(); }
  else if (moveMode || (e.pointerType === 'mouse' && e.button === 0 && e.altKey)) drag = 'pan';
  else { const inv = e.button === 2 ? -1 : 1; cursor.paint = (mode === 'add' ? 1 : -1) * inv; updateCursorCell(); cursor.pwx = cursor.wx; cursor.pwy = cursor.wy; }
});
canvas.addEventListener('pointermove', e => {
  const p = toCanvas(e), old = pointers.get(e.pointerId);
  cursor.sx = p[0]; cursor.sy = p[1];
  if (!old) return;
  pointers.set(e.pointerId, p);
  if (gesture && pointers.size >= 2) {
    const g = twoFinger();
    pan(g.cx - gesture.cx, g.cy - gesture.cy);
    zoomAt(g.cx, g.cy, gesture.dist / g.dist);
    rotAt(g.cx, g.cy, gesture.ang - g.ang);
    gesture = g;
  } else if (drag === 'pan') pan(p[0] - old[0], p[1] - old[1]);
  else if (drag === 'rotate') { rotAt(W / 2, H / 2, (p[0] - old[0]) * 0.01); zoomAt(W / 2, H / 2, Math.exp((p[1] - old[1]) * 0.005)); }
});
const up = e => {
  pointers.delete(e.pointerId);
  if (pointers.size < 2) gesture = null;
  if (pointers.size === 0) { cursor.paint = 0; drag = null; if (e.pointerType !== 'mouse') cursor.sx = -1; }
};
canvas.addEventListener('pointerup', up);
canvas.addEventListener('pointercancel', up);
canvas.addEventListener('pointerleave', e => { if (e.pointerType === 'mouse' && !pointers.size) cursor.sx = -1; });
function twoFinger() {
  const [a, b] = [...pointers.values()];
  return { cx: (a[0] + b[0]) / 2, cy: (a[1] + b[1]) / 2, dist: Math.max(Math.hypot(a[0] - b[0], a[1] - b[1]), 1), ang: Math.atan2(b[1] - a[1], b[0] - a[0]) };
}
canvas.addEventListener('wheel', e => {
  e.preventDefault();
  const p = toCanvas(e), d = e.deltaMode ? e.deltaY * 30 : e.deltaY;
  if (e.shiftKey) setSlider('radius', cursor.radius - Math.sign(d) * 2);
  else zoomAt(p[0], p[1], Math.exp(d * 0.0015));
}, { passive: false });

function updateCursorCell() {
  const { sx, sy } = cursor;
  cursor.cell = sx >= 0 && sy >= 0 && sx < W && sy < H ? pick[(sy | 0) * W + (sx | 0)] : -1;
  if (cursor.cell >= 0) { cursor.wx = cursor.cell % m.w + 0.5; cursor.wy = Math.floor(cursor.cell / m.w) + 0.5; }
}

const keys = new Set();
const TOOLS = ['stone', 'sand', 'water', 'lava', 'mist', 'foam', 'wind', 'erode'];
addEventListener('keydown', e => {
  if (e.target.tagName === 'INPUT' && e.target.type !== 'radio' && e.target.type !== 'checkbox') return;
  keys.add(e.code);
  const n = +e.key; if (n >= 1 && n <= TOOLS.length) selectTool(TOOLS[n - 1]);
  if (e.code === 'KeyB') newMap(m.w);
  if (e.code === 'KeyI') erode(m, 2000);
  if (e.code === 'KeyX') setMode(mode === 'add' ? 'remove' : 'add');
  if (e.code === 'Space') { e.preventDefault(); setPaused(!settings.paused); }
});
addEventListener('keyup', e => keys.delete(e.code));
addEventListener('blur', () => keys.clear());
function keyboard(dt) {
  const k = c => keys.has(c);
  if (k('KeyA')) pan(300 * dt, 0); if (k('KeyD')) pan(-300 * dt, 0);
  if (k('KeyW')) pan(0, 450 * dt); if (k('KeyS')) pan(0, -450 * dt);
  if (k('KeyR')) zoomAt(W / 2, H / 2, Math.exp(-dt)); if (k('KeyF')) zoomAt(W / 2, H / 2, Math.exp(dt));
  if (k('KeyQ')) rotAt(W / 2, H / 2, -1.1 * dt); if (k('KeyE')) rotAt(W / 2, H / 2, 1.1 * dt);
  if (k('KeyM')) setSun(sun.angle + 0.45 * dt); if (k('KeyN')) setSun(sun.angle - 0.45 * dt);
}

// ---------- UI ----------
const sun = { angle: Math.PI / 6 };
function setSun(a) { sun.angle = ((a % (2 * Math.PI)) + 2 * Math.PI) % (2 * Math.PI); $('sun').value = sun.angle; }
function selectTool(t) { cursor.tool = t; document.querySelector(`input[name=tool][value=${t}]`).checked = true; }
function setMode(md) { mode = md; $('mode').textContent = md === 'add' ? '＋ Add' : '－ Remove'; $('mode').classList.toggle('remove', md === 'remove'); }
function setPaused(p) { settings.paused = p; $('pause').textContent = p ? '▶ Play' : '❚❚ Pause'; }
function setSlider(id, v) { const el = $(id); el.value = v; el.dispatchEvent(new Event('input')); }
function bindRange(id, fn) { const el = $(id), out = $(id + 'Out'); const f = () => { if (out) out.textContent = el.value; fn(+el.value); }; el.addEventListener('input', f); f(); }

document.querySelectorAll('input[name=tool]').forEach(el => el.addEventListener('change', () => cursor.tool = el.value));
$('mode').onclick = () => setMode(mode === 'add' ? 'remove' : 'add');
$('move').onclick = () => { moveMode = !moveMode; $('move').classList.toggle('on', moveMode); $('move').setAttribute('aria-pressed', moveMode); };
$('pause').onclick = () => setPaused(!settings.paused);
$('recenter').onclick = fitCamera;
$('generate').onclick = () => newMap(+$('size').value);
$('genCancel').onclick = cancelMap;
$('erodeAll').onclick = () => erode(m, 3000);
$('size').onchange = e => newMap(+e.target.value);
bindRange('radius', v => cursor.radius = v);
bindRange('amount', v => cursor.amount = v);
bindRange('speed', v => settings.simSpeed = v);
$('sun').addEventListener('input', e => sun.angle = +e.target.value);
const regen = () => { if ($('auto').checked) newMap(m.w); };
for (const [id, key] of [['detail', 'detail'], ['sandLevel', 'sand'], ['seaLevel', 'sea'], ['genX', 'x'], ['genY', 'y']]) bindRange(id, v => { gen[key] = v; m && regen(); });
$('panelToggle').onclick = () => { const open = document.body.classList.toggle('panel-open'); $('panelToggle').setAttribute('aria-expanded', open); };

// debug lines the original drew on screen
const debug = $('debug');
debug.onchange = () => { $('dbg').textContent = ''; };
function debugText() {
  const c = Math.max(cursor.cell, 0);
  $('dbg').textContent = `Mouse: ${cursor.sx | 0}, ${cursor.sy | 0} | ${cursor.wx.toFixed(1)}, ${cursor.wy.toFixed(1)}\n` +
    `Camera: ${cam.x.toFixed(3)}, ${cam.y.toFixed(3)} | rot: ${cam.rot.toFixed(3)} | zoom: ${cam.zoom.toFixed(3)}\n` +
    `Shadow: ${shadow[c].toFixed(3)}\nWet: ${m.wet[c].toFixed(2)}`;
}

// ---------- main loop ----------
resize();
{ const it = buildMap(+$('size').value); let r; while (!(r = it.next()).done); useMap(r.value); } // first map: build at once
const SIM_DT = 0.065;
let simAcc = 0, last = performance.now(), fpsT = 0, frames = 0;
function frame(now) {
  const dt = Math.min((now - last) / 1000, 0.1); last = now;
  keyboard(dt);
  updateCursorCell();
  applyTool(dt);
  cursor.pwx = cursor.wx; cursor.pwy = cursor.wy;
  if (!settings.paused) {
    // Fixed-size steps: a step size that changes from frame to frame makes the water ring into tall spikes.
    simAcc += dt * settings.simSpeed;
    let n = 0;
    while (simAcc >= SIM_DT && n < 2) { step(m, SIM_DT, SIM_DT / settings.simSpeed); simAcc -= SIM_DT; n++; }
    if (n === 2) simAcc = 0; // device too slow: drop time rather than fall further behind
    if ($('spring').checked) { // the original's spring that slowly fills the map with water
      const sc = m.w / 256, x0 = Math.round(100 * sc), y0 = m.h - Math.round(25 * sc), a = 0.5 * 30 * dt * sc * sc; // 0.5 per frame at the original's ~30 fps
      for (let y = y0; y < y0 + 5; y++) for (let x = x0; x < x0 + 5; x++) m.water.d[x + y * m.w] += a;
    }
  }
  if (job) runJob();
  updateDroplets(dt);
  shadowMap();
  colorMap(now);
  render(now);
  if (debug.checked) debugText();
  frames++;
  if (now - fpsT > 500) { $('fps').textContent = `${Math.round(frames * 1000 / (now - fpsT))} fps`; fpsT = now; frames = 0; }
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
