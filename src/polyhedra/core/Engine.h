// SPDX-License-Identifier: AGPL-3.0-only
// Polyhedra core engine facade (contracts/engine-adapter.md).
// Composes pristine Elements components (Voice, OminousVoice, Reverb) with the
// module's own mixing semantics (part.cc) to provide shared-reverb polyphony.
// Native 32 kHz Part audio is converted at the stereo output boundary.
#pragma once
#include <cstdint>

#include "polyhedra/core/AdapterSampleRate.h"
#include "polyhedra/core/EngineParams.h"
#include "polyhedra/core/Meter.h"
#include "polyhedra/core/VoiceRouter.h"

namespace polyhedra::core {

struct EngineConfig {
  double sampleRate{48000.0};
  int maxBlockSize{512};
  int polyphony{4};
  int engineMode{0};  // 0 = Normal, 1 = Alternate (OminousVoice)
};

class Engine {
 public:
  static const ParameterInfo* parameterInfo();
  static constexpr int parameterCount() { return kParameterCount; }

  explicit Engine(const EngineConfig& config);
  ~Engine();
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

  void setParameter(int id, float nativeValue);
  float parameter(int id) const;

  // Real-time safe: no allocation, locks, or file I/O. stereoOut is
  // interleaved L/R before codec gain. Events carry block-relative positions.
  void render(const VoiceEvent* events, int eventCount, float* stereoOut, int frames);

  MeterSnapshot meter() const;
  int latencySamples() const;
  // The firmware codec transfer curve without 16-bit truncation.
  static float outputSample(float sample);

  // A host reconfiguration keeps the current voices, envelopes and reverb.
  void setSampleRate(double sampleRate);
  // Also accepts pre-roll events when the host provides no audio buffers.
  void dispatch(const VoiceEvent& event);
  void panic();
  void noteResets();

  bool errorFlag() const;  // surfaced via MeterSnapshot.error

 private:
  struct Impl;
  Impl* impl_;
};

}  // namespace polyhedra::core
