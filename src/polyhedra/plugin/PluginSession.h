// SPDX-License-Identifier: AGPL-3.0-only
// Shared instance state bridging controller, processor, and editor (family
// pattern: the session carries editor-facing parameter mirrors, lock-free
// metering, and the preset bank; the audio path never waits on it).
#pragma once
#include <atomic>
#include <memory>

#include "polyhedra/core/EngineParams.h"
#include "polyhedra/core/Meter.h"
#include "polyhedra/presets/PresetBank.h"

namespace polyhedra::plugin {

class PluginSession {
 public:
  PluginSession() {
    for (const auto& info : core::kParameterTable) setParameterValue(info.id, info.def);
  }
  float parameterValue(int index) const { return parameterValues_[index].load(std::memory_order_relaxed); }
  void setParameterValue(int index, float native) {
    parameterValues_[index].store(native, std::memory_order_relaxed);
  }

  core::Meter& meter() { return meter_; }
  presets::PresetBank& bank() { return bank_; }

 private:
  std::atomic<float> parameterValues_[core::kParameterCount]{};
  core::Meter meter_;
  presets::PresetBank bank_;
};

}  // namespace polyhedra::plugin
