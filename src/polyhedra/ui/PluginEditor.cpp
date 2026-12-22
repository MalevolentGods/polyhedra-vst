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
      controller_(controller),
      controllerConcrete_(dynamic_cast<plugin::Vst3Controller*>(controller)),
      browser_(session_, controllerConcrete_, this) {
  setLookAndFeel(&style_);
  addAndMakeVisible(browser_);
  addAndMakeVisible(emblem_);
  addAndMakeVisible(panicButton_);
  panicButton_.onClick = [this] {
    // FR-015: immediate all-voice silence. Routed as a temporary "message"
    // through a reserved high id: the processor handles it via session flag.
    // (Engine::panic is invoked by the processor on CC123 / editor action.)
    // The controller forwards value 1 on a virtual parameter slot.
    if (controller_) {
      controller_->setParamNormalized(plugin::parameterId(core::kEngineMode) + 100, 1.0);
    }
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
    performanceLabels_[i].setText(plugin::parameterTitle(id), juce::dontSendNotification);
    performanceLabels_[i].setColour(juce::Label::textColourId, ink::muted);
    performanceLabels_[i].setJustificationType(juce::Justification::centred);
    addAndMakeVisible(performanceLabels_[i]);
  }
  addAndMakeVisible(polyphonyReadout_);
  polyphonyReadout_.setColour(juce::Label::textColourId, ink::mint);
  polyphonyReadout_.setJustificationType(juce::Justification::centredLeft);

  setSize(1000, 700);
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
    label->setText(plugin::parameterTitle(id), juce::dontSendNotification);
    label->setColour(juce::Label::textColourId, ink::muted);
    label->setJustificationType(juce::Justification::centred);
    label->setFont(juce::FontOptions(9.5f));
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
  const auto snapshot = session_->meter().latest();
  emblem_.setActivity({snapshot.exciterLevel, snapshot.resonatorLevel, snapshot.masterLevel},
                      true);
  polyphonyReadout_.setText(juce::String(int(session_->parameterValue(core::kPolyphony))) +
                                " voices  ·  MPE " +
                                (snapshot.error ? "!" : ""),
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

  // Right rail: emblem + performance strip.
  auto rightRail = bounds.removeFromRight(210);
  emblem_.setBounds(rightRail.removeFromTop(rightRail.getHeight() * 0.45f).reduced(10));
  auto performance = rightRail.reduced(8);
  const int knobSize = (performance.getHeight() - 10) / 2;
  int x = performance.getX();
  for (int i = 0; i < 7; ++i) {
    const int width = performance.getWidth() / 4;
    performanceKnobs_[i].setBounds(x, performance.getY(), width, knobSize);
    performanceLabels_[i].setBounds(x, performance.getY() + knobSize, width, 18);
    x += width;
  }
  polyphonyReadout_.setBounds(performance.getX(), performance.getBottom() - 20,
                              performance.getWidth(), 18);
  panicButton_.setBounds(rightRail.removeFromBottom(34).removeFromLeft(90).reduced(4, 4));

  // Section grid: 2x2 on wide, stacked when narrow.
  const bool twoColumns = bounds.getWidth() >= 900;
  auto sectionBounds = bounds;
  for (int i = 0; i < 4; ++i) {
    auto& section = sections_[i];
    const int columns = twoColumns ? 2 : 1;
    const int rows = twoColumns ? 2 : 4;
    const int cellWidth = sectionBounds.getWidth() / columns;
    const int cellHeight = sectionBounds.getHeight() / rows;
    const int column = twoColumns ? i % 2 : 0;
    const int row = twoColumns ? i / 2 : i;
    auto cell = sectionBounds.withX(sectionBounds.getX() + column * cellWidth)
                    .withY(sectionBounds.getY() + row * cellHeight)
                    .withWidth(cellWidth)
                    .withHeight(cellHeight)
                    .reduced(6);
    section.panel.setBounds(cell.removeFromTop(42));
    const int knobCount = int(section.knobs.size());
    const int perRow = std::max(3, std::min(knobCount, cell.getWidth() / 64));
    const int knobRows = (knobCount + perRow - 1) / perRow;
    const int knobSize = std::min(64, (cell.getHeight() - knobRows * 16) / std::max(1, knobRows));
    int x = cell.getX();
    int y = cell.getY() + 4;
    for (int k = 0; k < knobCount; ++k) {
      if (k > 0 && k % perRow == 0) {
        x = cell.getX();
        y += knobSize + 16;
      }
      const int width = cell.getWidth() / perRow;
      section.knobs[size_t(k)]->setBounds(x + (width - knobSize) / 2, y, knobSize, knobSize);
      section.labels[size_t(k)]->setBounds(x, y + knobSize, width, 14);
      x += width;
    }
  }
}

}  // namespace polyhedra::ui