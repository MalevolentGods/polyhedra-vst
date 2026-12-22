# Contract: Core Engine Adapter (public core interface)

**Scope**: The host-independent core facade (`src/core/`) — the only interface between the plugin shell and pristine Elements DSP (constitution Principle I). This is the "public, documented interface" the core must expose before plugin-facing code exists. C++20, no GUI/host headers.

## Namespace & types

```cpp
namespace polyhedra::core {

enum class ResonatorModel { Modal, String, Strings };        // pristine RESONATOR_MODEL_*
enum class EngineMode      { Normal, Alternate };            // pristine easter-egg OminousVoice
enum class MpeMode         { Auto, Off };

// Immutable registry snapshot (see contracts/parameters.md for the table).
struct ParameterInfo { int id; const char* name; float min, max, def; };

struct EngineConfig {
  double sampleRate;          // 44100..192000 (FR-007)
  int    maxBlockSize;        // host block; engine dispatches in <=24-sample sub-blocks
  int    polyphony;           // 1..4 (FR-006); resonator resolution capped at 16 when >1 (R4)
  EngineMode mode;            // Normal | Alternate (R5)
};

struct VoiceEvent {           // one MIDI-derived event, pre-mapped (contracts/midi-mapping.md)
  enum class Kind { NoteOn, NoteOff, Pressure, Bend, ModWheel, AllNotesOff };
  Kind   kind;
  int    channel;              // MIDI channel as delivered (MPE routing input)
  int    note;                 // 0..127 (NoteOn/NoteOff)
  float  value;                // velocity/pressure/bend-semitones/mod-wheel, native units
};

struct MeterSnapshot {        // data-model.md; copy-able, POD
  float masterLevel, exciterLevel, resonatorLevel;
  bool  voiceActive[4];
};
}
```

## Facade

```cpp
class Engine {
public:
  static const ParameterInfo* parameterInfo();   // 38 entries, registry order = PatchState order
  static constexpr int parameterCount();

  explicit Engine(const EngineConfig&);          // allocates voice/reverb buffers here (R10);
                                                 // reverb buffer sized ~ sampleRate/48000 (R3)
  ~Engine();

  void setParameter(int id, float nativeValue);  // ingest-time SR scaling applied (R3)
  float parameter(int id) const;

  void render(const VoiceEvent* events, int eventCount,
              float* stereoOut, int frames);     // real-time safe: no alloc/lock/IO (R10)

  MeterSnapshot meter() const;                   // lock-free snapshot (FR-014)

  void panic();                                  // immediate silence of all voices (FR-015)
  void noteResets();                             // host transport reset / all-notes-off semantics
};
```

## Behavioral rules

1. **Parity**: at `sampleRate == 48000` and identical parameter/event streams, `render` output matches a pristine `elements::Part` render bit-exactly (≤1 LSB float) — enforced by `tests/reference/` (R7). This is the FR-020/SC-007 contract.
2. **Rate scaling**: all normalized-frequency quantities (pitch, LFO, envelope rates) are multiplied by `48000/sampleRate` at ingest; the reverb network is dimensioned for the active rate (R3). Pitch accuracy ≤1 cent across the rate sweep (FR-007).
3. **Polyphony**: ≤4 voices; stealing per data-model.md; mode cap 16 resonator modes when polyphony > 1 (R4, upstream scheme).
4. **Determinism**: identical input sequences + seeds produce identical output on both platforms (SC-006 parity); seeded randomness only (`Part::Seed`).
5. **Failure**: invalid `EngineConfig` (SR out of range, polyphony out of 1..4) → clamp to nearest legal value and flag via meter error flag; never throw in `render` (constitution IV).
6. **Threading**: `setParameter`, `render`, `meter`, `panic` are callable from the audio thread without allocation; preset/state application happens via the shell off-thread, publishing a new PatchState atomically.

## Non-goals

The core never touches: MIDI parsing (shell), host parameters (shell), files (presets module), GUI (ui module). Pristine sources under `third_party/` are compiled unmodified.