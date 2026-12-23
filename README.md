# FASER

**A texture synth: you hear the paper.**
VST3 / AU / Standalone · Windows · macOS · Linux · JUCE 8 · C++17 · by trockenmoos

*Faser* is German for fibre. In FASER, a scan of handmade paper (Büttenpapier) is the sound source.
A reading head travels slowly through the fibres, and what it finds there becomes waveforms,
fine noise and crackle. The character is quiet, close and tactile. Not another wavetable pad
(that is MOOS) and not a micro-sampling effect (that is SALZKORN): a playable instrument made of
paper structure. Part of the ink-drawing family with BÜTTEN, KASURE and AUSBLUTEN.

![FASER](docs/screenshot.jpg)

![“Gegenlicht”: the paper held against the light](docs/screenshot-gegenlicht.jpg)

## How the paper sounds

Around the head lies the *reading strip*. FASER reads it three ways:

| source | what is read | how it sounds |
|---|---|---|
| **Wellen** (waves) | one image line across the path, as wide as the strip, becomes one cycle of a wave; the position in the paper is the wavetable position | pitched, its colour wanders as the head moves |
| **Rauschen** (noise) | a small scribbling reader rubs over the paper around the head | coloured noise from the brightness of the fibres |
| **Knistern** (crackle) | dense fibres and inclusions (knots, petals, moss) under the strip | small clicks and grains, each read from the paper at that spot |

What sounds is the *structure*, not the brightness: smooth paper is soft and quiet, fibrous paper rich and bright.
In **Gegenlicht** (backlight) mode it turns around: the thin places sound instead of the dense fibres.

## Features (v1.0)

- **Papers:** six handmade papers generated in code, all seamless (cotton rag, laid paper with chain lines,
  kozo with long fibres, flower paper, paper with dried moss, blotting board), six ink drawings by
  Christoph Campregher, and your own scans (PNG / JPG, button or drag & drop; stored inside your project)
- **Reading path:** shape (*gerade* straight, *Welle* wave, *Spirale* spiral, *Zufallsweg* random walk),
  direction, tempo (0.4–400 px/s), *Halt* (hold), strip width (2–200 px), *Faser folgen* (the path bends
  along the fibre direction detected in the image), stereo width
- Click into the paper to place the head, drag to read with the mouse
- **Sources:** level + character for each: waves + *Ton* (how clearly the pitch stands out),
  noise + *Farbe* (how fast the reader rubs), crackle + *Dichte* (how many fibres crackle)
- **Playing:** 12 voices, velocity = pressure (louder, brighter, more crackle; amount set by *Anschlag*),
  aftertouch and mod wheel add pressure, ADSR, glide, pitch bend, sustain pedal
- Per-voice low-pass filter, *Körnung* (saturation that follows the paper under the head), reverb,
  output with a soft safety limiter
- **Interface:** the paper as the central surface with the visible path, the reading strip and crackle
  lighting up; a loupe; the current reading line as a waveform
- 18 presets “by trockenmoos”, version number in the interface
- The project stores the paper (incl. own scans) and where the head is

## Install (pre-built)

Download the ZIP for your system from the **Actions** artifacts or the **Releases** page (built automatically by GitHub Actions).

| System | Copy | to |
|---|---|---|
| Windows | `FASER.vst3` | `C:\Program Files\Common Files\VST3\` |
| macOS | `FASER.vst3` | `/Library/Audio/Plug-Ins/VST3/` |
| macOS (Logic, GarageBand) | `FASER.component` | `/Library/Audio/Plug-Ins/Components/` |
| Linux | `FASER.vst3` | `~/.vst3/` |

Rescan plug-ins in your DAW. FASER appears under *trockenmoos → FASER* (instrument).

**macOS:** the builds are ad-hoc signed, not notarised. If macOS refuses to load the plug-in, run once:

```bash
xattr -cr /Library/Audio/Plug-Ins/VST3/FASER.vst3
xattr -cr /Library/Audio/Plug-Ins/Components/FASER.component
```

## Build from source

CMake ≥ 3.22 and a C++17 compiler. JUCE 8.0.15 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Faser_VST3
```

Offline tests (every paper, every preset, all voices, path shapes, fibre following, Gegenlicht, Dichte,
own scans, state round trip, GUI snapshots): `-DFASER_BUILD_TESTS=ON`, then run `FaserTests <outDir>`
and `FaserHostCheck FASER.vst3`.

### Adding paper scans

Put scans into `assets/papers/` with a name starting with `Papier_` (PNG/JPG) and rebuild:
each file becomes a paper in the menu under *Scans*.

## Credits

Concept, ink drawings, sound design and testing: **Christoph Campregher (trockenmoos)**.
The code was written entirely by Claude (Anthropic) from Christoph's concept, an openly declared AI collaboration.
Built with JUCE. Free plug-in.

The ink drawings in `assets/drawings/` are © Christoph Campregher.

## Licence

FASER is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for the full text.

The plugin is built with [JUCE](https://juce.com), used here under the AGPLv3 arm of its dual licence, together with the Steinberg VST3 SDK that ships with JUCE. Choosing AGPLv3 is what keeps those licences compatible, and it is why the complete source is published here.

It comes with no warranty.
