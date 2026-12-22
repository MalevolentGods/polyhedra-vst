// SPDX-License-Identifier: AGPL-3.0-only
// T009: lock-free meter mailbox (data-model.md MeterSnapshot).
#include "TestHarness.h"
#include "polyhedra/core/Meter.h"

#include <thread>

using namespace polyhedra::core;

int main() {
  int failures = 0;
  failures += polyhedra::test::run("latest() returns the published snapshot", [] {
    Meter meter;
    MeterSnapshot snapshot;
    snapshot.masterLevel = 0.5f;
    snapshot.exciterLevel = 0.25f;
    snapshot.resonatorLevel = 0.75f;
    snapshot.voiceActive[0] = true;
    snapshot.voiceActive[3] = true;
    snapshot.error = true;
    meter.publish(snapshot);
    const MeterSnapshot read = meter.latest();
    REQUIRE(read.masterLevel == 0.5f);
    REQUIRE(read.exciterLevel == 0.25f);
    REQUIRE(read.resonatorLevel == 0.75f);
    REQUIRE(read.voiceActive[0] == true);
    REQUIRE(read.voiceActive[1] == false);
    REQUIRE(read.voiceActive[3] == true);
    REQUIRE(read.error == true);
  });
  failures += polyhedra::test::run("rapid publication never tears a copy", [] {
    Meter meter;
    std::thread writer([&meter] {
      for (int i = 0; i < 20000; ++i) {
        MeterSnapshot snapshot;
        snapshot.masterLevel = i % 2 == 0 ? 1.0f : 0.0f;
        snapshot.exciterLevel = snapshot.masterLevel;
        snapshot.resonatorLevel = snapshot.masterLevel;
        meter.publish(snapshot);
      }
    });
    for (int i = 0; i < 20000; ++i) {
      const MeterSnapshot read = meter.latest();
      REQUIRE(read.masterLevel == read.exciterLevel);
      REQUIRE(read.exciterLevel == read.resonatorLevel);
    }
    writer.join();
  });
  return failures == 0 ? 0 : 1;
}