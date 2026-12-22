// SPDX-License-Identifier: AGPL-3.0-only
// T032: bit-exact state round-trip + corruption handling (FR-011/FR-012).
#include "TestHarness.h"
#include <cstring>
#include "polyhedra/presets/StateCodec.h"
#include "polyhedra/plugin/PluginState.h"
using namespace polyhedra::presets;
int main() {
  int failures = 0;
  failures += polyhedra::test::run("PatchState round-trips bit-exactly", [] {
    PatchState state;
    for (int i = 0; i < polyhedra::core::kParameterCount; ++i) {
      state.values[i] = float(i) * 0.017f - 0.3f;
    }
    state.name = "Round Trip"; state.category = "bowed";
    state.author = "MG"; state.notes = "note";
    const std::string body = encode(state);
    PatchState out;
    std::string error;
    REQUIRE(decode(body, out, error));
    REQUIRE(std::memcmp(out.values, state.values, sizeof(state.values)) == 0);
    REQUIRE(out.name == state.name);
    REQUIRE(out.schemaVersion == state.schemaVersion);
  });
  failures += polyhedra::test::run("host state stream round-trips with digest", [] {
    PatchState state;
    for (int i = 0; i < polyhedra::core::kParameterCount; ++i) state.values[i] = 0.3f;
    const std::string host = polyhedra::plugin::encodeHostState(encode(state));
    std::string bodyOut, error;
    REQUIRE(polyhedra::plugin::decodeHostState(host, bodyOut, error));
    PatchState out;
    REQUIRE(decode(bodyOut, out, error));
    REQUIRE(std::memcmp(out.values, state.values, sizeof(state.values)) == 0);
  });
  failures += polyhedra::test::run("corrupted state fails gracefully to defaults", [] {
    PatchState state;
    for (int i = 0; i < polyhedra::core::kParameterCount; ++i) state.values[i] = 0.7f;
    std::string host = polyhedra::plugin::encodeHostState(encode(state));
    host[10] ^= 0xff;  // corrupt the bodyVersion
    std::string bodyOut, error;
    REQUIRE(!polyhedra::plugin::decodeHostState(host, bodyOut, error));
    REQUIRE(!error.empty());
  });
  failures += polyhedra::test::run("digest mismatch is detected", [] {
    PatchState state;
    std::string host = polyhedra::plugin::encodeHostState(encode(state));
    host.back() ^= 0x5a;
    std::string bodyOut, error;
    REQUIRE(!polyhedra::plugin::decodeHostState(host, bodyOut, error));
    REQUIRE(error.find("digest") != std::string::npos);
  });
  return failures == 0 ? 0 : 1;
}
