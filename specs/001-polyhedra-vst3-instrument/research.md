# Phase 0 Research: Polyhedra / Elements VST3

**Branch**: `001-polyhedra-vst3-instrument` | **Date**: 2026-12-21

Research resolved every open technical question against (a) the pristine Elements source (`~/Projects/coding/external/eurorack/elements`), (b) the family conventions in `marbls-vst` and `cumulus`, and (c) the constitution. Each decision below was verified in source — no speculation.

## R1 — Plugin shell framework

**Decision**: JUCE (vendored, pinned) hosting the vendored official VST3 SDK; plugin target is the VST3 instrument category only.

**Rationale**: Both siblings (MARBLS, CUMULUS) ship VST3 through a pinned JUCE + vendored vst3sdk tree with family `cmake/` machinery (`Apple.cmake`, `Windows.cmake`, `Vst3Sdk.cmake`, `WindowsValidator.cmake`). Reusing it transfers the validator gate, packaging, and install tooling directly, and the editor can share the `InstrumentStyle` look-and-feel approach for family cohesion (spec FR-017/US5).

**Alternatives considered**: Raw VST3 SDK with custom GUI toolkit — rejected: abandons family cohesion and re-implements editor plumbing; iPlug2 — rejected: no family precedent, no tooling reuse.

## R2 — Elements core acquisition & pinning

**Decision**: Vendor the `elements/` subtree from `pichenettes/eurorack` @ `f4cfa7697095a28d292bff758beb51deb49b5a86` (last commit touching elements; same commit MARBLS pins as `MARBLES_PRISTINE`) plus `stmlib` pristine @ `e3bd7c9cc00e4364166f9905c0509b6ffd0535ec` (MARBLS `STMLIB_PRISTINE` pin). Include generated `resources.cc` (~1.6 MB lookup tables, `SAMPLE_RATE = 48000` baked into `lut_midi_to_f_*`). No source modifications — wrap only.

**Rationale**: Constitution requires versioned, reproducible third-party code and forbids ad-hoc forks. Pinning the exact commit MARBLS already qualifies gives shared review history; MIT licensing permits AGPL incorporation with preserved notices (FR-023).

**Alternatives considered**: Runtime fetch (rejected: non-reproducible, violates constraints); hand-port with edits (rejected: fork maintenance + parity loss).

## R3 — Sample-rate adaptation (44.1–192 kHz)

**Decision**: Native-rate processing. The core adapter scales all normalized-frequency quantities by `ratio = 48000 / host_sr` before they reach pristine code:
- Voice pitch input: pristine computes normalized frequency via `lut_midi_to_f_*` (tables divided by 48000 — verified in `resources/lookup_tables.py`). The adapter multiplies the resulting normalized frequency by `ratio`, giving identical absolute Hz at every rate (FR-007, FR-003).
- Envelope (`MultistageEnvelope::set_adsr` rates) and internal modulation LFO (`resonator_modulation_frequency/offset`): scaled by `ratio` at parameter ingest.
- Reverb `FxEngine<32768, FORMAT_16_BIT>`: delay network length in samples defines echo time; buffer sized ∝ SR at Init (32768 at 48 kHz, ×2 at 96 kHz, ×4 at 192 kHz) via template instantiation dispatch, preserving reverb character (buffer ≤ 256 KB, preallocated — constitution IV).

**Rationale**: Elements' DSP is internally sample-rate-relative (resonator clamps partials at normalized 0.49; SVFs take normalized frequency), so a single multiplicative correction restores absolute pitch and time constants at any host rate with zero resampling latency/CPU. Bit-exact parity with the hardware reference is enforced at 48 kHz where `ratio == 1` (reference tests, R7); pitch accuracy is asserted at 44.1/88.2/96/176.4/192 kHz.

**Alternatives considered**: Fixed internal 48 kHz engine + boundary resampler — rejected: adds latency, CPU, and an audible resampling stage for zero parity gain at 48 kHz; accept-SR-drift — rejected: violates FR-007 pitch accuracy.

## R4 — Polyphony & voice architecture

**Decision**: Raise `kNumVoices` 1→4 in the adapter's engine configuration (Part already carries per-voice `note_[]`, gate handling, and the easter-egg `ominous_voice_[]` array); cap resonator resolution at 16 modes when polyphony > 1, per the upstream comment in `elements/dsp/part.h` ("polyphony is actually possible, but you have to reduce the number of modes to 16"). Default polyphony 4 (spec clarification); MIDI note routing via stmlib `note_stack` + `voice_allocator` (already in the vendored stmlib tree).

**Rationale**: The spec (clarified) requires max 4 voices, default 4, hardware-parity framing — this is exactly the upstream polyphony scheme, not a fork. Mode cap keeps CPU inside the 5% budget (SC-009) and matches the module's own tradeoff; sonic delta vs mono is documented and covered by reference tests at both 1- and 4-voice settings.

**Alternatives considered**: Multiple independent Part instances — rejected: reverb/diffuser and patch state are Part members; N Parts would need N reverb buffers and diverge from upstream voice management; >4 voices — rejected: contrad clarified hardware-parity scope.

## R5 — Easter-egg alternate voice (OminousVoice)

**Decision**: Surface as a first-class user-selectable engine mode ("Alternate voice" parameter, Normal | Alternate), mapping directly to `Part::set_easter_egg`. Exposed as an automatable parameter (spec assumption; parity requirement).

**Rationale**: `Part::Process` already dispatches to `ominous_voice_[]` per voice when the flag is set — zero core changes, full parity.

## R6 — Parameters & panel mapping (canonical set)

**Decision**: 35 automatable parameters (see `contracts/parameters.md`), derived by tracing `cv_scaler.cc` pot/CV bindings into `Patch`/`PerformanceState`:
- Exciter: envelope shape; bow/blow/strike level, timbre, meta (blow/strike) each 0–1; signature (patch field, hidden on hardware).
- Resonator: geometry, brightness, damping, position; model selector (Modal | String | Strings — verified enum `RESONATOR_MODEL_*`, 3 states); coarse transposition (module's `POT_RESONATOR_COARSE` quantized offset).
- Modulation: internal-modulation speed & strength (patch `resonator_modulation_frequency/offset`).
- Space: space amount 0–2, reverb diffusion, reverb LP (patch fields).
- Mod-depth attenuverters (10 on hardware: bow timbre, blow meta/timbre, strike meta/timbre, geometry, brightness, damping, position, space): exposed as bipolar −1..+1 "depth" parameters driving the pressure/modulation response of their target control — this is the module's attenuverter behavior translated to MIDI expression (FR-004).
- Performance/meta: polyphony (1–4, default 4), engine mode (Normal | Alternate), pitch-bend range (±2 semitones default), velocity depth, pressure depth, modulation-wheel routing (energy/timbre), MPE mode (Auto | Off).
- Metering (exciter/resonator/level) and panic are outputs/actions, not parameters.

**Rationale**: SC-002 demands no missing user-facing control; this enumeration is exhaustive against `patch.h` (all 20 fields) + the panel's pots/attenuverters/coarse.

**Alternatives considered**: Hiding attenuverters behind one "mod depth" macro — rejected: breaks SC-002 parity promise.

## R7 — Parity & verification strategy

**Decision**: Layered, proportional tests (constitution V):
1. **Reference parity (48 kHz)**: Python fixture harness (CUMULUS pattern: `generate.py`/`reference.py`/`reproducibility.py`, seeded) renders musical phrases through the pristine Elements Part (compiled unmodified in `third_party`) and through the Polyhedra core; C++ reference tests assert bit-exact (or ≤ε float) equality for identical parameter streams. This captures FR-020/SC-007 mechanically, not by ear.
2. **Rate sweep**: pitch-tracking assertions (note→Hz within 1 cent) at 44.1/48/88.2/96/176.4/192 kHz; reverb-time character bounds.
3. **Lifecycle**: init → play → parameter change → SR/buffer change → preset load → unload, in-process (integration tests) and scripted in OpenStudio (R8).
4. **Validator**: SDK validator on every build (family scripts).
5. **Soak**: 4-hour scripted musical session in host (SC-004) with memory tracking.

**Rationale**: Tests are deterministic, seeded, and limited to real-world musical scenarios; no exhaustive sweeps.

## R8 — Host qualification (OpenStudio + mainstream)

**Decision**: Reuse the CUMULUS `tools/host/` pattern: journey scripts (`.js`) driven through the locally installed OpenStudio DAW (v0.1.09) for insertion, automation, multi-instance, transport/record, save/reopen, and editor-open scenarios; plus family `install-plugin.py`-style installation of the built `.vst3`. Release candidates additionally exercised in mainstream hosts per constitution gate 6.

**Rationale**: Verified working precedent in CUMULUS artifacts (probe/insertion/automation/instances profiles with recorded evidence); satisfies the spec's development-environment assumption while keeping the plugin host-agnostic.

## R9 — Presets & state serialization

**Decision**: One canonical binary serialization of all parameter values (little-endian, versioned, digest-checked — see `contracts/preset-format.md` and `contracts/state-serialization.md`). Host project state = the same blob wrapped in the plugin's state chunk; portable preset file = header + blob + digest; factory presets ship as resources in the identical container (validated at build time by a generated-checksum test). Corruption/unknown-version → safe default + user notification (FR-012).

**Rationale**: One serializer = one code path = identical cross-platform round-trip (SC-003/SC-006); digest catches corruption; the family's `PortablePreset`/`StateCodec` pattern (commit-gated durable writes, error taxonomy) is adopted in simplified, sample-free form — Polyhedra presets contain no PCM data.

**Alternatives considered**: JSON presets — rejected: float round-trip text formatting risks exactness; family precedent is binary+digest.

## R10 — Real-time safety & threading model

**Decision**: Audio thread: pristine engine + parameter smoothing only; no allocation (all buffers/voices/reverb preallocated at Init; reverb buffer sized by SR per R3), no locks (lock-free parameter/mailbox handoff, family `CommitGate` pattern simplified), no file I/O. Preset load/decode, bank refresh, and meter serialization happen on a worker/editor thread; results published to the audio thread atomically (double-buffer swap at block boundary). MIDI-in-before-audio and unload-with-held-notes handled by the lifecycle test (spec edge cases).

**Rationale**: Constitution IV; block dispatch in ≤24-sample sub-blocks matches pristine `kMaxBlockSize` and the envelope's per-block increment design (verified in `voice.cc`).

## R11 — Editor & visual design

**Decision**: JUCE editor with a `PolyhedraStyle` LookAndFeel following the family ink palette (background `#10121E`, panel `#1B2033`, raised `#252B42`, text `#F0EEE9`, muted `#ADB5CC`, line `#394158`; accents mint/coral/violet/gold) but with its own identity: polyhedral geometry motif in an activity view, distinct accent assignment per section, family typography. Resizable within bounded min/max (planning deferral from spec), cached paths rebuilt on resize only (MARBLS `GeometryView` discipline). Metering drives the motif + numeric level readout (FR-014).

**Rationale**: US5 cohesion-without-copy requirement; verified family palette in MARBLS `InstrumentStyle.h`. Editor resize bounds (pinned 2026-12-21, resolves the spec's "reasonable bounds"): **800×520 px minimum, 1600×1040 px maximum** (logical pixels, 2× linear headroom, free proportional resize within bounds); enforced by `tests/unit/EditorLayoutTests.cpp`.

## R12 — Build system & CI

**Decision**: CMake ≥3.27.6, C++20, warnings-as-errors, family `CMakePresets.json` set (`dev`, `asan`, `tsan`, release; macOS + Windows), `scripts/verify-pins.py` guarding dependency hashes (MARBLS pattern), CTest across unit/reference/integration/qualification.

**Rationale**: Direct tooling reuse; constitution constraints (single build definition, reproducible deps).

## NEEDS CLARIFICATION resolution

All former unknowns from the spec/plan technical context are resolved above; none remain. Open items deliberately deferred to `/speckit.tasks`: exact factory-preset curation list (target ≥20, R6/R9 define the format), editor min/max pixel bounds (bounded, testable per SC-008).