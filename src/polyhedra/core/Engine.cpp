// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/core/Engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>
#include <vector>

#include "polyhedra/core/ElementsIncludes.h"
#include "stmlib/utils/random.h"

namespace polyhedra::core {
namespace {

using elements::OminousVoice;
using elements::Patch;
using elements::Reverb;
using elements::Voice;

// Pristine value caps (contracts/parameters.md ingest table).
constexpr float kCap9995 = 0.9995f;
constexpr float kCap995 = 0.995f;

// Adapter mapping reaches for expression gestures (Depth semantics).
constexpr float kTimbreGesture = 0.4f;

inline float clampInfo(float value, const ParameterInfo& info) {
  return std::clamp(value, info.min, info.max);
}

inline int stepped(float value, float max) {
  return std::clamp(static_cast<int>(value + 0.5f), 0, static_cast<int>(max));
}

// Stepped parameters quantize on ingest (display + automation parity).
bool isStepped(int id) {
  switch (id) {
    case kResonatorModel: case kCoarseTransposition: case kPolyphony:
    case kEngineMode: case kPitchBendRange: case kModWheelRouting: case kMpeMode:
      return true;
    default:
      return false;
  }
}

}  // namespace

// BSS emulation: the firmware places engine globals in zeroed storage and the
// pristine Init() routines rely on that for a few members (notably the tube
// delay pointer, which Voice::Init never touches). Zeroed aligned storage +
// manual Init() reproduces the module's construction semantics exactly.
struct Firmware {
  Reverb reverb;
  Voice voices[kMaxVoices];
  OminousVoice ominous[kMaxVoices];
};

struct Engine::Impl {
  explicit Impl(const EngineConfig& rawConfig) {
    // Contract rule 5: clamp invalid configuration, flag the error.
    sampleRate = rawConfig.sampleRate;
    // 32000 (the module's native rate) through 192000 are legal; the parity
    // reference renders at 32000 with ratio 1.
    if (!(sampleRate >= 32000.0 && sampleRate <= 192000.0)) {
      sampleRate = sampleRate < 32000.0 ? 32000.0 : 192000.0;
      error = true;
    }
    maxBlockSize = rawConfig.maxBlockSize < 1 ? kEngineBlockSize : rawConfig.maxBlockSize;
    polyphony = std::clamp(rawConfig.polyphony, 1, kMaxVoices);
    engineMode = std::clamp(rawConfig.engineMode, 0, 1);
    if (rawConfig.polyphony != polyphony || rawConfig.engineMode != engineMode) error = true;

    alternatePitch = float(12.0 * std::log2(rateRatio(sampleRate)));
    reverbBuffer.resize(reverbBufferSize(sampleRate));
    initFirmware();

    // Registry defaults overlay the pristine-style patch mirror (see the
    // defaults-parity note in contracts/parameters.md).
    patch.exciter_envelope_shape = 0.5f;
    patch.exciter_bow_level = 0.8f;
    patch.exciter_bow_timbre = 0.5f;
    patch.exciter_blow_level = 0.0f;
    patch.exciter_blow_meta = 0.2f;
    patch.exciter_blow_timbre = 0.3f;
    patch.exciter_strike_level = 0.8f;
    patch.exciter_strike_meta = 0.2f;
    patch.exciter_strike_timbre = 0.5f;
    patch.exciter_signature = 0.5f;
    patch.resonator_geometry = 0.35f;
    patch.resonator_brightness = 0.5f;
    patch.resonator_damping = 0.6f;
    patch.resonator_position = 0.3f;
    patch.resonator_modulation_frequency = 0.5f / static_cast<float>(sampleRate);
    patch.resonator_modulation_offset = 0.05f;
    patch.reverb_diffusion = 0.65f;
    patch.reverb_lp = 0.5f;
    patch.space = 0.5f;

    for (int i = 0; i < kParameterCount; ++i) values[i] = kParameterTable[i].def;
    values[kPolyphony] = static_cast<float>(polyphony);
    values[kEngineMode] = static_cast<float>(engineMode);
    router.configure(polyphony, MpeMode::Auto,
                     kParameterTable[kPitchBendRange].def,
                     kParameterTable[kVelocityDepth].def,
                     kParameterTable[kPressureDepth].def,
                     static_cast<int>(kParameterTable[kModWheelRouting].def));
  }

  void initFirmware() {
    dsp.reverb.Init(reverbBuffer.data());
    for (int v = 0; v < kMaxVoices; ++v) {
      dsp.voices[v].Init();
      dsp.ominous[v].Init();
    }
  }

  void resetFirmware() {
    // Recreate the firmware's zeroed startup state in existing storage.
    // The original Voice::Panic only resets the normal resonator.
    dsp.~Firmware();
    std::memset(storage, 0, sizeof(storage));
    ::new (storage) Firmware;
    initFirmware();
    resonatorLevel = 0;
    noiseSeed = 1;
    stmlib::Random::Seed(noiseSeed);
  }

  double sampleRate{48000.0};
  float alternatePitch{};
  int maxBlockSize{512};
  int polyphony{4};
  int engineMode{0};
  bool error{false};
  bool panic{false};
  bool muted{false};

  std::vector<uint16_t> reverbBuffer;
  alignas(Firmware) unsigned char storage[sizeof(Firmware)]{};
  Firmware& dsp = *::new (storage) Firmware;
  ~Impl() { dsp.~Firmware(); }
  uint32_t noiseSeed{1};
  Patch patch{};  // render-time mirror (SR-scaled modulation + gestures applied)
  VoiceRouter router;
  Meter meter;

  float values[kParameterCount]{};

  // Shared per-sub-block scratch (part.cc pattern).
  float raw[kEngineBlockSize]{};
  float center[kEngineBlockSize]{};
  float sides[kEngineBlockSize]{};
  float main[kEngineBlockSize]{};
  float aux[kEngineBlockSize]{};
  float silence[kEngineBlockSize]{};
  float resonatorLevel{0.0f};
};

const ParameterInfo* Engine::parameterInfo() { return kParameterTable; }

Engine::Engine(const EngineConfig& config) : impl_(new Impl(config)) {}
Engine::~Engine() { delete impl_; }

void Engine::setParameter(int id, float nativeValue) {
  Impl& engine = *impl_;
  if (id < 0 || id >= kParameterCount || !std::isfinite(nativeValue)) return;
  const ParameterInfo& info = kParameterTable[id];
  float value = clampInfo(nativeValue, info);
  if (isStepped(id)) value = std::round(value);  // step grid (1.0 wide)
  engine.values[id] = value;
  Patch& patch = engine.patch;
  auto reconfigureRouter = [&engine]() {
    engine.router.configure(
        std::clamp(stepped(engine.values[kPolyphony], 4.0f), 1, kMaxVoices),
        engine.values[kMpeMode] < 0.5f ? MpeMode::Auto : MpeMode::Off,
        engine.values[kPitchBendRange], engine.values[kVelocityDepth],
        engine.values[kPressureDepth], stepped(engine.values[kModWheelRouting], 2.0f));
  };
  switch (id) {
    case kExciterEnvelopeShape: patch.exciter_envelope_shape = value; break;
    case kBowLevel: patch.exciter_bow_level = value; break;
    case kBowTimbre: patch.exciter_bow_timbre = std::clamp(value, 0.0f, kCap9995); break;
    case kBlowLevel: patch.exciter_blow_level = value; break;
    case kBlowMeta: patch.exciter_blow_meta = std::clamp(value, 0.0f, kCap9995); break;
    case kBlowTimbre: patch.exciter_blow_timbre = std::clamp(value, 0.0f, kCap9995); break;
    case kStrikeLevel: patch.exciter_strike_level = value; break;
    case kStrikeMeta: patch.exciter_strike_meta = std::clamp(value, 0.0f, kCap9995); break;
    case kStrikeTimbre: patch.exciter_strike_timbre = std::clamp(value, 0.0f, kCap995); break;
    case kSignature: patch.exciter_signature = value; break;
    case kResonatorGeometry: patch.resonator_geometry = std::clamp(value, 0.0f, kCap9995); break;
    case kResonatorBrightness: patch.resonator_brightness = std::clamp(value, 0.0f, kCap9995); break;
    case kResonatorDamping: patch.resonator_damping = std::clamp(value, 0.0f, kCap9995); break;
    case kResonatorPosition: patch.resonator_position = std::clamp(value, 0.0f, kCap9995); break;
    case kReverbDiffusion: patch.reverb_diffusion = value; break;
    case kReverbLowPass: patch.reverb_lp = value; break;
    case kPolyphony: reconfigureRouter(); break;
    case kEngineMode: engine.engineMode = stepped(value, 1.0f); break;
    case kPitchBendRange: case kVelocityDepth: case kPressureDepth:
    case kModWheelRouting: case kMpeMode: reconfigureRouter(); break;
    // Applied at render time: model, coarse, modulation speed/strength, depths.
    default: break;
  }
}

float Engine::parameter(int id) const {
  if (id < 0 || id >= kParameterCount) return 0.0f;
  return impl_->values[id];
}

MeterSnapshot Engine::meter() const { return impl_->meter.latest(); }

bool Engine::errorFlag() const { return impl_->error; }

void Engine::setSampleRate(double sampleRate) {
  if (sampleRate >= 32000.0 && sampleRate <= 192000.0) {
    impl_->sampleRate = sampleRate;
    impl_->alternatePitch = float(12.0 * std::log2(rateRatio(sampleRate)));
  }
}

void Engine::dispatch(const VoiceEvent& event) {
  impl_->router.process(&event, 1);
}

void Engine::panic() {
  // FR-015: immediate silence of all voices. The panic sub-block resets the
  // engine state; afterwards the engine stays muted (all voice accents held
  // at zero) until the next note-on — the module's free-running exciters
  // would otherwise re-excite the resonator at the idle floor.
  impl_->panic = true;
  impl_->muted = true;
  impl_->router.noteResets();
}

void Engine::noteResets() { impl_->router.noteResets(); }

void Engine::render(const VoiceEvent* events, int eventCount, float* stereoOut, int frames) {
  Impl& engine = *impl_;
  if (frames <= 0 || !stereoOut) return;
  if (!events) eventCount = 0;
  stmlib::Random::Seed(engine.noiseSeed);
  const float pitchScale = static_cast<float>(rateRatio(engine.sampleRate));

  // ---- Render-time patch mirror: SR-scaled modulation + gesture mapping ----
  Patch& patch = engine.patch;
  patch.resonator_modulation_frequency =
      (0.4f + 0.8f * engine.values[kModulationSpeed]) / static_cast<float>(engine.sampleRate);
  patch.resonator_modulation_offset = 0.05f + 0.1f * engine.values[kModulationStrength];

  const int routing = stepped(engine.values[kModWheelRouting], 2.0f);
  const auto updateGestures = [&] {
    const float wheel = routing == 0 ? 0.0f : engine.router.modWheel();
    const auto modulate = [&](int id, float cap = kCap9995) {
      // Each modulated parameter is immediately followed by its bipolar depth.
      return std::clamp(engine.values[id] + kTimbreGesture * wheel * engine.values[id + 1],
                        0.0f, cap);
    };
    patch.exciter_bow_timbre = modulate(kBowTimbre);
    patch.exciter_blow_meta = modulate(kBlowMeta);
    patch.exciter_blow_timbre = modulate(kBlowTimbre);
    patch.exciter_strike_meta = modulate(kStrikeMeta);
    patch.exciter_strike_timbre = modulate(kStrikeTimbre, kCap995);
    patch.resonator_brightness = modulate(kResonatorBrightness);
    patch.resonator_damping = modulate(kResonatorDamping);
    patch.resonator_geometry = modulate(kResonatorGeometry);
    patch.resonator_position = modulate(kResonatorPosition);
    patch.space = modulate(kSpace, 2.0f);
  };

  const int polyphony = engine.router.polyphony();
  const bool ominousMode = engine.engineMode == 1;
  // The alternate oscillator interpolates a 65-point detune table with
  // index + 1, so its normalized lookup position must be strictly below 1.
  patch.exciter_bow_level = ominousMode
      ? std::min(engine.values[kBowLevel], 0x1.fffffep-1f) : engine.values[kBowLevel];
  const int model = stepped(engine.values[kResonatorModel], 2.0f);
  const float coarse = engine.values[kCoarseTransposition];

  int frame = 0;
  int consumed = 0;
  float exciterMeter = 0.0f;

  while (frame < frames) {
    const int start = consumed;
    while (consumed < eventCount && events[consumed].position <= frame) ++consumed;
    if (consumed > start) engine.router.process(events + start, consumed - start);
    if (frame == 0 || consumed > start) updateGestures();
    // Split at events, including inside the final short host sub-block.
    int count = std::min(frames - frame, kEngineBlockSize);
    if (consumed < eventCount) count = std::min(count, events[consumed].position - frame);

    // Panic block: silence + voice reset, mirroring part.cc's panic path.
    if (engine.panic) {
      engine.resetFirmware();
      engine.panic = false;
    }
    if (engine.muted) {
      // Held-mute until the next note-on: accents forced to zero.
      bool anyNote = false;
      for (int v = 0; v < polyphony; ++v) anyNote |= engine.router.voice(v).gate;
      if (anyNote) engine.muted = false;
      if (engine.muted) {
        for (int i = 0; i < count; ++i) {
          stereoOut[2 * (frame + i)] = 0.0f;
          stereoOut[2 * (frame + i) + 1] = 0.0f;
        }
        frame += count;
        continue;
      }
    }

    // ---- Per-voice render + mixdown (exact part.cc semantics) ----
    std::fill(engine.main, engine.main + count, 0.0f);
    std::fill(engine.aux, engine.aux + count, 0.0f);

    float space = patch.space >= 1.0f ? 1.0f : patch.space;
    float rawGain = space <= 0.05f ? 1.0f : (space <= 0.1f ? 2.0f - space * 20.0f : 0.0f);
    space = space >= 0.1f ? space - 0.1f : 0.0f;
    const float spread = space <= 0.7f ? space : 0.7f;
    const float reverbAmount = space >= 0.5f ? 1.0f * (space - 0.5f) : 0.0f;
    const float reverbTime = 0.35f + 1.2f * reverbAmount;

    int activeVoice = 0;
    std::uint32_t newestAge = 0;
    for (int v = 0; v < polyphony; ++v) {
      const VoiceState& state = engine.router.voice(v);
      if (state.age >= newestAge) {
        newestAge = state.age;
        activeVoice = v;
      }
      float midiPitch = state.note + coarse + state.bendOffset;
      const float strength = engine.router.strengthFor(v);

      if (ominousMode) {
        engine.dsp.ominous[v].Process(patch, midiPitch + engine.alternatePitch, strength,
                                      state.gate, engine.silence, engine.silence, engine.raw,
                                      engine.center, engine.sides, static_cast<size_t>(count));
      } else {
        int pitch = static_cast<int>((midiPitch + 48.0f) * 256.0f);
        pitch = std::clamp(pitch, 0, 65535);
        const float frequency = elements::lut_midi_to_f_high[pitch >> 8] *
                                elements::lut_midi_to_f_low[pitch & 0xff] * pitchScale;
        engine.dsp.voices[v].set_resonator_model(
            static_cast<elements::ResonatorModel>(model));
        engine.dsp.voices[v].Process(patch, frequency, strength, state.gate, engine.silence,
                                 engine.silence, engine.raw, engine.center, engine.sides,
                                 static_cast<size_t>(count));
      }

      for (int j = 0; j < count; ++j) {
        const float side = engine.sides[j] * spread;
        const float r = engine.center[j] - side;
        const float l = engine.center[j] + side;
        engine.main[j] += r;
        engine.aux[j] += l + (engine.raw[j] - l) * rawGain;
      }
    }

    // Pre-clipping (non-ominous), exactly part.cc.
    if (!ominousMode) {
      for (int i = 0; i < count; ++i) {
        engine.main[i] = stmlib::SoftLimit(engine.main[i]);
        engine.aux[i] = stmlib::SoftLimit(engine.aux[i]);
      }
    }

    // Metering (part.cc math; telemetry only, never affects audio).
    exciterMeter = engine.dsp.voices[activeVoice].exciter_level();
    for (int i = 0; i < count; ++i) {
      const float error = engine.main[i] * engine.main[i] - engine.resonatorLevel;
      engine.resonatorLevel += error * (error > 0.0f ? 0.05f : 0.0005f);
    }
    if (engine.resonatorLevel >= 200.0f) engine.panic = true;  // blow-up guard

    // ---- Reverb (exact part.cc) ----
    engine.dsp.reverb.set_amount(reverbAmount);
    engine.dsp.reverb.set_diffusion(patch.reverb_diffusion);
    if (patch.space >= 1.75f) {
      engine.dsp.reverb.set_time(1.0f);
      engine.dsp.reverb.set_input_gain(0.0f);
      engine.dsp.reverb.set_lp(1.0f);
    } else {
      engine.dsp.reverb.set_time(reverbTime);
      engine.dsp.reverb.set_input_gain(0.2f);
      engine.dsp.reverb.set_lp(patch.reverb_lp);
    }
    engine.dsp.reverb.Process(engine.main, engine.aux, static_cast<size_t>(count));

    // ---- Output (interleaved L/R; part.cc main=right, aux=left) ----
    for (int i = 0; i < count; ++i) {
      stereoOut[2 * (frame + i)] = engine.aux[i];
      stereoOut[2 * (frame + i) + 1] = engine.main[i];
    }
    frame += count;
  }

  engine.noiseSeed = stmlib::Random::state();
  // Publish metering (~per-render; the shell throttles UI reads).
  MeterSnapshot snapshot;
  snapshot.exciterLevel = ominousMode
      ? (patch.exciter_blow_level + patch.exciter_strike_level) * 0.5f
      : std::clamp(exciterMeter * 16.0f, 0.0f, 1.0f);
  if (engine.muted) snapshot.exciterLevel = 0.0f;
  const float resonator = engine.resonatorLevel * 16.0f;
  snapshot.resonatorLevel = resonator < 1.0f ? resonator : 1.0f;
  snapshot.masterLevel = std::max(snapshot.exciterLevel, snapshot.resonatorLevel);
  snapshot.error = engine.error;
  for (int v = 0; v < kMaxVoices; ++v) {
    snapshot.voiceActive[v] = !engine.muted && v < polyphony &&
        (engine.router.voice(v).gate ||
         (!ominousMode && engine.dsp.voices[v].exciter_level() > 1e-3f));
  }
  engine.meter.publish(snapshot);
}

}  // namespace polyhedra::core
