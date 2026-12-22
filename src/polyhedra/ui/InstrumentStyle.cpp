// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/ui/InstrumentStyle.h"

namespace polyhedra::ui {

PolyhedraStyle::PolyhedraStyle() {
  setColour(juce::ResizableWindow::backgroundColourId, ink::background);
  setColour(juce::TextButton::buttonColourId, ink::raised);
  setColour(juce::TextButton::buttonOnColourId, ink::mint.withAlpha(0.35f));
  setColour(juce::TextButton::textColourOffId, ink::text);
  setColour(juce::ComboBox::backgroundColourId, ink::raised);
  setColour(juce::ComboBox::textColourId, ink::text);
  setColour(juce::ComboBox::outlineColourId, ink::line);
  setColour(juce::Label::textColourId, ink::text);
  setColour(juce::Slider::backgroundColourId, ink::line);
  setColour(juce::Slider::trackColourId, ink::mint);
  setColour(juce::Slider::thumbColourId, ink::text);
  setColour(juce::Slider::rotarySliderFillColourId, ink::mint);
  setColour(juce::Slider::rotarySliderOutlineColourId, ink::line);
  setColour(juce::PopupMenu::backgroundColourId, ink::panel);
  setColour(juce::PopupMenu::textColourId, ink::text);
  setColour(juce::PopupMenu::highlightedBackgroundColourId, ink::raised);
}

void PolyhedraStyle::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                      float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                      juce::Slider& slider) {
  const auto bounds =
      juce::Rectangle<float>(float(x), float(y), float(width), float(height)).reduced(3.0f);
  const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
  const auto centre = bounds.getCentre();
  const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
  const float lineThickness = std::max(2.0f, radius * 0.10f);

  // Track
  juce::Path track;
  track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle,
                      true);
  g.setColour(slider.findColour(juce::Slider::rotarySliderOutlineColourId));
  g.strokePath(track, juce::PathStrokeType(lineThickness, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));

  // Fill (mint family accent; the slider may override per section)
  juce::Path fill;
  fill.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, angle, true);
  g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
  g.strokePath(fill, juce::PathStrokeType(lineThickness, juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded));

  const float cap = radius * 0.84f;
  const auto face = juce::Rectangle<float>(2 * cap, 2 * cap).withCentre(centre);
  juce::Path bevel;
  bevel.addPolygon(centre, 12, cap, 0);
  g.setGradientFill(juce::ColourGradient(juce::Colour(0xff929cb8), face.getTopLeft(),
                                         ink::background, face.getBottomRight(), false));
  g.fillPath(bevel);
  const auto top = face.reduced(std::max(1.5f, cap * 0.09f));
  juce::ColourGradient shading(juce::Colour(0xff5c6684), top.getTopLeft(), juce::Colour(0xff22273f),
                               top.getBottomRight(), false);
  shading.addColour(0.48, juce::Colour(0xff363d58));
  g.setGradientFill(shading);
  g.fillEllipse(top);
  if (slider.isMouseOverOrDragging()) {
    g.setColour(ink::text.withAlpha(0.09f));
    g.fillEllipse(top);
  }
  g.setColour(ink::text);
  g.drawLine({centre.getPointOnCircumference(cap * 0.35f, angle),
              centre.getPointOnCircumference(cap * 0.96f, angle)},
             std::max(2.0f, cap * 0.08f));
}

void PolyhedraStyle::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                      float position, float, float, juce::Slider::SliderStyle,
                                      juce::Slider& slider) {
  const bool vertical = slider.isVertical();
  const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
  const auto centre = bounds.getCentre();
  const auto accent = slider.findColour(juce::Slider::trackColourId);
  const auto thumb =
      vertical ? juce::Point<float>(centre.x, position) : juce::Point<float>(position, centre.y);
  g.setColour(ink::line.brighter(0.32f));
  if (vertical) {
    for (int i = 0; i <= 6; ++i) g.fillRect(centre.x - 14, y + i * height / 6.0f, 5.0f, 1.0f);
  } else {
    g.fillRect(centre.x - 1, centre.y - 10, 2.0f, 20.0f);
  }
  g.setColour(ink::background.darker());
  g.fillRoundedRectangle(vertical ? bounds.withSizeKeepingCentre(10, height + 6)
                                  : bounds.withSizeKeepingCentre(width + 6, 8),
                         4);
  if (!vertical) {
    g.setColour(ink::line);
    g.fillRect(float(x), centre.y - 1, float(width), 2.0f);
  }
  g.setColour(accent);
  const auto origin = vertical ? juce::Point<float>(centre.x, bounds.getBottom()) : centre;
  g.drawLine({origin, thumb}, 2.0f);
  const auto handle = juce::Rectangle<float>(vertical ? 23.0f : 12.0f, 16).withCentre(thumb);
  g.setColour(ink::muted);
  g.fillRoundedRectangle(handle, 3);
  const auto fill = vertical ? ink::line : accent;
  g.setColour(slider.isMouseOverOrDragging() ? fill.brighter(0.3f) : fill);
  g.fillRoundedRectangle(handle.reduced(1), 2);
  g.setColour(vertical ? accent : ink::raised);
  g.fillRect(handle.withSizeKeepingCentre(vertical ? 18 : 2, vertical ? 2 : 10));
}

void PolyhedraStyle::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                          const juce::Colour& background, bool highlighted,
                                          bool down) {
  const auto bounds = button.getLocalBounds().toFloat().reduced(1);
  const bool lit = button.getToggleState();
  auto fill = lit ? ink::panel.interpolatedWith(ink::mint, 0.14f) : background;
  if (down || highlighted) fill = fill.brighter(down ? 0.2f : 0.1f);
  g.setColour(fill);
  g.fillRoundedRectangle(bounds, 5);
  g.setColour(lit || button.hasKeyboardFocus(false) || down ? ink::mint : ink::line);
  g.drawRoundedRectangle(bounds, 5, 1);
}

void PolyhedraStyle::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) {
  const auto text =
      button.getToggleState() ? ink::mint : button.findColour(juce::TextButton::textColourOffId);
  g.setColour(button.isEnabled() ? text : ink::muted.withAlpha(0.6f));
  g.setFont(getTextButtonFont(button, button.getHeight()));
  g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(3, 0),
                   juce::Justification::centred, 1);
}

void PolyhedraStyle::drawComboBox(juce::Graphics& g, int width, int height, bool down, int, int,
                                  int, int, juce::ComboBox& box) {
  const auto bounds = juce::Rectangle<float>(float(width), float(height)).reduced(1);
  g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
  g.fillRoundedRectangle(bounds, 5);
  g.setColour(down || box.hasKeyboardFocus(true) ? ink::mint : ink::line);
  g.drawRoundedRectangle(bounds, 5, 1);
  g.setColour(ink::muted);
  juce::Path arrow;
  const float x = width - 12.0f, y = height / 2.0f;
  arrow.startNewSubPath(x - 3, y - 1);
  arrow.lineTo(x, y + 2);
  arrow.lineTo(x + 3, y - 1);
  g.strokePath(arrow, juce::PathStrokeType(1.6f));
}

void PolyhedraStyle::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
  label.setBorderSize({});
  label.setBounds(5, 1, box.getWidth() - 23, box.getHeight() - 2);
  label.setFont(getComboBoxFont(box));
}

juce::Font PolyhedraStyle::getComboBoxFont(juce::ComboBox& box) {
  return juce::FontOptions(std::clamp(box.getHeight() * 0.5f, 12.0f, 17.0f), juce::Font::bold);
}

juce::Font PolyhedraStyle::getTextButtonFont(juce::TextButton&, int height) {
  return juce::FontOptions(std::clamp(height * 0.48f, 12.0f, 17.0f), juce::Font::bold);
}

void GeometryView::drawMark(juce::Graphics& g, juce::Point<float> centre, float radius) {
  juce::Path outline;
  outline.addPolygon(centre, 6, radius, 0.5f * juce::MathConstants<float>::pi);
  g.setColour(ink::line);
  g.fillPath(outline);
  for (int i = 0; i < 3; ++i) {
    juce::Path strand;
    strand.addPolygon(centre, 3, radius * 0.78f, i * 0.7f);
    g.setColour(i == 0 ? ink::coral : i == 1 ? ink::mint : ink::violet);
    g.strokePath(strand, juce::PathStrokeType(1.0f));
  }
}

void GeometryView::resized() {
  radius_ = std::min(getWidth(), getHeight()) * 0.45f;
  rim_.clear();
  rim_.addPolygon({}, 6, radius_, juce::MathConstants<float>::halfPi);
  core_.clear();
  core_.addPolygon({}, 3, radius_ * 0.34f, 0.16f);
  core_.addPolygon({}, 3, radius_ * 0.34f, 0.16f + juce::MathConstants<float>::pi);
  core_.setUsingNonZeroWinding(true);
  const auto vertex = [&](int i, bool inner) {
    const float angle = i * juce::MathConstants<float>::pi / 3 - (inner ? 0.34f : 0);
    const float length = radius_ * (inner ? 0.48f : 0.86f);
    return juce::Point<float>(length * std::cos(angle), length * std::sin(angle));
  };
  for (int i = 0; i < 6; ++i) {
    for (auto& facet : facets_[i]) facet.clear();
    facets_[i][0].addTriangle(vertex(i, false), vertex(i + 1, false), vertex(i + 1, true));
    facets_[i][1].addTriangle(vertex(i, true), vertex(i, false), vertex(i + 1, true));
    facets_[i][2].addTriangle(vertex(i, true), vertex(i + 1, true), {});
  }
}

void GeometryView::paint(juce::Graphics& g) {
  const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
  g.setColour(ink::background);
  g.fillRoundedRectangle(bounds, 8);
  g.setColour(ink::line);
  g.drawRoundedRectangle(bounds, 8, 1);
  const auto centre = bounds.getCentre();
  const auto transform = [&](float scale) {
    return juce::AffineTransform::scale(scale).translated(centre.x, centre.y);
  };
  const auto [drive, resonance, energy] = activity_;
  g.setColour(ink::raised);
  for (int y = 10; y < getHeight() - 5; y += 11)
    for (int x = 10; x < getWidth() - 5; x += 11) g.fillRect(x, y, 1, 1);
  g.setColour(ink::line.brighter(0.25f));
  g.strokePath(rim_, juce::PathStrokeType(1.2f), transform(1));
  const auto outer = transform(0.72f + 0.28f * resonance);
  for (int i = 0; i < 6; ++i) {
    for (int j = 0; j < 3; ++j) {
      const bool mint = j == 2 || (j == 1 && i % 2);
      const auto base = mint ? ink::mint : ink::violet;
      const float level = mint ? energy : resonance;
      g.setColour(base.withAlpha(0.045f + level * (mint ? 0.1f : i % 2 ? 0.09f : 0.24f)));
      g.fillPath(facets_[i][j], outer);
      g.setColour(base.withAlpha(0.32f + level * 0.62f));
      g.strokePath(facets_[i][j], juce::PathStrokeType(1.2f), outer);
    }
  }
  const auto inner = transform(0.4f + 0.6f * drive);
  g.setGradientFill(juce::ColourGradient(ink::coral.withAlpha(0.6f * drive), centre,
                                         ink::coral.withAlpha(0.0f),
                                         centre.translated(radius_ * 0.5f, 0), true));
  g.fillEllipse(bounds.withSizeKeepingCentre(radius_, radius_));
  g.setColour(ink::coral.withAlpha(0.4f + 0.6f * drive));
  g.strokePath(core_, juce::PathStrokeType(1.6f), inner);
  g.setColour(ink::text);
  g.fillEllipse(bounds.withSizeKeepingCentre(4 + 3 * energy, 4 + 3 * energy));
}

void GeometryView::setActivity(const std::array<float, 3>& levels, bool animate) {
  auto next = activity_;
  for (size_t i = 0; i < next.size(); ++i) {
    const auto target = std::clamp(levels[i], 0.0f, 1.0f);
    // Fast attack, short release. Snap small differences so silence stops repaints.
    if (animate && target < next[i] - 0.01f)
      next[i] += 0.34f * (target - next[i]);
    else
      next[i] = target;
  }
  if (next == activity_) return;
  activity_ = next;
  repaint();
}

}  // namespace polyhedra::ui
