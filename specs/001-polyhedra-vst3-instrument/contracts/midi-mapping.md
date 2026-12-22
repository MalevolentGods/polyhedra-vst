# Contract: MIDI Mapping & Voice Routing

**Scope**: How the plugin shell translates host MIDI into `VoiceEvent`s and routes them to the core (`src/plugin/MidiInput` + `src/core/VoiceRouter`). The core receives pre-mapped, host-agnostic events only (constitution I).

## Channel model & MPE detection (FR-004, FR-013)

- **Auto mode (default)**: the shell watches incoming streams. If note events arrive on multiple MIDI channels per-note-bend/pressure semantics (MPE lower/upper zone pattern: ≥2 distinct channels carrying notes within one detection window, or explicit RPN MPE messages), the router switches to **per-note mode**; otherwise it stays in **shared mode**. Switching is glitch-free: per-note state initializes from the shared values currently held.
- **Off mode**: everything is shared mode, module-style (one pressure value, one bend value across all sounding voices).
- MPE zone configuration (RPN 0/6) is honored when present; otherwise channel membership is inferred per detection rules above.

## Event mapping

| Host MIDI | VoiceEvent | Native units |
|-----------|------------|--------------|
| Note On (ch) | `NoteOn` | `note` 0–127; `value` = velocity scaled by **Velocity Depth** (id 34): linear map `v' = clamp(v · (depth / 0.8), 0, 1)` — unity gain at the default depth 0.8, ×1.25 at full depth, silent mapping at depth 0 (no saturation of the default response; FR-004 "as on the original module") |
| Note Off (ch) | `NoteOff` | note; matching per-note in per-note mode, any-voice-in-pitch in shared mode |
| Channel/Polymorphic Pressure (ch) | `Pressure` | 0–1, scaled by **Pressure Depth** (id 35); per-note in per-note mode, else shared across active voices |
| Pitch Bend (ch) | `Bend` | semitones: `(value−8192)/8192 · Pitch Bend Range (id 33)`; per-note in per-note mode, else global |
| CC 1 (Mod Wheel) | `ModWheel` | 0–1; routed by **Mod-Wheel Routing** (id 36): Energy → acts as pressure source; Timbre → modulates exciter timbres via section depths; Energy+Timbre → both |
| CC 123 | `AllNotesOff` | releases all voices cleanly (natural tails, FR-015/FR-022) |

- **Velocity**: strike excitation intensity (pristine `strike_strength` path) — the clarified spec default mapping (FR-004).
- **Pressure**: excitation energy — feeds the `PerformanceState.strength` path (module's pressure CV behavior), scaled by Pressure Depth and each section's Depth parameters (ids 3/6/8/11/13/16/18/20/22/28).

## Voice routing (FR-006, ≤4 voices)

- Allocation via stmlib `voice_allocator` semantics over the 4 engine voices: most-recent note wins a free voice; when none are free, steal order = oldest released voice → oldest gated voice; retrigger of an already-sounding pitch reuses that voice (no self-steal).
- Per-note mode: channel+key identifies a voice; shared mode: key identifies a voice (module behavior).
- **Mono (Polyphony = 1)**: highest-note-last-pressed priority with note-stack memory; release returns to previous held note (musical mono legato), module gate behavior for retrigger.
- Events are dispatched at their host sample offsets. A cold start begins on the first note. During playback the DSP sees the latest values on the next 16-sample tick at 32 kHz. Each slot latches one attack per tick, including short gates. A stolen or repeated polyphonic note re-arms the gate detector.
- CC 1 also drives Pitch FM independently of timbre and energy routing. The full-wheel pitch change is the value of parameter 39 in semitones.

## Host tempo (FR-016)

Host tempo/BPM is delivered to the shell; time-based behaviors that benefit (envelope-shape character in Alternate mode) accept it; basic operation never requires it (FR-016). Tempo changes never interrupt the audio path.

## Lifecycle rules (edge cases)

- MIDI before audio start: events queue in a bounded pre-roll buffer (drop-oldest, never unbounded — spec edge case), flushed into the first render block.
- Unload with held notes: shell emits `NoteOff`/`AllNotesOff` flush so the host sees no stuck notes (FR-022).
- SR/buffer change: no MIDI state loss; held-note + expression state survives re-init (lifecycle gate).

## Testability

`tests/unit/` drives the router with synthetic streams (MPE chord with per-note pressure divergence — US4-5; shared-mode fallback; voice-steal storms — US4-3; mono legato). Deterministic, seeded, no host required.