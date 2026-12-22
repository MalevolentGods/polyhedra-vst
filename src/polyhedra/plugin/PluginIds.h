// SPDX-License-Identifier: AGPL-3.0-only
// Factory ids (FR-001): "Polyhedra" published by "Malevolent Gods", VST3
// instrument category. UIDs are fixed at project setup and never change.
#pragma once
#include "pluginterfaces/base/funknown.h"

namespace polyhedra::plugin {

inline constexpr const char* kVendor = "Malevolent Gods";
inline constexpr const char* kPluginName = "Polyhedra";
inline constexpr const char* kPluginVersion = POLYHEDRA_PLUGIN_VERSION;
inline constexpr int kPresetUidCount = 2;  // processor + controller

// Same four packed words as the original factory, in SDK platform byte order.
inline DECLARE_UID(processorClass, 0x44a21d7c, 0x604be893, 0xf2c735a1, 0xe9586d0b)
inline DECLARE_UID(controllerClass, 0xc9518b2f, 0xa69e07d4, 0x40b81c63, 0x3a1572fd)

}  // namespace polyhedra::plugin
