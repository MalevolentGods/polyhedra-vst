// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"
#include "polyhedra/core/Engine.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace polyhedra::core;
namespace {
using Kind = VoiceEvent::Kind;
using Audio = std::vector<float>;
Audio render(Engine& engine, int frames, std::vector<VoiceEvent> events = {}) {
  Audio audio(2 * frames);
  engine.render(events.data(), int(events.size()), audio.data(), frames);
  return audio;
}
float peak(const Audio& audio, int start = 0) {
  float level = 0;
  for (size_t i = 2 * start; i < audio.size(); ++i) {
    REQUIRE(std::isfinite(audio[i]));
    level = std::max(level, std::abs(audio[i]));
  }
  return level;
}
constexpr VoiceEvent on{Kind::NoteOn, 0, 60, 0.8f};
constexpr VoiceEvent off{Kind::NoteOff, 0, 60, 0};
void mallet(Engine& engine) {
  engine.setParameter(kBowLevel, 0);
  engine.setParameter(kStrikeMeta, 0.5f);
  engine.setParameter(kSpace, 0);
}
float rawPeak(const Audio& audio) {
  float result = 0;
  for (size_t i = 0; i < audio.size(); i += 2) result = std::max(result, std::abs(audio[i]));
  return result;
}
}

int main() {
  int failures = 0;
  for (int mode : {0, 1}) {
    failures += polyhedra::test::run("unplayed slots contribute no audio", [=] {
      Engine mono({48000, 512, 1, mode}), poly({48000, 512, 4, mode});
      REQUIRE(peak(render(poly, 4096)) == 0);
      REQUIRE(render(poly, 512, {on}) == render(mono, 512, {on}));
    });
  }
  for (float space : {0.0f, 0.5f}) {
    failures += polyhedra::test::run("Alternate releases at raw and stereo settings", [=] {
      Engine e({32000, 512, 1, 1});
      e.setParameter(kSpace, space);
      e.setParameter(kExciterEnvelopeShape, 1);
      REQUIRE(peak(render(e, 4096, {on})) > 0.02f);
      REQUIRE(peak(render(e, 32000, {off}), 30000) < 1e-5f);
    });
  }
  for (int kind : {0, 1, 2}) {
    failures += polyhedra::test::run("steal, repeat and simultaneous off/on retrigger", [=] {
      Engine e({32000, 512, 2, 0});
      mallet(e);
      render(e, 8192, {on, {Kind::NoteOn, 0, 64, 0.8f}});
      std::vector<VoiceEvent> events;
      if (kind == 2) events.push_back(off);
      events.push_back({Kind::NoteOn, 0, kind == 0 ? 67 : 60, 0.8f});
      REQUIRE(rawPeak(render(e, 128, events)) > 0.1f);
    });
  }
  failures += polyhedra::test::run("mono legato preserves the envelope", [] {
    Engine e({32000, 512, 1, 0});
    mallet(e);
    render(e, 8192, {on});
    REQUIRE(rawPeak(render(e, 128, {{Kind::NoteOn, 0, 64, 0.8f}})) < 0.0001f);
  });
  failures += polyhedra::test::run("a short gate between native ticks still strikes", [] {
    Engine e({48000, 512, 2, 0});
    mallet(e);
    render(e, 8193, {on});
    REQUIRE(rawPeak(render(e, 256, {{Kind::NoteOn, 0, 62, 0.8f, 1},
                                    {Kind::NoteOff, 0, 62, 0, 2}})) > 0.05f);
  });
  failures += polyhedra::test::run("host splits and redundant automation preserve audio", [] {
    for (int mode : {0, 1}) {
      Engine a({44100, 8192, 1, mode}), b({44100, 8192, 1, mode});
      a.setParameter(kBlowLevel, 0.7f);
      b.setParameter(kBlowLevel, 0.7f);
      Audio expected = render(a, 8192, {on});
      Audio actual(expected.size());
      b.dispatch(on);
      for (int i = 0; i < 8192; ++i) {
        b.setParameter(kReverbDiffusion, 0.65f);
        b.render(nullptr, 0, actual.data() + 2 * i, 1);
      }
      REQUIRE(actual == expected);
    }
  });
  failures += polyhedra::test::run("Space control slews through the raw range", [] {
    Engine e({32000, 512, 1, 0}), dry({32000, 512, 1, 0});
    for (auto* engine : {&e, &dry}) {
      engine->setParameter(kSpace, 0);
      render(*engine, 16, {on});
    }
    e.setParameter(kSpace, 1);
    REQUIRE(render(e, 64) == render(dry, 64));
    REQUIRE(render(e, 2048) != render(dry, 2048));
  });
  failures += polyhedra::test::run("section depths respond to pressure independently of wheel", [] {
    Engine a({}), b({});
    b.setParameter(kBrightnessDepth, -1);
    std::vector<VoiceEvent> events{on, {Kind::Pressure, 0, 0, 0.8f}};
    REQUIRE(render(a, 1024, events) != render(b, 1024, events));
  });
  failures += polyhedra::test::run("fine tune and wheel pitch FM are independent", [] {
    Engine base({}), fine({}), fm({}), coarse({});
    fine.setParameter(kFineTune, 1);
    fm.setParameter(kPitchFm, 1);
    coarse.setParameter(kCoarseTransposition, 1);
    std::vector<VoiceEvent> events{on, {Kind::ModWheel, 0, 0, 1}};
    const auto expected = render(coarse, 512, events);
    REQUIRE(expected != render(base, 512, events));
    REQUIRE(expected == render(fine, 512, events));
    REQUIRE(expected == render(fm, 512, events));
  });
  failures += polyhedra::test::run("retired slots and engine changes do not revive notes", [] {
    Engine e({32000, 512, 4, 1});
    e.setParameter(kSpace, 0);
    render(e, 1024, {on, {Kind::NoteOn, 1, 64, 0.9f}});
    e.setParameter(kPolyphony, 1);
    render(e, 64, {off});
    e.setParameter(kPolyphony, 4);
    REQUIRE(rawPeak(render(e, 1024)) < 1e-5f);
    e.setParameter(kEngineMode, 0);
    REQUIRE(peak(render(e, 1024)) == 0);
    e.setParameter(kEngineMode, 1);
    REQUIRE(peak(render(e, 1024)) == 0);
  });
  failures += polyhedra::test::run("default Alternate release eventually falls silent", [] {
    Engine e({32000, 512, 1, 1});
    render(e, 3200, {on});
    REQUIRE(peak(render(e, 160000, {off}), 159000) < 1e-5f);
  });
  return failures ? 1 : 0;
}
