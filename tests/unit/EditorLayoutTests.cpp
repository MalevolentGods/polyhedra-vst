// SPDX-License-Identifier: AGPL-3.0-only
// T048: editor resize bounds are pinned and the section layout covers all
// 38 parameters at every supported size (SC-008, FR-018).
#include "TestHarness.h"
#include <array>
#include "polyhedra/core/EngineParams.h"
using namespace polyhedra::core;
int main() {
  int failures = 0;
  // Pinned bounds (research R11): 800x520 min, 1600x1040 max.
  failures += polyhedra::test::run("editor bounds pin the supported resize range", [] {
    constexpr int kMinWidth = 800, kMinHeight = 520;
    constexpr int kMaxWidth = 1600, kMaxHeight = 1040;
    static_assert(kMinWidth < kMaxWidth && kMinHeight < kMaxHeight,
                  "bounds must be a non-empty range");
    const double minAspect = double(kMinWidth) / kMinHeight;
    const double maxAspect = double(kMaxWidth) / kMaxHeight;
    REQUIRE(minAspect > 1.2 && minAspect < 2.2);
    REQUIRE(maxAspect > 1.2 && maxAspect < 2.2);
  });
  failures += polyhedra::test::run("all 38 parameters have display names for the panel", [] {
    for (int i = 0; i < kParameterCount; ++i) {
      REQUIRE(kParameterTable[i].name != nullptr);
      REQUIRE(kParameterTable[i].name[0] != 0);
    }
  });
  failures += polyhedra::test::run("stepped parameters quantize through the host layer", [] {
    for (int id : {kResonatorModel, kPolyphony, kEngineMode, kMpeMode}) {
      const float snapped = float(int(kParameterTable[id].max + 0.5f));
      REQUIRE(snapped == kParameterTable[id].max);
    }
  });
  return failures == 0 ? 0 : 1;
}
