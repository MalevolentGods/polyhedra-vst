// SPDX-License-Identifier: AGPL-3.0-only
// T033: portable preset container (contracts/preset-format.md).
#include "TestHarness.h"
#include <cstring>
#include <limits>
#include "polyhedra/presets/PortablePreset.h"
using namespace polyhedra::presets;
namespace {
PatchState sample() {
  PatchState state;
  for (int i = 0; i < polyhedra::core::kParameterCount; ++i) state.values[i] = 0.4f + 0.01f * i;
  state.name = "Test Tone"; state.category = "bowed"; state.author = "MG"; state.notes = "n";
  return state;
}
}
int main() {
  int failures = 0;
  failures += polyhedra::test::run("container round-trips losslessly", [] {
    const std::string bytes = encodeContainer(sample());
    PortablePreset out;
    REQUIRE(decodeContainer(bytes, out) == PresetError::None);
    REQUIRE(out.state.name == "Test Tone");
    REQUIRE(std::memcmp(out.state.values, sample().values, sizeof(out.state.values)) == 0);
    // Byte-identical re-export:
    REQUIRE(encodeContainer(out.state) == bytes);
  });
  failures += polyhedra::test::run("magic/version/digest validation ladder", [] {
    std::string bytes = encodeContainer(sample());
    bytes[0] = 'X';
    PortablePreset sink;
    REQUIRE(decodeContainer(bytes, sink) == PresetError::Malformed);
    bytes = encodeContainer(sample());
    bytes[8] ^= 0xff;  // formatVersion corrupt → nonzero garbage → Unsupported
    PortablePreset sink4;
    const PresetError versionError = decodeContainer(bytes, sink4);
    REQUIRE(versionError == PresetError::Unsupported || versionError == PresetError::Malformed);
    bytes = encodeContainer(sample());
    bytes.back() ^= 0x5a;
    PortablePreset sink2;
    REQUIRE(decodeContainer(bytes, sink2) == PresetError::HashMismatch);
  });
  failures += polyhedra::test::run("truncated file is Malformed", [] {
    std::string bytes = encodeContainer(sample());
    PortablePreset sink3;
    REQUIRE(decodeContainer(bytes.substr(0, 20), sink3) == PresetError::Malformed);
  });
  failures += polyhedra::test::run("invalid body version and truncated digest are rejected", [] {
    auto bytes = encodeContainer(sample());
    PortablePreset out;
    bytes[16] = 2;
    REQUIRE(decodeContainer(bytes, out) == PresetError::Unsupported);
    bytes.resize(32);
    REQUIRE(decodeContainer(bytes, out) == PresetError::Malformed);
  });
  return failures == 0 ? 0 : 1;
}
