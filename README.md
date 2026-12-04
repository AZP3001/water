**▶ Play: <https://azp3001.github.io/water/>**

# Sandbox

A fluid simulation and terrain toy that runs in the browser. Pour water, lava, sand, stone and mist onto a landscape and watch them flow, erode, cool and settle.

Written in C with SDL2 and compiled to WebAssembly with Emscripten. Based on [Sandbox by benkt1](https://benkt1.itch.io/sandbox) ([source](https://github.com/thisismyusernameongithub/Sandbox)).

![lava and water](versions/media/Screenshot_2024-03-30_224156.png)
![lava](versions/media/Screenshot_2024-03-26_224435.png)

## Controls

| Action | Mouse / keyboard | Touch |
|---|---|---|
| Add material | Left mouse button | One finger (with **Add**) |
| Remove material | Right mouse button | One finger (with **Remove**) |
| Move camera | Middle-drag, or W A S D | Two-finger drag |
| Rotate | Shift + wheel, Shift + middle-drag, or Q / E | Two-finger twist, or the rotate buttons |
| Zoom | Wheel, or R / F | Pinch, or the + / − buttons |
| Pick tool | 1–6, or the Tool panel | Tool panel |
| Brush radius / amount | [ ] and − = | Sliders |
| Big view | B (Esc to leave) | ⛶ button |
| Screenshot | P | Screenshot button |
| Day/night cycle | N | Checkbox |
| Help | H | Show controls button |

On phones and tablets, on-screen buttons rotate and zoom (hold them), switch Add/Remove, and open a big full-screen view.

Settings also has:
- **Tool:** brush amount (1–50) and radius.
- **Map generation:** Generate, Stream and Beach.
- **Environment:** time of day, plus an optional day/night cycle.
- **Presets:** ten ready-made scenes, such as Beach at sunset, Volcano at dusk and Flash flood.
- **Graphics:** Original, Enhanced, Vivid or Cinematic, plus a Sharpness slider. These upscale the game image on your GPU to your screen's full pixel density, sharpen it and colour-grade it.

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
