// SPDX-License-Identifier: AGPL-3.0-only
// T041: MPE detection, per-note expression, bend range, mod-wheel routing.
#include "TestHarness.h"
#include <vector>
#include <cmath>
#include "polyhedra/core/VoiceRouter.h"
using namespace polyhedra::core;
namespace {
VoiceEvent make(VoiceEvent::Kind kind, int channel, int note, float value) {
  VoiceEvent e; e.kind = kind; e.channel = channel; e.note = note; e.value = value; return e;
}
}
int main() {
  int failures = 0;
  failures += polyhedra::test::run("MPE auto-detect switches to per-note on a second channel", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Auto, 2.0f, 0.8f, 0.7f, 0);
    router.process(std::vector<VoiceEvent>{make(VoiceEvent::Kind::NoteOn, 0, 60, 0.8f)}.data(), 1);
    REQUIRE(!router.perNote());
    router.process(std::vector<VoiceEvent>{make(VoiceEvent::Kind::NoteOn, 1, 64, 0.8f)}.data(), 1);
    REQUIRE(router.perNote());
    REQUIRE(router.mpeDetected());
  });
  failures += polyhedra::test::run("per-note pressure applies only to its channel", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Auto, 2.0f, 0.8f, 1.0f, 0);
    router.process((std::vector<VoiceEvent>{
        make(VoiceEvent::Kind::NoteOn, 0, 60, 1.0f),
        make(VoiceEvent::Kind::NoteOn, 1, 64, 1.0f)}).data(), 2);
    REQUIRE(router.perNote());
    router.process(std::vector<VoiceEvent>{make(VoiceEvent::Kind::Pressure, 0, 0, 1.0f)}.data(), 1);
    // Channel 0 attenuated to 0.1; channel 1 untouched at 1.0.
    REQUIRE(std::fabs(router.strengthFor(0) - 0.1f) < 1e-5f);
    REQUIRE(std::fabs(router.strengthFor(1) - 1.0f) < 1e-5f);
  });
  failures += polyhedra::test::run("Off mode keeps expression shared", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Off, 2.0f, 0.8f, 1.0f, 0);
    router.process((std::vector<VoiceEvent>{
        make(VoiceEvent::Kind::NoteOn, 0, 60, 1.0f),
        make(VoiceEvent::Kind::NoteOn, 1, 64, 1.0f)}).data(), 2);
    REQUIRE(!router.perNote());
    router.process(std::vector<VoiceEvent>{make(VoiceEvent::Kind::Pressure, 1, 0, 1.0f)}.data(), 1);
    REQUIRE(std::fabs(router.strengthFor(0) - 0.1f) < 1e-5f);
    REQUIRE(std::fabs(router.strengthFor(1) - 0.1f) < 1e-5f);
  });
  failures += polyhedra::test::run("bend offsets are per-note under MPE", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Auto, 2.0f, 0.8f, 0.0f, 0);
    router.process((std::vector<VoiceEvent>{
        make(VoiceEvent::Kind::NoteOn, 0, 60, 0.8f),
        make(VoiceEvent::Kind::NoteOn, 1, 64, 0.8f)}).data(), 2);
    router.process((std::vector<VoiceEvent>{
        make(VoiceEvent::Kind::Bend, 0, 0, 2.0f),
        make(VoiceEvent::Kind::Bend, 1, 0, -1.0f)}).data(), 2);
    REQUIRE(std::fabs(router.voice(0).bendOffset - 2.0f) < 1e-5f);
    REQUIRE(std::fabs(router.voice(1).bendOffset + 1.0f) < 1e-5f);
  });
  return failures == 0 ? 0 : 1;
}
