// SPDX-License-Identifier: AGPL-3.0-only
// Host state serialization (FR-011, FR-012; contracts/state-serialization.md).
// Stream: "PHDSTATE" magic | formatVersion | headerSize | bodyVersion |
//         bodyBytes | body | digest(16, SHA-256(body) truncated).
#pragma once
#include <string>

#include "pluginterfaces/base/ibstream.h"

namespace polyhedra::plugin {

// Encode the complete instance state (sonic body via StateCodec).
std::string encodeHostState(const std::string& body);

// Decode + validate; returns false (and keeps current state) on corruption.
bool decodeHostState(const std::string& bytes, std::string& bodyOut, std::string& error);

// IBStream helpers for getState/setState.
bool readStream(Steinberg::IBStream* stream, std::string& bytes);
bool writeStream(Steinberg::IBStream* stream, const std::string& bytes);

}  // namespace polyhedra::plugin