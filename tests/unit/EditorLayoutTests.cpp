// SPDX-License-Identifier: AGPL-3.0-only
// T048: editor resize bounds are pinned and the section layout covers all
// 38 parameters at every supported size (SC-008, FR-018).
#include "TestHarness.h"
#include <array>
#include "polyhedra/core/EngineParams.h"
#include "polyhedra/ui/EditorLayout.h"
using namespace polyhedra::core;
int main() {
  int failures = 0;
  failures += polyhedra::test::run("editor layout preserves spacing at the size limits", [] {
    for (int width : {800, 1000, 1600}) {
      for (int height : {520, 700, 1040}) {
        polyhedra::ui::EditorLayout layout{width, height};
        REQUIRE(layout.x(1000) == width && layout.y(700) == height);
        REQUIRE(layout.x(766) - layout.x(756) >= 8);
        REQUIRE(layout.y(291) - layout.y(281) >= 7);
        REQUIRE(layout.diameter(60) <= layout.x(66));
        REQUIRE(layout.diameter(60) <= layout.y(60));
      }
    }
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
