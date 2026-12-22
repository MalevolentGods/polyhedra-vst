// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"

#include <array>
#include <cmath>
#include <limits>

#include "polyhedra/plugin/Vst3Controller.h"
#include "polyhedra/plugin/Vst3Processor.h"
#include "polyhedra/plugin/Parameters.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/vstpresetfile.h"
#include "polyhedra/plugin/PluginState.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace polyhedra;

namespace {
struct Host {
  HostApplication app;
  plugin::Vst3Processor processor;
  plugin::Vst3Controller controller;
  ProcessSetup setup{kRealtime, kSample32, 128, 48000.0};
  ProcessData data;
  AudioBusBuffers bus;
  float left[512]{}, right[512]{};
  float* channels[2]{left, right};
  EventList events;
  ParameterChanges changes{40};

  Host() {
    REQUIRE(processor.initialize(&app) == kResultOk);
    REQUIRE(controller.initialize(&app) == kResultOk);
    REQUIRE(processor.setupProcessing(setup) == kResultOk);
    REQUIRE(processor.setActive(true) == kResultOk);
    data.numOutputs = 1;
    data.outputs = &bus;
    bus.numChannels = 2;
    bus.channelBuffers32 = channels;
    data.numSamples = 128;
    data.inputEvents = &events;
    data.inputParameterChanges = &changes;
  }

  void note(int position = 0) {
    Event event{};
    event.type = Event::kNoteOnEvent;
    event.noteOn.pitch = 60;
    event.noteOn.velocity = 0.8f;
    event.sampleOffset = position;
    REQUIRE(events.addEvent(event) == kResultOk);
  }

  void change(ParamID id, double normalized, int position = 0) {
    int32 index = 0;
    auto* queue = changes.addParameterData(id, index);
    REQUIRE(queue && queue->addPoint(position, normalized, index) == kResultOk);
  }

  ~Host() {
    processor.setActive(false);
    controller.terminate();
    processor.terminate();
  }
};
}  // namespace

int main() {
  int failures = 0;
  failures += test::run("host automation displays pitch controls in semitones", [] {
    Host host;
    for (auto id : {core::kPitchFm, core::kFineTune}) {
      REQUIRE(host.controller.normalizedParamToPlain(id, 0) == core::kParameterTable[id].min);
      REQUIRE(host.controller.normalizedParamToPlain(id, 0.5) == 0);
      REQUIRE(host.controller.normalizedParamToPlain(id, 1) == core::kParameterTable[id].max);
    }
  });
  failures += test::run("host receives native conversion latency and freeze tail", [] {
    Host host;
    REQUIRE(host.processor.getTailSamples() == kInfiniteTail);
    REQUIRE(host.processor.getLatencySamples() == 48);
    host.setup.sampleRate = 96000;
    REQUIRE(host.processor.setupProcessing(host.setup) == kResultOk);
    REQUIRE(host.processor.getLatencySamples() == 96);
  });
  failures += test::run("four voices stay quiet before MIDI and bounded on chords", [] {
    Host host;
    for (int i = 0; i < 16; ++i) {
      REQUIRE(host.processor.process(host.data) == kResultOk);
      for (auto* channel : host.channels)
        for (int j = 0; j < 128; ++j) REQUIRE(channel[j] == 0);
    }
    for (int key : {60, 64, 67, 72}) {
      Event e{};
      e.type = Event::kNoteOnEvent;
      e.noteOn.pitch = key;
      e.noteOn.velocity = 1;
      REQUIRE(host.events.addEvent(e) == kResultOk);
    }
    for (int i = 0; i < 32; ++i) {
      REQUIRE(host.processor.process(host.data) == kResultOk);
      host.events.clear();
      for (auto* channel : host.channels)
        for (int j = 0; j < 128; ++j) REQUIRE(std::abs(channel[j]) <= 1);
    }
  });
  for (bool offline : {false, true}) {
    failures += test::run(offline ? "offline setup discards the live voice"
                                  : "processing restart discards a pending attack", [offline] {
      Host host;
      host.processor.setProcessing(true);
      host.note(offline ? 0 : 127);
      REQUIRE(host.processor.process(host.data) == kResultOk);
      host.events.clear();
      if (offline) {
        REQUIRE(host.processor.setActive(false) == kResultOk);
        host.setup.processMode = host.data.processMode = kOffline;
        REQUIRE(host.processor.setupProcessing(host.setup) == kResultOk);
        REQUIRE(host.processor.setActive(true) == kResultOk);
      } else {
        host.processor.setProcessing(false);
        host.processor.setProcessing(true);
      }
      for (int block = 0; block < 8; ++block) {
        REQUIRE(host.processor.process(host.data) == kResultOk);
        for (auto* channel : host.channels)
          for (int i = 0; i < host.data.numSamples; ++i) REQUIRE(channel[i] == 0);
      }
      host.note();
      REQUIRE(host.processor.process(host.data) == kResultOk);
      bool audible = false;
      for (int i = 0; i < host.data.numSamples; ++i)
        audible |= std::abs(host.right[i]) > 1e-6f;
      REQUIRE(audible);
    });
  }
  failures += test::run("dense automation does not drop the last valid point", [] {
    Host host;
    int32 index{};
    host.setup.maxSamplesPerBlock = 4096;
    REQUIRE(host.processor.setupProcessing(host.setup) == kResultOk);
    host.data.numSamples = 4096;
    host.data.numOutputs = 0;
    auto* queue = host.changes.addParameterData(core::kBowLevel, index);
    for (int i = 0; i < 4096; ++i)
      REQUIRE(queue->addPoint(i, 0.25, index) == kResultOk);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    REQUIRE(host.processor.session()->parameterValue(core::kBowLevel) == 0.25f);
  });
  failures += test::run("short stream transfers cannot silently truncate state", [] {
    struct ShortStream : BufferStream {
      tresult PLUGIN_API write(void* data, int32 size, int32* written) override {
        return BufferStream::write(data, size - 1, written);
      }
    } stream;
    REQUIRE(!plugin::writeStream(&stream, "patch"));
  });
  failures += test::run("state survives connection, restore, playback and reactivation", [] {
    Host host;
    host.change(core::kSpace, 0.75);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    host.changes.clearQueue();
    BufferStream state;
    REQUIRE(host.processor.getState(&state) == kResultOk);
    REQUIRE(host.controller.connect(&host.processor) == kResultOk);
    REQUIRE(host.processor.session()->parameterValue(core::kSpace) == 1.5f);
    host.change(core::kSpace, 0);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    host.changes.clearQueue();
    REQUIRE(host.processor.setState(&state) == kResultOk);
    REQUIRE(host.controller.setComponentState(&state) == kResultOk);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    REQUIRE(host.controller.getParamNormalized(core::kSpace) == 0.75);
    REQUIRE(host.processor.session()->parameterValue(core::kSpace) == 1.5f);
  });
  failures += test::run("editor panic reaches the audio component", [] {
    Host host;
    host.note();
    REQUIRE(host.processor.process(host.data) == kResultOk);
    host.events.clear();
    HostMessage message;
    message.setMessageID("Panic");
    REQUIRE(host.processor.notify(&message) == kResultOk);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    for (float x : host.left) REQUIRE(x == 0);
  });
  failures += test::run("editor receives audio activity through the host connection", [] {
    Host host;
    REQUIRE(host.processor.connect(&host.controller) == kResultOk);
    REQUIRE(host.controller.connect(&host.processor) == kResultOk);
    host.note();
    REQUIRE(host.processor.process(host.data) == kResultOk);
    HostMessage message;
    message.setMessageID("RequestMeter");
    REQUIRE(host.processor.notify(&message) == kResultOk);
    REQUIRE(host.controller.session()->meter().latest().masterLevel > 0);
  });
  failures += test::run("host can discover the editor and all MIDI channels", [] {
    Host host;
    TUID cid{};
    REQUIRE(host.processor.getControllerClassId(cid) == kResultTrue);
    BusInfo info{};
    REQUIRE(host.processor.getBusInfo(kEvent, kInput, 0, info) == kResultTrue);
    REQUIRE(info.channelCount == 16);
  });
  failures += test::run("MIDI controls map through registered host parameters", [] {
    Host host;
    FUnknownPtr<IMidiMapping> mapping(static_cast<IEditController*>(&host.controller));
    REQUIRE(mapping);
    for (auto cc : {kCtrlModWheel, kCtrlAllNotesOff, kAfterTouch, kPitchBend}) {
      ParamID a{}, b{};
      REQUIRE(mapping->getMidiControllerAssignment(0, 0, cc, a) == kResultTrue);
      REQUIRE(mapping->getMidiControllerAssignment(0, 15, cc, b) == kResultTrue);
      if (cc == kPitchBend || cc == kAfterTouch) REQUIRE(a != b);
      REQUIRE(host.controller.getParameterObject(a));
      REQUIRE(host.controller.getParameterObject(b));
    }
  });
  failures += test::run("the processor starts with the registry defaults", [] {
    Host host;
    for (const auto& info : core::kParameterTable)
      REQUIRE(host.processor.session()->parameterValue(info.id) == info.def);
  });
  failures += test::run("stereo samples and mid-block automation match the core", [] {
    Host host;
    for (const auto& info : core::kParameterTable)
      host.change(info.id, plugin::defaultNormalized(info.id));
    host.change(core::kSpace, 0.0, 64);
    host.note();
    REQUIRE(host.processor.process(host.data) == kResultOk);
    core::Engine reference({});
    float expected[256]{};
    core::VoiceEvent note{core::VoiceEvent::Kind::NoteOn, 0, 60, 0.8f};
    reference.render(&note, 1, expected, 64);
    reference.setParameter(core::kSpace, 0);
    reference.render(nullptr, 0, expected + 128, 64);
    for (int i = 0; i < 128; ++i) {
      REQUIRE(host.left[i] == core::Engine::outputSample(expected[2 * i]));
      REQUIRE(host.right[i] == core::Engine::outputSample(expected[2 * i + 1]));
    }
  });
  failures += test::run("unsupported processing formats are rejected", [] {
    Host host;
    host.setup.symbolicSampleSize = kSample64;
    REQUIRE(host.processor.setupProcessing(host.setup) != kResultOk);
  });
  failures += test::run("parameter-only flush and note before audio", [] {
    Host host;
    host.note();
    host.change(core::kSpace, 0.75);
    ProcessData flush{};
    flush.inputParameterChanges = &host.changes;
    flush.inputEvents = &host.events;
    REQUIRE(host.processor.process(flush) == kResultOk);
    REQUIRE(host.processor.session()->parameterValue(core::kSpace) == 1.5f);
    host.events.clear();
    host.changes.clearQueue();
    REQUIRE(host.processor.process(host.data) == kResultOk);
    REQUIRE(host.processor.session()->meter().latest().voiceActive[0]);
  });
  failures += test::run("play, automate, resize, change rate and unload", [] {
    Host host;
    host.note(127);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    host.events.clear();
    host.change(core::kBowLevel, 0.25);
    REQUIRE(host.processor.process(host.data) == kResultOk);
    REQUIRE(host.processor.session()->meter().latest().voiceActive[0]);
    host.changes.clearQueue();
    host.setup.maxSamplesPerBlock = 512;
    host.setup.sampleRate = 96000.0;
    REQUIRE(host.processor.setActive(false) == kResultOk);
    REQUIRE(host.processor.setupProcessing(host.setup) == kResultOk);
    REQUIRE(host.processor.setActive(true) == kResultOk);
    host.data.numSamples = 512;
    REQUIRE(host.processor.process(host.data) == kResultOk);
    REQUIRE(host.processor.session()->parameterValue(core::kBowLevel) == 0.25f);
    REQUIRE(host.processor.session()->meter().latest().voiceActive[0]);
    for (float x : host.right) REQUIRE(std::isfinite(x));
    host.data.numSamples = 513;
    REQUIRE(host.processor.process(host.data) != kResultOk);
  });
  return failures ? 1 : 0;
}
