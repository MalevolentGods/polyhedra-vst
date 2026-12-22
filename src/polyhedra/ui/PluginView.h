// SPDX-License-Identifier: AGPL-3.0-only
// Editor bridge declarations shared by the platform view implementations.
#pragma once
#include <memory>

#include "polyhedra/plugin/PluginSession.h"

namespace Steinberg { class IPlugView; namespace Vst { class IEditController; } }
namespace polyhedra::plugin { class Vst3Controller; }

namespace polyhedra::ui {

// The editor reads parameters/metering/bank from the session and sends
// gestures back through the controller (FR-019 bidirectional).
Steinberg::IPlugView* makePluginView(std::shared_ptr<plugin::PluginSession> session,
                          Steinberg::Vst::IEditController* controller);

}  // namespace polyhedra::ui