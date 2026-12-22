// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/Vst3Controller.h"

#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/plugin/PluginIds.h"
#include "polyhedra/plugin/PluginState.h"
#include "polyhedra/presets/StateCodec.h"
#include "polyhedra/ui/PluginView.h"
#include "pluginterfaces/base/conststringtable.h"
#include "public.sdk/source/vst/vstparameters.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include "polyhedra/plugin/MidiInput.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"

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
    const auto* title = ConstStringTable::instance()->getString(parameterTitle(index));
    if (index == core::kFineTune || index == core::kPitchFm) {
      const auto& info = core::kParameterTable[index];
      auto* pitch = new RangeParameter(title, parameterId(index), STR16("st"),
                                       info.min, info.max, info.def);
      pitch->setPrecision(2);
      parameters.addParameter(pitch);
      continue;
    }
    const int32 steps = plugin::parameterStepCount(index);
    Parameter* parameter = new Parameter(
        title, parameterId(index), nullptr, defaultNormalized(index), steps,
        ParameterInfo::kCanAutomate | (steps > 0 ? ParameterInfo::kIsList : 0));
    parameters.addParameter(parameter);
  }
  for (int id = kBendBase; id <= kAllOff; ++id) {
    const auto* title = id < kPressureBase ? STR16("Pitch Bend") :
                        id < kWheel ? STR16("Channel Pressure") :
                        id == kWheel ? STR16("Mod Wheel") : STR16("All Notes Off");
    parameters.addParameter(new Parameter(title, id, nullptr, id < kPressureBase ? 0.5 : 0,
                                          0, ParameterInfo::kIsHidden | ParameterInfo::kIsReadOnly));
  }
  return kResultOk;
}

tresult PLUGIN_API Vst3Controller::terminate() {
  session_.reset();
  return EditController::terminate();
}

tresult PLUGIN_API Vst3Controller::getMidiControllerAssignment(
    int32 bus, int16 channel, CtrlNumber controller, ParamID& id) {
  if (bus != 0 || channel < 0 || channel >= 16) return kResultFalse;
  switch (controller) {
    case kPitchBend: id = kBendBase + channel; break;
    case kAfterTouch: id = kPressureBase + channel; break;
    case kCtrlModWheel: id = kWheel; break;
    case kCtrlAllNotesOff: id = kAllOff; break;
    default: return kResultFalse;
  }
  return kResultTrue;
}

tresult PLUGIN_API Vst3Controller::setParamNormalized(ParamID tag, ParamValue value) {
  if (!session_ || !std::isfinite(value)) return kResultFalse;
  value = std::clamp(value, 0.0, 1.0);
  if (tag >= kBendBase && tag <= kAllOff) return EditController::setParamNormalized(tag, value);
  const int index = int(tag);
  if (index < 0 || index >= polyhedra::core::kParameterCount) return kResultFalse;
  const float native = normalizedToNative(index, value);
  session_->setParameterValue(index, native);
  value = nativeToNormalized(index, native);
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
    const auto& range = core::kParameterTable[index];
    const float native = std::clamp(state.values[index], range.min, range.max);
    session_->setParameterValue(index, native);
    const ParamValue normalized = nativeToNormalized(index, native);
    EditController::setParamNormalized(parameterId(index), normalized);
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
  if (!session_ || !message || !message->getMessageID()) return kResultFalse;
  if (std::strcmp(message->getMessageID(), "Meter") == 0) {
    auto* attributes = message->getAttributes();
    double exciter{}, resonator{};
    int64 error{};
    if (!attributes || attributes->getFloat("exciter", exciter) != kResultOk ||
        attributes->getFloat("resonator", resonator) != kResultOk ||
        attributes->getInt("error", error) != kResultOk) return kResultFalse;
    core::MeterSnapshot meter;
    meter.exciterLevel = float(exciter);
    meter.resonatorLevel = float(resonator);
    meter.masterLevel = std::max(meter.exciterLevel, meter.resonatorLevel);
    meter.error = error != 0;
    session_->meter().publish(meter);
    return kResultOk;
  }
  return EditController::notify(message);
}

}  // namespace polyhedra::plugin