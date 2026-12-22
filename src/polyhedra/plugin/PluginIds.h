// SPDX-License-Identifier: AGPL-3.0-only
// Factory ids (FR-001): "Polyhedra" published by "Malevolent Gods", VST3
// instrument category. UIDs are fixed at project setup and never change.
#pragma once
#include "pluginterfaces/base/fplatform.h"

namespace polyhedra::plugin {

inline constexpr const char* kVendor = "Malevolent Gods";
inline constexpr const char* kPluginName = "Polyhedra";
inline constexpr const char* kPluginVersion = "0.1.0";
inline constexpr int kPresetUidCount = 2;  // processor + controller

// Stable random UIDs (generated once; do not regenerate for cosmetic changes).
inline constexpr Steinberg::uint8 kProcessorUid[16] = {
    0x7c, 0x1d, 0xa2, 0x44, 0x93, 0xe8, 0x4b, 0x60,
    0xa1, 0x35, 0xc7, 0xf2, 0x0b, 0x6d, 0x58, 0xe9};
inline constexpr Steinberg::uint8 kControllerUid[16] = {
    0x2f, 0x8b, 0x51, 0xc9, 0xd4, 0x07, 0x9e, 0xa6,
    0x63, 0x1c, 0xb8, 0x40, 0xfd, 0x72, 0x15, 0x3a};

}  // namespace polyhedra::plugin