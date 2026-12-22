// SPDX-License-Identifier: AGPL-3.0-only
// PatchState codec (contracts/state-serialization.md body; data-model.md
// PatchState). One serializer serves host state and portable preset bodies.
#pragma once
#include <cstdint>
#include <string>

#include "polyhedra/core/EngineParams.h"

namespace polyhedra::presets {

inline constexpr uint32_t kPatchSchemaVersion = 1;

struct PatchState {
  uint32_t schemaVersion{kPatchSchemaVersion};
  float values[polyhedra::core::kParameterCount]{};
  std::string name;      // preset metadata (empty for anonymous host state)
  std::string category;  // bowed|blown|struck|resonant|space
  std::string author;
  std::string notes;
};

// Encode the PatchState body (little-endian, deterministic bytes).
std::string encode(const PatchState& state);

// Decode a body; returns false and fills `error` on structure violations.
bool decode(const std::string& bytes, PatchState& out, std::string& error);

}  // namespace polyhedra::presets