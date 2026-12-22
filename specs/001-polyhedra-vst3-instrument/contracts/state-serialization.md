# Contract: Host State Serialization (Project State)

**Scope**: The byte stream the plugin exchanges with the host for project save/restore (FR-011) and instance duplication. Same PatchState encoding as the portable preset body — one serializer, one code path (research R9).

## Stream layout (little-endian)

```text
offset  size  field
0       8     magic          "PHDSTATE" (ASCII)
8       4     formatVersion  u32 LE = 1 (monotonic)
12      4     headerSize     u32 LE = 24
16      4     bodyVersion    u32 LE = PatchState schemaVersion (starts at 1)
20      4     bodyBytes      u32 LE
24      ...   body           PatchState blob
...     16    digest         SHA-256(body) first 16 bytes, trailing
```

## Body: PatchState blob (schemaVersion 1)

```text
4       u32    patchVersion   (= 1; equals bodyVersion)
4       u32    parameterCount (40, or 38 for older saves)
count*4 f32 LE values[count]     registry order (contracts/parameters.md)
...     metadata block (name/category/author/notes as length-prefixed UTF-8;
        absent/empty for anonymous host state)
4       u32    uiBlockSize; uiBlock bytes (editor size, last preset name —
        best-effort, non-sonic; unknown uiBlock → skip, never fail)
```

A legacy 38-value body receives zero Fine Tune and Pitch FM offsets. The writer emits 40 values. Earlier plugin versions reject that count.

Floats are IEEE-754 binary32; restore is bit-exact — no quantization, no text formatting (SC-003/SC-006, data-model invariant 1).

## Versioning & compatibility (FR-012)

- **Unknown `formatVersion`/`bodyVersion`**: accept the state but restore only the leading, recognized parameter prefix; unknown trailing values reset to defaults; user notified ("state from a newer version — some settings reset"). Never crash, never refuse the whole project.
- **Future append rule**: new parameters append to the registry; `parameterCount` in the body distinguishes old→new reads; older readers (if any) drop trailing values.
- **Corrupt/truncated**: digest mismatch or size inconsistency → restore factory defaults, notify user, keep plugin running (edge case).

## Threading & atomicity

- `getState` (audio-thread safe snapshot): reads the published PatchState atomically — no locks on the audio path (R10).
- `setState`: decode + validate off-thread → atomic publish at block boundary → editor refreshes from the new state (US3-4: no stuck notes/clicks during restore; parameter smoothing covers the transition).

## Testability

- Round-trip: random-seeded PatchState → serialize → deserialize → bit-exact equality (SC-003), both platforms, in CI.
- Cross-platform: same bytes restore identically when moved macOS ↔ Windows (SC-006) — covered by the shared reference vectors in `tests/fixtures/`.
- Host-lifecycle scenario test exercises getState/setState across init → play → SR change → unload (constitution gate 4).