// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"

#include <cmath>
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

int main() {
  return polyhedra::test::run("load the built VST3 and play through its factory", [] {
    HostApplication host;
    std::string error;
    const auto module = VST3::Hosting::Module::create(POLYHEDRA_BUNDLE, error);
    if (!module) throw std::runtime_error(error);
    const auto& factory = module->getFactory();
    const auto classes = factory.classInfos();
    REQUIRE(classes.size() == 2);
    for (const auto& info : classes) REQUIRE(info.version() == EXPECTED_VERSION);
    auto component = factory.createInstance<IComponent>(classes[0].ID());
    REQUIRE(component && component->initialize(&host) == kResultOk);
    TUID controllerId{};
    REQUIRE(component->getControllerClassId(controllerId) == kResultTrue);
    auto controller = factory.createInstance<IEditController>(VST3::UID(controllerId));
    REQUIRE(controller && controller->initialize(&host) == kResultOk);
    FUnknownPtr<IAudioProcessor> processor(component);
    REQUIRE(processor);
    for (ProcessSetup setup : {ProcessSetup{kRealtime, kSample32, 128, 48000},
                               ProcessSetup{kRealtime, kSample32, 512, 96000}}) {
      REQUIRE(processor->setupProcessing(setup) == kResultOk);
      REQUIRE(component->activateBus(kAudio, kOutput, 0, true) == kResultOk);
      REQUIRE(component->activateBus(kEvent, kInput, 0, true) == kResultOk);
      REQUIRE(component->setActive(true) == kResultOk);
      processor->setProcessing(true);
      ProcessData data;
      float left[512]{}, right[512]{};
      float* channels[]{left, right};
      AudioBusBuffers bus;
      bus.channelBuffers32 = channels;
      bus.numChannels = 2;
      data.numOutputs = 1;
      data.outputs = &bus;
      data.numSamples = setup.maxSamplesPerBlock;
      EventList events;
      Event event{};
      event.type = Event::kNoteOnEvent;
      event.noteOn.pitch = 64;
      event.noteOn.velocity = 0.9f;
      REQUIRE(events.addEvent(event) == kResultOk);
      data.inputEvents = &events;
      REQUIRE(processor->process(data) == kResultOk);
      events.clear();
      ParameterChanges changes{1};
      int32 index{};
      REQUIRE(changes.addParameterData(19, index)->addPoint(0, 0.5, index) == kResultOk);
      data.inputParameterChanges = &changes;
      REQUIRE(processor->process(data) == kResultOk);
      float peak = 0;
      for (int i = 0; i < data.numSamples; ++i) {
        REQUIRE(std::isfinite(left[i]) && std::isfinite(right[i]));
        peak = std::max(peak, std::abs(left[i]));
      }
      REQUIRE(peak > 1e-5f);
      processor->setProcessing(false);
      REQUIRE(component->setActive(false) == kResultOk);
    }
    REQUIRE(controller->terminate() == kResultOk);
    REQUIRE(component->terminate() == kResultOk);
  });
}
