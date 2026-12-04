**▶ Play: <https://azp3001.github.io/water/>**

# Sandbox

A fluid simulation and terrain toy that runs in the browser. Pour water, lava, sand, stone and mist onto a landscape and watch them flow, erode, cool and settle.

Written in C with SDL2 and compiled to WebAssembly with Emscripten. Based on [Sandbox by benkt1](https://benkt1.itch.io/sandbox) ([source](https://github.com/thisismyusernameongithub/Sandbox)).

![lava and water](versions/media/Screenshot_2024-03-30_224156.png)
![lava](versions/media/Screenshot_2024-03-26_224435.png)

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

## Project layout

```
index.html, application.*   The site: the v18 build from itch.io, plus page changes (dark mode, layout, touch)
coi-serviceworker.js        Adds the cross-origin isolation headers v18's threads need on GitHub Pages
src/                        Source of an older version (v0.12), kept for reference; not used by the site
```

## References

- J. O'Brien and J. K. Hodgins, *Dynamic simulation of splashing fluids*, Computer Animation '95. <https://smartech.gatech.edu/bitstream/handle/1853/3599/94-32.pdf>
- X. Mei, P. Decaudin, B.-G. Hu, *Fast Hydraulic Erosion Simulation and Visualization on GPU*. <https://hal.inria.fr/file/index/docid/402079/filename/FastErosion_PG07.pdf>
- Ranmantaru, *Water erosion on heightmap terrain*. <https://ranmantaru.com/blog/2011/10/08/water-erosion-on-heightmap-terrain/>
