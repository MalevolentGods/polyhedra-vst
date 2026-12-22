// SPDX-License-Identifier: AGPL-3.0-only
// VST3 event translation (contracts/midi-mapping.md): event list -> VoiceEvents
// with sample-accurate positions; bend range from parameter 33; CC1 -> mod
// wheel; CC123 -> all notes off; MPE channels pass through untouched.
#pragma once
#include <vector>

#include "polyhedra/core/VoiceRouter.h"

namespace polyhedra::plugin {

// The shell-side event collector; the processor fills it from the host event
// list each block. Events are kept sorted by position.
class MidiInput {
 public:
  void reset();
  // Translate one host event. bendRange in semitones (parameter 33).
  void noteOn(int channel, int pitch, float velocity, int position);
  void noteOff(int channel, int pitch, int position);
  void pressure(int channel, float normalized, int position);
  void bend(int channel, int lsbMsb14Bit, float bendRange, int position);
  void modWheel(float normalized, int position);
  void allNotesOff(int position);
  void controlChange(int controller, float normalized, int position);

  std::vector<polyhedra::core::VoiceEvent> take();

 private:
  std::vector<polyhedra::core::VoiceEvent> events_;
};

}  // namespace polyhedra::plugin