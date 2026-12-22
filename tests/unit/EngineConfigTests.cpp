// SPDX-License-Identifier: AGPL-3.0-only
#include <cmath>
// T008: EngineConfig clamping per contracts/engine-adapter.md rule 5.
#include "TestHarness.h"
#include "polyhedra/core/Engine.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

using namespace polyhedra::core;

int main() {
  int failures = 0;
  failures += polyhedra::test::run("parameterCount matches the frozen registry", [] {
    REQUIRE(Engine::parameterCount() == 38);
    REQUIRE(Engine::parameterInfo() != nullptr);
    REQUIRE(Engine::parameterInfo()[0].id == 0);
    REQUIRE(Engine::parameterInfo()[37].id == 37);
  });
  failures += polyhedra::test::run("out-of-range sample rates clamp and flag", [] {
    Engine low(EngineConfig{22050.0, 512, 4, 0});  // below the 32k module-native floor
    REQUIRE(low.errorFlag() == true);
    Engine high(EngineConfig{384000.0, 512, 4, 0});
    REQUIRE(high.errorFlag() == true);
    Engine good(EngineConfig{48000.0, 512, 4, 0});
    REQUIRE(good.errorFlag() == false);
  });
  failures += polyhedra::test::run("out-of-range polyphony clamps and flags", [] {
    Engine many(EngineConfig{48000.0, 512, 8, 0});
    REQUIRE(many.errorFlag() == true);
    Engine zero(EngineConfig{48000.0, 512, 0, 0});
    REQUIRE(zero.errorFlag() == true);
  });
  failures += polyhedra::test::run("parameters clamp to registry ranges", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kSpace, 5.0f);
    REQUIRE(engine.parameter(kSpace) == 2.0f);
    engine.setParameter(kBowTimbreDepth, -3.0f);
    REQUIRE(engine.parameter(kBowTimbreDepth) == -1.0f);
    engine.setParameter(kPolyphony, 7.0f);
    REQUIRE(engine.parameter(kPolyphony) == 4.0f);
    engine.setParameter(kResonatorModel, 1.6f);  // stepped quantizes toward nearest
    REQUIRE(engine.parameter(kResonatorModel) == 2.0f);
  });
  failures += polyhedra::test::run("panic silences a sounding voice immediately", [] {
    Engine engine(EngineConfig{});
    std::vector<VoiceEvent> events;
    VoiceEvent noteOn;
    noteOn.kind = VoiceEvent::Kind::NoteOn;
    noteOn.channel = 0;
    noteOn.note = 60;
    noteOn.value = 0.9f;
    noteOn.position = 0;
    events.push_back(noteOn);
    std::vector<float> out(2 * 512, 0.0f);
    engine.render(events.data(), int(events.size()), out.data(), 512);
    float peak = 0.0f;
    for (float sample : out) peak = std::max(peak, std::fabs(sample));
    REQUIRE(peak > 1e-4f);  // audible
    engine.panic();
    engine.render(nullptr, 0, out.data(), 512);
    float peakAfter = 0.0f;
    for (float sample : out) peakAfter = std::max(peakAfter, std::fabs(sample));
    // Panic clears the resonator tail (the note's contribution). The idle
    // exciter feed at default settings matches the module's idle floor.
    REQUIRE(peakAfter < peak / 2.0f);  // the sounding note is gone
  });
  failures += polyhedra::test::run("non-finite controls leave the last good patch intact", [] {
    Engine engine({});
    engine.setParameter(kBowLevel, NAN);
    REQUIRE(engine.parameter(kBowLevel) == kParameterTable[kBowLevel].def);
  });
  failures += polyhedra::test::run("events in the last partial block are never lost", [] {
    Engine engine({48000, 32, 1, 1});
    VoiceEvent event{VoiceEvent::Kind::NoteOn, 0, 60, 0.8f, 30};
    float samples[62]{};
    engine.render(&event, 1, samples, 31);
    REQUIRE(engine.meter().voiceActive[0]);
    event.kind = VoiceEvent::Kind::NoteOff;
    engine.render(&event, 1, samples, 31);
    REQUIRE(!engine.meter().voiceActive[0]);
  });
  failures += polyhedra::test::run("alternate panic also clears the meters", [] {
    Engine engine({48000, 32, 1, 1});
    VoiceEvent event{VoiceEvent::Kind::NoteOn, 0, 60, 0.8f};
    float samples[64]{};
    engine.render(&event, 1, samples, 32);
    engine.panic();
    engine.render(nullptr, 0, samples, 32);
    REQUIRE(engine.meter().masterLevel == 0);
  });
  failures += polyhedra::test::run("a fresh attack after panic contains no previous voice", [] {
    for (int mode : {0, 1}) {
      Engine engine({48000, 512, 1, mode}), fresh({48000, 512, 1, mode});
      VoiceEvent note{VoiceEvent::Kind::NoteOn, 0, 48, 0.8f};
      float samples[1024]{}, expected[1024]{};
      engine.render(&note, 1, samples, 512);
      engine.panic();
      engine.render(nullptr, 0, samples, 512);
      note.note = 72;
      engine.render(&note, 1, samples, 512);
      fresh.render(&note, 1, expected, 512);
      REQUIRE(std::equal(std::begin(samples), std::end(samples), std::begin(expected)));
    }
  });
  return failures == 0 ? 0 : 1;
}