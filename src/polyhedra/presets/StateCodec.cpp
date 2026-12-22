// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/presets/StateCodec.h"

#include <cmath>
#include <cstring>
#include <utility>

namespace polyhedra::presets {
namespace {

void putU32(std::string& out, uint32_t value) {
  out.push_back(char(value & 0xffu));
  out.push_back(char((value >> 8) & 0xffu));
  out.push_back(char((value >> 16) & 0xffu));
  out.push_back(char((value >> 24) & 0xffu));
}

bool getU32(const std::string& bytes, size_t& offset, uint32_t& value) {
  if (offset + 4 > bytes.size()) return false;
  const auto byte = [&bytes, &offset](size_t shift) {
    return uint32_t(uint8_t(bytes[offset + shift]));
  };
  value = byte(0) | (byte(1) << 8) | (byte(2) << 16) | (byte(3) << 24);
  offset += 4;
  return true;
}

void putF32(std::string& out, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  putU32(out, bits);
}

bool getF32(const std::string& bytes, size_t& offset, float& value) {
  uint32_t bits = 0;
  if (!getU32(bytes, offset, bits)) return false;
  std::memcpy(&value, &bits, 4);
  return true;
}

void putString(std::string& out, const std::string& text) {
  putU32(out, uint32_t(text.size()));
  out.append(text);
}

bool getString(const std::string& bytes, size_t& offset, std::string& value) {
  uint32_t length = 0;
  if (!getU32(bytes, offset, length)) return false;
  if (offset + length > bytes.size()) return false;
  value.assign(bytes, offset, length);
  offset += length;
  return true;
}

}  // namespace

std::string encode(const PatchState& state) {
  std::string out;
  out.reserve(4 + 4 + 4 * polyhedra::core::kParameterCount + 128);
  putU32(out, state.schemaVersion);
  putU32(out, uint32_t(polyhedra::core::kParameterCount));
  for (int i = 0; i < polyhedra::core::kParameterCount; ++i) {
    putF32(out, state.values[i]);
  }
  putString(out, state.name);
  putString(out, state.category);
  putString(out, state.author);
  putString(out, state.notes);
  putU32(out, 0);  // uiBlock size (no UI state inside the sonic body)
  return out;
}

bool decode(const std::string& bytes, PatchState& out, std::string& error) {
  size_t offset = 0;
  uint32_t version = 0;
  uint32_t count = 0;
  if (!getU32(bytes, offset, version) || !getU32(bytes, offset, count)) {
    error = "truncated header";
    return false;
  }
  if (version == 0 || version > kPatchSchemaVersion) {
    error = "unsupported patch schema version";
    return false;
  }
  // v0.1/v0.2 bodies predate Fine Tune and Pitch FM. Both default to zero.
  if (count != 38 && count != uint32_t(polyhedra::core::kParameterCount)) {
    error = "unexpected parameter count";
    return false;
  }
  PatchState patch;
  patch.schemaVersion = version;
  for (uint32_t i = 0; i < count; ++i) {
    if (!getF32(bytes, offset, patch.values[i])) {
      error = "truncated parameter block";
      return false;
    }
    if (!std::isfinite(patch.values[i])) {
      error = "invalid parameter value";
      return false;
    }
  }
  if (!getString(bytes, offset, patch.name) || !getString(bytes, offset, patch.category) ||
      !getString(bytes, offset, patch.author) || !getString(bytes, offset, patch.notes)) {
    error = "truncated metadata block";
    return false;
  }
  uint32_t uiBlock = 0;
  if (!getU32(bytes, offset, uiBlock)) {
    error = "missing ui block size";
    return false;
  }
  out = std::move(patch);
  // Trailing ui block is best-effort; unknown extra bytes are skipped.
  return true;
}

}  // namespace polyhedra::presets
