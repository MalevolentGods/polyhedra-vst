# Repository Guidelines

## Project Structure & Module Organization

Polyhedra is a C++20 VST3 instrument built on Mutable Instruments Elements.
Under `src/polyhedra/`, keep synthesis and voice routing in `core/`, VST3
and MIDI integration in `plugin/`, serialization in `presets/`, editor code
in `ui/`, and OS paths in `platform/`. Keep dependencies pinned in
`third_party/`. Regenerate `presets/FactoryPresets.cpp` with
`python3 scripts/generate-factory-presets.py` instead of editing it by hand.

## Build, Test, and Development Commands

Run these commands from the repository root with CMake 3.27.6 or newer.

- `cmake --preset dev` configures the Apple Silicon debug build and verifies dependency pins.
- `cmake --build --preset dev -j` builds the instrument and tests.
- `ctest --preset dev` runs the full suite and prints failures.
- `ctest --preset dev -R VoiceRouterTests` runs the voice routing suite.

On Windows 11 x64, use `dev-win` in all three preset commands.
For local playback on macOS, load `build/dev/Polyhedra.vst3` in a VST3 host.

## Coding Style & Naming Conventions

Use two-space indentation and opening braces on the same line. Match
`VoiceRouter.h` and `VoiceRouter.cpp` for type and file names. Use
`lowerCamelCase` for functions, `kMaxVoices` for constants, and trailing
underscores for private fields. Preserve SPDX headers. Keep allocations,
locks, and file I/O out of the audio callback.

## Testing Guidelines

Write and run a failing test before changing behavior. Use standalone
`main()` executables with `tests/support/TestHarness.h`. Register each
`*Tests.cpp` suite with `polyhedra_suite` in `tests/CMakeLists.txt`.
Place isolated checks in `tests/unit/`, DSP comparisons in `tests/reference/`,
and lifecycle scenarios in `tests/integration/`.

Cover every audible change with a regression test. For initialization,
state, audio, or MIDI changes, verify the host lifecycle on both platforms.
See [.specify/memory/constitution.md](.specify/memory/constitution.md) for validator and release gates.

## Commit & Pull Request Guidelines

The sole commit uses a versioned release summary. For routine changes,
use a specific subject such as `Fix voice stealing under sustain`.
Describe the behavior change, link relevant issues or spec tasks, and
include test results and any platform differences. Attach screenshots for
editor changes. Merge only after macOS and Windows CI pass.
