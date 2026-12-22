# Polyhedra

**Polyhedra** is a VST3 instrument plugin by **Malevolent Gods**, built on the
synthesis engine of the Mutable Instruments **Elements** module: a physical-
modeling voice with bow / blow / strike exciters driving a modal resonator,
plus the module's space/reverb section and its alternate ("easter egg") voice.

- 38 automatable parameters covering every user-facing module control
- MPE support: per-note pressure and pitch bend with automatic fallback
- Up to 4 voices of polyphony (the module's own limit), hardware-parity default
- Factory preset library (21 presets across bowed / blown / struck / resonant /
  space categories), user presets, and portable preset files that round-trip
  byte-identically between macOS and Windows 11
- Editor with the family ink palette and Polyhedra's own polyhedral identity

## Platforms

- macOS 26+ (Apple Silicon; universal builds on request)
- Windows 11 x64

## Building

```sh
cmake --preset dev          # macOS (Windows: --preset dev-win)
cmake --build build/dev -j
ctest --test-dir build/dev  # full test matrix
```

The VST3 bundle lands in `build/dev/Polyhedra.vst3`.

## Parameter overview

The editor groups the 38 parameters into the module's functional sections:

- **Exciter** — envelope shape; bow / blow / strike level, timbre and meta
  controls with bipolar Depth (attenuverter) parameters; signature
- **Resonator** — geometry, brightness, damping, position (each with a Depth),
  model (Modal / String / Strings), coarse transposition
- **Modulation** — internal LFO speed and strength
- **Space** — space amount (with Depth), reverb diffusion and low-pass
- **Performance** — polyphony (1–4), engine mode (Normal / Alternate),
  pitch-bend range, velocity and pressure depths, mod-wheel routing, MPE mode

## MIDI mapping

- Velocity → strike/excitation intensity (unity at the default depth)
- Channel pressure / mod wheel → excitation energy (module's pressure input)
- Pitch bend → ±2 semitones by default (adjustable 0–24)
- MPE controllers: per-note pressure and bend, auto-detected

## Presets

- Factory presets are bundled (read-only)
- User presets live in the per-user preset directory
  (macOS: `~/Library/Application Support/Malevolent Gods/Polyhedra/Presets`;
  Windows: `%APPDATA%\Malevolent Gods\Polyhedra\Presets`)
- Export/import uses the portable `.phdpreset` container (checksummed,
  cross-platform byte-exact)

## Host qualification (development)

With [OpenStudio](https://example.invalid) installed locally:

```sh
python3 scripts/build-sdk-validator.py   # SDK qualification gate (22 checks)
python3 tools/host/run_journeys.py --all # scripted real-host journeys
```

## License

AGPL-3.0-only — see `LICENSE`. The Elements and stmlib sources it builds on
are MIT-licensed; their copyright notices are preserved in
`THIRD_PARTY_NOTICES.md`.