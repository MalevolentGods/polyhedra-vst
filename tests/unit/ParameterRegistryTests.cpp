// SPDX-License-Identifier: AGPL-3.0-only
// T007: frozen registry — 40 entries, order/defaults/ranges match
// contracts/parameters.md (data-model.md Parameter.id/range/default).
#include "TestHarness.h"
#include "polyhedra/core/EngineParams.h"

#include <stdexcept>

using namespace polyhedra::core;

namespace {
const ParameterInfo& find(int id) {
  for (int i = 0; i < kParameterCount; ++i) {
    if (kParameterTable[i].id == id) return kParameterTable[i];
  }
  throw std::runtime_error("registry missing id");
}
}  // namespace

int main() {
  int failures = 0;
  failures += polyhedra::test::run("registry is frozen at 40 entries in contract order", [] {
    REQUIRE(kParameterCount == 40);
    for (int i = 0; i < kParameterCount; ++i) REQUIRE(kParameterTable[i].id == i);
  });
  failures += polyhedra::test::run("defaults match the contract table", [] {
    REQUIRE(find(kExciterEnvelopeShape).def == 0.5f);
    REQUIRE(find(kBowLevel).def == 0.8f);
    REQUIRE(find(kBlowLevel).def == 0.0f);
    REQUIRE(find(kStrikeLevel).def == 0.8f);
    REQUIRE(find(kResonatorGeometry).def == 0.35f);
    REQUIRE(find(kResonatorDamping).def == 0.6f);
    REQUIRE(find(kResonatorModel).def == 0.0f);
    REQUIRE(find(kCoarseTransposition).def == 0.0f);
    REQUIRE(find(kModulationSpeed).def == 0.5f);
    REQUIRE(find(kModulationStrength).def == 0.0f);
    REQUIRE(find(kSpace).def == 0.5f);
    REQUIRE(find(kReverbDiffusion).def == 0.65f);
    REQUIRE(find(kPolyphony).def == 4.0f);
    REQUIRE(find(kEngineMode).def == 0.0f);
    REQUIRE(find(kPitchBendRange).def == 2.0f);
    REQUIRE(find(kVelocityDepth).def == 0.8f);
    REQUIRE(find(kPressureDepth).def == 0.7f);
    REQUIRE(find(kModWheelRouting).def == 0.0f);
    REQUIRE(find(kMpeMode).def == 0.0f);
  });
  failures += polyhedra::test::run("ranges match the contract table", [] {
    REQUIRE(find(kSpace).min == 0.0f && find(kSpace).max == 2.0f);
    REQUIRE(find(kCoarseTransposition).min == -24.0f && find(kCoarseTransposition).max == 24.0f);
    REQUIRE(find(kPolyphony).min == 1.0f && find(kPolyphony).max == 4.0f);
    REQUIRE(find(kBowTimbreDepth).min == -1.0f && find(kBowTimbreDepth).max == 1.0f);
    REQUIRE(find(kResonatorModel).max == 2.0f);
    REQUIRE(find(kMpeMode).max == 1.0f);
  });
  return failures == 0 ? 0 : 1;
}