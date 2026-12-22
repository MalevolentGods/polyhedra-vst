// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/Parameters.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "polyhedra/core/EngineParams.h"

namespace polyhedra::plugin {
namespace {
using polyhedra::core::kParameterTable;

const polyhedra::core::ParameterInfo& info(int index) { return kParameterTable[index]; }
}  // namespace

Steinberg::Vst::ParamID parameterId(int index) { return Steinberg::Vst::ParamID(index); }
const char* parameterTitle(int index) { return info(index).name; }

bool parameterIsStepped(int index) {
  switch (index) {
    case polyhedra::core::kResonatorModel:
    case polyhedra::core::kCoarseTransposition:
    case polyhedra::core::kPolyphony:
    case polyhedra::core::kEngineMode:
    case polyhedra::core::kPitchBendRange:
    case polyhedra::core::kModWheelRouting:
    case polyhedra::core::kMpeMode:
      return true;
    default:
      return false;
  }
}

Steinberg::int32 parameterStepCount(int index) {
  switch (index) {
    case polyhedra::core::kResonatorModel: return 2;      // 0..2 -> 3 steps
    case polyhedra::core::kCoarseTransposition: return 48; // -24..24 -> 49 steps
    case polyhedra::core::kPolyphony: return 3;           // 1..4 -> 4 steps
    case polyhedra::core::kEngineMode: return 1;          // 0..1
    case polyhedra::core::kPitchBendRange: return 24;     // 0..24
    case polyhedra::core::kModWheelRouting: return 2;     // 0..2
    case polyhedra::core::kMpeMode: return 1;             // 0..1
    default: return 0;                                    // continuous
  }
}

Steinberg::Vst::ParamValue defaultNormalized(int index) {
  return nativeToNormalized(index, info(index).def);
}

Steinberg::Vst::ParamValue nativeToNormalized(int index, float native) {
  const auto& range = info(index);
  const float clamped = std::clamp(native, range.min, range.max);
  if (parameterStepCount(index) > 0) {
    // Quantize to the step grid (normalized space) for stepped parameters.
    const double steps = double(parameterStepCount(index));
    const double fraction = (clamped - range.min) / (range.max - range.min);
    return Steinberg::Vst::ParamValue(std::round(fraction * steps) / steps);
  }
  return Steinberg::Vst::ParamValue((clamped - range.min) / (range.max - range.min));
}

float normalizedToNative(int index, Steinberg::Vst::ParamValue normalized) {
  const auto& range = info(index);
  const Steinberg::Vst::ParamValue clamped = std::clamp(normalized, 0.0, 1.0);
  float native = float(range.min + clamped * (range.max - range.min));
  if (parameterStepCount(index) > 0) {
    const float steps = float(parameterStepCount(index));
    native = range.min + std::round(clamped * steps) * ((range.max - range.min) / steps);
  }
  return native;
}

std::string nativeDisplay(int index, float native) {
  char buffer[32];
  if (parameterIsStepped(index)) {
    const float snapped = normalizedToNative(index, nativeToNormalized(index, native));
    if (index == polyhedra::core::kCoarseTransposition) {
      std::snprintf(buffer, sizeof(buffer), "%+d st", int(snapped));
    } else if (index == polyhedra::core::kPitchBendRange) {
      std::snprintf(buffer, sizeof(buffer), "+/- %d st", int(snapped));
    } else if (index == polyhedra::core::kPolyphony) {
      std::snprintf(buffer, sizeof(buffer), "%d voices", int(snapped));
    } else if (index == polyhedra::core::kResonatorModel) {
      return int(snapped) == 0 ? "Modal" : (int(snapped) == 1 ? "String" : "Strings");
    } else if (index == polyhedra::core::kEngineMode) {
      return int(snapped) == 0 ? "Normal" : "Alternate";
    } else if (index == polyhedra::core::kModWheelRouting) {
      return int(snapped) == 0 ? "Energy" : (int(snapped) == 1 ? "Timbre" : "Energy+Timbre");
    } else if (index == polyhedra::core::kMpeMode) {
      return int(snapped) == 0 ? "Auto" : "Off";
    }
    return buffer;
  }
  std::snprintf(buffer, sizeof(buffer), "%.3f", native);
  return buffer;
}

}  // namespace polyhedra::plugin