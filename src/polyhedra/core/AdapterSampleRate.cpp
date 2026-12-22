// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/core/AdapterSampleRate.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

namespace polyhedra::core {

StereoOutput::Bank StereoOutput::makeBank() {
  Bank bank{};
  constexpr double pi = std::numbers::pi;
  constexpr double cutoff = 0.92;  // transition band below the 16 kHz image
  for (int p = 0; p <= kPhases; ++p) {
    double sum = 0;
    for (int i = 0; i < kTaps; ++i) {
      const double t = i + 1 - kTaps / 2 - double(p) / kPhases;
      const double sinc = t == 0 ? cutoff : std::sin(pi * cutoff * t) / (pi * t);
      const double x = 2 * pi * t / kTaps;
      const double blackman = 0.42 + 0.5 * std::cos(x) + 0.08 * std::cos(2 * x);
      bank[p][i] = float(sinc * blackman);
      sum += bank[p][i];
    }
    for (float& tap : bank[p]) tap = float(tap / sum);
  }
  return bank;
}

// Construct and share the table at engine creation, outside process().
StereoOutput::StereoOutput() : bank_([]() -> const Bank& {
  static const Bank bank = makeBank();
  return bank;
}()) {}

void StereoOutput::setRate(double rate) {
  phase_ *= rate / rate_;
  rate_ = rate;
}

void StereoOutput::reset() {
  std::memset(history_, 0, sizeof(history_));
  phase_ = 0;
  index_ = kEngineBlockSize;
}

int StereoOutput::latencySamples() const {
  return rate_ == kReferenceRate ? 0 : int(std::lround(kTaps * 0.5 * rate_ / kReferenceRate));
}

void StereoOutput::push(const float* left, const float* right) {
  for (int ch = 0; ch < 2; ++ch) {
    auto* h = history_[ch];
    std::memmove(h, h + kEngineBlockSize, kTaps * sizeof(float));
    std::copy_n(ch ? right : left, kEngineBlockSize, h + kTaps);
  }
  index_ = 0;
}

void StereoOutput::read(float* out) {
  if (rate_ == kReferenceRate) {
    out[0] = history_[0][kTaps + index_];
    out[1] = history_[1][kTaps + index_++];
    return;
  }
  const double phase = phase_ * kPhases / rate_;
  const int p = std::min(int(phase), kPhases - 1);
  const float fraction = float(phase - p);
  const auto& a = bank_[p];
  const auto& b = bank_[p + 1];
  const float* l = history_[0] + index_ + 1;
  const float* r = history_[1] + index_ + 1;
  float left = 0, right = 0;
  for (int i = 0; i < kTaps; ++i) {
    const float tap = a[i] + fraction * (b[i] - a[i]);
    left += tap * l[i];
    right += tap * r[i];
  }
  out[0] = left;
  out[1] = right;
  // Count in rate units so rational rates never creep across a tick.
  phase_ += kReferenceRate;
  if (phase_ >= rate_) {
    phase_ -= rate_;
    ++index_;
  }
}

}  // namespace polyhedra::core
