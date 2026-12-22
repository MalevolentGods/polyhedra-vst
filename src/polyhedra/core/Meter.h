// SPDX-License-Identifier: AGPL-3.0-only
// Lock-free metering mailbox (research R10; data-model.md MeterSnapshot).
// The audio thread is the only writer (wait-free publish); editor/test readers
// copy the latest published snapshot without locks.
#pragma once
#include <atomic>
#include <cstring>

#include "polyhedra/core/EngineParams.h"

namespace polyhedra::core {

struct MeterSnapshot {
  float masterLevel{0.0f};
  float exciterLevel{0.0f};
  float resonatorLevel{0.0f};
  bool voiceActive[kMaxVoices]{false, false, false, false};
  bool error{false};
};

class Meter {
 public:
  void publish(const MeterSnapshot& snapshot) {
    const unsigned next = (published_.load(std::memory_order_relaxed) + 1u) & 1u;
    slots_[next] = snapshot;  // POD copy; writer owns this slot until flip
    published_.store(next, std::memory_order_release);
  }

  MeterSnapshot latest() const {
    const unsigned index = published_.load(std::memory_order_acquire);
    return slots_[index];  // copy out; writer never mutates the published slot
  }

 private:
  MeterSnapshot slots_[2]{};
  std::atomic<unsigned> published_{0};
};

}  // namespace polyhedra::core