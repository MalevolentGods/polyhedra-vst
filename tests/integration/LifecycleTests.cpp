// SPDX-License-Identifier: AGPL-3.0-only
// T014: host lifecycle scenario (constitution gate 4):
// init -> play -> parameter change -> sample-rate/buffer change -> unload.
// Also covers the spec edge cases: MIDI before audio, unload with held notes.
#include "TestHarness.h"

#include <cmath>
#include <vector>

#include "polyhedra/core/Engine.h"

using namespace polyhedra::core;

namespace {
std::vector<VoiceEvent> heldNote(int note, int position = 0) {
  VoiceEvent event;
  event.kind = VoiceEvent::Kind::NoteOn;
  event.channel = 0;
  event.note = note;
  event.value = 0.8f;
  event.position = position;
  return {event};
}
float peakOf(const std::vector<float>& buffer) {
  float peak = 0.0f;
  for (float sample : buffer) peak = std::max(peak, std::fabs(sample));
  return peak;
}
}  // namespace

int main() {
  int failures = 0;

  failures += polyhedra::test::run("lifecycle init -> play -> param -> rate/buffer change -> unload",
                                    [] {
    Engine engine(EngineConfig{48000.0, 512, 4, 0});
    std::vector<VoiceEvent> events = heldNote(60);
    std::vector<float> out(2 * 512);
    engine.render(events.data(), int(events.size()), out.data(), 512);
    REQUIRE(peakOf(out) > 0.01f);

    engine.setParameter(kResonatorDamping, 0.2f);  // parameter change mid-play
    engine.render(nullptr, 0, out.data(), 512);
    REQUIRE(peakOf(out) > 0.01f);

    // Sample-rate + buffer change: engine re-init semantics exercised via a
    // fresh Engine configured like the shell's setupProcessing+setActive.
    Engine reinitialized(EngineConfig{96000.0, 128, 4, 0});
    reinitialized.setParameter(kResonatorDamping, 0.2f);
    std::vector<float> out96(2 * 128);
    reinitialized.render(events.data(), int(events.size()), out96.data(), 128);
    REQUIRE(peakOf(out96) > 0.01f);
  });

  failures += polyhedra::test::run("unload with held notes leaves no stuck voices", [] {
    Engine engine(EngineConfig{48000.0, 512, 4, 0});
    engine.render(heldNote(60).data(), 1, nullptr, 0);
    engine.noteResets();  // shell unload path (setActive(false))
    const MeterSnapshot snapshot = engine.meter();
    REQUIRE(snapshot.voiceActive[0] == false);
  });

  failures += polyhedra::test::run("MIDI before audio start queues without stuck notes", [] {
    // The shell's bounded pre-roll holds events until the first process call;
    // the engine ingests them at the first render and stays healthy.
    Engine engine(EngineConfig{48000.0, 512, 4, 0});
    std::vector<float> out(2 * 256);
    engine.render(heldNote(60).data(), 1, out.data(), 256);
    REQUIRE(peakOf(out) > 0.01f);
    engine.panic();  // editor panic / transport reset
    engine.render(nullptr, 0, out.data(), 256);
    REQUIRE(peakOf(out) < 0.2f);  // tail cleared; idle feed matches the module
  });

  failures += polyhedra::test::run("zero exciter levels silence the output", [] {
    Engine engine(EngineConfig{48000.0, 512, 4, 0});
    engine.setParameter(kBowLevel, 0.0f);
    engine.setParameter(kBlowLevel, 0.0f);
    engine.setParameter(kStrikeLevel, 0.0f);
    std::vector<float> out(2 * 512);
    engine.render(heldNote(60).data(), 1, out.data(), 512);
    // No uncontrolled drone (spec edge case); residual < -80 dBFS.
    REQUIRE(peakOf(out) < 1e-4f);
  });

  return failures == 0 ? 0 : 1;
}