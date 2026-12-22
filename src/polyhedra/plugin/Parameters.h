// SPDX-License-Identifier: AGPL-3.0-only
// Host-facing parameter layer (FR-005, FR-019): derives VST3 parameter
// descriptors from the frozen core registry and converts native <-> normalized.
#pragma once
#include <string>

#include "pluginterfaces/vst/vsttypes.h"

namespace polyhedra::plugin {

// Registry order (0..37) == VST3 parameter ids.
Steinberg::Vst::ParamID parameterId(int index);
const char* parameterTitle(int index);
bool parameterIsStepped(int index);       // displayed + automated as integers
Steinberg::int32 parameterStepCount(int index);
Steinberg::Vst::ParamValue defaultNormalized(int index);

Steinberg::Vst::ParamValue nativeToNormalized(int index, float native);
float normalizedToNative(int index, Steinberg::Vst::ParamValue normalized);
std::string nativeDisplay(int index, float native);

}  // namespace polyhedra::plugin