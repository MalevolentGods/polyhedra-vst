// SPDX-License-Identifier: AGPL-3.0-only
// Lock-free metering mailbox (research R10; data-model.md MeterSnapshot).
// The audio thread is the only writer (wait-free publish); editor/test readers
// copy the latest published snapshot without locks.
#pragma once
#include <atomic>
#include <cstdint>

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
    // A slow reader may span arbitrarily many publications. Keep the fields
    // atomic and use an odd sequence number while a snapshot is incomplete.
    ++sequence_;
    master_ = snapshot.masterLevel;
    exciter_ = snapshot.exciterLevel;
    resonator_ = snapshot.resonatorLevel;
    unsigned flags = snapshot.error ? 1u : 0u;
    for (int i = 0; i < kMaxVoices; ++i)
      if (snapshot.voiceActive[i]) flags |= 2u << i;
    flags_ = flags;
    ++sequence_;
  }

  MeterSnapshot latest() const {
    MeterSnapshot snapshot;
    for (;;) {
      const unsigned before = sequence_.load();
      if (before & 1u) continue;
      snapshot.masterLevel = master_;
      snapshot.exciterLevel = exciter_;
      snapshot.resonatorLevel = resonator_;
      const unsigned flags = flags_;
      if (sequence_.load() != before) continue;
      snapshot.error = (flags & 1u) != 0;
      for (int i = 0; i < kMaxVoices; ++i)
        snapshot.voiceActive[i] = (flags & (2u << i)) != 0;
      return snapshot;
    }
  }

 private:
  static_assert(std::atomic<float>::is_always_lock_free &&
                std::atomic<unsigned>::is_always_lock_free);
  std::atomic<unsigned> sequence_{0}, flags_{0};
  std::atomic<float> master_{0}, exciter_{0}, resonator_{0};
};

}  // namespace polyhedra::core
