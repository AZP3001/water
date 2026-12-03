// Web Worker: the original's "bouncy balls" droplets. Bounce on the terrain, slide downhill, and are
// rasterised into a hit-count buffer that the main thread blends as white dust.
const DMAX = 8192 * 128;
const x = new Float32Array(DMAX), y = new Float32Array(DMAX), z = new Float32Array(DMAX);
const vx = new Float32Array(DMAX), vy = new Float32Array(DMAX), vz = new Float32Array(DMAX);
let mw = 0, mh = 0;
function reset(w, h) {
  mw = w; mh = h;
  for (let i = 0; i < DMAX; i++) { x[i] = Math.random() * w; y[i] = Math.random() * h; z[i] = Math.random() * 100; vx[i] = vy[i] = vz[i] = 0; }
}
onmessage = ({ data: d }) => {
  const { w, h, height, W, H, dt, P } = d, hits = new Uint8Array(d.hits);
  if (d.reset || w !== mw || h !== mh) reset(w, h);
  hits.fill(0);
  // same on-screen density as the original (1M droplets on 800x800)
  const n = Math.min(DMAX, Math.max(100000, Math.round(W * H * 1.6))), dmp = Math.pow(0.999, dt * 60);
  const [ox, oy, ax, ay, bx, by, k] = P;
  for (let i = 0; i < n; i++) {
    let X = x[i], Y = y[i], Z = z[i], VX = vx[i], VY = vy[i], VZ = vz[i] - 9.81 * dt;
    X += VX * dt; Y += VY * dt; Z += VZ * dt;
    if (X < 0) { X = 0; VX = -VX; } else if (X >= w) { X = w - 0.001; VX = -VX; }
    if (Y < 0) { Y = 0; VY = -VY; } else if (Y >= h) { Y = h - 0.001; VY = -VY; }
    const ix = Math.min(Math.max(X | 0, 1), w - 2), iy = Math.min(Math.max(Y | 0, 1), h - 2), j = ix + iy * w;
    if (Z < height[j]) {
      Z = height[j]; VZ = -VZ * 0.5;
      VX += (height[j - 1] - height[j + 1]) * 0.9;
      VY += (height[j - w] - height[j + w]) * 0.9;
    }
    x[i] = X; y[i] = Y; z[i] = Z; vx[i] = VX * dmp; vy[i] = VY * dmp; vz[i] = VZ * dmp;
    const sx = (ox + ax * X + bx * Y) | 0, sy = (oy + ay * X + by * Y - Z * k) | 0;
    if (sx >= 0 && sy >= 0 && sx < W && sy < H) { const p = sx + sy * W; if (hits[p] < 6) hits[p]++; }
  }
  postMessage({ hits: hits.buffer, W, H }, [hits.buffer]);
};
