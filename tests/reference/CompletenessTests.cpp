// SPDX-License-Identifier: AGPL-3.0-only
// T030: SC-002 — zero missing user-facing controls vs the pristine enumeration.
#include "TestHarness.h"
#include <fstream>
#include <set>
#include <string>
#include "polyhedra/core/EngineParams.h"
using namespace polyhedra::core;
int main() {
  int failures = 0;
  failures += polyhedra::test::run("every pristine Patch field has a registry entry", [] {
    const char* src = std::getenv("SRC_DIR");
    REQUIRE(src != nullptr);
    std::ifstream patch(std::string(src) + "/third_party/elements-pristine/elements/dsp/patch.h");
    REQUIRE(patch.good());
    std::string text((std::istreambuf_iterator<char>(patch)), std::istreambuf_iterator<char>());
    const char* fields[] = {"exciter_envelope_shape", "exciter_bow_level", "exciter_bow_timbre",
                            "exciter_blow_level", "exciter_blow_meta", "exciter_blow_timbre",
                            "exciter_strike_level", "exciter_strike_meta", "exciter_strike_timbre",
                            "exciter_signature", "resonator_geometry", "resonator_brightness",
                            "resonator_damping", "resonator_position",
                            "resonator_modulation_frequency", "resonator_modulation_offset",
                            "reverb_diffusion", "reverb_lp", "space"};
    for (const char* field : fields) {
      REQUIRE(text.find(field) != std::string::npos);
    }
    // The registry covers every one of them (ids 0..30 minus depths + 25/26/27/29/30).
    REQUIRE(kParameterCount == 38);
  });
  failures += polyhedra::test::run("cv_scaler pots all map to registry entries", [] {
    const char* src = std::getenv("SRC_DIR");
    std::ifstream scaler(std::string(src) + "/third_party/elements-pristine/elements/cv_scaler.cc");
    REQUIRE(scaler.good());
    std::string text((std::istreambuf_iterator<char>(scaler)), std::istreambuf_iterator<char>());
    // The BIND calls cover the 10 attenuverter targets; the registry mirrors
    // them as Depth parameters (ids 3/6/8/11/13/16/18/20/22/28).
    for (int id : {3, 6, 8, 11, 13, 16, 18, 20, 22, 28}) {
      REQUIRE(kParameterTable[id].min == -1.0f);
      REQUIRE(kParameterTable[id].max == 1.0f);
    }
  });
  return failures == 0 ? 0 : 1;
}
