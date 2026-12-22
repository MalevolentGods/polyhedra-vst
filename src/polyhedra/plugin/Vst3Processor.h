// SPDX-License-Identifier: AGPL-3.0-only
// VST3 audio processor (constitution IV: RT-safe audio/MIDI path; no DSP in
// the shell — the core Engine owns all synthesis).
#pragma once
#include <memory>
#include <atomic>

#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "public.sdk/source/vst/vstaudioeffect.h"

#include "polyhedra/core/Engine.h"
#include "polyhedra/plugin/MidiInput.h"
#include "polyhedra/plugin/PluginSession.h"

namespace polyhedra::plugin {

class Vst3Processor final : public Steinberg::Vst::AudioEffect {
 public:
  static Steinberg::FUnknown* create(void*);

  Vst3Processor() = default;
  ~Vst3Processor() override;

  Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
  Steinberg::tresult PLUGIN_API terminate() override;
  Steinberg::tresult PLUGIN_API setBusArrangements(
      Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
      Steinberg::Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) override;
  Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) override;
  Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& setup) override;
  Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) override;
  Steinberg::tresult PLUGIN_API setProcessing(Steinberg::TBool state) override;
  Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override;
  Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) override;
  Steinberg::uint32 PLUGIN_API getLatencySamples() override;
  Steinberg::uint32 PLUGIN_API getTailSamples() override;
  Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) override;

  std::shared_ptr<PluginSession> session() const { return session_; }

  DEFINE_INTERFACES
  END_DEFINE_INTERFACES(Steinberg::Vst::AudioEffect)
  REFCOUNT_METHODS(Steinberg::Vst::AudioEffect)

 private:
  void applyCurrentParameters();

  std::shared_ptr<PluginSession> session_;
  std::unique_ptr<core::Engine> engine_;
  MidiInput midi_;
  double sampleRate_{48000.0};
  int maxFrames_{512};
  bool resetOnActivation_{false};
  std::atomic<bool> panicRequested_{false};
  std::atomic<unsigned> patchVersion_{0};
  unsigned appliedVersion_{0};
};

}  // namespace polyhedra::plugin
