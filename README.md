**▶ Play: <https://azp3001.github.io/water/>**

# Sandbox

A fluid simulation and terrain toy that runs in the browser. Pour water, lava, sand, stone and mist onto a landscape and watch them flow, erode, cool and settle.

Written in C with SDL2 and compiled to WebAssembly with Emscripten. Based on [Sandbox by benkt1](https://benkt1.itch.io/sandbox) ([source](https://github.com/thisismyusernameongithub/Sandbox)).

![lava and water](versions/media/Screenshot_2024-03-30_224156.png)
![lava](versions/media/Screenshot_2024-03-26_224435.png)

## Two versions

Pick one under **Settings → Version** on the site. The choice is remembered.

| Version | Where | What it is |
|---|---|---|
| **Stable** | site root (`index.html`, `application.*`) | The original v18 build from itch.io, unchanged. |
| **Experimental** | `experimental/` | Rebuilt from the source in `src/`, with the improvements below. Built automatically. |

### What Experimental adds

- **Water:** slower, ocean-like flow. Waves collide and heap up instead of passing through each other, small trailing ripples are damped, and no water is lost at the map edges.
- **Beach and Stream maps:** a sea with crossing swells that come in sets and run up the sand, and a river from a spring.
- **Foam and spray:** foam forms where water breaks, hits something, crests or runs up the shore, and lingers on wet sand.
- **Sand:** flowing water carries sand, and the bed smooths out under water. Sand gets wet and dries slowly, with a damp margin around water.
- **Lighting:**
  - Time of day with a moving sun and moon, plus soft shadows and ambient occlusion.
  - Clear water with sun caustics, reflections and highlights.
  - Lava that glows at night.
  - Wind ripples on sand.
- **Page:** dark mode, a layout that fits phones, tablets and desktops, and touch controls. No accidental page zoom or text selection.

## Controls

| Action | Mouse / keyboard | Touch |
|---|---|---|
| Add material | Left mouse button | One finger (with **Touch: Add**) |
| Remove material | Right mouse button | One finger (with **Touch: Remove**) |
| Move camera | W A S D | Two-finger drag |
| Rotate | Q / E | Two-finger twist |
| Zoom | R / F | Pinch |
| Pick tool | 1–6, or the Tool panel | Tool panel |

Settings also has brush amount and radius, terrain generation (Generate, Stream, Beach), and the time of day.

## Building

You don't need to build anything yourself. Every push to `main` that changes `src/`, `Resources/`, `dependencies/` or `build.sh` triggers GitHub Actions (`.github/workflows/build-experimental.yml`). The workflow builds `experimental/` with Emscripten and commits the result, and GitHub Pages serves the site from the root of `main`.

To build locally, install the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) and run:

```sh
bash ./build.sh        # writes experimental/application.{js,wasm,data}
python3 -m http.server # then open http://localhost:8000/experimental/
```

`coi-serviceworker.js` adds the cross-origin isolation headers that the threaded Stable build needs on GitHub Pages.

## Project layout

```
index.html, application.*   Stable site (v18, do not edit)
experimental/               Experimental site (built output, do not edit by hand)
src/                        C source: application.c (game, lighting, scenarios),
                            simulation.c (fluids, erosion), render.c, terrainGeneration.c, window.c
Resources/                  Fonts and assets packed into application.data
build.sh                    Emscripten build for experimental/
```

## References

- J. O'Brien and J. K. Hodgins, *Dynamic simulation of splashing fluids*, Computer Animation '95. <https://smartech.gatech.edu/bitstream/handle/1853/3599/94-32.pdf>
- X. Mei, P. Decaudin, B.-G. Hu, *Fast Hydraulic Erosion Simulation and Visualization on GPU*. <https://hal.inria.fr/file/index/docid/402079/filename/FastErosion_PG07.pdf>
- Ranmantaru, *Water erosion on heightmap terrain*. <https://ranmantaru.com/blog/2011/10/08/water-erosion-on-heightmap-terrain/>
