// SPDX-License-Identifier: AGPL-3.0-only
// Compact SHA-256 (FIPS 180-4) for preset/state digests (contracts/
// preset-format.md). Self-contained, allocation-free after construction.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <string>

namespace polyhedra::crypto {

class Sha256 {
 public:
  Sha256() = default;
  void update(const void* data, size_t length);
  void finish(uint8_t digest[32]);

  static std::array<uint8_t, 16> truncate16(const std::string& bytes) {
    Sha256 hasher;
    hasher.update(bytes.data(), bytes.size());
    uint8_t digest[32];
    hasher.finish(digest);
    std::array<uint8_t, 16> out{};
    for (size_t i = 0; i < 16; ++i) out[i] = digest[i];
    return out;
  }

 private:
  void compress(const uint8_t block[64]);
  std::array<uint32_t, 8> state_{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                                  0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                                  0x1f83d9abu, 0x5be0cd19u};
  std::array<uint8_t, 64> buffer_{};
  uint64_t bitLength_{0};
  size_t bufferLength_{0};
};

}  // namespace polyhedra::crypto