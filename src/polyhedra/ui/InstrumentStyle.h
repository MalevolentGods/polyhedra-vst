// SPDX-License-Identifier: AGPL-3.0-only
// Family Look-and-feel with Polyhedra's own identity (FR-017, US5): the
// publisher's ink palette and accent system, a polyhedral accent arrangement.
#pragma once
#include "juce_gui_basics/juce_gui_basics.h"

namespace polyhedra::ui {
namespace ink {
// Family ink palette (MARBLS-derived).
inline const juce::Colour background{0xff10121e}, panel{0xff1b2033}, raised{0xff252b42};
inline const juce::Colour text{0xfff0eee9}, muted{0xffadb5cc}, line{0xff394158};
// Family accents; Polyhedra assigns gold to space, violet to resonator,
// coral to exciter, mint to activity/performance.
inline const juce::Colour mint{0xff6fdfc6}, coral{0xffffa28f}, violet{0xffbf9cf8},
    gold{0xffeac58b};
}  // namespace ink

class PolyhedraStyle final : public juce::LookAndFeel_V4 {
 public:
  PolyhedraStyle();
  void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float,
                        juce::Slider&) override;
  void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool,
                            bool) override;
  void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
  void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int,
                    juce::ComboBox&) override;
  juce::Font getComboBoxFont(juce::ComboBox&) override;
  juce::Font getTextButtonFont(juce::TextButton&, int) override;
};

// Instrument panel header: title + subtitle + section accent rule.
class InstrumentPanel final : public juce::Component {
 public:
  juce::String title, subtitle;
  juce::Colour accent = ink::mint;
  void paint(juce::Graphics&) override;
};

// Decorative polyhedral activity motif; cached paths rebuilt on resize only
// (family GeometryView discipline). Driven by MeterSnapshot at ~30 Hz.
class GeometryView final : public juce::Component {
 public:
  enum class Design { emblem, memory };
  explicit GeometryView(Design design = Design::emblem) : juce::Component(), design_(design) {}
  void resized() override;
  void paint(juce::Graphics&) override;
  void setActivity(const std::array<float, 3>& activity, bool animate);

 private:
  [[maybe_unused]] Design design_;
  juce::Path rim_;
  std::array<juce::Path, 3> strands_{};
  std::array<float, 3> activity_{};
  bool animate_{false};
};

}  // namespace polyhedra::ui