// SPDX-License-Identifier: AGPL-3.0-only
// T038 build-time factory bank validation (FR-008, SC-005).
#include "TestHarness.h"
#include <vector>

#include <cmath>
#include <set>

#include "polyhedra/core/Engine.h"
#include "polyhedra/presets/FactoryPresets.h"
#include "polyhedra/presets/PortablePreset.h"

using namespace polyhedra::presets;

int main() {
  int failures = 0;
  failures += polyhedra::test::run("presets select advertised engines and accept fresh reverb", [] {
    for (const auto& preset : factoryPresets()) {
      PortablePreset decoded;
      REQUIRE(decodeContainer(preset.bytes, decoded) == PresetError::None);
      REQUIRE(decoded.state.values[polyhedra::core::kEngineMode] ==
              (preset.name == "Alternate Omen" ? 1 : 0));
      REQUIRE(decoded.state.values[polyhedra::core::kSpace] < 1.75f);
    }
  });
  failures += polyhedra::test::run("factory bank ships >= 20 valid containers", [] {
    const auto& bank = factoryPresets();
    REQUIRE(bank.size() >= 20);
    std::set<std::string> names;
    for (const auto& preset : bank) {
      PortablePreset decoded;
      REQUIRE(decodeContainer(preset.bytes, decoded) == PresetError::None);
      REQUIRE(decoded.state.name == preset.name);
      names.insert(preset.name);
    }
    REQUIRE(names.size() == bank.size());  // unique names
  });
  failures += polyhedra::test::run("each factory preset is audibly distinct from the default", [] {
    const auto& bank = factoryPresets();
    using namespace polyhedra::core;
    const auto play = [](const PatchState* state) {
      Engine engine({32000, 8192, 1, 0});
      if (state) {
        for (const auto& info : kParameterTable)
          engine.setParameter(info.id, state->values[info.id]);
      }
      VoiceEvent event{VoiceEvent::Kind::NoteOn, 0, 60, 0.8f};
      std::vector<float> samples(16384);
      engine.render(&event, 1, samples.data(), 8192);
      return samples;
    };
    const auto defaults = play(nullptr);
    for (const auto& preset : bank) {
      PortablePreset decoded;
      REQUIRE(decodeContainer(preset.bytes, decoded) == PresetError::None);
      const auto audio = play(&decoded.state);
      double energy = 0, difference = 0;
      for (size_t i = 0; i < audio.size(); ++i) {
        REQUIRE(std::isfinite(audio[i]));
        energy += audio[i] * audio[i];
        const double delta = audio[i] - defaults[i];
        difference += delta * delta;
      }
      REQUIRE(std::sqrt(energy / audio.size()) > 0.001);
      REQUIRE(std::sqrt(difference / audio.size()) > 0.001);
    }
  });
  failures += polyhedra::test::run("preset categories cover the module's character set", [] {
    const auto& bank = factoryPresets();
    std::set<std::string> categories;
    for (const auto& preset : bank) categories.insert(preset.category);
    for (const char* required : {"bowed", "blown", "struck", "resonant", "space"}) {
      REQUIRE(categories.count(required) == 1);
    }
  });
  return failures == 0 ? 0 : 1;
}
