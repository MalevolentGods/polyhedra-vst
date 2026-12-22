# Phase 1 Data Model: Polyhedra / Elements VST3

**Branch**: `001-polyhedra-vst3-instrument` | **Date**: 2026-12-21

Entities, fields, relationships, validation rules, and state transitions for the Polyhedra plugin. Serialization formats live in `contracts/` (preset-format, state-serialization); this document defines the domain.

## Entities

### Parameter

A single controllable quantity of the engine. One registry, 40 entries (full table: `contracts/parameters.md`).

- **id**: stable integer (host automation id) and ASCII name (e.g., `Resonator Damping`).
- **section**: `exciter | resonator | modulation | space | performance`.
- **kind**: `continuous | stepped | action`.
- **range/default/law**: min, max, default, display law (linear, bipolar, stepped-3 for resonator model, stepped-2 for engine mode / MPE mode).
- **automatable**: true for all 40 (FR-005); actions (panic) are not parameters.
- **value**: current float in native units (0–1 patch space for Elements fields; ±1 for depths; 1–4 polyphony; ±24 semitones bend range).

Validation: registry is immutable at runtime; unknown id on automation/state load → ignored + counted (corruption handling, FR-012).

### PatchState

Complete, ordered snapshot of all 40 parameter values — the unit of preset/project persistence.

- **values[40]**: native-unit floats/enums in registry order.
- **schemaVersion**: integer; monotonic; unknown version → reject per FR-012.
- Equality: exact float equality required for round-trip claims (SC-003/SC-006) — serialization is binary, so restore is bit-exact.

### Voice

One active engine voice responding to a note (engine-internal; observed, not directly controlled).

- **note**: MIDI pitch (float, fractional allowed via bend/mono glide).
- **velocity**: 0–1, strike intensity mapping (FR-004).
- **pressure**: 0–1 per-note under MPE; shared value otherwise.
- **bendOffset**: semitones per-note (MPE) or global.
- **age / activity**: allocation order and gate/decay state (for stealing and metering).

Constraints: ≤4 simultaneously gated+decaying voices (FR-006); stealing policy = oldest released first, then oldest gated; never steals a gate to play the same pitch (retrigger instead).

### PerformanceInput (per block)

MIDI-derived control stream fed to the engine: gate/trigger, note, velocity, pressure (per-note or shared), bend (per-note or global), modulation wheel, host tempo (FR-016). Produced by the shell's MIDI mapper (`contracts/midi-mapping.md`); consumed by the core. Core accepts it without host concepts (constitution I).

### Preset

Named PatchState with provenance.

- **name**: user-visible; unique within its library.
- **origin**: `factory` (read-only, bundled) | `user` (mutable).
- **metadata**: author, notes, category (`bowed | blown | struck | resonant | space` — FR-008 categories).
- **body**: PatchState blob (preset-format contract).

Factory presets: ≥20, bundled as resources in the same container format; validated at build time.

### PresetBank (library)

- **factoryBank**: read-only, loaded from resources; never written.
- **userBank**: per-user directory, add/rename/overwrite/delete; survives sessions/projects (FR-010).
- **export/import**: user presets ↔ portable files; import validates digest+version, then inserts into userBank (cross-platform identical file, SC-006).

### ProjectState

The host-stored serialization of one plugin instance (FR-011): schemaVersion + PatchState + UI face state (editor size, last preset name — non-sonic, best-effort restore). Identical bytes on macOS and Windows.

### MeterSnapshot

Audio→editor telemetry, lock-free copy at ~30 Hz: master level, per-voice activity, exciter/resonator energy (from pristine `exciter_level()`/`resonator_level()`), drives GeometryView motif (FR-014). Never blocks the audio thread (R10).

## Relationships

- Parameter IDs 0..39 → PatchState (registry order defines PatchState layout).
- PatchState 1:1 → Preset body; Preset N:1 → PresetBank; user Preset ↔ portable file (lossless, digest-verified).
- PerformanceInput → Voice(s) via VoiceRouter (MIDI mapping contract); Voice(s) → engine Part (4 max).
- MeterSnapshot ← audio thread; → editor only.

## State transitions

### Voice lifecycle
`idle → gated (note-on) → gated+expression (pressure/bend) → released (note-off, resonator tail) → idle (tail done or stolen)`.
Voice stealing (edge case): steal oldest `released`, else oldest `gated`; stolen voice ramps out over one sub-block (no click, US4-3).

### Preset lifecycle
`factory default → edited (dirty) → saved as user preset → exported to file → imported elsewhere`.
Preset switch during audio: decode off-thread → atomic publish at block boundary → envelope-preserving parameter transition (no clicks, US3-4). Dirty state resets on switch; switching away with unsaved edits prompts (editor-level, not audio-path).

### Plugin lifecycle (constitution gate 4)
`load → init (allocate buffers/voices/reverb by SR) → play → parameter change / preset change → SR or buffer change (re-init engine, restore parameters, no click) → unload (flush held notes as clean note-offs, free resources)`.
Every change to state/init/audio path re-runs this scenario on both platforms.

### Corruption handling
`read blob → verify magic+version+digest → ok: apply` / else `bad: keep current state, surface "preset/state invalid" notice, continue running` (FR-012; never crash, never half-apply).

## Invariants (test-enforced)

1. PatchState round-trip is bit-exact across platforms (SC-003/SC-006).
2. ≤4 voices active at any time; no stuck notes after any lifecycle event (FR-006/FR-022).
3. Audio thread performs no allocation/lock/IO after init (constitution IV — asserted by ASAN/TSAN presets + code review gate).
4. Meter/preset/state reads from the audio thread are lock-free and wait-free for the writer path used.
5. Factory presets are immutable at runtime; user operations never mutate factory bodies.
6. All 40 parameters restorable to exact defaults from `EngineParams.h` (SC-002 default parity).