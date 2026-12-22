// SPDX-License-Identifier: AGPL-3.0-only
// Polyhedra editor (FR-017..FR-019, US5): single main panel organized into
// the module's functional sections (exciter, resonator, modulation, space),
// family visual language with its own identity, resizable within pinned
// bounds, bidirectional control/automation sync.
#pragma once
#include "juce_gui_basics/juce_gui_basics.h"

#include "polyhedra/plugin/PluginSession.h"
#include "polyhedra/plugin/Vst3Controller.h"
#include "polyhedra/ui/InstrumentStyle.h"
#include "polyhedra/ui/PresetBrowser.h"



namespace polyhedra::ui {

class PluginEditor final : public juce::Component, private juce::Timer {
 public:
  PluginEditor(std::shared_ptr<plugin::PluginSession> session,
               Steinberg::Vst::IEditController* controller);
  ~PluginEditor() override;
  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  struct Section {
    InstrumentPanel panel;
    std::vector<int> parameterIds;
    std::vector<std::unique_ptr<juce::Slider>> knobs;
    std::vector<std::unique_ptr<juce::Label>> labels;
    juce::Colour accent;
  };

  void timerCallback() override;
  void buildSection(Section&, const juce::String& title, const juce::String& subtitle,
                    juce::Colour accent, const std::vector<int>& ids);
  void notifyParameter(int index, float native);

  std::shared_ptr<plugin::PluginSession> session_;
  Steinberg::Vst::IEditController* controller_;
  plugin::Vst3Controller* controllerConcrete_;
  PolyhedraStyle style_;
  PresetBrowser browser_;
  GeometryView emblem_{GeometryView::Design::emblem};
  juce::TextButton panicButton_{"Panic"};
  std::array<Section, 4> sections_;
  juce::Slider performanceKnobs_[7];
  juce::Label performanceLabels_[7];
  juce::Label polyphonyReadout_;
};

}  // namespace polyhedra::ui