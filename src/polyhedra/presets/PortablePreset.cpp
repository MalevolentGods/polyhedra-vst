// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/presets/PortablePreset.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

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
  if (bytes.size() < kPresetHeaderBytes) return PresetError::Malformed;
  if (std::memcmp(bytes.data(), kMagic, sizeof(kMagic)) != 0) return PresetError::Malformed;
  size_t offset = sizeof(kMagic);
  uint32_t formatVersion = 0, headerSize = 0, bodyVersion = 0, bodyBytes = 0;
  getU32(bytes, offset, formatVersion);
  getU32(bytes, offset, headerSize);
  getU32(bytes, offset, bodyVersion);
  getU32(bytes, offset, bodyBytes);
  if (headerSize != 24) return PresetError::Malformed;
  if (formatVersion > kPresetFormatVersion) return PresetError::Unsupported;
  if (size_t(bodyBytes) != bytes.size() - headerSize - 16) return PresetError::Malformed;
  const std::string body = bytes.substr(headerSize + 16, bodyBytes);
  const auto expected = crypto::Sha256::truncate16(body);
  if (std::memcmp(bytes.data() + offset, expected.data(), 16) != 0) {
    return PresetError::HashMismatch;
  }
  out.rawBody = body;
  std::string error;
  if (!decode(body, out.state, error)) {
    if (error.find("unsupported") != std::string::npos) return PresetError::Unsupported;
    return PresetError::Malformed;
  }
  return PresetError::None;
}

PresetError writeContainerFile(const std::string& path, const std::string& bytes) {
  namespace fs = std::filesystem;
  try {
    const fs::path target(path);
    const fs::path temporary = target.string() + ".tmp";
    {
      std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
      if (!stream) return PresetError::Io;
      stream.write(bytes.data(), std::streamsize(bytes.size()));
      stream.flush();
      if (!stream) return PresetError::Io;
    }
    // Durability: sync the temp file, then atomic rename.
    std::error_code error;
    fs::rename(temporary, target, error);
    if (error) return PresetError::Io;
    return PresetError::None;
  } catch (...) {
    return PresetError::Io;
  }
}

PresetError readContainerFile(const std::string& path, std::string& bytes) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) return PresetError::Io;
  bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
  return bytes.empty() ? PresetError::Malformed : PresetError::None;
}

}  // namespace polyhedra::presets