// SPDX-License-Identifier: AGPL-3.0-only
// T034: banks — factory read-only, user CRUD, export/import (data-model.md).
#include "TestHarness.h"
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <random>
#include "polyhedra/presets/PortablePreset.h"
#include "polyhedra/presets/PresetBank.h"
#include "polyhedra/platform/Paths.h"
using namespace polyhedra::presets;
namespace fs = std::filesystem;
int main() {
  int failures = 0;
  // Only clean up a directory created by this process, never a resolved user path.
  const auto home = fs::temp_directory_path() /
                    ("polyhedra-test-" + std::to_string(std::random_device{}()));
  if (!fs::create_directory(home)) return 1;
#if defined(_WIN32)
  if (_putenv_s("APPDATA", home.string().c_str()) != 0) return 1;
#else
  if (setenv("HOME", home.c_str(), 1) != 0) return 1;
#endif
  const fs::path userDir(polyhedra::platform::userPresetDirectory());
  if (fs::relative(userDir, home).begin()->string() == "..") return 1;

  failures += polyhedra::test::run("factory sorting preserves each patch", [] {
    PresetBank bank;
    for (const auto& entry : bank.entries()) {
      PatchState state;
      REQUIRE(bank.load(entry.name, entry.origin, state));
      REQUIRE(state.name == entry.name);
      REQUIRE(state.category == entry.category);
    }
  });
  failures += polyhedra::test::run("a preset name is a single safe filename", [&] {
    PresetBank bank;
    std::string error, name;
    PatchState patch;
    patch.name = "../outside";
    const auto source = (home / "input.phdpreset").string();
    REQUIRE(writeContainerFile(source, encodeContainer(patch)) == PresetError::None);
    REQUIRE(!bank.importPreset(source, name, error));
    REQUIRE(!bank.saveUser("..\\outside", patch, error));
    REQUIRE(!bank.saveUser(std::string("a\0b", 3), patch, error));
    REQUIRE(!fs::exists(userDir.parent_path() / "outside.phdpreset"));
  });
  failures += polyhedra::test::run("rename cannot delete or replace another patch", [] {
    PresetBank bank;
    std::string error;
    PatchState patch;
    REQUIRE(bank.saveUser("First", patch, error));
    REQUIRE(bank.saveUser("Second", patch, error));
    REQUIRE(bank.renameUser("First", "First", error));
    REQUIRE(bank.load("First", PresetOrigin::User, patch));
    REQUIRE(!bank.renameUser("First", "Second", error));
    REQUIRE(bank.load("First", PresetOrigin::User, patch));
  });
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
  failures += polyhedra::test::run("saving leaves unrelated temp files untouched", [&] {
    const auto output = (home / "target.phdpreset").string();
    const auto other = output + ".tmp";
    REQUIRE(writeContainerFile(other, "unrelated") == PresetError::None);
    REQUIRE(writeContainerFile(output, "new") == PresetError::None);
    std::string bytes;
    REQUIRE(readContainerFile(other, bytes) == PresetError::None);
    REQUIRE(bytes == "unrelated");
  });
  failures += polyhedra::test::run("import collisions preserve the original bytes", [&] {
    PresetBank bank;
    PatchState patch;
    patch.name = "First";
    auto bytes = encodeContainer(patch);
    const auto source = (home / "incoming.phdpreset").string();
    const auto output = (home / "again.phdpreset").string();
    REQUIRE(writeContainerFile(source, bytes) == PresetError::None);
    std::string name, error, exported;
    REQUIRE(bank.importPreset(source, name, error));
    REQUIRE(name == "First (2)");
    REQUIRE(bank.exportPreset(name, output, error));
    REQUIRE(readContainerFile(output, exported) == PresetError::None);
    REQUIRE(exported == bytes);
  });
  fs::remove_all(home);
  return failures == 0 ? 0 : 1;
}
