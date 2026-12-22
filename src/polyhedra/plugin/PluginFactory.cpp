// SPDX-License-Identifier: AGPL-3.0-only
// VST3 module factory (FR-001): "Polyhedra" by "Malevolent Gods",
// instrument category, processor + controller pair.
#include "polyhedra/plugin/Vst3Controller.h"
#include "polyhedra/plugin/Vst3Processor.h"
#include "polyhedra/plugin/PluginIds.h"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wpointer-bool-conversion"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
#pragma clang diagnostic pop

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace polyhedra::plugin;

BEGIN_FACTORY_DEF(kVendor, "", "", 2)

DEF_CLASS(processorClass, PClassInfo::kManyInstances, kVstAudioEffectClass, kPluginName,
          0, "Instrument|Generator", kPluginVersion, kVstVersionString,
          Vst3Processor::create, nullptr)

DEF_CLASS(controllerClass, PClassInfo::kManyInstances, kVstComponentControllerClass,
          "Polyhedra Controller", 0, "", kPluginVersion, kVstVersionString,
          Vst3Controller::create, nullptr)

END_FACTORY