// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/core/VoiceRouter.h"

#include <algorithm>
#include <cmath>

namespace polyhedra::core {
namespace {
constexpr float kPressureAtten = 0.9f;  // pressure reach on excitation gain

inline float velocityGain(float velocity, float depth) {
  return std::clamp(velocity * (depth / 0.8f), 0.0f, 1.0f);  // F1: unity at 0.8
}
}  // namespace

void VoiceRouter::configure(int polyphony, MpeMode mpe, float bendRange,
                            float velocityDepth, float pressureDepth,
                            int modWheelRouting) {
  polyphony_ = polyphony < 1 ? 1 : (polyphony > kMaxVoices ? kMaxVoices : polyphony);
  mpe_ = mpe;
  bendRange_ = bendRange;
  velocityDepth_ = velocityDepth;
  pressureDepth_ = pressureDepth;
  modWheelRouting_ = modWheelRouting;
  for (int i = polyphony_; i < kMaxVoices; ++i) voices_[i] = VoiceState{};
}

void VoiceRouter::process(const VoiceEvent* events, int count) {
  for (int i = 0; i < count; ++i) {
    const VoiceEvent& event = events[i];
    switch (event.kind) {
      case VoiceEvent::Kind::NoteOn:
        noteOn(event.channel, event.note, event.value);
        break;
      case VoiceEvent::Kind::NoteOff:
        noteOff(event.channel, event.note);
        break;
      case VoiceEvent::Kind::Pressure:
        pressure(event.channel, event.value);
        break;
      case VoiceEvent::Kind::Bend:
        bend(event.channel, event.value);
        break;
      case VoiceEvent::Kind::ModWheel:
        modWheel_ = event.value;
        break;
      case VoiceEvent::Kind::AllNotesOff:
        for (int v = 0; v < polyphony_; ++v) {
          voices_[v].gate = false;
          if (voices_[v].occupied) voices_[v].released = true;
        }
        break;
    }
  }
}

void VoiceRouter::noteOn(int channel, int note, float velocity) {
  const bool mono = polyphony_ == 1;
  // MPE detection: a second distinct channel carrying notes switches the
  // engine to per-note expression (contracts/midi-mapping.md).
  if (mpe_ == MpeMode::Auto && !perNote_) {
    for (int v = 0; v < polyphony_; ++v) {
      if (voices_[v].occupied && voices_[v].channel != channel &&
          voices_[v].channel >= 0) {
        perNote_ = true;
        mpeDetected_ = true;
        // Initialize per-note pressure from the shared value (glitch-free).
        for (int w = 0; w < polyphony_; ++w) voices_[w].pressure = sharedPressure_;
        break;
      }
    }
  }

  if (mono) {
    // Mono: note stack with legato return; a new note while gated glides the
    // pitch without re-triggering the envelope (module gate semantics).
    monoNotes_.push_back(note);
    voices_[0].note = static_cast<float>(note);
    voices_[0].gate = true;
    voices_[0].occupied = true;
    voices_[0].released = false;
    voices_[0].active = true;
    voices_[0].channel = channel;
    voices_[0].velocityGain = velocityGain(velocity, velocityDepth_);
    voices_[0].age = ++clock_;
    return;
  }
  const int slot = findVoice(channel, note);
  if (slot >= 0) {  // same-pitch retrigger: reuse the voice, no steal
    voices_[slot].note = static_cast<float>(note);
    voices_[slot].gate = true;
    voices_[slot].released = false;
    voices_[slot].active = true;
    voices_[slot].velocityGain = velocityGain(velocity, velocityDepth_);
    voices_[slot].age = ++clock_;
    return;
  }
  const int target = allocateVoice(channel, note);
  voices_[target].channel = channel;
  voices_[target].note = static_cast<float>(note);
  voices_[target].bendOffset = perNote_ ? 0.0f : sharedBend_;
  voices_[target].pressure = perNote_ ? 0.0f : sharedPressure_;
  voices_[target].gate = true;
  voices_[target].occupied = true;
  voices_[target].released = false;
  voices_[target].active = true;
  voices_[target].velocityGain = velocityGain(velocity, velocityDepth_);
  voices_[target].age = ++clock_;
}

void VoiceRouter::noteOff(int channel, int note) {
  if (polyphony_ == 1) {
    monoNotes_.erase(std::remove(monoNotes_.begin(), monoNotes_.end(), note),
                     monoNotes_.end());
    if (!monoNotes_.empty()) {
      voices_[0].note = static_cast<float>(monoNotes_.back());  // legato return
      return;
    }
    voices_[0].gate = false;
    voices_[0].released = true;
    return;
  }
  const int slot = findVoice(channel, note);
  if (slot < 0) return;
  voices_[slot].gate = false;
  voices_[slot].released = true;
}

void VoiceRouter::pressure(int channel, float value) {
  if (perNote_) {
    for (int v = 0; v < polyphony_; ++v) {
      if (voices_[v].occupied && voices_[v].channel == channel) {
        voices_[v].pressure = value * pressureDepth_;
      }
    }
  } else {
    sharedPressure_ = value * pressureDepth_;
    for (int v = 0; v < polyphony_; ++v) voices_[v].pressure = sharedPressure_;
  }
}

void VoiceRouter::bend(int channel, float semitones) {
  if (perNote_) {
    for (int v = 0; v < polyphony_; ++v) {
      if (voices_[v].occupied && voices_[v].channel == channel) {
        voices_[v].bendOffset = semitones;
      }
    }
  } else {
    sharedBend_ = semitones;
    for (int v = 0; v < polyphony_; ++v) voices_[v].bendOffset = semitones;
  }
}

float VoiceRouter::strengthFor(int index) const {
  const VoiceState& state = voices_[index];
  float pressureEff = state.pressure;
  if (modWheelRouting_ == 0 || modWheelRouting_ == 2) {
    pressureEff = std::clamp(pressureEff + modWheel_ * pressureDepth_, 0.0f, 1.0f);
  }
  // Module rest strength: the reference renders (and the calibrated hardware
  // pressure path) rest at strength 0.8; velocity accents above it — the
  // module has no velocity concept, so a note-on at the reference velocity
  // (0.8) continues at the rest accent, softer/harder velocities scale
  // around it. Idle voices use the rest value so the free-running exciter
  // feed matches the module exactly.
  const float rest = 0.8f * (1.0f - kPressureAtten * pressureEff);
  const float boost = std::clamp(state.velocityGain * 1.25f, 0.0f, 1.25f);
  const float strength = state.active ? rest * boost : rest;
  return std::clamp(strength, 0.0f, 1.0f);
}

int VoiceRouter::findVoice(int channel, int note) const {
  for (int v = 0; v < polyphony_; ++v) {
    if (voices_[v].occupied && voices_[v].note == static_cast<float>(note) &&
        (!perNote_ || voices_[v].channel == channel)) {
      return v;
    }
  }
  return -1;
}

int VoiceRouter::oldestReleased() const {
  int best = -1;
  std::uint32_t bestAge = 0xffffffffu;
  for (int v = 0; v < polyphony_; ++v) {
    if (voices_[v].occupied && voices_[v].released && voices_[v].age < bestAge) {
      bestAge = voices_[v].age;
      best = v;
    }
  }
  return best;
}

int VoiceRouter::oldestGated() const {
  int best = -1;
  std::uint32_t bestAge = 0xffffffffu;
  for (int v = 0; v < polyphony_; ++v) {
    if (voices_[v].occupied && voices_[v].age < bestAge) {
      bestAge = voices_[v].age;
      best = v;
    }
  }
  return best;
}

int VoiceRouter::allocateVoice(int channel, int note) {
  (void)channel;
  (void)note;
  for (int v = 0; v < polyphony_; ++v) {
    if (!voices_[v].occupied) return v;
  }
  const int released = oldestReleased();
  if (released >= 0) return released;
  return oldestGated();  // data-model.md stealing policy
}

void VoiceRouter::noteResets() {
  monoNotes_.clear();
  for (int v = 0; v < kMaxVoices; ++v) {
    voices_[v].gate = false;
    voices_[v].occupied = false;
    voices_[v].released = false;
    voices_[v].channel = -1;
    voices_[v].pressure = 0.0f;
    voices_[v].bendOffset = 0.0f;
  }
  sharedPressure_ = 0.0f;
  sharedBend_ = 0.0f;
  modWheel_ = 0.0f;
  perNote_ = mpe_ == MpeMode::Off;
  mpeDetected_ = false;
}

}  // namespace polyhedra::core