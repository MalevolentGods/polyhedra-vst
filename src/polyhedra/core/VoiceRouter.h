// SPDX-License-Identifier: AGPL-3.0-only
// MIDI -> voice routing (contracts/midi-mapping.md; data-model.md Voice).
// Owns per-voice note/pressure/bend state, MPE mode detection, mono legato
// stacking, and the voice-stealing policy. Strength is computed statelessly
// per sub-block from stored note-on velocity gain and current pressure, so
// expression changes never compound. No host concepts.
#pragma once
#include <cstdint>
#include <array>

#include "polyhedra/core/EngineParams.h"

namespace polyhedra::core {

enum class MpeMode { Auto, Off };

struct VoiceEvent {
  enum class Kind { NoteOn, NoteOff, Pressure, Bend, ModWheel, AllNotesOff };
  Kind kind{};
  int channel{};   // MIDI channel as delivered (MPE routing input)
  int note{};      // 0..127 (NoteOn/NoteOff)
  float value{};   // native units per contracts/midi-mapping.md
  int position{0};  // sample offset from the start of the render call
};

// One engine voice's performance state.
struct VoiceState {
  float note{69.0f};
  float bendOffset{0.0f};
  float velocityGain{0.0f};   // note-on accent after Velocity Depth (F1: unity at 0.8)
  float pressure{0.0f};       // effective pressure after Pressure Depth (0..1)
  bool gate{false};
  bool occupied{false};
  bool released{false};       // note-off received, tail ringing
  std::uint32_t age{0};       // allocation order stamp for stealing
  int channel{-1};            // bound MIDI channel in per-note (MPE) mode
  bool active{false};         // voice carries a musical note (post note-on)
};

class VoiceRouter {
 public:
  void configure(int polyphony, MpeMode mpe, float bendRange, float velocityDepth,
                 float pressureDepth, int modWheelRouting);

  void process(const VoiceEvent* events, int count);

  const VoiceState& voice(int index) const { return voices_[index]; }
  // Final excitation accent for a voice (data-model.md Voice; F1 contract):
  // the module's strength is (1 - pressure) at rest; MIDI velocity scales it
  // multiplicatively for the sounding voice. Idle (never-triggered) voices
  // use the module's rest strength (0.8 velocity-equivalent) so the
  // free-running exciter feed matches the hardware exactly.
  float strengthFor(int index) const;
  int polyphony() const { return polyphony_; }
  bool perNote() const { return perNote_; }
  bool mpeDetected() const { return mpeDetected_; }
  float modWheel() const { return modWheel_; }
  int modWheelRouting() const { return modWheelRouting_; }

  void noteResets();

 private:
  void noteOn(int channel, int note, float velocity);
  void noteOff(int channel, int note);
  void pressure(int channel, float value);
  void bend(int channel, float semitones);
  int allocateVoice(int channel, int note);
  int findVoice(int channel, int note) const;
  int oldestReleased() const;
  int oldestGated() const;

  VoiceState voices_[kMaxVoices]{};
  // At most one held entry per channel/key, including retriggers.
  struct HeldNote { int channel, note; float gain; };
  std::array<HeldNote, 16 * 128> monoNotes_{};
  int heldCount_{0};
  void removeHeld(int channel, int note);
  int polyphony_{4};
  MpeMode mpe_{MpeMode::Auto};
  bool perNote_{false};
  bool mpeDetected_{false};
  float bendRange_{2.0f};
  float velocityDepth_{0.8f};
  float pressureDepth_{0.7f};
  int modWheelRouting_{0};
  float modWheel_{0.0f};
  float sharedBend_{0.0f};
  float channelPressure_[16]{};
  float channelBend_[16]{};
  void applyExpression(VoiceState& voice);
  float sharedPressure_{0.0f};
  std::uint32_t clock_{0};
};

}  // namespace polyhedra::core
