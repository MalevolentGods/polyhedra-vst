# Implementation Plan: Polyhedra — Elements-Based VST3 Instrument

**Branch**: `001-polyhedra-vst3-instrument` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/001-polyhedra-vst3-instrument/spec.md`

## Summary

Build **Polyhedra**, a VST3 instrument plugin (published by Malevolent Gods) that wraps the Mutable Instruments **Elements** physical-modeling engine as a host-independent C++ core and presents it through a DAW-native editor, preset system, and MIDI/MPE performance layer. The Elements DSP (exciter → resonator, three resonator models, reverb space, easter-egg alternate voice) is vendored pristine and adapted — never forked — behind a documented core interface; a thin plugin shell provides parameter mapping, state, presets, and the family-styled editor. Parity with the module is enforced by reference render tests at 48 kHz; native-rate operation at 44.1–192 kHz is achieved by scaling the engine's normalized-frequency constants. All development follows the constitution's TDD, cross-platform (macOS + Windows 11), and real-time-safety gates, with scripted qualification in the locally installed OpenStudio DAW plus mainstream hosts.

## Technical Context

**Language/Version**: C++20 (single standard, warnings-as-errors, both platforms); Python 3 for tooling, reference fixtures, and qualification harnesses (family convention).

**Primary Dependencies** (all vendored + hash-pinned in `third_party/`, no configure-time fetch — family `verify-pins.py` pattern):
- **JUCE** (pinned to the same commit family as MARBLS: `654bdbc7…`) — plugin shell, editor, host plumbing.
- **VST3 SDK** (official Steinberg SDK + base/cmake/pluginterfaces/public.sdk, pinned set as MARBLS) — format target and validator; JUCE emits the `.vst3` bundle against it.
- **Elements pristine** (`pichenettes/eurorack` @ `f4cfa7697095a28d292bff758beb51deb49b5a86` — the same commit MARBLS pins; `elements/` subtree, MIT) — synthesis core: Part, Voice, OminousVoice, Exciter, Resonator, String, Tube, MultistageEnvelope, Diffuser/Reverb, lookup tables (`resources.cc`, ~1.6 MB generated, vendored as-is).
- **stmlib pristine** (`pichenettes/stmlib` @ `e3bd7c9cc00e4364166f9905c0509b6ffd0535ec` — the MARBLS pin), MIT.

**Storage**: Per-user preset store (platform-appropriate user directory) + portable preset files (custom binary container, see `contracts/preset-format.md`) + host-project state blob (same serialization, see `contracts/state-serialization.md`). Factory presets bundled as plugin resources in the same container format.

**Testing**: Family custom `TestHarness` (`test::run` + `REQUIRE`, plain `main()` C++ binaries — MARBLS pattern) for unit tests; Python reference/fixture harness (CUMULUS pattern: `tests/fixtures/generate.py`, `reference.py`, `reproducibility.py`) for DSP parity renders; CTest driver; ASAN/TSAN CMake presets; VST3 validator via SDK tooling (family `build-sdk-validator.py` / `WindowsValidator.cmake` pattern); scripted OpenStudio journeys for host qualification (CUMULUS `tools/host/*.js` pattern).

**Target Platform**: macOS (Apple Silicon — qualification arch; Intel per constitution, universal binary) and Windows 11 x64. VST3 instrument category only.

**Project Type**: Audio instrument plugin (core library + plugin shell + editor), built and tested host-independently per constitution Principle I.

**Performance Goals**: Full instance (4 voices + reverb) at 48 kHz under 5% of one modern core (SC-009); engine dispatched in ≤24-sample sub-blocks (Elements `kMaxBlockSize`); preset load and project restore complete without audio-thread stalls.

**Constraints**: Real-time-safe audio/MIDI path (no allocation, locks, file I/O on the audio thread — constitution IV); identical behavior on both platforms (constitution II); no DSP logic in the shell (constitution I); proportional verification (constitution V — no exhaustive parameter sweeps); AGPL-3.0-only licensing with preserved MIT notices (FR-023).

**Scale/Scope**: 1 plugin, 38 automatable parameters, 20+ factory presets, 4-voice engine, two platforms; source tree order-of ~10–15 kLOC first-party plus vendored pristine cores.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle / Constraint | Status | Evidence / Justification |
|---|---|---|
| I. Elements Core First | PASS | `src/core/` compiles standalone (no JUCE includes), exposes documented C++ interface (`contracts/engine-adapter.md`), unit-testable without host. Shell (`src/plugin/`, `src/ui/`) maps parameters and MIDI only. |
| II. Cross-Platform Parity | PASS | One CMake definition drives macOS + Windows 11 (family `Apple.cmake`/`Windows.cmake` split); CI builds+tests both; editor built from one component tree. |
| III. Test-Driven Development | PASS | Every behavior lands test-first via TestHarness units + Python reference renders; lifecycle scenario test mandated for all state/audio-path changes (gate 4). |
| IV. Real-Time Audio Stability | PASS | Reverb buffer, voice buffers, preset blobs all preallocated at Init; preset/state swaps performed off-thread then published atomically (family `StateCoordinator`/`CommitGate` pattern, simplified); lifecycle test per change. |
| V. Proportionate Verification | PASS | Verification targets: DSP reference parity (48 kHz), pitch/rate accuracy sweep (5 rates), lifecycle, presets, MPE mapping, 4-hour soak. Explicitly excluded: exhaustive parameter-combination sweeps, other formats, mobile. |
| Platform & Technology Constraints | PASS | C++20; CMake; **VST3-only target** — vendored official VST3 SDK is the format reference and validator source; JUCE is the shell/editor framework wrapping it (family precedent: MARBLS/CUMULUS both ship VST3 this way). No other formats configured. Dependency pins recorded in `cmake/Dependencies.cmake`. Warnings-as-errors. |
| Validator gate (6) | PASS (planned) | Every build passes the SDK validator; OpenStudio journeys + mainstream-host qualification for release candidates. |
| Licensing (FR-023) | PASS | AGPL-3.0-only `LICENSE`; `THIRD_PARTY_NOTICES.md` preserves eurorack/stmlib MIT notices verbatim. |

**Design notes accepted under Principle V / upstream guidance** (not violations):
- Polyphony 4 uses the upstream-documented scheme: `kNumVoices` 1→4 with resonator resolution capped at 16 modes when >1 voice (upstream comment in `elements/dsp/part.h`), matching the clarified spec (hardware-parity max 4, default 4). Sonic tradeoff vs mono/64-mode documented in `research.md` R4.
- Elements' normalized-frequency constants are scaled by `48000/host_sr` in the core adapter (R3) — the only arithmetic performed on pristine DSP inputs, confined to `src/core/Adapter*`.

## Project Structure

### Documentation (this feature)

```text
specs/001-polyhedra-vst3-instrument/
├── plan.md              # This file
├── research.md          # Phase 0 output: decisions & rationale
├── data-model.md        # Phase 1 output: entities, state, rules
├── quickstart.md        # Phase 1 output: build & validate guide
├── contracts/           # Phase 1 output: engine adapter, parameters,
│                        #   MIDI mapping, preset format, state serialization
└── tasks.md             # Phase 2 output (/speckit.tasks — NOT created here)
```

### Source Code (repository root)

```text
src/polyhedra/
├── core/                    # Host-independent Elements core (constitution I)
│   ├── Engine.h/.cpp        # Public facade: Init/Render/NoteOn/…/ Panic
│   ├── EngineParams.h       # Canonical parameter ids, ranges, defaults
│   ├── AdapterSampleRate.h  # SR scaling of normalized constants (R3)
│   ├── VoiceRouter.h/.cpp   # MIDI→Part voice allocation, MPE mapping
│   └── Meter.h/.cpp         # Exciter/resonator/level telemetry snapshots
├── plugin/                  # VST3 shell (thin, no DSP)
│   ├── PluginProcessor.*    # Audio/MIDI plumbing, parameter dispatch
│   ├── PluginState.*        # Host state get/set (state contract)
│   └── PluginIds.h          # Factory ids: vendor "Malevolent Gods", "Polyhedra"
├── presets/                 # Preset store, factory bank, portable I/O
│   ├── PresetBank.*         # Factory + user libraries, browser model
│   ├── PortablePreset.*     # Container read/write per preset-format contract
│   └── FactoryPresets.cpp   # Generated (scripts/generate-factory-presets.py)
├── ui/                      # Editor (family look, own identity)
│   ├── InstrumentStyle.*    # LookAndFeel: ink palette, knobs, buttons
│   ├── PluginEditor.*       # Panel layout: exciter/resonator/modulation/space
│   ├── GeometryView.*       # Polyhedral activity motif (decorative, cached)
│   └── PresetBrowser.*      # In-editor library + export/import dialogs
└── platform/                # Platform isolation (paths, per-user dirs)
tests/
├── unit/                    # Core units + shell logic (TestHarness)
├── reference/               # 48 kHz bit-parity renders vs pristine engine
├── integration/             # Lifecycle scenarios (init→play→rate change→unload)
├── qualification/           # Validator wrapper, replay runner, CPU probe
└── fixtures/                # Python: generate.py, reference.py, cases
tools/host/                  # OpenStudio journey scripts (.js) + python driver
scripts/                     # verify-pins, generate-factory-presets, install-plugin
cmake/                       # Apple.cmake, Windows.cmake, Vst3Sdk.cmake, presets
third_party/                 # JUCE, vst3sdk, elements-pristine, stmlib-pristine
```

**Structure Decision**: Core-first layout mirroring MARBLS/CUMULUS conventions (same `cmake/`, `tests/`, `scripts/`, `tools/host/` shapes) so family tooling — pins verification, validator packaging, OpenStudio journeys, replay qualification — transfers directly. The core/plugin/ui separation enforces constitution Principle I at directory granularity.

## Complexity Tracking

> No constitution violations require justification. The two design notes above (polyphony mode cap; SR-scaling adapter) follow upstream's own documented scheme and stay inside Principle I's "thin adapter" boundary.