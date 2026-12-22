// SPDX-License-Identifier: AGPL-3.0-only
// T022: registry id -> pristine Patch/PerformanceState mapping.
#include "TestHarness.h"
#include <cmath>
#include "polyhedra/core/Engine.h"
using namespace polyhedra::core;
int main() {
  int failures = 0;
  failures += polyhedra::test::run("resonator model steps 0..2", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kResonatorModel, 0.4f);
    REQUIRE(engine.parameter(kResonatorModel) == 0.0f);
    engine.setParameter(kResonatorModel, 1.6f);
    REQUIRE(engine.parameter(kResonatorModel) == 2.0f);
  });
  failures += polyhedra::test::run("coarse transposition quantizes to integers", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kCoarseTransposition, 3.7f);
    REQUIRE(engine.parameter(kCoarseTransposition) == 4.0f);
    engine.setParameter(kCoarseTransposition, -24.0f);
    REQUIRE(engine.parameter(kCoarseTransposition) == -24.0f);
  });
  failures += polyhedra::test::run("space spans 0..2", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kSpace, 1.5f);
    REQUIRE(engine.parameter(kSpace) == 1.5f);
    engine.setParameter(kSpace, 2.5f);
    REQUIRE(engine.parameter(kSpace) == 2.0f);
  });
  failures += polyhedra::test::run("modulation speed/strength ingest", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kModulationSpeed, 0.25f);
    REQUIRE(engine.parameter(kModulationSpeed) == 0.25f);
    engine.setParameter(kModulationStrength, 1.0f);
    REQUIRE(engine.parameter(kModulationStrength) == 1.0f);
  });
  failures += polyhedra::test::run("signature and reverb fields ingest", [] {
    Engine engine(EngineConfig{});
    engine.setParameter(kSignature, 0.9f);
    REQUIRE(engine.parameter(kSignature) == 0.9f);
    engine.setParameter(kReverbDiffusion, 0.3f);
    REQUIRE(engine.parameter(kReverbDiffusion) == 0.3f);
    engine.setParameter(kReverbLowPass, 0.8f);
    REQUIRE(engine.parameter(kReverbLowPass) == 0.8f);
  });
  return failures == 0 ? 0 : 1;
}
