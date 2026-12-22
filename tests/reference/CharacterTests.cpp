// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"
#include "polyhedra/core/Engine.h"

#include <cmath>
#include <vector>

using namespace polyhedra::core;
namespace {
std::vector<float> solo(int source) {
  Engine engine({32000, 32000, 1, 0});
  for (int id : {kBowLevel, kBlowLevel, kStrikeLevel})
    engine.setParameter(id, source == id ? 0.8f : 0.0f);
  engine.setParameter(kSpace, 0);
  engine.setParameter(kExciterEnvelopeShape, 1);
  engine.setParameter(kStrikeMeta, 0.5f);
  const VoiceEvent notes[]{{VoiceEvent::Kind::NoteOn, 0, 69, 0.8f},
                           {VoiceEvent::Kind::NoteOff, 0, 69, 0, 16000}};
  std::vector<float> audio(64000);
  engine.render(notes, 2, audio.data(), 32000);
  for (float sample : audio) REQUIRE(std::isfinite(sample));
  return audio;
}

double rms(const std::vector<float>& audio, int begin, int end, int channel) {
  double sum = 0;
  for (int i = begin; i < end; ++i) {
    double x = audio[i * 2 + channel];
    sum += x * x;
  }
  return std::sqrt(sum / (end - begin));
}
}

int main() {
  int failures = 0;
  for (int source : {kBowLevel, kBlowLevel}) {
    failures += polyhedra::test::run(kParameterTable[source].name, [=] {
      const auto audio = solo(source);
      REQUIRE(rms(audio, 8000, 16000, 0) > 0.001);
      REQUIRE(rms(audio, 8000, 16000, 1) > 0.001);
      REQUIRE(rms(audio, 30000, 32000, 0) < 1e-5);
    });
  }
  failures += polyhedra::test::run("isolated mallet excites the resonator then stops", [] {
    const auto audio = solo(kStrikeLevel);
    REQUIRE(rms(audio, 0, 128, 0) > 0.01);
    REQUIRE(rms(audio, 512, 2048, 1) > 0.001);
    REQUIRE(rms(audio, 8000, 16000, 0) < 1e-5);
  });
  failures += polyhedra::test::run("zero levels silence both channels", [] {
    for (float sample : solo(-1)) REQUIRE(sample == 0);
  });
  return failures ? 1 : 0;
}
