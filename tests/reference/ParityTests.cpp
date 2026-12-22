// SPDX-License-Identifier: AGPL-3.0-only
// Compare pre-codec Part outputs at the actual firmware rate. Both paths
// start with a note and use the same noise seed, patch and gate transitions.
#include "TestHarness.h"
#include "polyhedra/core/ElementsIncludes.h"
#include "polyhedra/core/Engine.h"
#include "stmlib/utils/random.h"

#include <cmath>
#include <new>
#include <vector>

using namespace polyhedra::core;
int main() {
  int failures = 0;
  for (int model : {0, 1, 2, 3}) {
    failures += polyhedra::test::run("native Part attack, sustain, reverb and release", [=] {
      const bool alternate = model == 3;
      constexpr int frames = 32000, release = 12000;
      alignas(elements::Part) unsigned char storage[sizeof(elements::Part)]{};
      auto* part = new (storage) elements::Part;
      std::vector<uint16_t> reverb(32768);
      part->Init(reverb.data());
      part->set_easter_egg(alternate);
      part->set_resonator_model(elements::ResonatorModel(model % 3));
      *part->mutable_patch() = {0.5f, 0.8f, 0.5f, 0.7f, 0.2f, 0.3f, 0.8f, 0.2f, 0.5f,
                                0.5f, 0.35f, 0.5f, 0.6f, 0.3f, 0.8f / 32000, 0.05f,
                                0.65f, 0.5f, 0.95f, 0};
      Engine engine({32000, frames, 1, alternate});
      engine.setParameter(kResonatorModel, float(model % 3));
      engine.setParameter(kBlowLevel, 0.7f);
      engine.setParameter(kSpace, 0.95f);
      VoiceEvent events[]{{VoiceEvent::Kind::NoteOn, 0, 69, 0.8f},
                          {VoiceEvent::Kind::NoteOff, 0, 69, 0, release}};
      std::vector<float> audio(2 * frames);
      engine.render(events, 2, audio.data(), frames);
      stmlib::Random::Seed(1);
      float peak = 0, tail = 0;
      for (int i = 0; i < frames; i += 16) {
        float silence[16]{}, left[16], right[16];
        const bool gate = i < release;
        elements::PerformanceState state{gate, 69, 0, alternate && !gate ? 0.0f : 0.8f};
        part->Process(state, silence, silence, right, left, 16);
        for (int j = 0; j < 16; ++j) {
          REQUIRE(audio[(i + j) * 2] == left[j]);
          REQUIRE(audio[(i + j) * 2 + 1] == right[j]);
          peak = std::max(peak, std::abs(left[j]));
          if (!gate) tail = std::max(tail, std::abs(right[j]));
        }
      }
      part->~Part();
      REQUIRE(peak > 0.01f && tail > 0.001f);
    });
  }
  return failures ? 1 : 0;
}
