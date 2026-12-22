// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/Vst3Processor.h"

#include <algorithm>
#include <cstring>

#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/plugin/PluginIds.h"
#include "polyhedra/plugin/PluginState.h"
#include "polyhedra/presets/StateCodec.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace polyhedra::plugin {

FUnknown* Vst3Processor::create(void*) {
  return static_cast<IAudioProcessor*>(new Vst3Processor);
}

Vst3Processor::~Vst3Processor() = default;

tresult PLUGIN_API Vst3Processor::initialize(FUnknown* context) {
  if (AudioEffect::initialize(context) != kResultOk) return kResultFalse;
  session_ = std::make_shared<PluginSession>();
  // One stereo output bus, one MIDI event input bus (instrument).
  addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);
  addEventInput(STR16("MIDI In"), 1);
  return kResultOk;
}

tresult PLUGIN_API Vst3Processor::terminate() {
  engine_.reset();
  session_.reset();
  return AudioEffect::terminate();
}

tresult PLUGIN_API Vst3Processor::setBusArrangements(SpeakerArrangement* inputs,
                                                     int32 numIns,
                                                     SpeakerArrangement* outputs,
                                                     int32 numOuts) {
  (void)inputs;
  if (numIns == 0 && numOuts == 1 && outputs[0] == SpeakerArr::kStereo) {
    return kResultTrue;
  }
  return kResultFalse;
}

tresult PLUGIN_API Vst3Processor::canProcessSampleSize(int32 symbolicSampleSize) {
  // 32-bit float only for v1 (hosts convert 64-bit buses).
  return symbolicSampleSize == kSample32 ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API Vst3Processor::setupProcessing(ProcessSetup& setup) {
  sampleRate_ = setup.sampleRate;
  maxFrames_ = setup.maxSamplesPerBlock;
  if (engine_) {
    // SR/buffer changes re-init the engine (lifecycle gate; parameters kept).
    const int polyphony = std::clamp(int(session_->parameterValue(core::kPolyphony) + 0.5f), 1, core::kMaxVoices);
    engine_ = std::make_unique<core::Engine>(
        core::EngineConfig{sampleRate_, maxFrames_, polyphony,
                           int(session_->parameterValue(core::kEngineMode) + 0.5f)});
    applyCurrentParameters();
  }
  return kResultOk;
}

tresult PLUGIN_API Vst3Processor::setActive(TBool state) {
  if (state) {
    ensureEngine();
    applyCurrentParameters();
    if (engine_) engine_->noteResets();
  } else {
    // Unload with held notes: clean note-offs (FR-022; no stuck notes).
    if (engine_) engine_->noteResets();
  }
  active_ = state != 0;
  return AudioEffect::setActive(state);
}

void Vst3Processor::ensureEngine() {
  if (engine_) return;
  const int polyphony =
      std::clamp(int(session_->parameterValue(core::kPolyphony) + 0.5f), 1, core::kMaxVoices);
  engine_ = std::make_unique<core::Engine>(core::EngineConfig{
      sampleRate_, maxFrames_, polyphony, int(session_->parameterValue(core::kEngineMode) + 0.5f)});
  applyCurrentParameters();
  interleave_.assign(size_t(maxFrames_) * 2, 0.0f);
}

void Vst3Processor::applyCurrentParameters() {
  if (!engine_) return;
  for (int index = 0; index < core::kParameterCount; ++index) {
    engine_->setParameter(index, session_->parameterValue(index));
  }
}

tresult PLUGIN_API Vst3Processor::process(ProcessData& data) {
  if (!engine_) {
    ensureEngine();
    if (!engine_) return kResultFalse;
  }

  const int32 frames = data.numSamples;
  float* left = data.outputs[0].channelBuffers32[0];
  float* right = data.outputs[0].channelBuffers32[1];

  // Parameter automation (host queue) -> engine ingest.
  if (data.inputParameterChanges) {
    const int32 queueCount = data.inputParameterChanges->getParameterCount();
    for (int32 q = 0; q < queueCount; ++q) {
      IParamValueQueue* queue = data.inputParameterChanges->getParameterData(q);
      if (!queue) continue;
      const int32 id = int32(queue->getParameterId());
      if (id < 0 || id >= core::kParameterCount) continue;
      const int32 pointCount = queue->getPointCount();
      for (int32 p = 0; p < pointCount; ++p) {
        int32 offset = 0;
        ParamValue normalized = 0.0;
        if (queue->getPoint(p, offset, normalized) == kResultTrue) {
          const float native = normalizedToNative(id, normalized);
          session_->setParameterValue(id, native);
          engine_->setParameter(id, native);
        }
      }
    }
  }

  // MIDI events -> VoiceEvents (sample-accurate positions).
  midi_.reset();
  if (data.inputEvents) {
    const int32 eventCount = data.inputEvents->getEventCount();
    for (int32 i = 0; i < eventCount; ++i) {
      Event event{};
      if (data.inputEvents->getEvent(i, event) != kResultOk) continue;
      const int position = int(event.sampleOffset);
      switch (event.type) {
        case Event::kNoteOnEvent:
          if (event.noteOn.velocity > 0.0f) {
            midi_.noteOn(int(event.noteOn.channel), int(event.noteOn.pitch),
                         float(event.noteOn.velocity), position);
          } else {
            midi_.noteOff(int(event.noteOn.channel), int(event.noteOn.pitch), position);
          }
          break;
        case Event::kNoteOffEvent:
          midi_.noteOff(int(event.noteOff.channel), int(event.noteOff.pitch), position);
          break;
        case Event::kPolyPressureEvent:
          midi_.pressure(int(event.polyPressure.channel), float(event.polyPressure.pressure),
                         position);
          break;
        case Event::kLegacyMIDICCOutEvent:
          midi_.controlChange(int(event.midiCCOut.controlNumber),
                             float(event.midiCCOut.value) / 127.0f, position);
          break;
        default:
          break;
      }
    }
  }
  std::vector<core::VoiceEvent> events = midi_.take();

  // Render into the interleaved scratch, then de-interleave (RT-safe).
  engine_->render(events.data(), int(events.size()), interleave_.data(), frames);
  if (left) std::memcpy(left, interleave_.data(), sizeof(float) * size_t(frames));
  if (right) std::memcpy(right, interleave_.data() + frames, sizeof(float) * size_t(frames));
  if (!left && !right) {
    // Nothing routed; silence is implicit (no crash — constitution IV).
  }

  // Metering -> session (lock-free mailbox, editor reads at ~30 Hz).
  session_->meter().publish(engine_->meter());
  return kResultOk;
}

tresult PLUGIN_API Vst3Processor::getState(IBStream* state) {
  if (!session_) return kResultFalse;
  polyhedra::presets::PatchState patchState;
  for (int index = 0; index < core::kParameterCount; ++index) {
    patchState.values[index] = session_->parameterValue(index);
  }
  return writeStream(state, encodeHostState(polyhedra::presets::encode(patchState)))
             ? kResultOk
             : kResultFalse;
}

tresult PLUGIN_API Vst3Processor::setState(IBStream* state) {
  std::string bytes;
  if (!readStream(state, bytes)) return kResultFalse;
  std::string body;
  std::string error;
  if (!decodeHostState(bytes, body, error)) { std::fprintf(stderr, "POLY: setState decodeHostState failed: %s\n", error.c_str()); return kResultFalse; }
  polyhedra::presets::PatchState patchState;
  if (!polyhedra::presets::decode(body, patchState, error)) return kResultFalse;
  for (int index = 0; index < core::kParameterCount; ++index) {
    session_->setParameterValue(index, patchState.values[index]);
  }
  ensureEngine();
  applyCurrentParameters();
  return kResultOk;
}

uint32 PLUGIN_API Vst3Processor::getTailSamples() {
  // Reverb tail: ~1.6 s at the current rate (space-dependent).
  return uint32(sampleRate_ * 1.6);
}

tresult PLUGIN_API Vst3Processor::connect(IConnectionPoint* other) {
  controller_ = other;
  return AudioEffect::connect(other);
}

tresult PLUGIN_API Vst3Processor::notify(IMessage* message) {
  if (message && message->getMessageID() &&
      std::strcmp(message->getMessageID(), "SetParameter") == 0) {
    int64 id = -1;
    double value = 0.0;
    if (message->getAttributes()->getInt("id", id) == kResultTrue &&
        message->getAttributes()->getFloat("value", value) == kResultTrue) {
      const int index = int(id);
      if (index >= 0 && index < core::kParameterCount) {
        session_->setParameterValue(index, float(value));
        if (engine_) engine_->setParameter(index, float(value));
      }
      return kResultOk;
    }
  }
  return AudioEffect::notify(message);
}

}  // namespace polyhedra::plugin