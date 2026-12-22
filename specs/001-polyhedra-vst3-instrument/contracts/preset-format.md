# Contract: Portable Preset File Format

**Scope**: The file format for user-preset export/import (FR-010) and bundled factory presets (FR-008). One format, identical bytes on macOS and Windows (SC-006). Sample-free — parameter data only (research R9). Family pattern: MARBLS `PortablePreset` container concepts, simplified.

## Container layout (little-endian throughout)

```text
offset  size  field
0       8     magic          "PHDPSET\0" (ASCII, NUL-terminated)
8       4     formatVersion  u32 LE = 1 (monotonic; readers reject unknown > own)
12      4     headerSize     u32 LE = 24 (structural header length, before digest)
16      4     bodyVersion    u32 LE = PatchState schemaVersion (starts at 1)
20      4     bodyBytes      u32 LE = length of body
24      16    digest         128-bit (first 16 bytes of SHA-256 over bodyBytes of body)
40      ...   body           PatchState blob (state-serialization contract), exact bytes
...     ...   padding        none; file ends after body
```

- **digest** covers the body only; header fields are validated structurally.
- **Metadata** (name, category, author, notes): stored in the body's metadata block (state-serialization contract), so the file is self-describing and the browser model needs no sidecar.

## Reader rules (FR-012)

1. File < 32 bytes or magic mismatch → `Malformed`.
2. `formatVersion` > reader's → `Unsupported` (newer file: keep current sound, notify user — spec edge case).
3. Digest mismatch → `HashMismatch`.
4. `bodyVersion` unknown or body size ≠ expected for that schema → `Malformed`.
5. On any error: current sound is untouched; user is notified (editor toast/status); nothing half-applies.
6. On success: body → PatchState; preset inserted into user bank under its embedded name (collision policy below).

## Writer rules

- Export writes from the current PatchState atomically (write-temp → fsync → rename — family `CommitGate` discipline) so a crash never leaves a partial file.
- Imported file bytes are preserved verbatim on re-export (byte-identical round trip, test-enforced).

## Name collisions (US3)

- Import with an existing user-preset name: auto-suffix ` (2)`, ` (3)`, … — never silently overwrites.
- Export over an existing file: allowed only through the explicit save/overwrite dialog (user confirmation); the reader never deletes or rewrites files implicitly.
- Factory names are reserved in the user bank (a user preset may share a factory name — it lists under "User", but the browser displays origin so no ambiguity).

## Factory bank

- Factory presets ship as resources in this exact container, loaded read-only; a build-time test validates every bundled file (magic/version/digest/body-schema) and asserts count ≥ 20 with distinct default-value deltas (SC-005).

## Cross-platform invariance

- No endianness assumption beyond LE-on-disk (readers convert); no path, locale, or newline dependence; floats are IEEE-754 binary32 in the body — identical restore on both platforms (SC-006, data-model invariant 1).