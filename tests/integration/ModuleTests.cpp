// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"

#include <cmath>
#include "polyhedra/plugin/PluginState.h"
#include "polyhedra/presets/PresetBank.h"
#include "pluginterfaces/gui/iplugview.h"
#include "public.sdk/source/vst/vstpresetfile.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"

#ifdef _WIN32
#include <windows.h>
#else
#import <AppKit/AppKit.h>
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {
// A private native parent exercises the actual bundle's editor bridge.
struct EditorHost {
#ifdef _WIN32
  HWND parent = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1600, 1040, nullptr, nullptr,
                                GetModuleHandleW(nullptr), nullptr);
  ~EditorHost() { DestroyWindow(parent); }
  void* handle() const { return parent; }
  const char* type = kPlatformTypeHWND;
  void pump() {
    const auto end = GetTickCount64() + 65;
    while (GetTickCount64() < end) {
      MSG message{};
      while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
      }
      Sleep(1);
    }
  }
#else
  NSView* parent;
  EditorHost() {
    [NSApplication sharedApplication];
    parent = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1600, 1040)];
  }
  void* handle() const { return (__bridge void*)parent; }
  const char* type = kPlatformTypeNSView;
  void pump() {
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.065]];
  }
#endif
};
}  // namespace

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
    EditorHost window;
    REQUIRE(window.handle());
    FUnknownPtr<IConnectionPoint> audio(component), ui(controller);
    REQUIRE(audio && ui);
    REQUIRE(audio->connect(ui) == kResultOk);
    REQUIRE(ui->connect(audio) == kResultOk);
    polyhedra::presets::PresetBank bank;
    REQUIRE(!bank.entries().empty());
    const auto& first = bank.entries().front();
    polyhedra::presets::PatchState patch;
    REQUIRE(bank.load(first.name, first.origin, patch));
    BufferStream preset;
    REQUIRE(polyhedra::plugin::writeStream(
        &preset, polyhedra::plugin::encodeHostState(polyhedra::presets::encode(patch))));
    for (ProcessSetup setup : {ProcessSetup{kRealtime, kSample32, 128, 48000},
                               ProcessSetup{kRealtime, kSample32, 512, 96000}}) {
      auto view = owned(controller->createView(ViewType::kEditor));
      REQUIRE(view && view->attached(window.handle(), window.type) == kResultOk);
      for (auto size : {ViewRect(0, 0, 800, 520), ViewRect(0, 0, 1600, 1040),
                        ViewRect(0, 0, 1200, 520), ViewRect(0, 0, 1000, 700)}) {
        REQUIRE(view->onSize(&size) == kResultOk);
        ViewRect actual;
        REQUIRE(view->getSize(&actual) == kResultOk);
        REQUIRE(actual.getWidth() == size.getWidth() && actual.getHeight() == size.getHeight());
      }
      constexpr auto damping = polyhedra::core::kResonatorDamping;
      // Exercise the default sound first, then recall a factory patch after reopening.
      if (setup.sampleRate == 96000) {
        REQUIRE(component->setState(&preset) == kResultOk);
        REQUIRE(controller->setComponentState(&preset) == kResultOk);
        REQUIRE(std::abs(controller->getParamNormalized(damping) - patch.values[damping]) < 1e-6);
      }
      window.pump();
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
      REQUIRE(processor->process(data) == kResultOk);
      for (int i = 0; i < data.numSamples; ++i) REQUIRE(left[i] == 0 && right[i] == 0);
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
      REQUIRE(changes.addParameterData(damping, index)->addPoint(0, 0.5, index) == kResultOk);
      REQUIRE(controller->setParamNormalized(damping, 0.5) == kResultOk);
      data.inputParameterChanges = &changes;
      REQUIRE(processor->process(data) == kResultOk);
      window.pump();
      float peak = 0;
      for (int i = 0; i < data.numSamples; ++i) {
        REQUIRE(std::isfinite(left[i]) && std::isfinite(right[i]));
        peak = std::max(peak, std::abs(left[i]));
      }
      REQUIRE(peak > 1e-5f);
      HostMessage panic;
      panic.setMessageID("Panic");
      REQUIRE(audio->notify(&panic) == kResultOk);
      REQUIRE(processor->process(data) == kResultOk);
      for (int i = 0; i < data.numSamples; ++i) REQUIRE(left[i] == 0 && right[i] == 0);
      processor->setProcessing(false);
      REQUIRE(component->setActive(false) == kResultOk);
      REQUIRE(view->removed() == kResultOk);
    }
    REQUIRE(ui->disconnect(audio) == kResultOk);
    REQUIRE(audio->disconnect(ui) == kResultOk);
    REQUIRE(controller->terminate() == kResultOk);
    REQUIRE(component->terminate() == kResultOk);
  });
}
