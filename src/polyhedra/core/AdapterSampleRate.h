// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>

namespace polyhedra::core {

inline constexpr double kReferenceRate = 32000.0;
inline constexpr int kEngineBlockSize = 16;

// A causal polyphase interpolator. The engine supplies whole firmware ticks,
// even when the host splits a block into single-sample automation segments.
class StereoOutput {
 public:
  StereoOutput();
  void setRate(double rate);
  void reset();
  int latencySamples() const;
  bool needsBlock() const { return index_ == kEngineBlockSize; }
  void push(const float* left, const float* right);
  void read(float* out);

 private:
  static constexpr int kTaps = 64;
  static constexpr int kPhases = 256;
  using Kernel = std::array<float, kTaps>;
  using Bank = std::array<Kernel, kPhases + 1>;
  static Bank makeBank();
  const Bank& bank_;
  float history_[2][kTaps + kEngineBlockSize]{};
  int index_{kEngineBlockSize};
  double phase_{};
  double rate_{kReferenceRate};
};

}  // namespace polyhedra::core
