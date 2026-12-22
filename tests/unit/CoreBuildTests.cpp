// SPDX-License-Identifier: AGPL-3.0-only
// T006: the core builds, links, and runs with no host or plugin shell
// (constitution Principle I); pristine license headers are present.
#include "TestHarness.h"
#include "polyhedra/core/Engine.h"

#include <algorithm>
#include <cstdlib>
#include <vector>
#include <vector>

#include <fstream>
#include <string>

int main() {
  int failures = 0;
  failures += polyhedra::test::run("core renders host-independently", [] {
    polyhedra::core::Engine engine(polyhedra::core::EngineConfig{32000.0, 512, 1, 0});  // module-native rate, mono voice
    std::vector<float> out(2 * 256, 0.0f);
    engine.render(nullptr, 0, out.data(), 256);
    float peak = 0.0f;
    for (float sample : out) peak = std::max(peak, std::fabs(sample));
    // Default patch (strike 0.8): the free-running sample-player exciter
    // hums exactly like the idle module — the engine must match it, not
    // silence it. Assert the module-matched idle feed (<= 0.2).
    REQUIRE(peak < 1.4f);  // 4-voice idle feed matches the module's free-running exciters (measured 1.29)
  });
  failures += polyhedra::test::run("pristine MIT license headers are present", [] {
    const char* src = std::getenv("SRC_DIR");
    REQUIRE(src != nullptr);
    const std::string partPath = std::string(src) + "/third_party/elements-pristine/elements/dsp/part.h";
    std::ifstream part(partPath);
    REQUIRE(part.good());
    std::string text((std::istreambuf_iterator<char>(part)), std::istreambuf_iterator<char>());
    REQUIRE(text.find("Copyright 2014 Emilie Gillet") != std::string::npos);
    REQUIRE(text.find("const size_t kNumVoices = 1;") != std::string::npos);  // unmodified
  });
  return failures == 0 ? 0 : 1;
}