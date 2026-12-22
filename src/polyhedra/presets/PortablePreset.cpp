// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/presets/PortablePreset.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

#include "polyhedra/presets/Sha256.h"

namespace polyhedra::presets {
namespace {

constexpr char kMagic[8] = {'P', 'H', 'D', 'P', 'S', 'E', 'T', '\0'};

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

}  // namespace

std::string encodeContainer(const PatchState& state) {
  std::string body = encode(state);
  std::string out;
  out.reserve(kPresetHeaderBytes + body.size());
  out.append(kMagic, sizeof(kMagic));
  putU32(out, kPresetFormatVersion);
  putU32(out, uint32_t(kPresetHeaderBytes));
  putU32(out, state.schemaVersion);
  putU32(out, uint32_t(body.size()));
  const auto digest = crypto::Sha256::truncate16(body);
  out.append(reinterpret_cast<const char*>(digest.data()), digest.size());
  out.append(body);
  return out;
}

PresetError decodeContainer(const std::string& bytes, PortablePreset& out) {
  if (bytes.size() < kPresetHeaderBytes + 16) return PresetError::Malformed;
  if (std::memcmp(bytes.data(), kMagic, sizeof(kMagic)) != 0) return PresetError::Malformed;
  size_t offset = sizeof(kMagic);
  uint32_t formatVersion = 0, headerSize = 0, bodyVersion = 0, bodyBytes = 0;
  getU32(bytes, offset, formatVersion);
  getU32(bytes, offset, headerSize);
  getU32(bytes, offset, bodyVersion);
  getU32(bytes, offset, bodyBytes);
  if (headerSize != kPresetHeaderBytes || !formatVersion || !bodyVersion) return PresetError::Malformed;
  if (formatVersion > kPresetFormatVersion || bodyVersion > kPatchSchemaVersion) return PresetError::Unsupported;
  if (size_t(bodyBytes) != bytes.size() - headerSize - 16) return PresetError::Malformed;
  const std::string body = bytes.substr(headerSize + 16, bodyBytes);
  const auto expected = crypto::Sha256::truncate16(body);
  if (std::memcmp(bytes.data() + offset, expected.data(), 16) != 0) {
    return PresetError::HashMismatch;
  }
  PatchState patch;
  std::string error;
  if (!decode(body, patch, error)) {
    if (error.find("unsupported") != std::string::npos) return PresetError::Unsupported;
    return PresetError::Malformed;
  }
  if (patch.schemaVersion != bodyVersion) return PresetError::Malformed;
  out.state = std::move(patch);
  out.rawBody = body;
  return PresetError::None;
}

PresetError writeContainerFile(const std::string& path, const std::string& bytes, bool replace) {
  namespace fs = std::filesystem;
  try {
    const fs::path target(path);
    auto temporary = target;
    temporary += "." + std::to_string(std::random_device{}()) + ".tmp";
    // Exclusive creation avoids trampling an unrelated file or a concurrent save.
#if defined(_WIN32)
    auto* file = _wfopen(temporary.c_str(), L"wbx");
#else
    auto* file = std::fopen(temporary.c_str(), "wbx");
#endif
    if (!file) return PresetError::Io;
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size() &&
              std::fflush(file) == 0;
#if defined(_WIN32)
    if (ok) ok = _commit(_fileno(file)) == 0;
#else
    if (ok) ok = fsync(fileno(file)) == 0;
#endif
    if (std::fclose(file) != 0) ok = false;
    std::error_code error;
    if (ok) {
      if (replace) fs::rename(temporary, target, error);
      else fs::create_hard_link(temporary, target, error);
      ok = !error;
    }
    if (!replace || !ok) fs::remove(temporary, error);
    return ok ? PresetError::None : PresetError::Io;
  } catch (...) {
    return PresetError::Io;
  }
}

PresetError readContainerFile(const std::string& path, std::string& bytes) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  if (!stream) return PresetError::Io;
  const auto length = stream.tellg();
  if (length <= 0 || length > 1024 * 1024) return PresetError::Malformed;
  bytes.resize(size_t(length));
  stream.seekg(0);
  return stream.read(bytes.data(), length) ? PresetError::None : PresetError::Io;
}

}  // namespace polyhedra::presets
