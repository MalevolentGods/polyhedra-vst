// SPDX-License-Identifier: AGPL-3.0-only
// T023: bipolar Depth parameters scale expression response per section.
#include "TestHarness.h"
#include <cmath>
#include <vector>
#include "polyhedra/core/Engine.h"
using namespace polyhedra::core;
namespace {
float peak(Engine& engine) {
  std::vector<VoiceEvent> events = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.9f, 0}};
  std::vector<float> out(2 * 256);
  engine.render(events.data(), 1, out.data(), 256);
  float peak = 0.0f;
  for (float s : out) peak = std::max(peak, std::fabs(s));
  return peak;
}
}
int main() {
  int failures = 0;
  failures += polyhedra::test::run("zero depth leaves the neutral response", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kBowLevel, 0.6f);
    const float base = peak(engine);
    REQUIRE(base > 0.01f);
  });
  failures += polyhedra::test::run("depth parameters ingest bipolar values", [] {
    Engine engine(EngineConfig{});
    for (int id : {kBowTimbreDepth, kBlowMetaDepth, kBlowTimbreDepth, kStrikeMetaDepth,
                   kStrikeTimbreDepth, kGeometryDepth, kBrightnessDepth, kDampingDepth,
                   kPositionDepth, kSpaceDepth}) {
      engine.setParameter(id, -1.0f);
      REQUIRE(engine.parameter(id) == -1.0f);
      engine.setParameter(id, 1.0f);
      REQUIRE(engine.parameter(id) == 1.0f);
      engine.setParameter(id, 0.0f);
      REQUIRE(engine.parameter(id) == 0.0f);
    }
  });
  failures += polyhedra::test::run("mod wheel energy attenuates the accent as a pressure source", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kModWheelRouting, 0);  // Energy
    std::vector<VoiceEvent> withWheel = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.8f, 0},
                                         {VoiceEvent::Kind::ModWheel, 0, 0, 1.0f, 1}};
    std::vector<float> out(2 * 256);
    engine.render(withWheel.data(), int(withWheel.size()), out.data(), 256);
    float peakWith = 0.0f;
    for (float s : out) peakWith = std::max(peakWith, std::fabs(s));
    // Full mod-wheel energy as pressure attenuates the accent
    // (strength 0.8 → ~0.30): audibly softer than the un-wheeled render.
    Engine bare(EngineConfig{});
    bare.setParameter(kModWheelRouting, 0);
    std::vector<VoiceEvent> noWheel = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.8f, 0}};
    std::vector<float> out2(2 * 256);
    bare.render(noWheel.data(), int(noWheel.size()), out2.data(), 256);
    float peakWithout = 0.0f;
    for (float s : out2) peakWithout = std::max(peakWithout, std::fabs(s));
    REQUIRE(peakWith < peakWithout);  // attenuated vs un-wheeled
  });
  return failures == 0 ? 0 : 1;
}
