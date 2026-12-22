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

float slew(float from, float to, float coefficient) {
  const float next = from + coefficient * (to - from);
  return next == from ? to : next;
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
struct Slot {
  Voice voice;
  OminousVoice alternate;
  Patch patch{};
  bool started{};
  float rawGain{};

  void init() {
    voice.Init();
    alternate.Init();
  }
};

struct Firmware {
  Reverb reverb;
  Slot slots[kMaxVoices];
};

struct Engine::Impl {
  explicit Impl(const EngineConfig& config) : reverbBuffer(32768) {
    const bool validRate = config.sampleRate >= kReferenceRate && config.sampleRate <= 192000;
    output.setRate(validRate ? config.sampleRate :
                   (config.sampleRate < kReferenceRate ? kReferenceRate : 192000));
    const int polyphony = std::clamp(config.polyphony, 1, kMaxVoices);
    const int mode = std::clamp(config.engineMode, 0, 1);
    error = !validRate || config.polyphony != polyphony || config.engineMode != mode;
    for (const auto& info : kParameterTable) values[info.id] = info.def;
    values[kPolyphony] = float(polyphony);
    values[kEngineMode] = float(mode);
    configureRouter();
    initFirmware();
  }

  void configureRouter() {
    router.configure(int(values[kPolyphony]), values[kMpeMode] ? MpeMode::Off : MpeMode::Auto,
                     values[kPitchBendRange], values[kVelocityDepth], values[kPressureDepth],
                     int(values[kModWheelRouting]));
  }

  void initFirmware() {
    dsp.reverb.Init(reverbBuffer.data());
    for (auto& slot : dsp.slots) slot.init();
  }

  void resetSlot(int v) {
    auto* slot = &dsp.slots[v];
    if (!slot->started) return;
    slot->~Slot();
    std::memset(static_cast<void*>(slot), 0, sizeof(Slot));
    ::new (slot) Slot;
    slot->init();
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
    output.reset();
    running = false;
    exciterLevel = 0;
  }

  void renderBlock();
  void updatePatch(Slot& slot, float gesture);
  void publishMeter();

  StereoOutput output;
  bool running{};
  bool error{};
  bool panic{};
  float exciterLevel{};
  float space{};
  float fm{};
  float panel[kParameterCount]{};

  std::vector<uint16_t> reverbBuffer;
  alignas(Firmware) unsigned char storage[sizeof(Firmware)]{};
  Firmware& dsp = *::new (storage) Firmware;
  ~Impl() { dsp.~Firmware(); }
  uint32_t noiseSeed{1};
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
  float value = std::clamp(nativeValue, info.min, info.max);
  if (isStepped(id)) value = std::round(value);
  if (engine.values[id] == value) return;
  engine.values[id] = value;
  if (id == kPolyphony || id == kEngineMode) {
    // Retired slots must not resume an old oscillator or gate on re-entry.
    for (int v = id == kPolyphony ? int(value) : 0; v < kMaxVoices; ++v)
      engine.resetSlot(v);
  }
  if (id >= kPolyphony && id <= kMpeMode) engine.configureRouter();
}

float Engine::parameter(int id) const {
  if (id < 0 || id >= kParameterCount) return 0.0f;
  return impl_->values[id];
}

MeterSnapshot Engine::meter() const { return impl_->meter.latest(); }

bool Engine::errorFlag() const { return impl_->error; }

int Engine::latencySamples() const { return impl_->output.latencySamples(); }

float Engine::outputSample(float sample) {
  return stmlib::SoftClip(0.5f * sample);
}

void Engine::setSampleRate(double sampleRate) {
  if (sampleRate >= kReferenceRate && sampleRate <= 192000) impl_->output.setRate(sampleRate);
}

void Engine::dispatch(const VoiceEvent& event) {
  impl_->router.process(&event, 1);
}

void Engine::panic() {
  impl_->panic = true;
  impl_->router.noteResets();
}

void Engine::noteResets() { panic(); }

void Engine::Impl::updatePatch(Slot& slot, float gesture) {
  Patch& patch = slot.patch;
  // Match cv_scaler.cc's post-CV smoothing at the firmware's 2 kHz cadence.
  const auto bind = [&](float& dest, int id, float coefficient, float cap = kCap9995) {
    const float target = std::clamp(panel[id] + gesture * panel[id + 1], 0.0f, cap);
    dest = slot.started && coefficient < 1 ? slew(dest, target, coefficient) : target;
  };
  patch.exciter_envelope_shape = panel[kExciterEnvelopeShape];
  // Alternate's detune lookup reads the next entry even at the last point.
  patch.exciter_bow_level = values[kEngineMode] ?
      std::min(panel[kBowLevel], 0x1.fffffep-1f) : panel[kBowLevel];
  patch.exciter_blow_level = panel[kBlowLevel];
  patch.exciter_strike_level = panel[kStrikeLevel];
  patch.exciter_signature = values[kSignature];
  bind(patch.exciter_bow_timbre, kBowTimbre, 1);
  bind(patch.exciter_blow_meta, kBlowMeta, 0.05f);
  bind(patch.exciter_blow_timbre, kBlowTimbre, 1);
  bind(patch.exciter_strike_meta, kStrikeMeta, 0.05f);
  bind(patch.exciter_strike_timbre, kStrikeTimbre, 1, kCap995);
  bind(patch.resonator_geometry, kResonatorGeometry, 0.05f);
  bind(patch.resonator_brightness, kResonatorBrightness, 1);
  bind(patch.resonator_damping, kResonatorDamping, 1);
  bind(patch.resonator_position, kResonatorPosition, 0.01f);
  patch.resonator_modulation_frequency =
      (0.4f + 0.8f * values[kModulationSpeed]) / float(kReferenceRate);
  patch.resonator_modulation_offset = 0.05f + 0.1f * values[kModulationStrength];
}

void Engine::Impl::renderBlock() {
  constexpr int count = kEngineBlockSize;
  static_assert(count == elements::kMaxBlockSize);
  const int polyphony = router.polyphony();
  const bool alternate = values[kEngineMode] != 0;
  for (int id = 0; id < kParameterCount; ++id)
    panel[id] = running ? slew(panel[id], values[id], 0.01f) : values[id];

  const float wheel = router.modWheelRouting() == 0 ? 0 : router.modWheel();
  const auto gesture = [wheel](float pressure) {
    return kTimbreGesture * std::min(1.0f, wheel + pressure);
  };
  // Space is shared by all notes. Use the strongest pressure on a held key.
  float pressure = 0;
  for (int v = 0; v < polyphony; ++v)
    if (router.voice(v).gate) pressure = std::max(pressure, router.voice(v).pressure);
  const float target = std::clamp(panel[kSpace] + gesture(pressure) * panel[kSpaceDepth], 0.f, 2.f);
  space = running ? slew(space, target, 0.01f) : target;
  const float pitchFm = panel[kPitchFm] * router.modWheel();
  fm = running ? slew(fm, pitchFm, 0.5f) : pitchFm;
  const float transpose = values[kCoarseTransposition] + panel[kFineTune] + fm;

  // Part::Process uses main as right and aux as left.
  const float width = std::min(space, 1.0f);
  const float rawMix = width <= 0.05f ? 1 : (width <= 0.1f ? 2 - width * 20 : 0);
  const float wet = std::max(0.0f, width - 0.1f);
  const float spread = std::min(0.7f, wet);
  const float amount = std::max(0.0f, wet - 0.5f);
  std::fill_n(main, count, 0.0f);
  std::fill_n(aux, count, 0.0f);
  exciterLevel = 0;

  for (int v = 0; v < polyphony; ++v) {
    auto& slot = dsp.slots[v];
    const auto& state = router.voice(v);
    const bool attack = router.consumeAttack(v);
    const bool gate = state.gate || attack;
    if (!gate && !slot.started) continue;
    updatePatch(slot, gesture(state.pressure));
    slot.started = true;
    const float midi = state.note + transpose + state.bendOffset;
    const float strength = router.strengthFor(v);
    if (alternate) {
      if (attack) slot.alternate.Retrigger();
      // Ominous adds strength directly to the VCA even with a low gate.
      slot.alternate.Process(slot.patch, midi, gate ? strength : 0, gate,
                             silence, silence, raw, center, sides, count);
      // Raw FM bypasses that VCA. Fade its direct feed over one tick.
      const float next = gate ? 1.0f : 0.0f;
      for (int i = 0; i < count; ++i) {
        raw[i] *= slot.rawGain + (next - slot.rawGain) * (i + 1) / count;
        exciterLevel = std::max(exciterLevel, std::abs(raw[i]));
      }
      slot.rawGain = next;
    } else {
      if (attack) slot.voice.Retrigger();
      const int pitch = std::clamp(int((midi + 48) * 256), 0, 65535);
      const float frequency = elements::lut_midi_to_f_high[pitch >> 8] *
                              elements::lut_midi_to_f_low[pitch & 0xff];
      slot.voice.set_resonator_model(elements::ResonatorModel(int(values[kResonatorModel])));
      slot.voice.Process(slot.patch, frequency, strength, gate, silence, silence,
                         raw, center, sides, count);
      exciterLevel = std::max(exciterLevel, slot.voice.exciter_level() * 16);
    }
    for (int j = 0; j < count; ++j) {
      const float side = sides[j] * spread;
      const float left = center[j] + side;
      main[j] += center[j] - side;
      aux[j] += left + (raw[j] - left) * rawMix;
    }
  }

  for (int i = 0; i < count; ++i) {
    if (!alternate) {
      main[i] = stmlib::SoftLimit(main[i]);
      aux[i] = stmlib::SoftLimit(aux[i]);
    }
    const float delta = main[i] * main[i] - resonatorLevel;
    resonatorLevel += delta * (delta > 0 ? 0.05f : 0.0005f);
  }
  const bool freeze = space >= 1.75f;
  dsp.reverb.set_amount(amount);
  dsp.reverb.set_diffusion(values[kReverbDiffusion]);
  dsp.reverb.set_time(freeze ? 1 : 0.35f + 1.2f * amount);
  dsp.reverb.set_input_gain(freeze ? 0 : 0.2f);
  dsp.reverb.set_lp(freeze ? 1 : values[kReverbLowPass]);
  dsp.reverb.Process(main, aux, count);
  output.push(aux, main);
  running = true;
  if (!(resonatorLevel < 200)) panic = true;
}

void Engine::Impl::publishMeter() {
  MeterSnapshot snapshot;
  snapshot.exciterLevel = std::min(1.0f, exciterLevel);
  snapshot.resonatorLevel = std::min(1.0f, resonatorLevel * 16);
  snapshot.masterLevel = std::max(snapshot.exciterLevel, snapshot.resonatorLevel);
  snapshot.error = error;
  for (int v = 0; v < router.polyphony(); ++v) {
    const auto& slot = dsp.slots[v];
    snapshot.voiceActive[v] = router.voice(v).gate ||
        (!values[kEngineMode] && slot.started && slot.voice.exciter_level() > 1e-3f);
  }
  meter.publish(snapshot);
}

void Engine::render(const VoiceEvent* events, int eventCount, float* stereoOut, int frames) {
  if (!stereoOut || frames <= 0) return;
  auto& engine = *impl_;
  if (!events) eventCount = 0;
  if (engine.panic) {
    engine.resetFirmware();
    engine.panic = false;
  }
  stmlib::Random::Seed(engine.noiseSeed);
  int next = 0;
  for (int i = 0; i < frames; ++i) {
    while (next < eventCount && events[next].position <= i) dispatch(events[next++]);
    if (engine.output.needsBlock()) {
      if (!engine.running) {
        bool start = false;
        for (int v = 0; v < engine.router.polyphony(); ++v)
          start |= engine.router.voice(v).gate || engine.router.voice(v).attack;
        if (!start) {
          stereoOut[2 * i] = stereoOut[2 * i + 1] = 0;
          continue;
        }
      }
      engine.renderBlock();
    }
    engine.output.read(stereoOut + 2 * i);
  }
  engine.noiseSeed = stmlib::Random::state();
  engine.publishMeter();
}

}  // namespace polyhedra::core
