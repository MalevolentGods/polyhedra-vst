// SPDX-License-Identifier: AGPL-3.0-only
// Preset banks (data-model.md PresetBank): read-only factory resources +
// per-user library with CRUD and portable import/export (FR-008..FR-010).
#pragma once
#include <string>
#include <vector>

#include "polyhedra/presets/StateCodec.h"

namespace polyhedra::presets {

enum class PresetOrigin { Factory, User };

struct PresetEntry {
  std::string name;
  PresetOrigin origin{PresetOrigin::Factory};
  std::string category;
  std::string author;
  std::string notes;
};

class PresetBank {
 public:
  PresetBank();  // loads the factory bank from bundled resources

  const std::vector<PresetEntry>& entries() const { return entries_; }

  // Load by name+origin; false if unknown.
  bool load(const std::string& name, PresetOrigin origin, PatchState& out) const;

  bool saveUser(const std::string& name, const PatchState& state, std::string& error);
  bool deleteUser(const std::string& name, std::string& error);
  bool renameUser(const std::string& oldName, const std::string& newName, std::string& error);

  bool exportPreset(const std::string& name, const std::string& filePath, std::string& error) const;
  // Import with collision auto-suffix ("Name (2)"); always lands in the user
  // bank (contracts/preset-format.md name collisions).
  bool importPreset(const std::string& filePath, std::string& importedName, std::string& error);

  static bool factoryNameExists(const std::string& name);

 private:
  void refreshUserBank();
  std::string userPath(const std::string& name) const;

  std::vector<PresetEntry> entries_;
  std::vector<PatchState> factoryStates_;
};

}  // namespace polyhedra::presets