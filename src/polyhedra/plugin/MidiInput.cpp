// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/MidiInput.h"

#include <algorithm>

namespace polyhedra::plugin {

void MidiInput::reset() { events_.clear(); }

void MidiInput::noteOn(int channel, int pitch, float velocity, int position) {
  polyhedra::core::VoiceEvent event;
  event.kind = polyhedra::core::VoiceEvent::Kind::NoteOn;
  event.channel = channel;
  event.note = pitch;
  event.value = velocity;
  event.position = position;
  events_.push_back(event);
}

void MidiInput::noteOff(int channel, int pitch, int position) {
  polyhedra::core::VoiceEvent event;
  event.kind = polyhedra::core::VoiceEvent::Kind::NoteOff;
  event.channel = channel;
  event.note = pitch;
  event.position = position;
  events_.push_back(event);
}

void MidiInput::pressure(int channel, float normalized, int position) {
  polyhedra::core::VoiceEvent event;
  event.kind = polyhedra::core::VoiceEvent::Kind::Pressure;
  event.channel = channel;
  event.value = normalized;
  event.position = position;
  events_.push_back(event);
}

void MidiInput::bend(int channel, int value14Bit, float bendRange, int position) {
  polyhedra::core::VoiceEvent event;
  event.kind = polyhedra::core::VoiceEvent::Kind::Bend;
  event.channel = channel;
  // (value - 8192) / 8192 * bendRange semitones (contracts/midi-mapping.md).
  event.value = float((value14Bit - 8192) / 8192.0 * bendRange);
  event.position = position;
  events_.push_back(event);
}

void MidiInput::modWheel(float normalized, int position) {
  polyhedra::core::VoiceEvent event;
  event.kind = polyhedra::core::VoiceEvent::Kind::ModWheel;
  event.value = normalized;
  event.position = position;
  events_.push_back(event);
}

void MidiInput::allNotesOff(int position) {
  polyhedra::core::VoiceEvent event;
  event.kind = polyhedra::core::VoiceEvent::Kind::AllNotesOff;
  event.position = position;
  events_.push_back(event);
}

void MidiInput::controlChange(int controller, float normalized, int position) {
  if (controller == 1) modWheel(normalized, position);
  if (controller == 123) allNotesOff(position);
}

std::vector<polyhedra::core::VoiceEvent> MidiInput::take() {
  std::stable_sort(events_.begin(), events_.end(),
                   [](const polyhedra::core::VoiceEvent& a,
                      const polyhedra::core::VoiceEvent& b) {
                     return a.position < b.position;
                   });
  return std::exchange(events_, {});
}

}  // namespace polyhedra::plugin