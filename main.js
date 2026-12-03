import { createMap, generateTerrain, step, erode, gen, settings, B, turbulence, addSand, updateHeight } from './sim.js';

const $ = id => document.getElementById(id);
const canvas = $('canvas'), ctx = canvas.getContext('2d');
let W = 0, H = 0, img, buf, pick; // render size, ImageData, Uint32 view, picked cell per pixel

// ---------- palette ----------
const C = {
  white: [255, 255, 255], black: [0, 0, 0], stone: [104, 92, 86], waterDark: [38, 78, 92], water: [64, 136, 140],
  foam: [236, 240, 240], mist: [214, 218, 224], sand: [214, 190, 150], sandDark: [120, 100, 82], lava: [254, 62, 10], lavaBright: [255, 176, 40],
  tool: { stone: [255, 255, 255], sand: [255, 230, 0], water: [40, 90, 255], lava: [255, 140, 0], mist: [214, 218, 224], foam: [0, 255, 120], wind: [255, 40, 40], erode: [160, 60, 255] },
};

// ---------- state ----------
let m;
const cam = { x: 0, y: 0, rot: 0, zoom: 0.3 };
const cursor = { tool: 'water', radius: 15, amount: 10, sx: -1, sy: -1, cell: -1, wx: 0, wy: 0, pwx: 0, pwy: 0, paint: 0 };
let stoneCol, colR, colG, colB, packed, packedSide, blurR, blurG, blurB, shadow;

function newMap(size) {
  m = createMap(size);
  const n = m.n;
  stoneCol = new Float32Array(n * 3);
  [colR, colG, colB, blurR, blurG, blurB, shadow] = Array.from({ length: 7 }, () => new Float32Array(n));
  packed = new Uint32Array(n); packedSide = new Uint32Array(n);
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    const r = turbulence(x / size * 20, y / size * 20, 2, 0.5, 4), v = (0.5 + r / 2) * 50 - 50, i = (x + y * size) * 3;
    stoneCol[i] = C.stone[0] + v; stoneCol[i + 1] = C.stone[1] + v; stoneCol[i + 2] = C.stone[2] + v;
  }
  generateTerrain(m);
  fitCamera();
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
  if (!W) return;
  cam.rot = 0;
  // diamond is w*√2/zoom wide and about w*2/√6/zoom + height tall
  cam.zoom = Math.max(m.w * S2 / (W * 0.92), (m.w * 2 / S6 + gen.maxHeight * 0.5 / S2) / (H * 0.85));
  const [x, y] = w2s(m.w / 2, m.h / 2);
  pan(W / 2 - x, H / 2 + gen.maxHeight * 0.25 / S2 / cam.zoom - y);
}

// ---------- canvas size ----------
function resize() {
  const r = canvas.getBoundingClientRect(), dpr = window.devicePixelRatio || 1;
  const scale = Math.min(dpr, Math.sqrt(900000 / Math.max(1, r.width * r.height))); // cap pixel count for speed
  const nw = Math.max(1, Math.round(r.width * scale)), nh = Math.max(1, Math.round(r.height * scale));
  if (nw === W && nh === H) return;
  const first = !W, cx = W / 2, cy = H / 2, f = W ? nw / W : 1;
  W = canvas.width = nw; H = canvas.height = nh;
  img = ctx.createImageData(W, H); buf = new Uint32Array(img.data.buffer); pick = new Int32Array(W * H);
  if (first) fitCamera();
  else { const p = s2w(cx, cy); cam.zoom /= f; const q = w2s(p[0], p[1]); pan(W / 2 - q[0], H / 2 - q[1]); }
}
new ResizeObserver(resize).observe(canvas);

// ---------- colour map ----------
const pack = (r, g, b) => (255 << 24 | Math.max(0, Math.min(255, b)) << 16 | Math.max(0, Math.min(255, g)) << 8 | Math.max(0, Math.min(255, r))) >>> 0;
let lastBlur = 0, hasMist = false;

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
      shadow[i] += Math.min(Math.max((height[i - 1 + w] - height[i + 1 - w]) * (sx / (2 * Math.PI)), -0.3 * f), 0);
    }
  }
}

function colorMap(now) {
  const { w, h, n, height, water, lava, mist, sand, sandTint, susSed, susTint, foam, lavaFoam, wet } = m;
  const a = s2w(0, 0), b = s2w(0, H); let ux = a[0] - b[0], uy = a[1] - b[1]; const ul = Math.hypot(ux, uy); ux /= ul; uy /= ul;
  const glareAt = (i, x, y) => {
    if (x < 4 || y < 4 || x > w - 5 || y > h - 5) return 0;
    let gx = height[i + 1] - height[i - 1] + 1e-9, gy = height[i + w] - height[i - w] + 1e-9; const l = Math.hypot(gx, gy); gx /= l; gy /= l;
    return Math.min(((gx - ux) ** 2 + (gy - uy) ** 2) * 0.05, 1);
  };
  hasMist = false;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const i = x + y * w;
    // sand colour carries the tint of where the sediment came from
    const t = sand[i] > 0 ? Math.min(sandTint[i] / sand[i], 1) : 0;
    const sr = C.sand[0] + (C.sandDark[0] - C.sand[0]) * t, sg = C.sand[1] + (C.sandDark[1] - C.sand[1]) * t, sb = C.sand[2] + (C.sandDark[2] - C.sand[2]) * t;
    const k = Math.min(sand[i] / 2, 1);
    let r = stoneCol[i * 3] + (sr - stoneCol[i * 3]) * k, g = stoneCol[i * 3 + 1] + (sg - stoneCol[i * 3 + 1]) * k, bl = stoneCol[i * 3 + 2] + (sb - stoneCol[i * 3 + 2]) * k;
    let lit = true;
    const mix = (c, f) => { r += (c[0] - r) * f; g += (c[1] - g) * f; bl += (c[2] - bl) * f; };
    if (lava.d[i] > 0.01) {
      const ld = lava.d[i], q = Math.min(ld / 10, 1);
      r = C.lava[0] + (C.lavaBright[0] - C.lava[0]) * q; g = C.lava[1] + (C.lavaBright[1] - C.lava[1]) * q; bl = C.lava[2] + (C.lavaBright[2] - C.lava[2]) * q;
      mix(C.white, glareAt(i, x, y));
      if (lavaFoam[i] > 0) mix(C.stone, Math.min(lavaFoam[i] / 10, 1));
      const sc = Math.min(1 / ld, 1);
      r += (stoneCol[i * 3] - r) * sc; g += (stoneCol[i * 3 + 1] - g) * sc; bl += (stoneCol[i * 3 + 2] - bl) * sc;
      lit = false;
    } else if (water.d[i] > 0.01) {
      const d = water.d[i];
      mix(C.water, Math.min(d * 0.15, 1));
      mix(C.waterDark, Math.min(d * 0.04, 1));
      if (susSed[i] > 0) {
        const st = Math.min(susTint[i] / susSed[i], 1), q = Math.min(susSed[i], 0.75);
        mix([C.sand[0] + (C.sandDark[0] - C.sand[0]) * st, C.sand[1] + (C.sandDark[1] - C.sand[1]) * st, C.sand[2] + (C.sandDark[2] - C.sand[2]) * st], q);
      }
      mix(C.white, glareAt(i, x, y));
    } else if (wet[i] > 0) mix(C.black, 0.25 * wet[i]);
    if (foam[i] > 0) mix(C.foam, Math.min(foam[i] / 10, 1));
    // brush preview
    if (cursor.cell >= 0) {
      const dx = x - cursor.wx, dy = y - cursor.wy, d2 = dx * dx + dy * dy, R = cursor.radius;
      if (d2 <= R * R) mix(C.tool[cursor.tool], (0.08 + 0.015 * cursor.amount) * Math.exp(-d2 / (R * R / 4)));
    }
    colR[i] = r; colG[i] = g; colB[i] = bl;
    if (mist.d[i] > 0.01) hasMist = true;
    if (lit) { const s = shadow[i]; r *= s; g *= s; bl *= s; }
    packed[i] = pack(r, g, bl); packedSide[i] = pack(r * 0.72, g * 0.72, bl * 0.72);
  }
  if (!hasMist) return;
  if (now - lastBlur > 100) { lastBlur = now; blur(colR, blurR); blur(colG, blurG); blur(colB, blurB); }
  // Mist: march a ray away from the viewer and blend what it sees through the mist (blurred).
  for (let y = B; y < h - B; y++) for (let x = B; x < w - B; x++) {
    const i = x + y * w; if (mist.d[i] <= 0.01) continue;
    const top = height[i]; let md = 0, r = C.mist[0], g = C.mist[1], bl = C.mist[2];
    for (let d = 0; d < 120; d++) {
      const X = (x + ux * d) | 0, Y = (y + uy * d) | 0;
      if (X < 0 || Y < 0 || X >= w || Y >= h) break;
      const j = X + Y * w, ray = top - d * 0.79;
      if (height[j] > ray) md++;
      if (height[j] - mist.d[j] > ray) {
        const q = Math.min(Math.max(md / 20, 0.1), 1);
        r = colR[j] + (blurR[j] - colR[j]) * q; g = colG[j] + (blurG[j] - colG[j]) * q; bl = colB[j] + (blurB[j] - colB[j]) * q; break;
      }
    }
    const q = Math.min(Math.max(md / 50, 0.1), 1);
    r += (C.mist[0] - r) * q; g += (C.mist[1] - g) * q; bl += (C.mist[2] - bl) * q;
    packed[i] = pack(r, g, bl); packedSide[i] = pack(r * 0.85, g * 0.85, bl * 0.85);
  }
}

function blur(src, dst) { // separable box blur, radius 10
  const { w, h } = m, R = 10, t = m.tmp2;
  for (let y = 0; y < h; y++) { let s = 0; const o = y * w; for (let x = -R; x <= R; x++) s += src[o + Math.min(Math.max(x, 0), w - 1)];
    for (let x = 0; x < w; x++) { t[o + x] = s / (2 * R + 1); s += src[o + Math.min(x + R + 1, w - 1)] - src[o + Math.max(x - R, 0)]; } }
  for (let x = 0; x < w; x++) { let s = 0; for (let y = -R; y <= R; y++) s += t[x + Math.min(Math.max(y, 0), h - 1) * w];
    for (let y = 0; y < h; y++) { dst[x + y * w] = s / (2 * R + 1); s += t[x + Math.min(y + R + 1, h - 1) * w] - t[x + Math.max(y - R, 0) * w]; } }
}

// ---------- isometric height-field renderer ----------
// For each screen column, walk the ground plane from the front of the screen to the back and draw
// each map cell lifted by its height, painting only what is above everything drawn so far.
function render() {
  buf.fill(0); pick.fill(-1);
  const { w, h, height } = m;
  let maxH = 0; for (let i = 0; i < m.n; i++) if (height[i] > maxH) maxH = height[i];
  const k = 1 / (S2 * cam.zoom), extra = Math.ceil(maxH * k) + 2, sy0 = H + extra;
  const o = s2w(0, sy0), e = s2w(0, sy0 - 1), dx = e[0] - o[0], dy = e[1] - o[1], col = s2w(1, sy0), cx = col[0] - o[0], cy = col[1] - o[1];
  for (let sx = 0; sx < W; sx++) {
    const px = o[0] + cx * sx, py = o[1] + cy * sx;
    // clip the ray px + t*d (t in [0, sy0]) to the map rectangle
    let t0 = 0, t1 = sy0;
    for (const [p, d, hi] of [[px, dx, w], [py, dy, h]]) {
      if (Math.abs(d) < 1e-12) { if (p < 0 || p >= hi) { t0 = 1; t1 = 0; } continue; }
      let a = (0 - p) / d, b = (hi - 1e-4 - p) / d; if (a > b) [a, b] = [b, a];
      t0 = Math.max(t0, a); t1 = Math.min(t1, b);
    }
    if (t0 > t1) continue;
    let ybuf = Math.min(H, Math.ceil(sy0 - t0)); // the map's ground level at its front edge
    for (let t = Math.ceil(t0); t <= t1; t++) {
      const i = ((px + dx * t) | 0) + ((py + dy * t) | 0) * w;
      let ys = (sy0 - t - height[i] * k) | 0;
      if (ys < ybuf) {
        if (ys < 0) ys = 0;
        let p = ys * W + sx; buf[p] = packed[i]; pick[p] = i;
        const side = packedSide[i];
        for (let Y = ys + 1; Y < ybuf; Y++) { p += W; buf[p] = side; pick[p] = i; }
        ybuf = ys;
        if (ybuf <= 0) break;
      }
    }
  }
  ctx.putImageData(img, 0, 0);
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
  if (e.code === 'KeyB') generateTerrain(m);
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
$('generate').onclick = () => generateTerrain(m);
$('erodeAll').onclick = () => erode(m, 3000);
$('size').onchange = e => newMap(+e.target.value);
bindRange('radius', v => cursor.radius = v);
bindRange('amount', v => cursor.amount = v);
bindRange('speed', v => settings.simSpeed = v);
$('sun').addEventListener('input', e => sun.angle = +e.target.value);
const regen = () => { if ($('auto').checked) generateTerrain(m); };
for (const [id, key] of [['detail', 'detail'], ['sandLevel', 'sand'], ['seaLevel', 'sea'], ['genX', 'x'], ['genY', 'y']]) bindRange(id, v => { gen[key] = v; m && regen(); });
$('panelToggle').onclick = () => { const open = document.body.classList.toggle('panel-open'); $('panelToggle').setAttribute('aria-expanded', open); };

// ---------- main loop ----------
newMap(+$('size').value);
resize(); fitCamera();
let last = performance.now(), acc = 0, fpsT = 0, frames = 0;
function frame(now) {
  const dt = Math.min((now - last) / 1000, 0.1); last = now;
  keyboard(dt);
  updateCursorCell();
  applyTool(dt);
  cursor.pwx = cursor.wx; cursor.pwy = cursor.wy;
  if (!settings.paused) {
    acc += dt * settings.simSpeed;
    let steps = 0;
    while (acc >= 0.13 && steps < 3) { step(m, 0.13, 0.013); acc -= 0.13; steps++; }
    if (steps === 3) acc = 0; // too slow to keep up: drop time instead of spiralling
  }
  shadowMap();
  colorMap(now);
  render();
  frames++;
  if (now - fpsT > 500) { $('fps').textContent = `${Math.round(frames * 1000 / (now - fpsT))} fps`; fpsT = now; frames = 0; }
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
