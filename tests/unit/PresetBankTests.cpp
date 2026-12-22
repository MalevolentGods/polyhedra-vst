// SPDX-License-Identifier: AGPL-3.0-only
// T034: banks — factory read-only, user CRUD, export/import (data-model.md).
#include "TestHarness.h"
#include <filesystem>
#include "polyhedra/presets/PresetBank.h"
#include "polyhedra/platform/Paths.h"
using namespace polyhedra::presets;
namespace fs = std::filesystem;
int main() {
  int failures = 0;
  // Isolated user directory for the test run.
  setenv("POLYHEDRA_TEST_HOME", "1", 1);
  const fs::path userDir = fs::path(polyhedra::platform::userPresetDirectory());
  fs::remove_all(userDir);
  fs::create_directories(userDir);

    failures += polyhedra::test::run("factory bank loads and is read-only", [] {
    PresetBank bank;
    REQUIRE(!bank.entries().empty());
    for (const auto& entry : bank.entries()) {
      if (entry.origin == PresetOrigin::Factory) {
        PatchState state;
        REQUIRE(bank.load(entry.name, PresetOrigin::Factory, state));
        std::string error;
        // Factory entries cannot be deleted through the user API.
        REQUIRE(!bank.deleteUser(entry.name, error));
        break;
      }
    }
  });
  failures += polyhedra::test::run("user preset save/recall/delete lifecycle", [] {
    PresetBank bank;
    PatchState state;
    for (int i = 0; i < polyhedra::core::kParameterCount; ++i) state.values[i] = 0.6f;
    state.category = "bowed";
    std::string error;
    REQUIRE(bank.saveUser("Journey Test", state, error));
    PatchState loaded;
    REQUIRE(bank.load("Journey Test", PresetOrigin::User, loaded));
    REQUIRE(std::abs(loaded.values[0] - 0.6f) < 1e-6f);
    REQUIRE(bank.deleteUser("Journey Test", error));
    REQUIRE(!bank.load("Journey Test", PresetOrigin::User, loaded));
  });
  failures += polyhedra::test::run("export/import round-trips losslessly", [] {
    PresetBank bank;
    PatchState state;
    for (int i = 0; i < polyhedra::core::kParameterCount; ++i) state.values[i] = 0.2f + 0.005f * i;
    std::string error;
    REQUIRE(bank.saveUser("Export Test", state, error));
    const std::string path = (fs::path(polyhedra::platform::userPresetDirectory()) / "export-test.phdpreset").string();
    REQUIRE(bank.exportPreset("Export Test", path, error));
    std::string imported;
    REQUIRE(bank.importPreset(path, imported, error));
    // Import with the same name collides → auto-suffix "Export Test (2)".
    REQUIRE(imported == "Export Test (2)");
    PatchState round;
    REQUIRE(bank.load(imported, PresetOrigin::User, round));
    REQUIRE(std::memcmp(round.values, state.values, sizeof(state.values)) == 0);
    bank.deleteUser("Export Test", error);
    bank.deleteUser(imported, error);
  });
  return failures == 0 ? 0 : 1;
}
