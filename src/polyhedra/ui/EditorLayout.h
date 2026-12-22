// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>

namespace polyhedra::ui {

// Anchor positions follow the 1000 x 700 drawing. Round controls use the
// smaller scale so wide, short host windows cannot stretch them into ovals.
struct EditorLayout {
  int width, height;

  int x(int position) const { return std::lround(position * width / 1000.0); }
  int y(int position) const { return std::lround(position * height / 700.0); }
  int diameter(int size) const { return std::min(x(size), y(size)); }
  int rowHeight() const { return std::max(24, y(30)); }
  float fontSize(float size) const {
    return std::max(12.0f, size * std::min(width / 1000.0f, height / 700.0f));
  }
};

}  // namespace polyhedra::ui
