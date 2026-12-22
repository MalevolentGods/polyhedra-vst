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
  const int next = std::clamp(polyphony, 1, kMaxVoices);
  if (next != polyphony_) {
    heldCount_ = 0;
    if (next == 1 && voices_[0].gate)
      monoNotes_[heldCount_++] = {voices_[0].channel, int(voices_[0].note), voices_[0].velocityGain};
    polyphony_ = next;
  }
  if (mpe == MpeMode::Off && perNote_) {
    perNote_ = mpeDetected_ = false;
    for (auto& voice : voices_) {
      voice.pressure = sharedPressure_;
      voice.bendOffset = sharedBend_;
    }
  }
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
    if (event.kind != VoiceEvent::Kind::AllNotesOff &&
        (event.channel < 0 || event.channel >= 16 || !std::isfinite(event.value))) continue;
    if ((event.kind == VoiceEvent::Kind::NoteOn || event.kind == VoiceEvent::Kind::NoteOff) &&
        (event.note < 0 || event.note > 127)) continue;
    switch (event.kind) {
      case VoiceEvent::Kind::NoteOn:
        noteOn(event.channel, event.note, event.value);
        break;
      case VoiceEvent::Kind::NoteOff:
        noteOff(event.channel, event.note);
        break;
      case VoiceEvent::Kind::Pressure:
        pressure(event.channel, std::clamp(event.value, 0.0f, 1.0f));
        break;
      case VoiceEvent::Kind::Bend:
        bend(event.channel, std::clamp(event.value, -bendRange_, bendRange_));
        break;
      case VoiceEvent::Kind::ModWheel:
        modWheel_ = std::clamp(event.value, 0.0f, 1.0f);
        break;
      case VoiceEvent::Kind::AllNotesOff:
        heldCount_ = 0;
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
      if (voices_[v].gate && voices_[v].channel != channel &&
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
    removeHeld(channel, note);
    monoNotes_[heldCount_++] = {channel, note, velocityGain(velocity, velocityDepth_)};
    voices_[0].note = static_cast<float>(note);
    voices_[0].gate = true;
    voices_[0].occupied = true;
    voices_[0].released = false;
    voices_[0].active = true;
    voices_[0].channel = channel;
    applyExpression(voices_[0]);
    voices_[0].velocityGain = velocityGain(velocity, velocityDepth_);
    voices_[0].age = ++clock_;
    return;
  }
  const int slot = findVoice(channel, note);
  if (slot >= 0) {  // same-pitch retrigger: reuse the voice, no steal
    voices_[slot].channel = channel;
    applyExpression(voices_[slot]);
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
  applyExpression(voices_[target]);
  voices_[target].gate = true;
  voices_[target].occupied = true;
  voices_[target].released = false;
  voices_[target].active = true;
  voices_[target].velocityGain = velocityGain(velocity, velocityDepth_);
  voices_[target].age = ++clock_;
}

void VoiceRouter::removeHeld(int channel, int note) {
  const auto end = monoNotes_.begin() + heldCount_;
  const auto next = std::remove_if(monoNotes_.begin(), end, [&](const HeldNote& held) {
    return held.note == note && (!perNote_ || held.channel == channel);
  });
  heldCount_ = int(next - monoNotes_.begin());
}

void VoiceRouter::noteOff(int channel, int note) {
  if (polyphony_ == 1) {
    removeHeld(channel, note);
    if (heldCount_) {
      const auto& held = monoNotes_[heldCount_ - 1];
      voices_[0].note = float(held.note);
      voices_[0].channel = held.channel;
      applyExpression(voices_[0]);
      voices_[0].velocityGain = held.gain;
      return;
    }
  }
  for (int i = 0; i < polyphony_; ++i) {
    auto& voice = voices_[i];
    if (voice.note == note && voice.occupied && (!perNote_ || voice.channel == channel)) {
      voice.gate = false;
      voice.released = true;
    }
  }
}

void VoiceRouter::applyExpression(VoiceState& voice) {
  voice.bendOffset = perNote_ ? channelBend_[voice.channel] : sharedBend_;
  voice.pressure = perNote_ ? channelPressure_[voice.channel] : sharedPressure_;
}

void VoiceRouter::pressure(int channel, float value) {
  channelPressure_[channel] = value * pressureDepth_;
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
  channelBend_[channel] = semitones;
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
  heldCount_ = 0;
  for (auto& voice : voices_) voice = VoiceState{};
  std::fill_n(channelPressure_, 16, 0.0f);
  std::fill_n(channelBend_, 16, 0.0f);
  sharedPressure_ = 0.0f;
  sharedBend_ = 0.0f;
  modWheel_ = 0.0f;
  perNote_ = false;
  mpeDetected_ = false;
}

}  // namespace polyhedra::core
