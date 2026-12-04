**▶ Play: <https://azp3001.github.io/water/>**

# water

A fluid simulation and terrain editing toy: water, sand, lava, mist and foam on a height map you can sculpt.
It is a plain-JavaScript rewrite of [thisismyusernameongithub/Sandbox](https://github.com/thisismyusernameongithub/Sandbox)
(C + Emscripten). It needs no WebAssembly, threads or special server headers, so it runs straight from GitHub Pages
on desktop and on phones. The original C source is kept in [`original/`](original/) for reference.

Every commit to `main` updates the site.

## Files

- `index.html` – page, layout and controls (responsive, touch friendly)
- `main.js` – camera, isometric renderer, colours, input and UI
- `droplets.js` – Web Worker for the original's bouncy-ball droplets (runs on its own core)
- `sim.js` – terrain generation and the simulation (no DOM, also runs in Node)
- `test.mjs` – self-check: `node test.mjs` checks water, foam and erosion keep their mass

Run locally with any static server, e.g. `python3 -m http.server`, then open <http://localhost:8000>.

## Controls

Touch: one finger paints, two fingers move, pinch zooms, twist rotates. **✋ Move** makes one finger move the camera.
**＋ Add / － Remove** switches between adding and removing.

Mouse: left drag adds, right drag removes, wheel zooms, Shift+wheel sets brush size, middle drag (or Alt+left drag) moves,
Shift+middle drag rotates. Keys: WASD move, Q/E rotate, R/F zoom, 1–8 tools, X add/remove, M/N sun, B new map,
I erode whole map, Space pause.

## Todo list from the original, and what happened

- [x] Move background to separate layer – the sky is a CSS gradient behind the canvas.
- [x] Remove esc quitting the game.
- [x] Water velocity super high along some edge / velocity bug at the map edge – the map edge is now a wall (no flow through it) instead of moving water back from the border cells.
- [x] Make exported zip file smaller – no WASM: the whole site is a few tens of KB.
- [x] Remove updating window name to fps – fps shows in a corner.
- [x] White foam – the original's foam rule (where water piles up), plus foam spawner particles where it is strongest.
- [x] Add water to terrain generation – **Water level** slider fills low ground.
- [x] Erosion brush – **⛏ Erode** tool runs droplet erosion inside the brush.
- [x] Wind brush follows mouse direction and speed – drag with **🌬 Wind** to push mist (and a little water).
- [x] Map buffers allocated, map resizable, camera centred for any size – **Map size** 128–512, **⌖ Recenter**.
- [x] Particles that spawn foam – foam spawner particles ride the current and leave foam trails.
- [x] All camera controls on the mouse – wheel zoom, middle drag move, Shift+middle drag rotate.
- [x] Touch support – paint, pan, pinch zoom and twist rotate.
- [x] Foam and sand transport not mass-conserving – sediment and foam now move with the water's own flows, so their totals are exact (checked in `test.mjs`).
- [x] Nicer colours.
- [x] Nicer HTML – full-screen canvas, floating toolbar and settings panel that work on phones.
- [x] Sediment colour transported with the sediment – sand has a tint; rock eroded by droplets gives dark sediment that the water carries and deposits elsewhere.
- [~] Chunked updates – lava and mist simulation is skipped while none exists; real chunking was not needed for speed.

All graphics effects of the original are kept and use its colours: shadows, water and lava glare, foam, mist ray-marching
with a 20px Gaussian blur and the background showing through, tile-edge darkening when zoomed in, the debug text
(**Debug info**) and the million "bouncy balls" droplets (**Bouncy balls**, off by default because they cover the map).
Each cell is drawn with its own colour like the original (fine detail), and the canvas renders at the screen's real
resolution so it is not blurry or pixelated. Foam and mist follow the original's rules exactly.
**Enhanced graphics** (on by default) adds lava glow on nearby ground and water, ambient occlusion in valleys,
distance haze and a soft vignette. The simulation uses a fixed step size, which fixes the water turning into
spikes when the frame rate changes, and mist is gently smoothed so steam doesn't form spikes. The original's water spring is back (**Spring** in settings), the
simulation runs one step per frame like the original, and new maps build a slice per frame with a progress bar and **Cancel**. Not ported: the unfinished GPU code paths.
