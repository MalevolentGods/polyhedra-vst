// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/Vst3Processor.h"

#include <algorithm>
#include <cmath>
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
  setControllerClass(plugin::controllerClass);
  session_ = std::make_shared<PluginSession>();
  engine_ = std::make_unique<core::Engine>(core::EngineConfig{});
  // One stereo output bus, one MIDI event input bus (instrument).
  addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);
  addEventInput(STR16("MIDI In"), 16);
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
  if (numIns == 0 && numOuts == 1 && outputs && outputs[0] == SpeakerArr::kStereo) {
    return kResultTrue;
  }
  return kResultFalse;
}

tresult PLUGIN_API Vst3Processor::canProcessSampleSize(int32 symbolicSampleSize) {
  // 32-bit float only for v1 (hosts convert 64-bit buses).
  return symbolicSampleSize == kSample32 ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API Vst3Processor::setupProcessing(ProcessSetup& setup) {
  const bool offlineBoundary = setup.processMode == kOffline || processSetup.processMode == kOffline;
  if (!engine_ || setup.maxSamplesPerBlock <= 0 ||
      !(setup.sampleRate >= 32000 && setup.sampleRate <= 192000) ||
      AudioEffect::setupProcessing(setup) != kResultOk) return kResultFalse;
  sampleRate_ = setup.sampleRate;
  maxFrames_ = setup.maxSamplesPerBlock;
  engine_->setSampleRate(sampleRate_);
  // Keep held notes across live buffer/rate changes, but never carry
  // live voices into a bounce or reuse the previous bounce's tail.
  if (offlineBoundary) engine_->noteResets();
  resetOnActivation_ = false;
  return kResultOk;
}

tresult PLUGIN_API Vst3Processor::setActive(TBool state) {
  if (!engine_) return kResultFalse;
  if (state && resetOnActivation_) engine_->noteResets();
  resetOnActivation_ = !state;
  return AudioEffect::setActive(state);
}

tresult PLUGIN_API Vst3Processor::setProcessing(TBool state) {
  if (!engine_) return kResultFalse;
  // Reset on stop so MIDI queued before the next audio block survives.
  if (!state) engine_->noteResets();
  return kResultOk;
}

void Vst3Processor::applyCurrentParameters() {
  // The UI publishes state, but only the audio thread touches DSP. Defer
  // to the next block if a state restore overlaps this snapshot.
  const unsigned version = patchVersion_.load();
  if (version == appliedVersion_ || (version & 1u)) return;
  float values[core::kParameterCount];
  for (const auto& info : core::kParameterTable)
    values[info.id] = session_->parameterValue(info.id);
  if (patchVersion_.load() != version) return;
  for (const auto& info : core::kParameterTable)
    engine_->setParameter(info.id, values[info.id]);
  appliedVersion_ = version;
}

tresult PLUGIN_API Vst3Processor::process(ProcessData& data) {
  const int frames = data.numSamples;
  if (!engine_ || frames < 0 || frames > maxFrames_ || data.symbolicSampleSize != kSample32)
    return kResultFalse;

  float** channels = nullptr;
  if (frames > 0 && data.numOutputs > 0) {
    if (!data.outputs || data.outputs[0].numChannels != 2 ||
        !data.outputs[0].channelBuffers32) return kResultFalse;
    channels = data.outputs[0].channelBuffers32;
    data.outputs[0].silenceFlags = 0;
  }

  applyCurrentParameters();
  if (panicRequested_.exchange(false)) engine_->panic();
  const auto changes = midi_.collect(data);
  size_t next = 0;
  int frame = 0;
  float stereo[2 * core::kEngineBlockSize];
  do {
    while (next < changes.size() && changes[next].event.position <= frame) {
      const auto& change = changes[next++];
      if (change.parameter >= 0) {
        session_->setParameterValue(change.parameter, change.event.value);
        engine_->setParameter(change.parameter, change.event.value);
      } else {
        auto event = change.event;
        if (event.kind == core::VoiceEvent::Kind::Bend)
          event.value *= engine_->parameter(core::kPitchBendRange);
        engine_->dispatch(event);
      }
    }
    if (!frames) break;  // parameter-only flush or MIDI pre-roll
    const int end = next < changes.size() ? changes[next].event.position : frames;
    const int count = std::min(core::kEngineBlockSize, end - frame);
    engine_->render(nullptr, 0, stereo, count);
    if (channels) {
      for (int i = 0; i < count; ++i) {
        if (channels[0]) channels[0][frame + i] = core::Engine::outputSample(stereo[2 * i]);
        if (channels[1]) channels[1][frame + i] = core::Engine::outputSample(stereo[2 * i + 1]);
      }
    }
    frame += count;
  } while (frame < frames);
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
  if (!session_ || !readStream(state, bytes)) return kResultFalse;
  std::string body;
  std::string error;
  if (!decodeHostState(bytes, body, error)) return kResultFalse;
  presets::PatchState patchState;
  if (!presets::decode(body, patchState, error)) return kResultFalse;
  ++patchVersion_;
  for (const auto& info : core::kParameterTable)
    session_->setParameterValue(info.id, std::clamp(patchState.values[info.id], info.min, info.max));
  ++patchVersion_;
  return kResultOk;
}

uint32 PLUGIN_API Vst3Processor::getLatencySamples() {
  return engine_ ? uint32(engine_->latencySamples()) : 0;
}

uint32 PLUGIN_API Vst3Processor::getTailSamples() {
  // Space can enter freeze under automation even during an existing tail.
  return kInfiniteTail;
}

tresult PLUGIN_API Vst3Processor::notify(IMessage* message) {
  if (!session_ || !message || !message->getMessageID()) return kResultFalse;
  if (std::strcmp(message->getMessageID(), "Panic") == 0) {
    panicRequested_.store(true);
    return kResultOk;
  }
  // The editor timer requests a snapshot on the UI thread. Never allocate
  // or send VST messages in process().
  if (std::strcmp(message->getMessageID(), "RequestMeter") == 0) {
    auto reply = owned(allocateMessage());
    if (!reply || !reply->getAttributes()) return kResultFalse;
    reply->setMessageID("Meter");
    const auto meter = session_->meter().latest();
    auto* attributes = reply->getAttributes();
    attributes->setFloat("exciter", meter.exciterLevel);
    attributes->setFloat("resonator", meter.resonatorLevel);
    attributes->setInt("error", meter.error);
    return sendMessage(reply);
  }
  return AudioEffect::notify(message);
}

}  // namespace polyhedra::plugin
