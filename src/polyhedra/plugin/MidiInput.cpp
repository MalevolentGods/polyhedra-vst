// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/MidiInput.h"

#include <algorithm>
#include <cmath>

#include "polyhedra/plugin/Parameters.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

namespace polyhedra::plugin {

std::span<const InputChange> MidiInput::collect(Steinberg::Vst::ProcessData& data) {
  using namespace Steinberg;
  using namespace Steinberg::Vst;
  using Kind = core::VoiceEvent::Kind;
  int count = 0;
  const int last = std::max(0, data.numSamples - 1);
  const auto add = [&](core::VoiceEvent event, int parameter = -1) {
    event.position = std::clamp(event.position, 0, last);
    changes_[count] = {event, parameter, count};
    ++count;
  };
  auto* automation = data.inputParameterChanges;
  auto* events = data.inputEvents;
  const int queues = automation ? automation->getParameterCount() : 0;
  const int notes = events ? events->getEventCount() : 0;
  // Bound work even for malformed queues. Never leave a gate held if a
  // release may have been lost to an overflowing host block.
  int remaining = kCapacity;
  bool overflow = false;
  for (int q = 0; q < std::min(queues, kCapacity); ++q) {
    auto* queue = automation->getParameterData(q);
    if (!queue) continue;
    const ParamID id = queue->getParameterId();
    if (id >= core::kParameterCount && (id < kBendBase || id > kAllOff)) continue;
    const int points = queue->getPointCount();
    if (points > remaining) {
      overflow = true;
      break;
    }
    for (int p = 0; p < points && remaining > 0; ++p, --remaining) {
      int32 offset{};
      ParamValue value{};
      if (queue->getPoint(p, offset, value) != kResultTrue || !std::isfinite(value)) continue;
      value = std::clamp(value, 0.0, 1.0);
      if (id < core::kParameterCount) {
        add({Kind::NoteOn, 0, 0, normalizedToNative(int(id), value), offset}, int(id));
      } else if (id < kPressureBase) {
        add({Kind::Bend, int(id) - kBendBase, 0, float(value * 2 - 1), offset});
      } else if (id < kWheel) {
        add({Kind::Pressure, int(id) - kPressureBase, 0, float(value), offset});
      } else {
        add({id == kWheel ? Kind::ModWheel : Kind::AllNotesOff, 0, 0, float(value), offset});
      }
    }
  }
  if (notes > remaining || queues > kCapacity || overflow) {
    count = 0;
    add({Kind::AllNotesOff, 0, 0, 0});
    return {changes_.data(), 1};
  }
  for (int i = 0; i < notes; ++i) {
    Event e{};
    if (events->getEvent(i, e) != kResultOk || e.busIndex != 0) continue;
    switch (e.type) {
      case Event::kNoteOnEvent:
        add({e.noteOn.velocity > 0 ? Kind::NoteOn : Kind::NoteOff,
             e.noteOn.channel, e.noteOn.pitch, e.noteOn.velocity, e.sampleOffset});
        break;
      case Event::kNoteOffEvent:
        add({Kind::NoteOff, e.noteOff.channel, e.noteOff.pitch, 0, e.sampleOffset});
        break;
      case Event::kPolyPressureEvent:
        add({Kind::Pressure, e.polyPressure.channel, 0, e.polyPressure.pressure, e.sampleOffset});
        break;
      case Event::kLegacyMIDICCOutEvent:
        if (e.midiCCOut.controlNumber == 1 || e.midiCCOut.controlNumber == 123)
          add({e.midiCCOut.controlNumber == 1 ? Kind::ModWheel : Kind::AllNotesOff,
               e.midiCCOut.channel, 0, float(e.midiCCOut.value) / 127, e.sampleOffset});
        break;
      default: break;
    }
  }
  std::sort(changes_.begin(), changes_.begin() + count, [](const auto& a, const auto& b) {
    if (a.event.position != b.event.position) return a.event.position < b.event.position;
    if ((a.parameter >= 0) != (b.parameter >= 0)) return a.parameter >= 0;
    return a.order < b.order;
  });
  return {changes_.data(), size_t(count)};
}

}  // namespace polyhedra::plugin
