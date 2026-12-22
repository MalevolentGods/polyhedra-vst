// SPDX-License-Identifier: AGPL-3.0-only
// Per-user directories (data-model.md PresetBank; src/platform isolation).
#pragma once
#include <string>

namespace polyhedra::platform {

// User preset library directory; created on demand.
std::string userPresetDirectory();

// App root for per-user data (".../Malevolent Gods/Polyhedra").
std::string applicationDataDirectory();

}  // namespace polyhedra::platform