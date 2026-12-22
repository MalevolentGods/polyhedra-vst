// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/core/Meter.h"

// Header-only; translation unit kept for ABI clarity in the static library.
namespace polyhedra::core {
static_assert(std::is_trivially_copyable_v<MeterSnapshot>,
              "MeterSnapshot must stay POD for lock-free publication");
}  // namespace polyhedra::core