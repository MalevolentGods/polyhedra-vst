// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/plugin/PluginState.h"

#include <cstring>

#include "polyhedra/presets/Sha256.h"

namespace polyhedra::plugin {
namespace {

constexpr char kMagic[8] = {'P', 'H', 'D', 'S', 'T', 'A', 'T', 'E'};
constexpr uint32_t kStateFormatVersion = 1;
constexpr uint32_t kStateHeaderSize = 24;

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

std::string encodeHostState(const std::string& body) {
  std::string out;
  out.reserve(kStateHeaderSize + body.size() + 16);
  out.append(kMagic, sizeof(kMagic));
  putU32(out, kStateFormatVersion);
  putU32(out, kStateHeaderSize);
  putU32(out, kStateFormatVersion);  // bodyVersion tracks format for now
  putU32(out, uint32_t(body.size()));
  out.append(body);
  const auto digest = polyhedra::crypto::Sha256::truncate16(body);
  out.append(reinterpret_cast<const char*>(digest.data()), digest.size());
  return out;
}

bool decodeHostState(const std::string& bytes, std::string& bodyOut, std::string& error) {
  if (bytes.size() < kStateHeaderSize + 16 || std::memcmp(bytes.data(), kMagic, sizeof(kMagic)) != 0) {
    error = "state header invalid";
    return false;
  }
  size_t offset = sizeof(kMagic);
  uint32_t formatVersion = 0, headerSize = 0, bodyVersion = 0, bodyBytes = 0;
  getU32(bytes, offset, formatVersion);
  getU32(bytes, offset, headerSize);
  getU32(bytes, offset, bodyVersion);
  getU32(bytes, offset, bodyBytes);
  if (headerSize != kStateHeaderSize || formatVersion != kStateFormatVersion ||
      bodyVersion != kStateFormatVersion) {
    error = "state version unsupported";
    return false;
  }
  if (size_t(bodyBytes) != bytes.size() - kStateHeaderSize - 16) {
    error = "state size inconsistent";
    return false;
  }
  const auto body = bytes.substr(kStateHeaderSize, bodyBytes);
  const auto expected = polyhedra::crypto::Sha256::truncate16(body);
  if (std::memcmp(bytes.data() + kStateHeaderSize + bodyBytes, expected.data(), 16) != 0) {
    error = "state digest mismatch";
    return false;
  }
  bodyOut = body;
  return true;
}

bool readStream(Steinberg::IBStream* stream, std::string& bytes) {
  if (!stream) return false;
  // Seek-end can report backing buffer capacity (SDK BufferStream). Read only
  // the framed state, never allocate based on the backing stream size.
  stream->seek(0, Steinberg::IBStream::kIBSeekSet, nullptr);
  auto readExact = [&](char* data, Steinberg::int32 size) {
    Steinberg::int32 count = 0;
    return stream->read(data, size, &count) == Steinberg::kResultTrue && count == size;
  };
  std::string frame(kStateHeaderSize, '\0');
  if (!readExact(frame.data(), kStateHeaderSize) ||
      std::memcmp(frame.data(), kMagic, sizeof(kMagic)) != 0) return false;
  size_t offset = kStateHeaderSize - 4;
  uint32_t bodyBytes{};
  if (!getU32(frame, offset, bodyBytes) || bodyBytes > 1024 * 1024) return false;
  frame.resize(kStateHeaderSize + bodyBytes + 16);
  if (!readExact(frame.data() + kStateHeaderSize, Steinberg::int32(bodyBytes + 16))) return false;
  bytes.swap(frame);
  return true;
}

bool writeStream(Steinberg::IBStream* stream, const std::string& bytes) {
  if (!stream || bytes.size() > INT32_MAX) return false;
  Steinberg::int32 written{};
  const auto size = Steinberg::int32(bytes.size());
  return stream->write(const_cast<char*>(bytes.data()), size, &written) == Steinberg::kResultTrue &&
         written == size;
}

}  // namespace polyhedra::plugin
