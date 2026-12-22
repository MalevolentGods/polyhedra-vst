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
                                      float sliderPos, float rotaryStartAngle,
                                      float rotaryEndAngle, juce::Slider& slider) {
  const auto bounds = juce::Rectangle<float>(float(x), float(y), float(width), float(height))
                          .reduced(3.0f);
  const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
  const auto centre = bounds.getCentre();
  const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
  const float lineThickness = std::max(2.0f, radius * 0.10f);

  // Track
  juce::Path track;
  track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle,
                      rotaryEndAngle, true);
  g.setColour(slider.findColour(juce::Slider::rotarySliderOutlineColourId));
  g.strokePath(track, juce::PathStrokeType(lineThickness, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));

  // Fill (mint family accent; the slider may override per section)
  juce::Path fill;
  fill.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, angle, true);
  g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
  g.strokePath(fill, juce::PathStrokeType(lineThickness, juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded));

  // Polyhedral needle: a faceted wedge rather than a plain line.
  juce::Path needle;
  const float needleLength = radius * 0.78f;
  needle.startNewSubPath(centre.x, centre.y);
  needle.lineTo(centre.x + needleLength * std::cos(angle - 0.10f),
                centre.y + needleLength * std::sin(angle - 0.10f));
  needle.lineTo(centre.x + needleLength * std::cos(angle),
                centre.y + needleLength * std::sin(angle));
  needle.lineTo(centre.x + needleLength * std::cos(angle + 0.10f),
                centre.y + needleLength * std::sin(angle + 0.10f));
  needle.closeSubPath();
  g.setColour(ink::text);
  g.fillPath(needle);

  g.setColour(ink::panel);
  g.fillEllipse(centre.x - radius * 0.22f, centre.y - radius * 0.22f, radius * 0.44f,
                radius * 0.44f);
}

void PolyhedraStyle::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                          const juce::Colour& backgroundColour, bool highlighted,
                                          bool down) {
  const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
  const float corner = 5.0f;
  juce::Colour fill = backgroundColour;
  if (down) fill = fill.brighter(0.15f);
  else if (highlighted) fill = fill.brighter(0.08f);
  g.setColour(fill);
  g.fillRoundedRectangle(bounds, corner);
  g.setColour(ink::line);
  g.drawRoundedRectangle(bounds, corner, 1.0f);
  if (down) {
    g.setColour(ink::mint.withAlpha(0.6f));
    g.drawRoundedRectangle(bounds.reduced(1.5f), corner - 1.0f, 1.2f);
  }
}

void PolyhedraStyle::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) {
  g.setColour(button.findColour(juce::TextButton::textColourOffId));
  g.setFont(getTextButtonFont(button, button.getHeight()));
  g.drawText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred);
}

void PolyhedraStyle::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int,
                                  int, int, juce::ComboBox& box) {
  const auto bounds = juce::Rectangle<float>(0, 0, float(width), float(height));
  g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
  g.fillRoundedRectangle(bounds.reduced(1.0f), 5.0f);
  g.setColour(box.findColour(juce::ComboBox::outlineColourId));
  g.drawRoundedRectangle(bounds.reduced(1.0f), 5.0f, 1.0f);
  g.setColour(ink::muted);
  juce::Path arrow;
  const float cx = float(width) - 14.0f;
  const float cy = float(height) * 0.5f;
  arrow.addTriangle(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
  g.fillPath(arrow);
}

juce::Font PolyhedraStyle::getComboBoxFont(juce::ComboBox&) {
  return juce::FontOptions(13.0f);
}

juce::Font PolyhedraStyle::getTextButtonFont(juce::TextButton&, int height) {
  return juce::FontOptions(std::min(13.0f, height * 0.55f));
}

void InstrumentPanel::paint(juce::Graphics& g) {
  const auto bounds = getLocalBounds().toFloat();
  g.setColour(ink::panel);
  g.fillRoundedRectangle(bounds, 8.0f);
  g.setColour(accent.withAlpha(0.9f));
  g.fillRect(bounds.getX(), bounds.getY(), 3.0f, bounds.getHeight());
  g.setColour(ink::text);
  g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
  g.drawText(title, bounds.getX() + 12, int(bounds.getY()) + 4, int(bounds.getWidth()) - 20, 20,
             juce::Justification::topLeft);
  if (subtitle.isNotEmpty()) {
    g.setColour(ink::muted);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText(subtitle, bounds.getX() + 12, int(bounds.getY()) + 22,
               int(bounds.getWidth()) - 20, 16, juce::Justification::topLeft);
  }
}

void GeometryView::resized() {
  // Cached paths rebuilt on resize only — never during audio processing.
  const auto bounds = getLocalBounds().toFloat().reduced(4.0f);
  const auto centre = bounds.getCentre();
  const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
  rim_.clear();
  // Polyhedral emblem: hexagonal rim + three triangular strands.
  rim_.addPolygon(centre, radius, 6, -juce::MathConstants<float>::halfPi);
  for (int strand = 0; strand < 3; ++strand) {
    strands_[size_t(strand)].clear();
    const float offset = float(strand) * juce::MathConstants<float>::twoPi / 3.0f;
    juce::Path triangle;
    for (int corner = 0; corner < 3; ++corner) {
      const float angle = offset + float(corner) * juce::MathConstants<float>::twoPi / 3.0f;
      const float r = radius * 0.62f;
      const auto point = centre + juce::Point<float>(r * std::cos(angle), r * std::sin(angle));
      if (corner == 0) triangle.startNewSubPath(point);
      else triangle.lineTo(point);
    }
    triangle.closeSubPath();
    strands_[size_t(strand)] = triangle;
  }
}

void GeometryView::paint(juce::Graphics& g) {
  const auto centre = getLocalBounds().toFloat().getCentre();
  const auto accents = std::array<juce::Colour, 3>{ink::coral, ink::mint, ink::violet};
  g.setColour(ink::line);
  g.strokePath(rim_, juce::PathStrokeType(1.4f));
  for (size_t i = 0; i < 3; ++i) {
    const float alpha = 0.25f + 0.75f * std::clamp(activity_[i], 0.0f, 1.0f);
    g.setColour(accents[i].withAlpha(alpha));
    g.strokePath(strands_[i], juce::PathStrokeType(1.8f));
  }
  g.setColour(ink::text.withAlpha(0.8f));
  g.fillEllipse(centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f);
}

void GeometryView::setActivity(const std::array<float, 3>& activity, bool animate) {
  activity_ = activity;
  animate_ = animate;
  repaint();
}

}  // namespace polyhedra::ui