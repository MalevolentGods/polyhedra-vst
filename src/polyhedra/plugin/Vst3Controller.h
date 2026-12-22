// SPDX-License-Identifier: AGPL-3.0-only
// VST3 edit controller (FR-005, FR-019): exposes the 38 frozen registry
// parameters, reports editor gestures through the host, and serializes controller state.
#pragma once
#include <memory>

#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include "polyhedra/plugin/PluginSession.h"

namespace Steinberg::Vst {
class Parameter;
}

namespace polyhedra::plugin {

class Vst3Controller final : public Steinberg::Vst::EditController,
                             public Steinberg::Vst::IMidiMapping {
 public:
  static Steinberg::FUnknown* create(void*);

  Vst3Controller();
  ~Vst3Controller() override;

  Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
  Steinberg::tresult PLUGIN_API terminate() override;
  Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API setParamNormalized(Steinberg::Vst::ParamID tag,
                                                   Steinberg::Vst::ParamValue value) override;
  Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) override;
  Steinberg::tresult PLUGIN_API getMidiControllerAssignment(
      Steinberg::int32 bus, Steinberg::int16 channel, Steinberg::Vst::CtrlNumber controller,
      Steinberg::Vst::ParamID& id) override;
  Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) override;

  std::shared_ptr<PluginSession> session() const { return session_; }
  void applyPatchState(const polyhedra::presets::PatchState& state);
  // Editor gestures bracket host notifications with these (VST3: programmatic
  // state application must not re-enter the host).
  void beginGesture() { gestureDepth_++; }
  void endGesture() { if (gestureDepth_ > 0) gestureDepth_--; }

  DEFINE_INTERFACES
    DEF_INTERFACE(Steinberg::Vst::IMidiMapping)
  END_DEFINE_INTERFACES(Steinberg::Vst::EditController)
  REFCOUNT_METHODS(Steinberg::Vst::EditController)

 private:
  int gestureDepth_{0};

  std::shared_ptr<PluginSession> session_;
};

}  // namespace polyhedra::plugin
