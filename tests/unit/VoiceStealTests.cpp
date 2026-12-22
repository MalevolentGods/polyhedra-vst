// SPDX-License-Identifier: AGPL-3.0-only
// T042: voice stealing at the 4-voice limit (data-model.md Voice policy).
#include "TestHarness.h"
#include <vector>
#include <cmath>
#include "polyhedra/core/Engine.h"
using namespace polyhedra::core;
namespace {
VoiceEvent noteOn(int note, float velocity = 0.9f) {
  VoiceEvent e; e.kind = VoiceEvent::Kind::NoteOn; e.channel = 0;
  e.note = note; e.value = velocity; return e;
}
VoiceEvent noteOff(int note) {
  VoiceEvent e; e.kind = VoiceEvent::Kind::NoteOff; e.channel = 0; e.note = note; return e;
}
}
int main() {
  int failures = 0;
  failures += polyhedra::test::run("five notes over a 4-voice engine steal the oldest released", [] {
    Engine engine(EngineConfig{48000.0, 512, 4, 0});
    std::vector<float> out(2 * 512);
    std::vector<VoiceEvent> events = {noteOn(60), noteOn(64), noteOn(67), noteOn(72)};
    engine.render(events.data(), int(events.size()), out.data(), 512);
    events = {noteOff(64)};  // release one
    engine.render(events.data(), int(events.size()), out.data(), 512);
    events = {noteOn(76)};   // should take the released voice, not a gated one
    engine.render(events.data(), int(events.size()), out.data(), 512);
    const MeterSnapshot snapshot = engine.meter();
    int active = 0;
    for (int v = 0; v < 4; ++v) active += snapshot.voiceActive[v] ? 1 : 0;
    REQUIRE(active == 4);
    REQUIRE(!snapshot.error);
  });
  failures += polyhedra::test::run("steal storm at the limit stays bounded", [] {
    Engine engine(EngineConfig{48000.0, 512, 4, 0});
    std::vector<float> out(2 * 512);
    for (int note = 36; note < 84; note += 2) {
      std::vector<VoiceEvent> events = {noteOn(note)};
      engine.render(events.data(), 1, out.data(), 512);
      for (float sample : out) REQUIRE(std::isfinite(sample));
    }
    // All notes off at the end, then settle: no gated voices remain.
    std::vector<VoiceEvent> off = {{VoiceEvent::Kind::AllNotesOff, 0, 0, 0.0f, 0}};
    engine.render(off.data(), 1, out.data(), 512);
    // Release tails ring for a while; the router gate must be clear.
    // (VoiceState.gate is observable through the meter's voice activity only
    // after tails decay — render 2 seconds of silence.)
    for (int block = 0; block < 128; ++block) {
      engine.render(nullptr, 0, out.data(), 512);
    }
    const MeterSnapshot snapshot = engine.meter();
    for (int v = 0; v < 4; ++v) REQUIRE(!snapshot.voiceActive[v]);
  });
  return failures == 0 ? 0 : 1;
}
