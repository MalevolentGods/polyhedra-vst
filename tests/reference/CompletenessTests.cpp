// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"
#include "polyhedra/core/Engine.h"

#include <cstdlib>
#include <vector>
#include <fstream>
#include <map>
#include <set>
#include <string>

using namespace polyhedra::core;
namespace {
std::set<std::string> declarations(const char* file, const char* prefix, char delimiter) {
  const char* root = std::getenv("SRC_DIR");
  REQUIRE(root);
  std::ifstream input(std::string(root) + "/third_party/elements-pristine/elements/" + file);
  REQUIRE(input.good());
  std::set<std::string> names;
  for (std::string line; std::getline(input, line);) {
    if (!line.starts_with(prefix)) continue;
    const auto end = line.find(delimiter);
    if (end != std::string::npos) names.insert(line.substr(0, end));
  }
  return names;
}
}

int main() {
  int failures = 0;
  failures += polyhedra::test::run("all firmware panel pots have distinct host destinations", [] {
    const std::map<std::string, int> controls{
        {"EXCITER_ENVELOPE_SHAPE", kExciterEnvelopeShape}, {"EXCITER_BOW_LEVEL", kBowLevel},
        {"EXCITER_BLOW_LEVEL", kBlowLevel}, {"EXCITER_STRIKE_LEVEL", kStrikeLevel},
        {"RESONATOR_COARSE", kCoarseTransposition}, {"RESONATOR_FINE", kFineTune},
        {"RESONATOR_FM_ATTENUVERTER", kPitchFm}};
    const std::map<std::string, int> pairs{
        {"EXCITER_BOW_TIMBRE", kBowTimbre}, {"EXCITER_BLOW_META", kBlowMeta},
        {"EXCITER_BLOW_TIMBRE", kBlowTimbre}, {"EXCITER_STRIKE_META", kStrikeMeta},
        {"EXCITER_STRIKE_TIMBRE", kStrikeTimbre}, {"RESONATOR_GEOMETRY", kResonatorGeometry},
        {"RESONATOR_BRIGHTNESS", kResonatorBrightness}, {"RESONATOR_DAMPING", kResonatorDamping},
        {"RESONATOR_POSITION", kResonatorPosition}, {"SPACE", kSpace}};
    auto pots = declarations("drivers/pots_adc.h", "  POT_", ',');
    std::set<int> used;
    auto check = [&](const std::string& name, int id) {
      REQUIRE(pots.erase("  POT_" + name) == 1);
      REQUIRE(used.insert(id).second);
      REQUIRE(kParameterTable[id].id == id);
    };
    for (const auto& [name, id] : controls) check(name, id);
    for (const auto& [name, id] : pairs) {
      check(name, id);
      check(name + "_ATTENUVERTER", id + 1);
      REQUIRE(kParameterTable[id + 1].min == -1 && kParameterTable[id + 1].max == 1);
    }
    REQUIRE(pots.empty());
    REQUIRE(kParameterTable[kFineTune].min == -2 && kParameterTable[kFineTune].max == 2);
    REQUIRE(kParameterTable[kPitchFm].min == -60 && kParameterTable[kPitchFm].max == 60);
  });
  failures += polyhedra::test::run("all active Patch fields are mapped by the engine", [] {
    auto fields = declarations("dsp/patch.h", "  float ", ';');
    REQUIRE(fields.erase("  float modulation_frequency") == 1);  // unused firmware member
    const std::map<std::string, int> mappings{
        {"exciter_envelope_shape", kExciterEnvelopeShape}, {"exciter_bow_level", kBowLevel},
        {"exciter_bow_timbre", kBowTimbre}, {"exciter_blow_level", kBlowLevel},
        {"exciter_blow_meta", kBlowMeta}, {"exciter_blow_timbre", kBlowTimbre},
        {"exciter_strike_level", kStrikeLevel}, {"exciter_strike_meta", kStrikeMeta},
        {"exciter_strike_timbre", kStrikeTimbre}, {"exciter_signature", kSignature},
        {"resonator_geometry", kResonatorGeometry}, {"resonator_brightness", kResonatorBrightness},
        {"resonator_damping", kResonatorDamping}, {"resonator_position", kResonatorPosition},
        {"resonator_modulation_frequency", kModulationSpeed},
        {"resonator_modulation_offset", kModulationStrength}, {"space", kSpace},
        {"reverb_diffusion", kReverbDiffusion}, {"reverb_lp", kReverbLowPass}};
    const auto play = [](int changed) {
      Engine engine({32000, 8192, 1, 0});
      engine.setParameter(kBlowLevel, 0.7f);
      engine.setParameter(kSpace, 0.95f);
      if (changed >= 0) engine.setParameter(changed, 0.83f);
      std::vector<float> samples(16384);
      VoiceEvent note{VoiceEvent::Kind::NoteOn, 0, 60, 0.8f};
      engine.render(&note, 1, samples.data(), 8192);
      return samples;
    };
    const auto baseline = play(-1);
    for (const auto& [name, id] : mappings) {
      REQUIRE(fields.erase("  float " + name) == 1);
      if (play(id) == baseline) throw std::runtime_error("No audio change for " + name);
    }
    REQUIRE(fields.empty());
  });
  return failures ? 1 : 0;
}
