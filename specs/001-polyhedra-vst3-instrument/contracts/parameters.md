# Contract: Parameter Registry

**Scope**: The complete, canonical set of host-automatable parameters (FR-005, SC-002). Registry order defines `PatchState` layout and is **frozen** for v1 (append-only in later versions, per state-serialization contract). Elements patch fields use native 0–1 patch space; "Depth" parameters are bipolar −1…+1 and mirror the hardware panel's attenuverters (they scale how strongly per-note pressure/modulation gestures modulate their target control — FR-004, research R6).

Registry ids 0–37 (38 parameters), grouped by editor section (FR-017):

## Exciter (ids 0–14)

| Id | Name | Kind | Range | Default | Maps to |
|----|------|------|-------|---------|---------|
| 0 | Exciter Envelope Shape | continuous | 0–1 | 0.5 | `exciter_envelope_shape` |
| 1 | Bow Level | continuous | 0–1 | 0.8 | `exciter_bow_level` |
| 2 | Bow Timbre | continuous | 0–1 | 0.5 | `exciter_bow_timbre` (cap 0.9995 per cv_scaler) |
| 3 | Bow Timbre Depth | continuous | −1…+1 | 0 | attenuverter → id 2 response |
| 4 | Blow Level | continuous | 0–1 | 0.0 | `exciter_blow_level` |
| 5 | Blow Meta | continuous | 0–1 | 0.2 | `exciter_blow_meta` (hardware smoothing lp 0.05; value range 0–0.9995 — see ingest table) |
| 6 | Blow Meta Depth | continuous | −1…+1 | 0 | attenuverter → id 5 |
| 7 | Blow Timbre | continuous | 0–1 | 0.3 | `exciter_blow_timbre` |
| 8 | Blow Timbre Depth | continuous | −1…+1 | 0 | attenuverter → id 7 |
| 9 | Strike Level | continuous | 0–1 | 0.8 | `exciter_strike_level` |
| 10 | Strike Meta | continuous | 0–1 | 0.2 | `exciter_strike_meta` |
| 11 | Strike Meta Depth | continuous | −1…+1 | 0 | attenuverter → id 10 |
| 12 | Strike Timbre | continuous | 0–1 | 0.5 | `exciter_strike_timbre` |
| 13 | Strike Timbre Depth | continuous | −1…+1 | 0 | attenuverter → id 12 |
| 14 | Signature | continuous | 0–1 | 0.5 | `exciter_signature` (hidden on hardware panel) |

## Resonator (ids 15–24)

| Id | Name | Kind | Range | Default | Maps to |
|----|------|------|-------|---------|---------|
| 15 | Resonator Geometry | continuous | 0–1 | 0.35 | `resonator_geometry` |
| 16 | Geometry Depth | continuous | −1…+1 | 0 | attenuverter → id 15 |
| 17 | Resonator Brightness | continuous | 0–1 | 0.5 | `resonator_brightness` |
| 18 | Brightness Depth | continuous | −1…+1 | 0 | attenuverter → id 17 |
| 19 | Resonator Damping | continuous | 0–1 | 0.6 | `resonator_damping` |
| 20 | Damping Depth | continuous | −1…+1 | 0 | attenuverter → id 19 |
| 21 | Resonator Position | continuous | 0–1 | 0.3 | `resonator_position` |
| 22 | Position Depth | continuous | −1…+1 | 0 | attenuverter → id 21 |
| 23 | Resonator Model | stepped | 0–2 | 0 (Modal) | `RESONATOR_MODEL_*`: Modal / String / Strings |
| 24 | Coarse Transposition | stepped | −24…+24 st | 0 | module `POT_RESONATOR_COARSE` (integer) |

## Modulation (ids 25–26)

| Id | Name | Kind | Range | Default | Maps to |
|----|------|------|-------|---------|---------|
| 25 | Modulation Speed | continuous | 0–1 | 0.5 | `resonator_modulation_frequency` (rate-scaled at ingest, R3) |
| 26 | Modulation Strength | continuous | 0–1 | 0.0 | `resonator_modulation_offset` |

## Space (ids 27–30)

| Id | Name | Kind | Range | Default | Maps to |
|----|------|------|-------|---------|---------|
| 27 | Space | continuous | 0–2 | 0.5 | `space` (dry→spread→reverb continuum, part.cc) |
| 28 | Space Depth | continuous | −1…+1 | 0 | attenuverter → id 27 |
| 29 | Reverb Diffusion | continuous | 0–1 | 0.65 | `reverb_diffusion` |
| 30 | Reverb Low-Pass | continuous | 0–1 | 0.5 | `reverb_lp` |

## Performance (ids 31–37)

| Id | Name | Kind | Range | Default | Maps to |
|----|------|------|-------|---------|---------|
| 31 | Polyphony | stepped | 1–4 | 4 | FR-006; >1 caps resonator modes at 16 (R4) |
| 32 | Engine Mode | stepped | 0–1 | 0 (Normal) | Normal / Alternate (`Part::set_easter_egg`, R5) |
| 33 | Pitch Bend Range | stepped | 0–24 st | 2 | FR-013 |
| 34 | Velocity Depth | continuous | 0–1 | 0.8 | velocity → strike intensity (FR-004) |
| 35 | Pressure Depth | continuous | 0–1 | 0.7 | pressure → excitation energy (FR-004) |
| 36 | Mod-Wheel Routing | stepped | 0–2 | 0 (Energy) | Energy / Timbre / Energy+Timbre |
| 37 | MPE Mode | stepped | 0–1 | 0 (Auto) | Auto per-note detection / Off (shared expression) |

## Pristine ingest transfer functions (source-verified)

Sourced from `elements/cv_scaler.cc` BIND macro (`value = clamp(pot + attenuverter·cv, min, max)`, then one-pole lp) and `elements/dsp/part.cc`. The plugin has no CV path: the hardware attenuverter role is filled by the Depth parameters (research R6), so the value path is simply the clamped panel value.

**Value mapping (ids 0–30 patch fields)**: `patch = clamp(pluginValue, 0, cap)` with caps: **0.9995** for ids 2, 5, 7, 10, 15, 17, 19, 21; **0.995** for id 12 (Strike Timbre); **2.0** for id 27 (Space). Direct pass-through, no transform: ids 0, 1, 3, 4, 6, 9, 11, 13, 14, 29, 30. Depth ids (3/6/8/11/13/16/18/20/22/28) are plugin-side modulation scalers — they never touch `Patch` fields directly (see midi-mapping.md Pressure/ModWheel semantics).

**Smoothing parity**: hardware panel smoothing (one-pole lp coefficient in BIND) — none (1.0): ids 2, 7, 12, 17, 19; 0.05: ids 5, 10, 15; 0.01 (heavy): ids 21, 27. The plugin's per-parameter smoothing MUST mirror these coefficients for parity of feel (position and space glide noticeably on hardware).

**Modulation section**: id 25 Modulation Speed `v` → `patch.resonator_modulation_frequency = (0.4 + 0.8·v) / kSampleRate`, rate-scaled ×48000/sr at ingest (research R3); id 26 Modulation Strength `v` → `patch.resonator_modulation_offset = 0.05 + 0.1·v` (pristine part.cc:91–95).

**⚠️ Defaults parity (open decision — resolve before T012 fixtures)**: the Default column reflects characteristic-sound choices, not yet source-derived values. SC-002 requires the default patch to reproduce the module's default sonic behavior. Two candidates: (a) **panel-at-noon** — every 0–1 parameter defaults to 0.5, Space 0.5 (the hardware panel centered); (b) pristine `Part::Init` values (part.cc:53–54 correspond to Speed 0.125 / Strength 0.5). Pin one canonically before generating reference fixtures; recommended: panel-at-noon for user predictability, with the reference test asserting equivalence to the module's centered-panel render.

## Rules

1. **Ordering**: registry order is serialization order (`PatchState.values[38]`); never reorder within a schema version; new parameters append only.
2. **Total**: `Engine::parameterCount() == 38`; PatchState carries 38 values.
3. **Defaults**: factory default PatchState = the "Default" column; must reproduce the module's default sonic behavior (SC-002) — captured by the reference test at default settings.
4. **Automation**: all 38 automatable; stepped parameters quantize on display and on automation write (FR-005/FR-019).
5. **Naming**: display names above are canonical (UI + host); no synonyms elsewhere in the codebase.
6. **Panic / metering**: actions and telemetry, not parameters (FR-014/FR-015; data-model.md MeterSnapshot).
7. **Unknown ids** in automation or state: ignored, counted, surfaced in the corruption notice (FR-012).