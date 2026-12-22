// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/Vst3Controller.h"

#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/plugin/PluginIds.h"
#include "polyhedra/plugin/PluginState.h"
#include "polyhedra/presets/StateCodec.h"
#include "polyhedra/ui/PluginView.h"
#include "pluginterfaces/base/conststringtable.h"
#include "public.sdk/source/vst/vstparameters.h"

#include <cstring>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace polyhedra::plugin {

FUnknown* Vst3Controller::create(void*) {
  return static_cast<IEditController*>(new Vst3Controller);
}

Vst3Controller::Vst3Controller() = default;

Vst3Controller::~Vst3Controller() = default;

tresult PLUGIN_API Vst3Controller::initialize(FUnknown* context) {
  if (EditController::initialize(context) != kResultOk) return kResultFalse;
  session_ = std::make_shared<PluginSession>();
  for (int index = 0; index < polyhedra::core::kParameterCount; ++index) {
    const int32 steps = plugin::parameterStepCount(index);
    Parameter* parameter = new Parameter(
        Steinberg::ConstStringTable::instance()->getString(parameterTitle(index)), parameterId(index), nullptr,
        defaultNormalized(index), steps,
        ParameterInfo::kCanAutomate | (steps > 0 ? ParameterInfo::kIsList : 0));
    parameters.addParameter(parameter);
    session_->setParameterValue(index, polyhedra::core::kParameterTable[index].def);
  }
  return kResultOk;
}

tresult PLUGIN_API Vst3Controller::terminate() {
  session_.reset();
  return EditController::terminate();
}

tresult PLUGIN_API Vst3Controller::connect(IConnectionPoint* other) {
  processor_ = other;
  // Push the full current parameter set to the processor (initial sync).
  for (int index = 0; index < polyhedra::core::kParameterCount; ++index) {
    forwardToProcessor(parameterId(index), session_->parameterValue(index));
  }
  return EditController::connect(other);
}

void Vst3Controller::forwardToProcessor(ParamID id, float nativeValue) {
  if (!processor_) return;
  IMessage* message = allocateMessage();
  if (!message) return;
  message->setMessageID("SetParameter");
  message->getAttributes()->setInt("id", int64(id));
  message->getAttributes()->setFloat("value", nativeValue);
  processor_->notify(message);
  message->release();
}

tresult PLUGIN_API Vst3Controller::setParamNormalized(ParamID tag, ParamValue value) {
  const int index = int(tag);
  if (index < 0 || index >= polyhedra::core::kParameterCount) return kResultFalse;
  const float native = normalizedToNative(index, value);
  session_->setParameterValue(index, native);
  forwardToProcessor(tag, native);
  const tresult result = EditController::setParamNormalized(tag, value);
  // Host automation awareness: only editor gestures notify the host — state
  // recall and programmatic paths must not re-enter the host (VST3 rule).
  if (componentHandler && gestureDepth_ > 0) {
    componentHandler->beginEdit(tag);
    componentHandler->performEdit(tag, value);
    componentHandler->endEdit(tag);
  }
  return result;
}

void Vst3Controller::applyPatchState(const polyhedra::presets::PatchState& state) {
  for (int index = 0; index < polyhedra::core::kParameterCount; ++index) {
    const float native = state.values[index];
    session_->setParameterValue(index, native);
    const ParamValue normalized = nativeToNormalized(index, native);
    EditController::setParamNormalized(parameterId(index), normalized);
    forwardToProcessor(parameterId(index), native);
  }
}

tresult PLUGIN_API Vst3Controller::setComponentState(IBStream* state) {
  // Component state shares the same body as our own state chunk.
  std::string bytes;
  if (!readStream(state, bytes)) return kResultFalse;
  std::string body;
  std::string error;
  if (!decodeHostState(bytes, body, error)) return kResultFalse;  // FR-012 graceful
  polyhedra::presets::PatchState patchState;
  if (!polyhedra::presets::decode(body, patchState, error)) return kResultFalse;
  applyPatchState(patchState);
  return kResultOk;
}

tresult PLUGIN_API Vst3Controller::setState(IBStream* state) {
  return setComponentState(state);
}

tresult PLUGIN_API Vst3Controller::getState(IBStream* state) {
  polyhedra::presets::PatchState patchState;
  for (int index = 0; index < polyhedra::core::kParameterCount; ++index) {
    patchState.values[index] = session_->parameterValue(index);
  }
  return writeStream(state, encodeHostState(polyhedra::presets::encode(patchState)))
             ? kResultOk
             : kResultFalse;
}

IPlugView* PLUGIN_API Vst3Controller::createView(FIDString name) {
  if (!name || std::strcmp(name, "editor") != 0) return nullptr;
  return polyhedra::ui::makePluginView(session_, this);  // IEditController* — the view dynamic_casts to the concrete controller
}

tresult PLUGIN_API Vst3Controller::notify(Vst::IMessage* message) {
  return EditController::notify(message);
}

}  // namespace polyhedra::plugin