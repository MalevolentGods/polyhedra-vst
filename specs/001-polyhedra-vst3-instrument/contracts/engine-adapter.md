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
  double sampleRate;          // 32000..192000 (FR-007)
  int    maxBlockSize;        // host block size, independent of the native 16-frame tick
  int    polyphony;           // 1..4 (FR-006); full resonator resolution per voice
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
  static const ParameterInfo* parameterInfo();   // 40 entries, registry order = PatchState order
  static constexpr int parameterCount();

  explicit Engine(const EngineConfig&);          // allocates voice/reverb buffers here (R10);
                                                 // 32768-word reverb buffer (R3)
  ~Engine();

  void setParameter(int id, float nativeValue);  // native parameter units
  float parameter(int id) const;

  void render(const VoiceEvent* events, int eventCount,
              float* stereoOut, int frames);     // real-time safe: no alloc/lock/IO (R10)

  int latencySamples() const;
  static float outputSample(float sample);       // float codec stage for the VST3
  MeterSnapshot meter() const;                   // lock-free snapshot (FR-014)

  void panic();                                  // immediate silence of all voices (FR-015)
  void noteResets();                             // host transport reset / all-notes-off semantics
};
```

## Behavioral rules

1. At 32 kHz the seeded mono fixture compares left and right samples before the output gain against Elements Part. It covers all three resonators and Alternate with matched gate and strength streams.
2. Synthesis always advances in 16-frame blocks at 32 kHz. Higher host rates use a 64-tap polyphase output interpolator with 32 native samples of group delay. Host buffer splits and repeated automation leave the DSP clock unchanged. The 32 kHz path bypasses interpolation and has zero latency.
3. Polyhedra extends the module's single voice to four independent voices with one reverb. The firmware requests 52 modes per modal voice. Unplayed slots contribute no sound. Alternate uses zero strength on release and fades the direct oscillator feed.
4. **Determinism**: identical input sequences + seeds produce identical output on both platforms (SC-006 parity); instance-local noise sequence.
5. **Failure**: invalid `EngineConfig` (SR out of range, polyphony out of 1..4) → clamp to nearest legal value and flag via meter error flag; never throw in `render` (constitution IV).
6. **Threading**: `setParameter`, `render`, `meter`, `panic` are callable from the audio thread without allocation; preset/state application happens via the shell off-thread, publishing a new PatchState atomically.

## Non-goals

The core never touches: MIDI parsing (shell), host parameters (shell), files (presets module), GUI (ui module). The vendor tree stays pristine. CMake generates header adapters for thread-local noise, signed FM phase conversion and gate re-arming.