<!--
  SYNC IMPACT REPORT (temporary review material — remove before committing)
  =========================================================================
  Version change: (none) → 1.0.0 (initial ratification)
  Modified principles: n/a (first adoption)
  Added sections:
    - Core Principles I–V (Elements Core First; Cross-Platform Parity;
      Test-Driven Development; Real-Time Audio Stability;
      Proportionate Verification)
    - Platform & Technology Constraints
    - Quality Gates & Development Workflow
    - Governance
  Removed sections: n/a (replaced unfilled scaffold)
  Follow-up TODOs:
    - TODO(RATIFICATION_DATE): set to actual adoption date if ratified later
      than 2026-12-21; currently stamped with creation date.
    - Minimum supported macOS version line left generic ("currently
      supported macOS releases"); pin exact minimum versions in a release
      policy when decided.
-->

# Elements VST3 Constitution

## Core Principles

### I. Elements Core First

All synthesis and DSP functionality MUST be implemented on top of the Elements module
as a platform-independent core. The VST3 plugin layer MUST be a thin adapter shell
(parameter mapping, host communication, audio/MIDI plumbing) with no DSP logic of its
own. The core MUST be buildable and testable without a host or plugin shell, so it can
be exercised directly by unit and integration tests. New features start as core
capabilities with a public, documented interface before plugin-facing code is written.

**Rationale**: A host-independent core is the only way to test DSP deterministically,
reuse it in future formats (AU, standalone), and keep platform shells from diverging.

### II. Cross-Platform Parity (macOS & Windows 11, NON-NEGOTIABLE)

The plugin MUST build, load, and pass qualification on macOS and Windows 11 from a
single source tree. Every feature MUST behave identically on both platforms within the
tolerances defined by its tests; platform-specific code paths MUST be isolated behind
abstractions in the core or shell, never scattered ad hoc. A feature is not "done" if
it works on only one platform. Supported targets:

- macOS: current supported macOS release line, Apple Silicon + Intel (universal binary).
- Windows 11: x64, current supported Windows 11 release line.

**Rationale**: Divergent platform behavior is the most common source of user-facing
plugin defects; parity enforced per feature keeps both hosts equally reliable.

### III. Test-Driven Development (NON-NEGOTIABLE)

Development follows TDD: tests are written first, observed to fail, then implementation
is written to pass. The Red-Green-Refactor cycle MUST be followed for every behavior
change in the core. Tests define the contract; implementation exists to satisfy tests.
No feature or bugfix may be merged without a failing-then-passing test that
demonstrates it. Tests and their acceptance MUST be proportional to the behavior's
real-world risk (see Principle V).

**Rationale**: TDD is the primary defense against regressions in signal-path code,
where subtle breakage is hard to detect by ear and expensive to debug in a host.

### IV. Real-Time Audio Stability (NON-NEGOTIABLE)

Stability outranks feature velocity. The audio/MIDI processing path MUST be real-time
safe: no allocation, locks, file I/O, or unbounded work on the audio thread. The plugin
MUST tolerate all host lifecycle events (sample-rate/buffer-size changes, bypass,
preset load, transport changes) without clicks, dropouts, crashes, or state corruption.
Invalid input MUST fail safely (silence or last-good state), never crash the host.

**Rationale**: A crashing or noisy plugin damages trust in a way a missing feature
never does; hosts and users judge stability above everything else.

### V. Proportionate Verification

Testing and qualification MUST be reasonable in scope and limited to real-world use
cases and scenarios — the way musicians actually use an instrument plugin. Automated
coverage MUST target: core DSP behavior (deterministic unit tests), host lifecycle
scenarios, and representative musical workflows (playing, patch changes, automation,
long sessions). Explicitly out of scope unless risk justifies it: exhaustive
parameter-combination sweeps, hardware certification, mobile/embedded targets, and
load testing beyond realistic session lengths. Any additional test burden MUST be
justified by a concrete, plausible failure mode.

**Rationale**: Verification exists to protect real users, not to achieve abstract
coverage numbers; unbounded testing costs slow the product without adding stability
where it matters.

## Platform & Technology Constraints

- Language: C++ (single standard across all platforms; agreed at project setup and
  changed only by amendment).
- Build system: CMake, one build definition driving both macOS and Windows 11 builds.
- Plugin SDK: Steinberg VST3 SDK; the plugin targets the VST3 instrument category only
  (no other formats in scope for this constitution).
- CI MUST build and run the test suite on both macOS and Windows 11 for every change;
  a change is only mergeable when green on both.
- Warnings MUST be treated as errors in CI builds on both platforms.
- Third-party dependencies (including the Elements module itself) MUST be versioned
  and reproducible; no ad-hoc vendored forks without documented reason.
- All user-audible behavior changes require a test that captures the before/after
  contract of the affected DSP path.

## Quality Gates & Development Workflow

1. **Red**: Write the failing test that defines the next behavior. Run it and observe
   the failure. No production code is written first.
2. **Green**: Implement the minimal core change that passes the test on both platforms.
3. **Refactor**: Clean up under a green suite, on both platforms, before the next cycle.
4. **Lifecycle gate**: Every change touching plugin state, initialization, or the
   audio/MIDI path MUST pass a host-lifecycle scenario test (init → play → parameter
   change → sample-rate/buffer change → unload) on both platforms.
5. **Validator gate**: Every build MUST pass the official VST3 validator (or equivalent
   host-load smoke check) before release qualification.
6. **Real-world qualification**: Release candidates MUST be exercised in at least one
   mainstream host per platform (e.g., Logic or Ableton on macOS; Ableton, Reaper, or
   Cubase on Windows) using representative musical scenarios, including a sustained
   play session long enough to expose resource leaks.
7. **Definition of done**: Tests green on both platforms, lifecycle and validator gates
   passed, code reviewed against this constitution, and any platform-specific divergence
   explicitly documented or eliminated.

## Governance

- This constitution supersedes all other development practices, conventions, and
  ad-hoc decisions for this repository. Conflicts are resolved in its favor.
- **Amendment procedure**: Propose the change in a dedicated discussion or PR that
  states the amendment, its rationale, and its impact on existing code and tests.
  Amendments require explicit maintainer approval and a migration note for any practice
  that changes how existing code must be brought into compliance.
- **Versioning policy**: MAJOR for principle removals, redefinitions, or
  backward-incompatible governance changes; MINOR for new principles or materially
  expanded guidance; PATCH for clarifications and wording. The version line below MUST
  be updated with every amendment, along with the Last Amended date.
- **Compliance review**: Every PR review MUST check the change against the Core
  Principles. Complexity, platform-specific code, and any test-scope expansion MUST be
  justified in review or rejected. Justified exceptions MUST be recorded in the PR, not
  silently accepted.
- **Runtime guidance**: Day-to-day development guidance derived from this constitution
  lives in generated spec/plan documents under `.specify/`; where they conflict with
  this file, this file wins.

**Version**: 1.0.0 | **Ratified**: 2026-12-21 | **Last Amended**: 2026-12-21