// SPDX-License-Identifier: AGPL-3.0-only
// T013: MIDI -> voice routing (contracts/midi-mapping.md; data-model.md Voice).
#include "TestHarness.h"
#include <vector>

#include <algorithm>
#include <cmath>

#include "polyhedra/core/VoiceRouter.h"

using namespace polyhedra::core;

namespace {
VoiceEvent noteOn(int channel, int note, float velocity, int position = 0) {
  VoiceEvent event;
  event.kind = VoiceEvent::Kind::NoteOn;
  event.channel = channel;
  event.note = note;
  event.value = velocity;
  event.position = position;
  return event;
}
VoiceEvent noteOff(int channel, int note, int position = 0) {
  VoiceEvent event;
  event.kind = VoiceEvent::Kind::NoteOff;
  event.channel = channel;
  event.note = note;
  event.position = position;
  return event;
}
}  // namespace

int main() {
  int failures = 0;
  failures += polyhedra::test::run("changing pressure depth preserves an inherited bend", [] {
    VoiceRouter router;
    VoiceEvent events[]{noteOn(0, 60, 1), {VoiceEvent::Kind::Bend, 1, 0, 1}, noteOn(1, 67, 1)};
    router.process(events, 3);
    REQUIRE(router.voice(0).bendOffset == 1);
    router.configure(4, MpeMode::Auto, 2, 0.8f, 1, 0);
    REQUIRE(router.voice(0).bendOffset == 1);
  });
  failures += polyhedra::test::run("automating Pressure Depth updates held MPE channels", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Auto, 2, 0.8f, 0, 0);
    VoiceEvent events[]{noteOn(0, 60, 1), noteOn(1, 67, 1),
                        {VoiceEvent::Kind::Pressure, 1, 0, 0.75f}};
    router.process(events, 3);
    REQUIRE(router.voice(1).pressure == 0);
    router.configure(4, MpeMode::Auto, 2, 0.8f, 1, 0);
    REQUIRE(router.voice(1).pressure == 0.75f);
    REQUIRE(router.voice(0).pressure == 0);
    REQUIRE(router.strengthFor(1) < router.strengthFor(0));
  });

  failures += polyhedra::test::run("mono last-pressed priority with legato return", [] {
    VoiceRouter router;
    router.configure(1, MpeMode::Off, 2.0f, 0.8f, 0.7f, 0);
    std::vector<VoiceEvent> events = {noteOn(0, 60, 0.8f), noteOn(0, 64, 0.9f),
                                      noteOff(0, 64)};
    router.process(events.data(), int(events.size()));
    // After releasing 64, the stack returns to 60 (still gated).
    REQUIRE(router.voice(0).note == 60.0f);
    REQUIRE(router.voice(0).gate == true);
    // Release 60 -> gate drops, tail ringing.
    events = {noteOff(0, 60)};
    router.process(events.data(), int(events.size()));
    REQUIRE(router.voice(0).gate == false);
    REQUIRE(router.voice(0).released == true);
  });

  failures += polyhedra::test::run("same-pitch retrigger reuses the voice", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Off, 2.0f, 0.8f, 0.7f, 0);
    router.process(std::vector<VoiceEvent>{noteOn(0, 60, 0.5f)}.data(), 1);
    const std::uint32_t ageBefore = router.voice(0).age;
    router.process(std::vector<VoiceEvent>{noteOn(0, 60, 0.9f)}.data(), 1);
    // No steal: voice 0 retriggered; no second voice occupied.
    int occupied = 0;
    for (int v = 0; v < 4; ++v) occupied += router.voice(v).occupied ? 1 : 0;
    REQUIRE(occupied == 1);
    REQUIRE(router.voice(0).age == ageBefore + 1);
  });

  failures += polyhedra::test::run("velocity depth maps with unity at the default", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Off, 2.0f, 0.8f, 0.0f, 0);
    router.process(std::vector<VoiceEvent>{noteOn(0, 60, 1.0f)}.data(), 1);
    REQUIRE(router.strengthFor(0) == 1.0f);
    VoiceRouter quiet;
    quiet.configure(4, MpeMode::Off, 2.0f, 0.8f, 0.0f, 0);
    quiet.process(std::vector<VoiceEvent>{noteOn(0, 60, 0.5f)}.data(), 1);
    REQUIRE(std::fabs(quiet.strengthFor(0) - 0.5f) < 1e-6f);  // F1: no saturation
    VoiceRouter deep;
    deep.configure(4, MpeMode::Off, 2.0f, 1.0f, 0.0f, 0);
    deep.process(std::vector<VoiceEvent>{noteOn(0, 60, 0.5f)}.data(), 1);
    REQUIRE(std::fabs(deep.strengthFor(0) - 0.625f) < 1e-6f);  // 0.5 * 1.25
  });

  failures += polyhedra::test::run("shared pressure attenuates excitation (module behavior)", [] {
    VoiceRouter router;
    router.configure(4, MpeMode::Off, 2.0f, 0.8f, 1.0f, 0);
    router.process(std::vector<VoiceEvent>{noteOn(0, 60, 1.0f)}.data(), 1);
    REQUIRE(router.strengthFor(0) == 1.0f);
    router.process(std::vector<VoiceEvent>{
        [] { VoiceEvent e; e.kind = VoiceEvent::Kind::Pressure; e.channel = 0; e.value = 1.0f;
             e.position = 0; return e; }()}.data(), 1);
    // Full pressure attenuates excitation energy to 0.1 (1 - 0.9).
    REQUIRE(std::fabs(router.strengthFor(0) - 0.1f) < 1e-6f);
  });

  failures += polyhedra::test::run("all notes off clears the mono legato history", [] {
    VoiceRouter router;
    router.configure(1, MpeMode::Off, 2, 0.8f, 1, 0);
    VoiceEvent events[]{noteOn(0, 55, 0.7f), {VoiceEvent::Kind::AllNotesOff, 0, 0, 0},
                        noteOn(0, 67, 0.8f), noteOff(0, 67)};
    router.process(events, 4);
    REQUIRE(!router.voice(0).gate);
  });
  failures += polyhedra::test::run("mono legato restores channel and velocity", [] {
    VoiceRouter router;
    router.configure(1, MpeMode::Auto, 2, 0.8f, 1, 0);
    VoiceEvent events[]{noteOn(0, 55, 0.4f), noteOn(1, 67, 0.9f), noteOff(1, 67)};
    router.process(events, 3);
    REQUIRE(router.voice(0).channel == 0);
    REQUIRE(router.voice(0).velocityGain == 0.4f);
  });
  failures += polyhedra::test::run("disabling MPE and resetting always restore shared mode", [] {
    VoiceRouter router;
    VoiceEvent events[]{noteOn(0, 60, 0.8f), noteOn(1, 61, 0.8f)};
    router.process(events, 2);
    REQUIRE(router.perNote());
    router.configure(4, MpeMode::Off, 2, 0.8f, 1, 0);
    REQUIRE(!router.perNote());
    router.noteResets();
    REQUIRE(!router.perNote());
    REQUIRE(!router.voice(0).active);
  });
  failures += polyhedra::test::run("mono MPE restores held expression on legato return", [] {
    VoiceRouter router;
    router.configure(1, MpeMode::Auto, 2, 0.8f, 1, 0);
    VoiceEvent events[]{noteOn(0, 55, 0.4f), {VoiceEvent::Kind::Bend, 0, 0, -1},
                        noteOn(1, 67, 0.9f), {VoiceEvent::Kind::Bend, 1, 0, 1},
                        noteOff(1, 67)};
    router.process(events, 5);
    REQUIRE(router.voice(0).bendOffset == -1);
  });
  failures += polyhedra::test::run("MPE retains channel expression before a new note", [] {
    VoiceRouter router;
    VoiceEvent events[]{noteOn(0, 55, 0.4f), noteOn(1, 67, 0.9f),
                        {VoiceEvent::Kind::Bend, 2, 0, 1}, noteOn(2, 72, 0.8f)};
    router.process(events, 4);
    REQUIRE(router.voice(2).bendOffset == 1);
  });
  return failures == 0 ? 0 : 1;
}