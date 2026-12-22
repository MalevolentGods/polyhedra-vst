# Polyhedra

**Polyhedra** is a VST3 instrument plugin by **Malevolent Gods**, built on the
synthesis engine of the Mutable Instruments **Elements** module: a physical-
modeling voice with bow / blow / strike exciters driving a modal resonator,
plus the module's space/reverb section and its alternate ("easter egg") voice.

- 40 automatable parameters, including Fine Tune and Pitch FM
- MPE support: per-note pressure and pitch bend with automatic fallback
- 1–4 voices, defaulting to 4. The original Elements module is monophonic.
- Factory preset library (21 presets across bowed / blown / struck / resonant /
  space categories), user presets, and portable preset files that round-trip
  byte-identically between macOS and Windows 11
- Editor with the family ink palette and Polyhedra's own polyhedral identity

## Platforms

- macOS 14+ (Apple Silicon; universal builds on request)
- Windows 11 x64

## Building

```sh
cmake --preset dev          # macOS (Windows: --preset dev-win)
cmake --build build/dev -j
ctest --test-dir build/dev  # full test matrix
```

The VST3 bundle lands in `build/dev/Polyhedra.vst3`.

## CI and releases

Pull requests and pushes to `main` or `001-*` run unit tests on macOS arm64
and Windows x64 before building the plugin for integration and reference tests.
Hosted Mac builds use the runner's Apple Clang with CMake 3.27.6.
Local builds retain the exact compiler pin.

Use Conventional Commits (for example, `fix: correct preset loading` or
`feat: add a preset category`). From a clean release branch, run:

```sh
cz bump --check-consistency
git push origin HEAD
git push origin "v$(cz version --project)"
```

Commitizen updates `.cz.toml` and the CMake source version, commits the
change and creates a local tag. Use `cz bump --increment PATCH` if there
are no eligible commits and you want a patch release.

Pushing a tag such as `v1.2.3` starts the release workflow. Only numeric
`vMAJOR.MINOR.PATCH` tags match. Both platforms must pass CI before the
Release builds start. The tag supplies the VST3 version and macOS bundle
version. After both Release builds pass the full suite, GitHub publishes
one release with two ZIPs containing the plugin, license and notices.
The macOS bundle is ad-hoc signed and unnotarized. Windows is unsigned.

## Parameter overview

The editor groups the 40 parameters into the module's functional sections:

- **Exciter** — envelope shape; bow / blow / strike level, timbre and meta
  controls with bipolar Depth (attenuverter) parameters; signature
- **Resonator** — geometry, brightness, damping, position (each with a Depth),
  model (Modal / String / Strings), coarse transposition, Fine Tune and Pitch FM
- **Modulation** — internal LFO speed and strength
- **Space** — space amount (with Depth), reverb diffusion and low-pass
- **Performance** — polyphony (1–4), engine mode (Normal / Alternate),
  pitch-bend range, velocity and pressure depths, mod-wheel routing, MPE mode

## Native DSP prototype

The engine runs the Elements voices and shared reverb at 32 kHz in fixed
16-sample blocks. At higher host rates a 64-tap windowed sinc interpolator
converts the stereo output and reports about 1 ms of latency to the host
(48 samples at 48 kHz). At 32 kHz the converter is bypassed. During playback
the next 0.5 ms engine tick applies incoming changes. Brief gates still
trigger an attack. The VST3 applies the module's output gain and soft clipping
in floating point.

Existing 38-parameter projects and presets load with both new controls at
zero. Expect changes in attack, decay, level and reverb relative to previous
builds, particularly at high sample rates. Older releases cannot read new
40-parameter saves.

## MIDI mapping

- Velocity → strike/excitation intensity (unity at the default depth)
- Channel pressure / mod wheel → excitation energy (module's pressure input)
- Pitch bend → ±2 semitones by default (adjustable 0–24)
- MPE controllers: per-note pressure and bend, auto-detected

Fine Tune offsets the pitch by up to two semitones. Pitch FM sets the signed
pitch change at full mod wheel, up to ±60 semitones, independently of the
wheel's energy and timbre routing. Double-click either knob to return to zero.
Pressure also drives the bipolar Depth controls per voice. Shared Space
uses the strongest held pressure.

Space at zero sends raw excitation to the left and the resonator to the
right. Spread and reverb reach their maximum by 1.0. To freeze a wash,
play with Space below 1.75, then raise it to 1.75 or above. Lower it to
let new sound into the reverb. The plugin reports an infinite tail because
freeze can hold audio indefinitely. Panic clears the voices and reverb.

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