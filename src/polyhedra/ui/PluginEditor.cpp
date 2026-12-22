// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/ui/PluginEditor.h"

#include <cmath>

#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/plugin/Vst3Controller.h"
#include "pluginterfaces/base/ipluginbase.h"

namespace polyhedra::ui {

PluginEditor::PluginEditor(std::shared_ptr<plugin::PluginSession> session,
                           Steinberg::Vst::IEditController* controller)
    : session_(std::move(session)),
      controllerConcrete_(dynamic_cast<plugin::Vst3Controller*>(controller)),
      browser_(session_, controllerConcrete_, this) {
  setLookAndFeel(&style_);
  addAndMakeVisible(browser_);
  addAndMakeVisible(emblem_);
  addAndMakeVisible(panicButton_);
  panicButton_.onClick = [this] {
    if (controllerConcrete_) controllerConcrete_->sendMessageID("Panic");
  };

  const std::vector<int> exciterIds = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
  buildSection(sections_[0], "Exciter", "bow / blow / strike", ink::coral, exciterIds);
  const std::vector<int> resonatorIds = {15, 16, 17, 18, 19, 20, 21, 22, 23, 24};
  buildSection(sections_[1], "Resonator", "modal / string / strings", ink::violet,
               resonatorIds);
  const std::vector<int> modulationIds = {25, 26};
  buildSection(sections_[2], "Modulation", "internal lfo", ink::mint, modulationIds);
  const std::vector<int> spaceIds = {27, 28, 29, 30};
  buildSection(sections_[3], "Space", "reverb", ink::gold, spaceIds);

  // Performance strip (ids 31..37).
  for (int i = 0; i < 7; ++i) {
    const int id = core::kPolyphony + i;
    auto& knob = performanceKnobs_[i];
    knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    knob.setRange(core::kParameterTable[id].min, core::kParameterTable[id].max);
    if (plugin::parameterStepCount(id) > 0) {
      knob.setRange(core::kParameterTable[id].min, core::kParameterTable[id].max,
                    (core::kParameterTable[id].max - core::kParameterTable[id].min) /
                        float(plugin::parameterStepCount(id)));
    }
    knob.setValue(session_->parameterValue(id), juce::dontSendNotification);
    knob.onValueChange = [this, id, &knob] { notifyParameter(id, float(knob.getValue())); };
    addAndMakeVisible(knob);
    static constexpr const char* labels[] = {
        "Polyphony", "Engine Mode", "Bend Range", "Velocity Depth",
        "Pressure Depth", "Mod Wheel", "MPE Mode"};
    performanceLabels_[i].setText(labels[i], juce::dontSendNotification);
    performanceLabels_[i].setFont(juce::FontOptions(11.0f));
    performanceLabels_[i].setColour(juce::Label::textColourId, ink::muted);
    performanceLabels_[i].setJustificationType(juce::Justification::centred);
    addAndMakeVisible(performanceLabels_[i]);
  }
  addAndMakeVisible(polyphonyReadout_);
  polyphonyReadout_.setColour(juce::Label::textColourId, ink::mint);
  polyphonyReadout_.setJustificationType(juce::Justification::centredLeft);

  setSize(1000, 700);
  timerCallback();
  startTimerHz(30);
}

PluginEditor::~PluginEditor() { setLookAndFeel(nullptr); }

void PluginEditor::buildSection(Section& section, const juce::String& title,
                                const juce::String& subtitle, juce::Colour accent,
                                const std::vector<int>& ids) {
  section.panel.title = title;
  section.panel.subtitle = subtitle;
  section.panel.accent = accent;
  section.parameterIds = ids;
  section.accent = accent;
  addAndMakeVisible(section.panel);
  for (int id : ids) {
    auto knob = std::make_unique<juce::Slider>();
    knob->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob->setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    knob->setRange(core::kParameterTable[id].min, core::kParameterTable[id].max);
    if (plugin::parameterStepCount(id) > 0) {
      knob->setRange(core::kParameterTable[id].min, core::kParameterTable[id].max,
                     (core::kParameterTable[id].max - core::kParameterTable[id].min) /
                         float(plugin::parameterStepCount(id)));
    }
    knob->setValue(session_->parameterValue(id), juce::dontSendNotification);
    knob->setColour(juce::Slider::rotarySliderFillColourId, accent);
    knob->onValueChange = [this, id, raw = knob.get()] { notifyParameter(id, float(raw->getValue())); };
    addAndMakeVisible(*knob);
    auto label = std::make_unique<juce::Label>();
    auto caption = juce::String(plugin::parameterTitle(id));
    if (id == core::kBowTimbreDepth) caption = "Bow T. Depth";
    if (caption.startsWith("Resonator ") || caption.startsWith("Exciter "))
      caption = caption.fromFirstOccurrenceOf(" ", false, false);
    label->setText(caption, juce::dontSendNotification);
    label->setColour(juce::Label::textColourId, ink::muted);
    label->setJustificationType(juce::Justification::centred);
    label->setFont(juce::FontOptions(11.0f));
    addAndMakeVisible(*label);
    section.knobs.push_back(std::move(knob));
    section.labels.push_back(std::move(label));
  }
}

void PluginEditor::notifyParameter(int index, float native) {
  session_->setParameterValue(index, native);
  if (controllerConcrete_) {
    controllerConcrete_->beginGesture();
    controllerConcrete_->setParamNormalized(plugin::parameterId(index),
                                            plugin::nativeToNormalized(index, native));
    controllerConcrete_->endGesture();
  }
}

void PluginEditor::timerCallback() {
  // Bidirectional sync (FR-019): automation/preset changes move the controls;
  // user gestures win while dragging.
  const auto update = [this](juce::Slider& knob, int id) {
    if (!knob.isMouseButtonDown()) {
      const double value = session_->parameterValue(id);
      if (std::abs(knob.getValue() - value) > 1e-6) {
        knob.setValue(value, juce::dontSendNotification);
      }
    }
  };
  for (auto& section : sections_) {
    for (size_t i = 0; i < section.knobs.size(); ++i) {
      update(*section.knobs[i], section.parameterIds[i]);
    }
  }
  for (int i = 0; i < 7; ++i) update(performanceKnobs_[i], core::kPolyphony + i);

  // Metering -> emblem activity (FR-014).
  if (controllerConcrete_) controllerConcrete_->sendMessageID("RequestMeter");
  const auto snapshot = session_->meter().latest();
  emblem_.setActivity({snapshot.exciterLevel, snapshot.resonatorLevel, snapshot.masterLevel},
                      true);
  const int voices = int(session_->parameterValue(core::kPolyphony));
  const auto mpe = plugin::nativeDisplay(core::kMpeMode, session_->parameterValue(core::kMpeMode));
  polyphonyReadout_.setText(juce::String(voices) + (voices == 1 ? " voice" : " voices") +
                                "  ·  MPE " + juce::String(mpe) + (snapshot.error ? " !" : ""),
                            juce::dontSendNotification);
}

void PluginEditor::paint(juce::Graphics& g) {
  g.fillAll(ink::background);
  g.setColour(ink::line);
  g.drawRect(getLocalBounds(), 1);
}

void PluginEditor::resized() {
  auto bounds = getLocalBounds().reduced(10);
  browser_.setBounds(bounds.removeFromTop(44));
  bounds.removeFromTop(6);

  auto rail = bounds.removeFromRight(218).reduced(6);
  auto footer = rail.removeFromBottom(36);
  panicButton_.setBounds(footer.removeFromRight(66).reduced(2, 4));
  polyphonyReadout_.setBounds(footer);
  polyphonyReadout_.setFont(juce::FontOptions(12.0f));
  emblem_.setBounds(rail.removeFromTop(rail.getHeight() / 3).reduced(8));
  const int rowHeight = rail.getHeight() / 3;
  for (int i = 0; i < 7; ++i) {
    const int row = i < 3 ? 0 : (i < 5 ? 1 : 2);
    const int col = row == 0 ? i : (i - 3) % 2;
    const int width = rail.getWidth() / (row == 0 ? 3 : 2);
    auto cell = juce::Rectangle<int>(rail.getX() + col * width,
                                     rail.getY() + row * rowHeight, width, rowHeight);
    const int size = std::min({56, width - 6, rowHeight - 22});
    cell = cell.withSizeKeepingCentre(width, size + 18);
    performanceLabels_[i].setBounds(cell.removeFromBottom(18));
    performanceKnobs_[i].setBounds(cell.withSizeKeepingCentre(size, size));
  }

  // Give the two dense sections two rows each. The lower controls share
  // one row, so the knobs stay usable even in a wide, short window.
  const auto sectionLayout = [](Section& section, juce::Rectangle<int> cell, int columns) {
    cell.reduce(6, 4);
    section.panel.setBounds(cell.removeFromTop(38));
    const int n = int(section.knobs.size());
    const int rows = (n + columns - 1) / columns;
    const int height = cell.getHeight() / rows;
    for (int i = 0; i < n; ++i) {
      const int row = i / columns;
      const int width = cell.getWidth() / std::min(columns, n - row * columns);
      const int size = std::min({68, width - 4, height - 19});
      auto slot = juce::Rectangle<int>(cell.getX() + (i % columns) * width,
                                       cell.getY() + row * height, width, height);
      slot = slot.withSizeKeepingCentre(width, size + 16);
      section.labels[size_t(i)]->setBounds(slot.removeFromBottom(16));
      section.knobs[size_t(i)]->setBounds(slot.withSizeKeepingCentre(size, size));
    }
  };
  const int row = (bounds.getHeight() - 3 * 46) / 5;
  sectionLayout(sections_[0], bounds.removeFromTop(46 + 2 * row), 8);
  sectionLayout(sections_[1], bounds.removeFromTop(46 + 2 * row), 5);
  sectionLayout(sections_[2], bounds.removeFromLeft(bounds.getWidth() / 3), 2);
  sectionLayout(sections_[3], bounds, 4);
}

}  // namespace polyhedra::ui
