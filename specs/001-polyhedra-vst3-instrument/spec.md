# Feature Specification: Polyhedra — Elements-Based VST3 Instrument

**Feature Branch**: `001-polyhedra-vst3-instrument`

**Created**: 2026-12-21

**Status**: Draft

**Input**: User description: "Create a cross platform VST3 plugin named Polyhedra, published by Malevolent Gods, based on the Elements module. It should have all the same functionality, engines, features, etc but adapted for use in a DAW. It should function like any classic DAW instrument plugin in terms of supporting presets, interface, etc. The visual design should be inspired by that of its sibling plugins. They shouldn't look exactly the same but should form a cohesive visual design."

## Clarifications

### Session 2026-12-21

- Q: What should Polyhedra's maximum polyphony (simultaneous sounding notes) be, and what should the out-of-the-box default be? (FR-006) → A: Hardware parity — maximum 4 simultaneous voices (the original module's own limit), default 4.
- Q: What measurable CPU budget should Polyhedra meet when running a full 4-voice instance with reverb at 48 kHz? (FR-022 / SC-004) → A: Under 5% of one modern CPU core.
- Q: Should Polyhedra support MPE (per-note pressure and per-note pitch bend) in its first release, or only module-style shared single-channel expression? (FR-004 / FR-013) → A: MPE in v1 — per-note pressure and pitch bend, with automatic fallback to shared single-channel expression.
- Q: How portable should user presets be — locked inside the plugin's own library, or exportable as files users can back up and share? (FR-010 / SC-006) → A: Export/import — user presets can be saved to portable preset files and re-imported (backup, sharing, cross-platform transfer).
- Q: What license should Polyhedra carry, given its synthesis core is derived from the MIT-licensed Elements code? → A: AGPL-3.0-only, matching the sibling plugins, with Elements' MIT copyright notices preserved in attribution.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Play Polyhedra from a MIDI track in a DAW (Priority: P1)

A producer inserts Polyhedra on an instrument track in their DAW, plays notes on a MIDI keyboard, and hears the Elements physical-modeling synthesis engine respond: notes trigger resonant, excitated sounds (bowed, blown, struck behavior) with natural pitch tracking, velocity response, and release tails. The plugin behaves like any classic DAW instrument: it loads, receives MIDI, outputs stereo audio, and survives transport start/stop without clicks or dropouts.

**Why this priority**: Making sound from MIDI is the product's entire reason to exist; without this, no other feature has value.

**Independent Test**: Can be fully tested by loading the plugin on an instrument track, playing held notes and short staccato notes, and verifying audible, in-tune, velocity-responsive synthesis — and delivers a playable instrument.

**Acceptance Scenarios**:

1. **Given** an empty instrument track in a host on macOS or Windows 11, **When** the user inserts Polyhedra, **Then** the plugin loads without errors and is recognized as an audio instrument.
2. **Given** Polyhedra is loaded with default settings, **When** the user plays a MIDI note, **Then** a sound is produced at the expected pitch (standard tuning), with the note's velocity influencing the excitation intensity as on the original module.
3. **Given** a note is sounding, **When** the note is released, **Then** the sound decays naturally (the resonator's tail is preserved, not truncated abruptly).
4. **Given** the user plays overlapping notes, **When** polyphony is available, **Then** each sounding note is sustained independently without cutting off previously held notes.
5. **Given** the host changes sample rate or buffer size mid-session, **When** playback continues, **Then** the plugin keeps producing correct-pitched, artifact-free audio.

---

### User Story 2 - Shape the sound with the complete Elements parameter set (Priority: P1)

A sound designer opens Polyhedra's editor and finds every synthesis control from the original Elements module laid out as an on-screen interface: the three excitation families (Bow, Blow, Strike) each with level, timbre, and character controls, the excitation envelope shape, the signature/randomness control, the resonator section (geometry, brightness, damping, position), the internal modulation section (speed and strength), and the space/reverb section (diffusion, low-pass, space amount). Every control can be automated in the host and can be driven by MIDI performance expressions (pressure/modulation mapped to excitation energy).

**Why this priority**: The parameter set IS the instrument's identity; parity with the module is the core promise of the product.

**Independent Test**: Can be fully tested by moving each on-screen control and observing a corresponding, distinct change in the audio, then recording automation over a control and verifying the change replays identically — and delivers full sound-design parity with the original module.

**Acceptance Scenarios**:

1. **Given** Polyhedra's editor is open, **When** the user adjusts each excitation level (Bow, Blow, Strike), **Then** the character of the sound changes accordingly (sustained bowed energy, breathy blown noise, percussive strike impulses) and inaudible-at-zero levels silence that exciter's contribution.
2. **Given** a resonant sound is playing, **When** the user adjusts resonator geometry, brightness, damping, or position, **Then** the tone changes in the same direction and comparable manner as the original hardware module.
3. **Given** the internal modulation section is active, **When** the user raises modulation strength and changes modulation speed, **Then** the resonator pitch/color is audibly modulated at a periodic rate.
4. **Given** the user raises the space/reverb amount, **When** a note is played, **Then** a sense of acoustic space is added, with the reverb diffusion and low-pass controls shaping its texture.
5. **Given** a DAW automation lane is recorded while turning a control, **When** playback is repeated, **Then** the control reproduces the recorded movement and the audio matches.

---

### User Story 3 - Manage presets like a classic DAW instrument (Priority: P2)

A musician browses a built-in library of factory presets covering the module's classic sounds, saves their own edits as user presets, renames and organizes them, and loads them from a preset browser inside the editor. User presets can also be exported as portable files to back up, move between machines, or share, and imported back losslessly. The DAW project stores the current sound; reopening the project restores the exact sound, and switching presets never produces stuck notes or damaged audio.

**Why this priority**: Preset support is what makes it "function like any classic DAW instrument"; users expect to store and recall sounds as a baseline capability.

**Independent Test**: Can be fully tested by editing a sound, saving it as a named user preset, changing to another preset, saving/reopening the project, and verifying the sound returns exactly — and delivers dependable sound management.

**Acceptance Scenarios**:

1. **Given** a fresh instance of Polyhedra, **When** the user opens the preset browser, **Then** a library of factory presets is listed and selectable, and selecting one audibly changes the sound and updates the interface.
2. **Given** the user has edited a sound, **When** they save it as a named user preset, **Then** the preset appears in the user library and can be recalled in a new session.
3. **Given** a project with Polyhedra is saved and closed, **When** the project is reopened, **Then** the plugin restores the exact sound it had, including any automation assignments.
4. **Given** a preset is switching or the project is loading, **When** audio is running, **Then** no stuck notes, loud clicks, or crashes occur during the transition.
5. **Given** a user preset is exported on one platform and imported on the other (macOS ↔ Windows 11), **When** the imported preset is loaded, **Then** it reproduces the identical sound with all parameter values intact.

---

### User Story 4 - Perform with expressions, polyphony, and voice controls (Priority: P2)

A performer uses MIDI expression to play Polyhedra expressively: channel pressure or mod wheel drives excitation energy (the module's "pressure" behavior), pitch-bend glides pitch, and mod wheel/pedal gestures shape timbre. On MPE controllers, each held note carries its own pressure and bend, so chords can hold individual expressive shapes; ordinary keyboards fall back to shared expression with no loss of function. The user can set the instrument's polyphony and voice behavior to taste, and the interface provides a visual indication of activity (voice/level metering) so the performer can see the engine responding.

**Why this priority**: Expressive, physical-modeling performance is the module's hallmark; it elevates the plugin from a preset player to an instrument.

**Independent Test**: Can be fully tested by sending pressure/modulation/pitch-bend data while playing and observing expressive timbral changes, and by loading the engine with dense overlapping input at various polyphony settings without audio degradation — and delivers a performance-grade instrument.

**Acceptance Scenarios**:

1. **Given** a note is held, **When** the user raises channel pressure (aftertouch) or the mod wheel, **Then** excitation energy increases audibly, mimicking the module's pressure response, in a smooth, controllable way.
2. **Given** a note is sounding, **When** the user moves the pitch-bend wheel, **Then** pitch bends smoothly and returns to true pitch when the wheel is centered.
3. **Given** dense overlapping MIDI input (e.g., held chords plus fast notes), **When** the voice limit is reached, **Then** the engine handles voice stealing musically (no stuck notes, no runaway CPU, no loud artifacts).
4. **Given** the plugin is playing, **When** the user looks at the editor, **Then** a clear activity indication (level/voice metering) shows the engine's response in real time.
5. **Given** an MPE controller sends different pressure values to different held notes, **When** the user listens, **Then** each note's timbre responds independently while non-MPE keyboards still work with shared expression.

---

### User Story 5 - A polished, cohesive editor with the family look (Priority: P3)

The user opens the editor and sees a dark, elegant panel design that clearly belongs to the same family as the publisher's sibling instruments — same ink-dark background palette, same accent color system, same quality of knob/slider/button styling and typography — but with its own distinct identity (a polyhedral/geometric motif, its own accent arrangement) rather than a copy. The editor is resizable, scales cleanly on both platforms' displays, and remains fully legible.

**Why this priority**: Strong visual polish drives adoption and brand cohesion, but the product is usable without it; it can be refined after core sound and workflow are proven.

**Independent Test**: Can be fully tested by comparing screenshots of Polyhedra against sibling plugins (cohesive palette, distinct identity) and by resizing the editor across supported displays on both platforms — and delivers a professional, brand-consistent presentation.

**Acceptance Scenarios**:

1. **Given** the editor is open, **When** reviewed alongside the publisher's sibling plugins, **Then** it shares the same dark background/palette family and typographic voice while presenting its own distinct identity and layout.
2. **Given** the user resizes the editor window (including host-constrained sizes), **When** the editor redraws, **Then** all controls remain correctly laid out, legible, and clickable at each size.
3. **Given** the same project is opened on macOS and Windows 11, **When** the editor is compared, **Then** the visual presentation is substantially identical with no platform-specific visual defects.

---

### Edge Cases

- What happens when the host loads the plugin with a project created on the other platform? The sound and preset state must restore identically.
- What happens when MIDI input arrives before audio processing starts (e.g., a note-on during preload)? The engine must not hang, play a stuck note, or leak voices.
- What happens when the host requests an extreme sample rate (e.g., 44.1–192 kHz) or very small buffer sizes (e.g., 32 samples)? The engine must remain stable and pitch-accurate.
- What happens when all exciter levels are set to zero? The output must silence rather than produce an uncontrolled drone.
- What happens when a preset file is corrupted or from a newer version? The plugin must fail gracefully (keep a safe default sound, notify the user) rather than crash.
- What happens when automation writes to a control while the user is simultaneously dragging it? The user's gesture must win during the drag with no jumping or glitching.
- What happens when the plugin is unloaded while notes are held? No stuck notes may remain in the host, and shutdown must be clean.

## Requirements *(mandatory)*

### Functional Requirements

**Instrument core**

- **FR-001**: The plugin MUST be loadable as a VST3 audio instrument in mainstream hosts on macOS and Windows 11, advertising itself as "Polyhedra" published by "Malevolent Gods".
- **FR-002**: The plugin MUST reproduce the Elements module's synthesis architecture: exciter (bow, blow, strike paths with level/timbre/character controls and an excitation envelope shape), resonator (geometry, brightness, damping, position), internal modulation (speed, strength), and space/reverb (diffusion, low-pass, amount).
- **FR-003**: The plugin MUST respond to standard MIDI note on/off with 1 volt-per-octave-equivalent pitch tracking at equal temperament (A440 reference), including the module's note-range behavior.
- **FR-004**: The plugin MUST map MIDI velocity to strike/excitation intensity and map channel pressure or mod wheel to the module's pressure/energy behavior, with the mapping depth adjustable by the user. Under MPE input (per-note channels), pressure and expression are applied independently per note; without MPE, expression is shared across all sounding voices (module-style behavior).
- **FR-005**: The plugin MUST expose every user-relevant Elements parameter as a host-automatable parameter with meaningful names, ranges, and default values matching the module's behavior.
- **FR-006**: The plugin MUST support user-adjustable polyphony from 1 (monophonic) up to a maximum of 4 simultaneous voices — matching the original module's multi-voice limit — with a factory default of 4, and voice stealing when the limit is reached (per User Story 4's acceptance behavior: no stuck notes, no runaway CPU, no loud artifacts).
- **FR-007**: The plugin MUST process audio glitch-free across the sample rates and buffer sizes hosts commonly use (44.1–192 kHz; buffer sizes from 32 samples up), maintaining pitch accuracy at all rates.

**Presets & state**

- **FR-008**: The plugin MUST ship with a factory preset library that demonstrates the module's characteristic sounds (bowed, blown, struck, resonant-percussive, and space-heavy categories).
- **FR-009**: The plugin MUST provide an in-editor preset browser that lists factory presets and user presets, supports loading, and reflects the currently selected preset.
- **FR-010**: The plugin MUST let users save, rename, and overwrite their own user presets, stored per-user and available across sessions and projects. Users MUST also be able to export a user preset to a portable preset file and import such files back, with the same file restoring the identical sound on both macOS and Windows 11 (backup, machine-to-machine transfer, and sharing).
- **FR-011**: The plugin MUST serialize its complete state (all parameter values) into the host project and restore it exactly when the project reloads, identically on both platforms.
- **FR-012**: The plugin MUST handle corrupted or incompatible state gracefully: fall back to a safe default and inform the user rather than crash.

**Performance & expression**

- **FR-013**: The plugin MUST support pitch-bend with standard range and smooth, artifact-free response, applied per note under MPE input and globally otherwise.
- **FR-014**: The plugin MUST provide a visible real-time activity indication (audio level / voice activity) in the editor.
- **FR-015**: The plugin MUST provide a panic/quiet action available from the editor that immediately silences all voices.
- **FR-016**: The plugin MUST accept MIDI clock-derived tempo information from the host where the module's time-based behaviors (e.g., envelope shape character) benefit from it, without requiring it for basic operation.

**Interface**

- **FR-017**: The editor MUST present all FR-002 controls on a single main panel, organized into the module's functional sections (exciter, resonator, modulation, space), with the publisher's cohesive visual design language (dark ink palette, accent system, family typography) while having its own distinct identity.
- **FR-018**: The editor MUST be resizable within reasonable bounds and remain legible and operable at all supported sizes on both platforms.
- **FR-019**: Every editor control MUST reflect incoming automation and preset changes bidirectionally (control moves → parameter changes; automation/preset load → control position updates).

**Quality & parity**

- **FR-020**: The synthesis behavior MUST match the original Elements module within perceptual tolerance for equivalent settings, verified against the module's own behavior as reference.
- **FR-021**: All features MUST behave identically on macOS and Windows 11 (same parameter behavior, same presets, same editor layout) with no platform-only features.
- **FR-022**: The plugin MUST NOT produce stuck notes, audio dropouts, or memory growth over a prolonged multi-hour play session in a host.
- **FR-023**: The plugin and its distribution package MUST carry the project's AGPL-3.0-only license, matching the sibling plugins, and MUST preserve the Elements module's MIT copyright notices in the bundled attribution/licensing materials.

### Key Entities *(include if feature involves data)*

- **Preset**: A named, complete snapshot of all parameter values. Attributes: name, category, factory/user origin, parameter values, optional metadata (author, notes), and — for user presets — a portable file form that can be exported and re-imported. Factory presets are read-only; user presets are creatable, editable, and deletable.
- **Parameter**: A single controllable quantity of the synthesis engine (e.g., "Resonator Damping"). Attributes: name, display name, value range, default, current value, automation state.
- **Voice**: One active instance of the synthesis engine responding to a note. Attributes: note, velocity, age, activity state.
- **Project State**: The complete serialized parameter set the host stores per instance.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A user with no manual can load Polyhedra on an instrument track and produce a musical sound from MIDI within 2 minutes.
- **SC-002**: 100% of the module's user-facing synthesis controls are present as automatable parameters; a side-by-side comparison with the original Elements module shows no missing user-facing control.
- **SC-003**: Preset round-trip is exact: saving a project and reopening it restores the identical sound (parameter values match exactly) in at least two mainstream hosts on each platform.
- **SC-004**: The plugin runs 4 hours of continuous musical use in a host on each platform with no audio dropouts, stuck notes, crashes, or measurable memory growth.
- **SC-005**: Factory presets (target: at least 20) load successfully and each is audibly distinct from the default sound.
- **SC-006**: The same project file containing Polyhedra state restores identically when moved between macOS and Windows 11 hosts.
- **SC-007**: In blind listening, equivalent settings on the plugin and the original module produce sounds judged equivalent in character by a knowledgeable listener (perceptual parity for bow/blow/strike characters, resonator color, and space).
- **SC-008**: The editor remains fully usable and legible at every supported size from minimum to maximum, on both platforms, with no overlapping or clipped controls.
- **SC-009**: A full instance (4 voices with reverb active) at 48 kHz consumes under 5% of one modern CPU core, as reported by the host's own performance meter, on both platforms.

## Assumptions

- "All the same functionality" refers to the module's user-facing synthesis capabilities (exciter/resonator/modulation/space, note/pressure/trigger performance behavior, and its voice architecture); hardware-specific concerns (CV jacks, panel LEDs, calibration routines, firmware bootloader) are replaced by their DAW equivalents (MIDI, on-screen meters, host state) and are out of scope.
- The module's hidden/easter-egg alternate voice is included as part of feature parity, surfaced as a normal user-selectable option in the plugin.
- MIDI mapping defaults: velocity → strike intensity, channel pressure/mod wheel → excitation energy (pressure), pitch-bend range = standard ±2 semitones; all user-adjustable.
- Polyphony follows the module's hardware limit: maximum 4 simultaneous voices, factory default 4, user-adjustable between 1 and 4 (clarified 2026-12-21).
- The plugin is an instrument only (no sidechain, no other plugin formats) for this feature; other formats (AU, standalone) are out of scope.
- The visual design language already established by the publisher's sibling plugins (dark ink palette with mint/coral/violet/gold accent system) is the reference for cohesion; Polyhedra gets its own geometric identity and accent arrangement within it.
- Factory preset library is created for this feature (the original module has no preset memory); at least 20 presets covering the module's characteristic categories is the working target.
- Supported platforms per project constitution: macOS (Apple Silicon + Intel) and Windows 11 (x64).
- Licensing: Polyhedra is distributed under AGPL-3.0-only (family-consistent with the sibling plugins); the Elements module's MIT license permits this incorporation provided its copyright notices are preserved (clarified 2026-12-21, see FR-023).
- Development environment: the publisher's OpenStudio DAW (locally installed, currently v0.1.09) is available as the development-time host for scripted real-world plugin qualification (load/insert, automation, multi-instance, transport/recording probes), mirroring the practice used for the sibling plugins; it supplements — not replaces — the additional mainstream hosts named in the project constitution for release qualification. Being locally installed, it is a development convenience, not a user-facing requirement: nothing in the plugin may depend on OpenStudio specifically.