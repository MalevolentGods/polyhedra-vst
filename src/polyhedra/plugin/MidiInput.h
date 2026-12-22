// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <span>

#include "polyhedra/core/VoiceRouter.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"

namespace polyhedra::plugin {

// Hidden host-only MIDI assignments, outside the serialized registry.
inline constexpr int kBendBase = 1000;
inline constexpr int kPressureBase = kBendBase + 16;
inline constexpr int kWheel = kPressureBase + 16;
inline constexpr int kAllOff = kWheel + 1;

// Combine automation and MIDI in timestamp order, preserving host order for
// simultaneous events. A negative parameter ID denotes a regular voice event.
struct InputChange {
  core::VoiceEvent event;
  int parameter{-1};
  int order{};
};

class MidiInput {
 public:
  std::span<const InputChange> collect(Steinberg::Vst::ProcessData& data);

 private:
  static constexpr int kCapacity = 4096;
  std::array<InputChange, kCapacity> changes_{};
};

}  // namespace polyhedra::plugin
