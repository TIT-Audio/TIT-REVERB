# TIT REVERB

Free reverb plugin by TIT Audio (VST3 for Windows, Linux and macOS, AU for macOS). Seven modes on one engine:

| Mode | What it is |
|---|---|
| **80s** | Gated reverb: decay, pre-delay, gate, attack, chorus, width |
| **Air** | Clean electronic plate-style reverb: long, smooth, dark top end |
| **Plate** | Classic plate: bass / treble, low cut, pre-delay |
| **Chamber** | Echo chamber: chamber 2 / 4 / 6 / 7, mic 1–4, position (min–max), filter, bass / mid / treble |
| **Hall** | Large hall: decay, shape, damping, pre-delay |
| **Room** | Room: decay, size, diffusion, low / high cut, modulation |
| **Shim** | Shimmer: pitch-shifted feedback (shift, feedback), Mono or Stereo |

- **MIX** is the general dry/wet control; **WET ONLY** outputs just the reverb.
- Only the controls a mode uses are shown.
- Presets: factory presets, your own presets (SAVE / DEL), and **START** to open the plugin with a chosen preset by default.
- Resizable window; the background never stretches.

Each mode was tuned from measurements (decay time per band, pre-delay, colour, modulation, stereo width) taken with test signals. The measurements are close, not identical: this is a new reverb inspired by those behaviours, not a copy of anything.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target TITREVERB_VST3
```

Offline tests (no JUCE needed): `g++ -std=c++17 -O2 tests/core_test.cpp Source/TitReverbCore.cpp -o core_test && ./core_test`

## Licence

AGPL-3.0, see `LICENSE`.
