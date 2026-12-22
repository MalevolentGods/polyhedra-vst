// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <functional>
#include <memory>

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
  void refreshFromSession();

 private:
  struct Binding {
    std::unique_ptr<juce::Component> widget;
    juce::Label caption;
    std::function<void(float)> refresh;
  };

  void timerCallback() override;
  void bindParameter(int id);
  void notifyParameter(int index, float native);

  std::shared_ptr<plugin::PluginSession> session_;
  plugin::Vst3Controller* controllerConcrete_;
  PolyhedraStyle style_;
  PresetBrowser browser_;
  GeometryView emblem_;
  juce::TextButton panicButton_{"Panic"};
  juce::Label polyphonyReadout_;
  std::array<Binding, core::kParameterCount> controls_;
};

// VST3 reports physical pixels on Windows. The JUCE peer lives in logical
// pixels, which can be smaller than our minimum layout at higher DPI.
class EditorFrame final : public juce::Component {
 public:
  EditorFrame(std::shared_ptr<plugin::PluginSession> session,
              Steinberg::Vst::IEditController* controller)
      : editor_(std::move(session), controller) {
    addAndMakeVisible(editor_);
  }

  void resized() override {
    if (getWidth() <= 0 || getHeight() <= 0) return;
    const auto scale = std::min({1.0f, getWidth() / 800.0f, getHeight() / 520.0f});
    editor_.setSize(juce::roundToInt(getWidth() / scale), juce::roundToInt(getHeight() / scale));
    editor_.setTransform(juce::AffineTransform::scale(float(getWidth()) / editor_.getWidth(),
                                                      float(getHeight()) / editor_.getHeight()));
  }

 private:
  PluginEditor editor_;
};

}  // namespace polyhedra::ui
