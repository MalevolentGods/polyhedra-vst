# Quickstart: Build & Validate Polyhedra

**Branch**: `001-polyhedra-vst3-instrument`

Prerequisites: CMake ≥ 3.27.6, C++20 toolchain (Apple Clang / MSVC), Python 3, vendored `third_party/` (JUCE, vst3sdk, elements-pristine, stmlib-pristine — hash-pinned; `scripts/verify-pins.py` enforces).

## 1. Configure & build (macOS dev)

```sh
cmake --preset dev                      # debug, arm64, sanitizer off
cmake --build build/dev -j              # core lib, plugin, tests, validator target
```

Windows: `cmake --preset dev-win` (VS 2022, x64) — same targets from one build definition.

Sanitizer passes (mirrors family presets): `--preset asan` / `--preset tsan` — required green for any change touching the audio path.

## 2. Unit & reference tests (TDD gate)

```sh
ctest --test-dir build/dev --output-on-failure
```

Suites (family TestHarness binaries + CTest):
- `tests/unit` — core facade, voice routing, parameters, preset store logic.
- `tests/reference` — 48 kHz bit-parity: seeded phrase renders through pristine `elements::Part` vs Polyhedra core must match ≤1 LSB float (FR-020/SC-007); default-patch sonic identity; 4-voice mode-cap behavior.
- `tests/fixtures` — Python: `python3 tests/fixtures/generate.py --check` regenerates/validates seeded vectors; `reference.py` renders the pristine comparison streams.

Red-Green-Refactor: every behavior lands with its failing test first (constitution III).

## 3. Lifecycle & serialization gates

```sh
ctest --test-dir build/dev -R lifecycle    # init→play→param→SR/buffer change→unload (gate 4)
ctest --test-dir build/dev -R state        # bit-exact state/preset round-trips (SC-003)
ctest --test-dir build/dev -R ratessweep   # pitch ≤1 cent @ 44.1–192 kHz (FR-007)
```

Run ASAN+TSAN variants of the lifecycle suite before merging audio-path changes.

## 4. Build the VST3 & validate

```sh
cmake --build build/dev --target polyhedra_vst3   # .vst3 bundle (malevolent_gods.polyhedra)
ctest --test-dir build/dev -R validator           # SDK validator wrapper (gate 5)
```

## 5. Install & qualify in OpenStudio (development host)

```sh
python3 scripts/install-plugin.py build/dev/Polyhedra.vst3   # family install pattern
python3 tools/host/run_journeys.py --all                     # scripted journeys below
```

Journeys (`tools/host/*.js`, CUMULUS pattern) against OpenStudio v0.1.09:
- `insert-and-play.js` — load on instrument track, MIDI clip play, render capture (US1-1/2).
- `automation-sweep.js` — record + replay automation on Bow Level / Resonator Damping (US2-5).
- `preset-cycle.js` — factory bank load ×N, save/reopen project, byte-check state (US3).
- `mpe-expression.js` — per-note pressure divergence via MPE fixture (US4-5).
- `multi-instance.js` — 8 instances, 4-voice each, CPU meter capture < 5% (SC-009).
- `soak-4h.js` — overnight musical session script (SC-004), memory tracker on.

Each journey writes evidence to `build/journeys/<name>/` (log + renders + screenshots) — reviewed per change like MARBLS/CUMULUS artifacts.

## 6. Editor visual check

Launch any host (or the validator's editor smoke), confirm: family ink palette with Polyhedra's own polyhedral motif, section layout (exciter/resonator/modulation/space), resize min→max without clipping (US5, SC-008). Side-by-side screenshot with siblings for cohesion review.

## Release qualification (gate 6)

Beyond OpenStudio: exercise release candidates in one mainstream host per platform (Logic or Ableton on macOS; Ableton/Reaper/Cubase on Windows) with the same journey scenarios, plus the 4-hour soak. Definition of done per constitution: tests green both platforms, lifecycle + validator gates passed, parity references green, notices bundled (`LICENSE` AGPL-3.0-only, `THIRD_PARTY_NOTICES.md` with MIT texts — FR-023).

## Where to look

- Parameter table: `contracts/parameters.md` · Engine interface: `contracts/engine-adapter.md`
- MIDI mapping: `contracts/midi-mapping.md` · Preset file: `contracts/preset-format.md` · Host state: `contracts/state-serialization.md`
- Decisions & rationale: `research.md` · Domain model: `data-model.md`