// SPDX-License-Identifier: AGPL-3.0-only
// Portable preset container (contracts/preset-format.md).
// Layout: magic(8) | formatVersion u32 | headerSize u32=24 | bodyVersion u32 |
//         bodyBytes u32 | digest(16, SHA-256(body) truncated) | body
#pragma once
#include <string>

#include "polyhedra/presets/StateCodec.h"

namespace polyhedra::presets {

enum class PresetError {
  None,
  Malformed,
  Unsupported,
  HashMismatch,
  Io,
};

struct PortablePreset {
  PatchState state;
  std::string rawBody;  // exact body bytes as stored (verbatim re-export)
};

constexpr uint32_t kPresetFormatVersion = 1;
constexpr size_t kPresetHeaderBytes = 24;  // structural header before the 16-byte digest

// Encode a full container from a PatchState (deterministic bytes).
std::string encodeContainer(const PatchState& state);

// Validate + decode a container. Never throws; on failure `error` reports the
// ladder stage (Malformed / Unsupported / HashMismatch) per FR-012.
PresetError decodeContainer(const std::string& bytes, PortablePreset& out);

// Durable atomic write: temp file -> fsync -> rename. Returns Io on failure.
PresetError writeContainerFile(const std::string& path, const std::string& bytes,
                               bool replace = true);

// Read a container file.
PresetError readContainerFile(const std::string& path, std::string& bytes);

}  // namespace polyhedra::presets
