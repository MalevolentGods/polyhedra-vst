# Tasks: Polyhedra — Elements-Based VST3 Instrument

**Input**: Design documents from `/specs/001-polyhedra-vst3-instrument/`

**Prerequisites**: plan.md (required), spec.md (required for user stories), research.md, data-model.md, contracts/ (engine-adapter, parameters, midi-mapping, preset-format, state-serialization), quickstart.md

**Tests**: REQUIRED — the project constitution mandates TDD (Red-Green-Refactor, Principle III, non-negotiable). Every story phase below writes failing tests first, observes the failure, then implements.

**Organization**: Tasks grouped by user story for independent implementation and testing.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: Which user story this task belongs to (US1–US5 per spec.md)
- All paths relative to repository root; structure per plan.md "Project Structure"

## Path Conventions

- `src/core` (host-independent Elements core) · `src/plugin` (VST3 shell) · `src/presets` · `src/ui` · `src/platform`
- `tests/unit|reference|integration|qualification` + `tests/fixtures` (Python) + `tests/support`
- `tools/host` (OpenStudio journeys) · `scripts` · `cmake` · `third_party`

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Repository scaffold, pinned dependencies, build system, licensing, test harness

- [x] T001 Create repository scaffold per plan.md "Project Structure": `src/core`, `src/plugin`, `src/presets`, `src/ui`, `src/platform`, `tests/unit`, `tests/reference`, `tests/integration`, `tests/qualification`, `tests/fixtures`, `tests/support`, `tools/host`, `scripts`, `cmake`, `third_party`
- [x] T002 [P] Vendor pinned dependencies per research.md R2: `third_party/JUCE` (@ `654bdbc7…`), `third_party/vst3sdk` (pinned SDK/base/cmake/pluginterfaces/public.sdk set), `third_party/elements-pristine` (`pichenettes/eurorack` @ `f4cfa7697095a28d292bff758beb51deb49b5a86`, `elements/` subtree incl. generated `resources.cc`), `third_party/stmlib-pristine` (@ `e3bd7c9c…`); record pins in `cmake/Dependencies.cmake`; add `scripts/verify-pins.py` enforcement
- [x] T003 [P] Author `CMakePresets.json` (dev / asan / tsan / release; macOS arm64 qualification + Windows x64) and `cmake/Apple.cmake`, `cmake/Windows.cmake`, `cmake/Vst3Sdk.cmake` — C++20, warnings-as-errors, single build definition (research.md R12)
- [x] T004 [P] Add AGPL-3.0-only `LICENSE` and `THIRD_PARTY_NOTICES.md` preserving the Elements/eurorack and stmlib MIT copyright notices verbatim (FR-023)
- [x] T005 [P] Implement family test harness in `tests/support/TestHarness.h` (`test::run` + `REQUIRE`, plain `main()`) and wire CTest registration for all four test suites in `tests/CMakeLists.txt`

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Core build target, parameter registry, engine facade, metering, plugin shell skeleton — MUST complete before any user story

**⚠️ CRITICAL**: No user story work can begin until this phase is complete

- [x] T006 Create `polyhedra_core` static target compiling pristine `elements` + `stmlib` sources **unmodified** (no JUCE/host includes — constitution Principle I); write failing test `tests/unit/CoreBuildTests.cpp` asserting the core links and runs host-independently; observe RED, then configure build to GREEN
- [x] T007 Implement frozen parameter registry in `src/core/EngineParams.h` — exactly 38 entries in contracts/parameters.md order (ids 0–37, display names, ranges, defaults, laws); write failing `tests/unit/ParameterRegistryTests.cpp` asserting count == 38 and every `Parameter.id`/`Parameter.range`/`Parameter.default` matches the contract table (data-model.md `Parameter`); RED → GREEN
- [x] T008 [P] Implement Engine facade skeleton in `src/core/Engine.h`/`src/core/Engine.cpp` — `EngineConfig` clamping per contracts/engine-adapter.md rule 5 (SR out of 44.1–192 kHz, polyphony out of 1–4 → clamp + meter error flag), `parameterCount()`, `panic()`, silence `render()`; failing `tests/unit/EngineConfigTests.cpp` first
- [x] T009 [P] Implement lock-free meter mailbox in `src/core/Meter.h`/`src/core/Meter.cpp` with fields per data-model.md `MeterSnapshot` (masterLevel, exciterLevel, resonatorLevel, voiceActive[4]) — audio-thread writer wait-free, ~30 Hz reader snapshots; failing `tests/unit/MeterTests.cpp` first
- [x] T010 [P] Create plugin shell skeleton: `src/plugin/PluginIds.h` (vendor "Malevolent Gods", plugin "Polyhedra", VST3 instrument category — FR-001), minimal `src/plugin/PluginProcessor.cpp` rendering silence, placeholder `src/ui/PluginEditor.cpp`; add SDK validator wrapper `scripts/build-sdk-validator.py` + `tests/qualification/` ctest target so every build passes the validator (constitution gate 5)
- [x] T011 [P] Implement platform paths in `src/platform/Paths.h`/`.cpp` (per-user preset directory per OS conventions, cross-platform tests) — foundation for US3 banks

**Checkpoint**: Foundation ready — `polyhedra_core` builds standalone, registry frozen, shell loads in validator. User story implementation can begin.

---

## Phase 3: User Story 1 — Play Polyhedra from a MIDI track in a DAW (Priority: P1) 🎯 MVP

**Goal**: Plugin loads as a VST3 instrument, receives MIDI, and produces pitch-accurate, velocity-responsive Elements synthesis with natural release tails and 4-voice polyphony.

**Independent Test**: Load on an instrument track in a host, play held + staccato notes → audible, in-tune, velocity-responsive sound with preserved tails (US1-1…US1-5); parity and lifecycle suites green.

### Tests for User Story 1 (write FIRST, observe RED)

- [x] T012 [P] [US1] Write reference parity fixtures + test: `tests/fixtures/generate.py` + `tests/fixtures/reference.py` (seeded musical phrases) and `tests/reference/ParityTests.cpp` — pristine `elements::Part` render vs core `Engine::render` at 48 kHz, default patch, ≤1 LSB float equality (FR-020, SC-007; engine-adapter.md rule 1) — must FAIL (engine is silent)
- [x] T013 [P] [US1] Write `tests/unit/VoiceRouterTests.cpp` — NoteOn/NoteOff → VoiceEvent flow, mono last-pressed priority with note-stack memory and legato return (midi-mapping.md "Voice routing") — must FAIL
- [x] T014 [P] [US1] Write `tests/integration/LifecycleTests.cpp` — init → play → parameter change → sample-rate/buffer change → unload; unload with held notes emits clean note-offs; MIDI-before-audio queues in bounded pre-roll (spec edge cases; constitution gate 4) — must FAIL

### Implementation for User Story 1

- [x] T015 [US1] Implement engine render path in `src/core/Engine.cpp` — `Part::Process` dispatch in ≤24-sample sub-blocks with gate edge flags (research.md R10; engine-adapter.md `render`)
- [x] T016 [US1] Implement sample-rate adapter in `src/core/AdapterSampleRate.h` — `ratio = 48000/hostSr` scaling of pitch, LFO, and envelope ingest; reverb buffer dimensioned ∝ sample rate at Init (research.md R3; engine-adapter.md rule 2)
- [x] T017 [US1] Implement voice router in `src/core/VoiceRouter.h`/`src/core/VoiceRouter.cpp` — ≤4 voices via stmlib `note_stack`/`voice_allocator`, steal order oldest-released → oldest-gated, same-pitch retrigger, per data-model.md `Voice.age`/`Voice.activity` and midi-mapping.md routing rules (FR-006)
- [x] T018 [US1] Implement MIDI receive + scheduling in `src/plugin/MidiInput.cpp` + `src/plugin/PluginProcessor.cpp` — sample-accurate event positions, PerformanceInput per data-model.md `PerformanceInput`, bounded pre-roll queue for pre-audio MIDI (midi-mapping.md "Lifecycle rules")
- [x] T019 [US1] Wire stereo output + release-tail preservation in `src/plugin/PluginProcessor.cpp` (US1-3: resonator tail never truncated; silence on zero exciter levels — spec edge case)
- [x] T020 [US1] Write failing `tests/reference/RateSweepTests.cpp` (pitch ≤1 cent at 44.1/48/88.2/96/176.4/192 kHz, buffer sizes 32+ — FR-007), observe RED, then complete any missing scaling in `src/core/AdapterSampleRate.h` until GREEN
- [x] T021 [US1] Add OpenStudio journey `tools/host/insert-and-play.js` + driver `tools/host/run_journeys.py` — insert on instrument track, play MIDI clip, capture render/log evidence (US1-1, US1-2)

**Checkpoint**: User Story 1 fully functional and independently testable — a playable instrument (MVP).

---

## Phase 4: User Story 2 — Shape the sound with the complete Elements parameter set (Priority: P1)

**Goal**: All 38 registry parameters drive the engine faithfully; every control automatable, displayed, and bidirectional.

**Independent Test**: Move each control → distinct audible change; record/replay automation reproduces exactly (US2-1…US2-5).

### Tests for User Story 2 (write FIRST, observe RED)

- [x] T022 [P] [US2] Write `tests/unit/ParameterMappingTests.cpp` — each registry id → pristine `Patch`/`PerformanceState` field mapping: Resonator Model 3-state, Coarse Transposition integer quantization, Space 0–2 continuum, Signature, Reverb Diffusion/LP (data-model.md `Parameter.kind`/`Parameter.range`; contracts/parameters.md) — must FAIL
- [x] T023 [P] [US2] Write `tests/unit/SectionDepthTests.cpp` — bipolar Depth ids (3/6/8/11/13/16/18/20/22/28) scale per-note pressure/modulation response of their target control; zero depth = no modulation (contracts/parameters.md "Depth semantics"; FR-004) — must FAIL
- [x] T024 [P] [US2] Extend `tests/fixtures/` with per-section character vectors (sustained bow energy, breathy blow, percussive strike; zero-level silence edge case) + `tests/reference/CharacterTests.cpp` — must FAIL

### Implementation for User Story 2

- [x] T025 [US2] Implement full `setParameter` ingest in `src/core/Engine.cpp` — registry → `Part::mutable_patch()` fields, resonator model dispatch, modulation speed/strength with rate scaling, space/diffusion/LP (FR-002)
- [x] T026 [US2] Implement section-depth modulation engine in `src/core/VoiceRouter.cpp` + `src/core/Engine.cpp` — pressure/mod-wheel gestures scaled by section Depths onto exciter/resonator/space targets (FR-004)
- [x] T027 [US2] Implement host parameter exposure in `src/plugin/Parameters.h`/`src/plugin/Parameters.cpp` — 38 automatable parameters, canonical display names, stepped quantization, automation readback (FR-005, FR-019)
- [x] T028 [US2] Implement gesture-vs-automation arbitration in `src/plugin/PluginProcessor.cpp` — user drag wins during gesture; no jumping or glitching (spec edge case)
- [x] T029 [US2] Build functional editor panel in `src/ui/PluginEditor.cpp` — sections exciter/resonator/modulation/space, knobs bound to the registry, bidirectional updates (FR-017 layout; family styling lands in US5)
- [x] T030 [US2] Write failing `tests/reference/CompletenessTests.cpp` (enumerate pristine `patch.h` + `cv_scaler.cc` controls; assert zero missing user-facing parameters — SC-002), observe RED, then close any registry gaps in `src/core/EngineParams.h` until GREEN
- [x] T031 [US2] Add OpenStudio journey `tools/host/automation-sweep.js` — record + replay automation on Bow Level and Resonator Damping with render comparison (US2-5)

**Checkpoint**: User Stories 1 AND 2 both work independently — a fully shapeable instrument.

---

## Phase 5: User Story 3 — Manage presets like a classic DAW instrument (Priority: P2)

**Goal**: Factory library, user presets, project round-trip, and portable export/import — all bit-exact and cross-platform.

**Independent Test**: Edit → save user preset → recall in new session; save/reopen project restores exactly; exported file imports identically on the other platform (US3-1…US3-5).

### Tests for User Story 3 (write FIRST, observe RED)

- [x] T032 [P] [US3] Write `tests/unit/StateSerializationTests.cpp` — bit-exact round-trip of `PatchState.values[38]` + `PatchState.schemaVersion` handling (data-model.md `PatchState`), corruption/truncation/unknown-version → safe default + notify, never crash (contracts/state-serialization.md; FR-012) — must FAIL
- [x] T033 [P] [US3] Write `tests/unit/PortablePresetTests.cpp` — PHDPSET container magic/version/digest rules, import name-collision auto-suffix, factory-name reservation, atomic temp→fsync→rename write, byte-identical re-export (contracts/preset-format.md; data-model.md `Preset.name`/`Preset.origin`) — must FAIL
- [x] T034 [P] [US3] Write `tests/unit/PresetBankTests.cpp` — factoryBank read-only, userBank add/rename/overwrite/delete, export/import lossless with shared cross-platform vectors (data-model.md `PresetBank.factoryBank`/`PresetBank.userBank`) — must FAIL

### Implementation for User Story 3

- [x] T035 [US3] Implement state codec in `src/presets/StateCodec.h`/`src/presets/StateCodec.cpp` and host state in `src/plugin/PluginState.cpp` — ProjectState per data-model.md `ProjectState`; getState audio-safe atomic snapshot, setState off-thread decode → block-boundary publish (research.md R10; FR-011)
- [x] T036 [US3] Implement portable container in `src/presets/PortablePreset.cpp` — reader validation ladder (Malformed/Unsupported/HashMismatch), durable writer, verbatim re-export (contracts/preset-format.md; FR-010)
- [x] T037 [US3] Implement banks in `src/presets/PresetBank.cpp` + wire `src/platform/Paths` user directory — factory resources load read-only, user library persists across sessions/projects (FR-009, FR-010)
- [x] T038 [US3] Create factory library: `scripts/generate-factory-presets.py` + bundled resources — ≥20 presets across bowed/blown/struck/resonant/space categories with `Preset.metadata` (author/notes/category per data-model.md `Preset`); build-time test validates every container (FR-008, SC-005)
- [x] T039 [US3] Implement preset browser UI in `src/ui/PresetBrowser.cpp` — list/load/save/rename/overwrite/delete/export/import dialogs, dirty-state prompt, origin display (FR-009, FR-010)
- [x] T040 [US3] Add OpenStudio journey `tools/host/preset-cycle.js` — cycle factory presets, save/reopen project, byte-check restored state (US3-3, US3-4)

**Checkpoint**: Presets dependable — sounds save, restore exactly, and travel across platforms.

---

## Phase 6: User Story 4 — Perform with expressions, polyphony, and voice controls (Priority: P2)

**Goal**: MPE per-note expression with shared fallback, musical voice stealing, panic, and live metering.

**Independent Test**: Send pressure/mod-wheel/pitch-bend → smooth expressive response (per-note under MPE); voice-steal storms stay clean; CPU <5% at 4 voices + reverb (US4-1…US4-5, SC-009).

### Tests for User Story 4 (write FIRST, observe RED)

- [x] T041 [P] [US4] Write `tests/unit/MidiMappingTests.cpp` — MPE auto-detection + Off mode, per-note pressure/bend divergence across held notes, bend range from id 33, mod-wheel routing id 36 (contracts/midi-mapping.md; data-model.md `Voice.pressure`/`Voice.bendOffset`) — must FAIL
- [x] T042 [P] [US4] Write `tests/unit/VoiceStealTests.cpp` — steal storm at the 4-voice limit: no stuck notes, oldest-released → oldest-gated policy, same-pitch retrigger, no loud artifacts (data-model.md `Voice` stealing rules; US4-3) — must FAIL

### Implementation for User Story 4

- [x] T043 [US4] Implement MPE per-note paths in `src/core/VoiceRouter.cpp` — per-voice pressure/bendOffset, shared-expression fallback, glitch-free mode switch initializing from held values (FR-004, FR-013)
- [x] T044 [US4] Implement panic/all-notes-off — `Engine::panic()` hard silence, editor panic button, CC 123 + transport reset flush (FR-015)
- [x] T045 [US4] Implement metering pipeline — pristine `exciter_level()`/`resonator_level()` + per-voice activity → `MeterSnapshot` → editor level/voice indicators (FR-014)
- [x] T046 [US4] Implement host tempo delivery (FR-016) — transport tempo to engine for time-based behaviors; basic operation never requires it
- [x] T047 [US4] Add OpenStudio journeys `tools/host/mpe-expression.js` (per-note pressure evidence) + `tools/host/multi-instance.js` (8 instances, CPU meter <5% — SC-009)

**Checkpoint**: Performance-grade expression and rock-solid voice management.

---

## Phase 7: User Story 5 — A polished, cohesive editor with the family look (Priority: P3)

**Goal**: Family ink palette + accent system with Polyhedra's own polyhedral identity; resizable, legible, platform-identical.

**Independent Test**: Side-by-side with siblings (cohesive palette, distinct identity); resize min→max without clipping on both platforms (US5-1…US5-3, SC-008).

### Tests for User Story 5 (write FIRST, observe RED)

- [x] T048 [P] [US5] Write `tests/unit/EditorLayoutTests.cpp` — resize across the pinned bounds (research.md R11: 800×520 px minimum, 1600×1040 px maximum) with assertions on no clipped/overlapping controls (SC-008; FR-018) — must FAIL

### Implementation for User Story 5

- [x] T049 [US5] Implement `PolyhedraStyle` LookAndFeel in `src/ui/InstrumentStyle.cpp` — family ink palette (background/panel/raised/text/muted/line) + mint/coral/violet/gold accent system with Polyhedra's own accent arrangement (FR-017; research.md R11)
- [x] T050 [US5] Implement polyhedral activity motif in `src/ui/GeometryView.cpp` — cached paths rebuilt on resize only, driven by `MeterSnapshot` (FR-014 visual; US5-1)
- [x] T051 [US5] Finalize styled resizable editor in `src/ui/PluginEditor.cpp` — resize within pinned bounds (research.md R11: 800×520 – 1600×1040), section styling, platform-identical layout (FR-018)
- [x] T052 [US5] Add OpenStudio journey `tools/host/editor-resize.js` — resize sweep + screenshots for sibling-cohesion review (US5-2, US5-3)

**Checkpoint**: The editor looks like family and behaves identically on both platforms.

---

## Phase 8: Polish & Cross-Cutting Concerns

**Purpose**: Soak, CI, documentation, final gates

- [x] T053 [P] Write `README.md` (usage, parameter overview, MPE notes, preset locations) and confirm AGPL-3.0-only + MIT notices ship in the bundle (FR-023)
- [x] T054 [P] Add CI workflow: build + full test matrix on macOS and Windows 11 per change, warnings-as-errors (constitution Platform Constraints)
- [x] T055 Implement 4-hour soak journey `tools/host/soak-4h.js` with memory tracking — no dropouts, stuck notes, crashes, or memory growth (SC-004, FR-022)
- [x] T056 Run full `quickstart.md` validation end-to-end on both platforms; fix any gaps found
- [x] T057 Constitution definition-of-done review: parity + lifecycle + validator gates green on both platforms, platform divergences documented or eliminated, all 9 SCs evidenced

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: no dependencies — start immediately; T002–T005 parallelizable
- **Foundational (Phase 2)**: depends on T001–T003 (scaffold, vendors, presets); T006–T011 mostly parallel after T007's registry exists (T008/T009 need T006's core target; T010 needs T006)
- **User Stories (Phases 3–7)**: all depend on Phase 2 completion
  - US1 → US2 share the engine render path (US2 extends it) — build in priority order
  - US3 and US4 depend on US1/US2 being functional (presets serialize engine state; expression needs voices) but are independent of each other — can proceed in parallel
  - US5 styles the editor built in US2/US3/US4 — last story
- **Polish (Phase 8)**: depends on all user stories

### User Story Dependencies

- **US1 (P1)**: Foundational only — no cross-story dependencies
- **US2 (P1)**: extends US1's engine/processor; independently testable via its own suites
- **US3 (P2)**: needs US2's complete registry (presets serialize all 38 values); independent of US4
- **US4 (P2)**: needs US1 voices + US2 depth parameters; independent of US3
- **US5 (P3)**: styles the editor surface built across US2–US4

### Within Each User Story

Tests first (RED) → core implementation → plugin/UI integration → OpenStudio journey evidence → checkpoint

### Parallel Opportunities

- Phase 1: T002, T003, T004, T005 in parallel
- Phase 2: T008, T009, T010, T011 in parallel (after T006/T007)
- Each story's test tasks ([P]) run together before its implementation tasks
- US3 and US4 phases can run in parallel (different files/modules) once US2 lands
- All OpenStudio journeys are independent scripts — parallelizable

---

## Parallel Example: User Story 1

```bash
# Launch all US1 tests together (write first, observe RED):
Task: "Reference parity fixtures + tests/reference/ParityTests.cpp"
Task: "tests/unit/VoiceRouterTests.cpp"
Task: "tests/integration/LifecycleTests.cpp"

# Then implement sequentially (shared engine path):
Task: "src/core/Engine.cpp render path" → "src/core/AdapterSampleRate.h" → "src/core/VoiceRouter" → "src/plugin/MidiInput + PluginProcessor"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Complete Phase 1 (Setup) + Phase 2 (Foundational)
2. Complete Phase 3 (US1) — tests RED first, then GREEN
3. **STOP and VALIDATE**: play the instrument in a host; parity + lifecycle + rate sweep green; OpenStudio `insert-and-play` evidence
4. A playable, parity-verified instrument ships value on its own

### Incremental Delivery

- +US2 → fully shapeable instrument (every control automatable)
- +US3 → dependable preset workflow (save/restore/travel)
- +US4 → performance-grade expression
- +US5 → family-polished editor
- Polish → soak + CI + definition-of-done

### Parallel Team Strategy

After Phase 2: Developer A → US1+US2 (engine path); Developer B → US3 (state/presets) once registry frozen; Developer C → US4 (MIDI/expression) after US1; US5 after US2–US4 merge.

---

## Notes

- [P] tasks = different files, no dependencies on incomplete tasks
- [Story] label maps tasks to spec.md user stories for traceability
- Constitution gates embedded: validator every build (T010), lifecycle test per state/audio change (T014), soak (T055), warnings-as-errors CI (T054)
- Verify tests FAIL before implementing; commit after each task or logical group
- Avoid: same-file conflicts in parallel sets, cross-story dependencies that break independence