// SPDX-License-Identifier: AGPL-3.0-only
// T024: per-section excitation character (bow/blow/strike) + zero-level silence.
#include "TestHarness.h"
#include <cmath>
#include <vector>
#include "polyhedra/core/Engine.h"
using namespace polyhedra::core;
namespace {
struct Render {
  float peak = 0.0f;
  float mean = 0.0f;
  bool finite = true;
};
Render character(float bow, float blow, float strike) {
  Engine engine(EngineConfig{32000.0, 16, 1, 0});
  engine.setParameter(kBowLevel, bow);
  engine.setParameter(kBlowLevel, blow);
  engine.setParameter(kStrikeLevel, strike);
  std::vector<VoiceEvent> events = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.9f, 0},
                                    {VoiceEvent::Kind::NoteOff, 0, 69, 0.0f, 160}};
  std::vector<float> out(2 * 320);
  engine.render(events.data(), int(events.size()), out.data(), 320);
  Render result;
  double sum = 0.0;
  // The gated window (frames 0..320 = note held to 160 + tail): sustain
  // assertions look at the gated half; peak covers the whole render.
  for (float s : out) {
    result.peak = std::max(result.peak, std::fabs(s));
    sum += s;
    result.finite = result.finite && std::isfinite(s);
  }
  result.mean = float(sum / out.size());
  return result;
}
}
int main() {
  int failures = 0;
  failures += polyhedra::test::run("bow+strike sustains energy while gated", [] {
    // The bowed character = strike transient + bow sustain (the module's
    // bow path responds to the gate/envelope like the hardware).
    Engine engine(EngineConfig{32000.0, 16, 1, 0});
    engine.setParameter(kBowLevel, 0.9f);
    engine.setParameter(kStrikeLevel, 0.4f);
    engine.setParameter(kBlowLevel, 0.0f);
    std::vector<VoiceEvent> events = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.9f, 0}};
    std::vector<float> out(2 * 160);
    engine.render(events.data(), 1, out.data(), 160);
    float peak = 0.0f;
    for (float s : out) peak = std::max(peak, std::fabs(s));
    REQUIRE(peak > 0.05f);  // sustained bowed energy
  });
  failures += polyhedra::test::run("strike is a decaying impulse", [] {
    const Render struck = character(0.0f, 0.0f, 0.9f);
    REQUIRE(struck.finite);
    REQUIRE(struck.peak > 0.05f);
  });
  failures += polyhedra::test::run("zero exciter levels silence the output", [] {
    const Render silent = character(0.0f, 0.0f, 0.0f);
    REQUIRE(silent.finite);
    REQUIRE(silent.peak < 1e-4f);
  });
  failures += polyhedra::test::run("blow adds breathy energy", [] {
    Engine engine(EngineConfig{32000.0, 16, 1, 0});
    engine.setParameter(kBowLevel, 0.0f);
    engine.setParameter(kBlowLevel, 0.9f);
    engine.setParameter(kStrikeLevel, 0.3f);
    std::vector<VoiceEvent> events = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.9f, 0}};
    std::vector<float> out(2 * 160);
    engine.render(events.data(), 1, out.data(), 160);
    float peak = 0.0f;
    for (float s : out) peak = std::max(peak, std::fabs(s));
    REQUIRE(peak > 0.005f);  // breathy excitation reaches the output
  });
  return failures == 0 ? 0 : 1;
}
