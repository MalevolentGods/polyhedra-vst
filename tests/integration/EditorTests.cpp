// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"

#include <cstdlib>
#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/ui/PluginEditor.h"

using namespace polyhedra;

namespace {
struct EditLog final : Steinberg::FObject, Steinberg::Vst::IComponentHandler {
  using Id = Steinberg::Vst::ParamID;
  std::vector<Id> started, changed, ended;
  double lastValue{};
  Steinberg::tresult PLUGIN_API beginEdit(Id id) override {
    started.push_back(id);
    return Steinberg::kResultOk;
  }
  Steinberg::tresult PLUGIN_API performEdit(Id id, double value) override {
    changed.push_back(id);
    lastValue = value;
    return Steinberg::kResultOk;
  }
  Steinberg::tresult PLUGIN_API endEdit(Id id) override {
    ended.push_back(id);
    return Steinberg::kResultOk;
  }
  Steinberg::tresult PLUGIN_API restartComponent(Steinberg::int32) override {
    return Steinberg::kNotImplemented;
  }
  DEFINE_INTERFACES
  DEF_INTERFACE(Steinberg::Vst::IComponentHandler)
  END_DEFINE_INTERFACES(Steinberg::FObject)
  REFCOUNT_METHODS(Steinberg::FObject)
};

template <typename T = juce::Component>
T& control(ui::PluginEditor& editor, int id) {
  auto* child = dynamic_cast<T*>(editor.findChildWithID(plugin::parameterTitle(id)));
  REQUIRE(child);
  return *child;
}

void capture(juce::Component& editor, juce::String name, float scale = 1.0f) {
  if (const char* path = std::getenv("POLYHEDRA_SCREENSHOTS")) {
    auto file = juce::File(path).getChildFile(name + ".png");
    juce::FileOutputStream output(file);
    REQUIRE(output.openedOk());
    output.setPosition(0);
    output.truncate();
    REQUIRE(juce::PNGImageFormat().writeImageToStream(
        editor.createComponentSnapshot(editor.getLocalBounds(), true, scale), output));
  }
}

juce::TextButton& button(juce::Component& parent, const juce::String& text) {
  for (auto* child : parent.getChildren())
    if (auto* b = dynamic_cast<juce::TextButton*>(child); b && b->getButtonText() == text)
      return *b;
  throw std::runtime_error("Missing button " + text.toStdString());
}
}  // namespace

int main() {
  juce::ScopedJuceInitialiser_GUI gui;
  int failures = test::run("delete is disabled without a user preset", [] {
    auto session = std::make_shared<plugin::PluginSession>();
    ui::PresetBrowser browser(session, nullptr, nullptr);
    REQUIRE(!button(browser, "Delete").isEnabled());
  });
  failures += test::run("rotary cap is shaded and pointer ends at the fill arc", [] {
    ui::PolyhedraStyle style;
    juce::Slider knob;
    juce::Image image(juce::Image::ARGB, 100, 100, true);
    {
      juce::Graphics g(image);
      style.drawRotarySlider(g, 0, 0, 100, 100, 0.5f, -1, 1, knob);
    }
    REQUIRE(image.getPixelAt(50, 24).getBrightness() > 0.8f);
    REQUIRE(image.getPixelAt(34, 35).getAlpha() > 200);
    REQUIRE(image.getPixelAt(34, 35).getBrightness() > image.getPixelAt(34, 65).getBrightness());
  });
  failures += test::run("resonating facets expand beyond the resting core", [] {
    ui::GeometryView view;
    view.setSize(160, 160);
    view.setActivity({0, 0, 0}, false);
    auto rest = view.createComponentSnapshot(view.getLocalBounds());
    view.setActivity({1, 1, 1}, false);
    auto image = view.createComponentSnapshot(view.getLocalBounds());
    int outer = 0, coral = 0, mint = 0;
    for (int y = 0; y < 160; ++y) {
      for (int x = 0; x < 160; ++x) {
        const auto colour = image.getPixelAt(x, y);
        if (std::hypot(x - 80, y - 80) > 51 && colour != rest.getPixelAt(x, y)) ++outer;
        if (colour.getRed() > colour.getBlue() + 50) ++coral;
        if (colour.getGreen() > colour.getRed() + 50) ++mint;
      }
    }
    REQUIRE(outer > 500);
    REQUIRE(coral > 20 && mint > 20);
  });
  failures += test::run("Blow fits the minimum window with paired controls", [] {
    auto session = std::make_shared<plugin::PluginSession>();
    ui::PluginEditor editor(session, nullptr);
    editor.setSize(800, 520);
    auto& level = control<juce::Slider>(editor, core::kBlowLevel);
    REQUIRE(level.isVertical());
    for (int id : {core::kBlowMeta, core::kBlowTimbre}) {
      auto knob = control(editor, id).getBounds();
      auto depth = control(editor, id + 1).getBounds();
      REQUIRE(level.getRight() <= knob.getX());
      REQUIRE(knob.getCentreX() == depth.getCentreX());
      REQUIRE(knob.getBottom() < depth.getY());
    }
  });
  failures += test::run("all five preset actions fit at minimum width", [] {
    auto session = std::make_shared<plugin::PluginSession>();
    ui::PluginEditor editor(session, nullptr);
    editor.setSize(800, 520);
    for (auto* child : editor.getChildren()) {
      if (auto* browser = dynamic_cast<ui::PresetBrowser*>(child)) {
        for (const auto* name : {"Load", "Save", "Delete", "Export", "Import"})
          REQUIRE(button(*browser, name).getWidth() >= 48);
        return;
      }
    }
    REQUIRE(false);
  });
  failures += test::run("scaled hosts leave room for both pitch buttons and the value", [] {
    auto session = std::make_shared<plugin::PluginSession>();
    session->setParameterValue(core::kPitchBendRange, 24);
    session->setParameterValue(core::kModWheelRouting, 2);
    ui::EditorFrame frame(session, nullptr);
    auto& editor = dynamic_cast<ui::PluginEditor&>(*frame.getChildComponent(0));
    for (float scale : {1.25f, 1.5f, 2.0f}) {
      frame.setSize(juce::roundToInt(800 / scale), juce::roundToInt(520 / scale));
      auto& pitch = control(editor, core::kPitchBendRange);
      REQUIRE(button(pitch, "+").getX() - button(pitch, "-").getRight() >= 34);
      REQUIRE(frame.getLocalArea(&editor, editor.getLocalBounds().toFloat()).toNearestInt() ==
              frame.getLocalBounds());
      capture(frame, "scaled-" + juce::String(int(scale * 100)), scale);
    }
  });
  failures += test::run("all parameters are reachable without overlap at supported sizes", [] {
    auto session = std::make_shared<plugin::PluginSession>();
    ui::PluginEditor editor(session, nullptr);
    const auto check = [&](int w, int h, bool screenshot) {
      editor.setSize(w, h);
      if (screenshot) capture(editor, juce::String(w) + "-" + juce::String(h));
      int knobs = 0, faders = 0, depths = 0, selectors = 0, pairs = 0;
      std::vector<juce::Rectangle<int>> occupied;
      juce::Rectangle<int> velocityLabel, pressureLabel;
      for (const auto& param : core::kParameterTable) {
        auto& widget = control(editor, param.id);
        auto bounds = widget.getBounds();
        REQUIRE(widget.isVisible() && editor.getLocalBounds().contains(bounds));
        REQUIRE(bounds.getWidth() >= 24 && bounds.getHeight() >= 24);
        for (auto other : occupied) REQUIRE(!bounds.intersects(other));
        occupied.push_back(bounds);
        if (auto* slider = dynamic_cast<juce::Slider*>(&widget)) {
          REQUIRE(slider->getMinimum() == param.min && slider->getMaximum() == param.max);
          if (slider->isVertical()) {
            REQUIRE(param.id == core::kBowLevel || param.id == core::kBlowLevel ||
                    param.id == core::kStrikeLevel);
            ++faders;
          } else if (slider->isHorizontal()) {
            REQUIRE(param.min == -1 && slider->getValue() == 0);
            auto parent = control(editor, param.id - 1).getBounds();
            REQUIRE(parent.getCentreX() == bounds.getCentreX());
            REQUIRE(parent.getBottom() < bounds.getY());
            ++depths;
          } else {
            REQUIRE(slider->isRotary());
            ++knobs;
          }
        } else if (auto* combo = dynamic_cast<juce::ComboBox*>(&widget)) {
          REQUIRE(combo->getNumItems() == plugin::parameterStepCount(param.id) + 1);
          ++selectors;
        } else {
          ++pairs;
        }
      }
      REQUIRE(knobs == 20 && faders == 3 && depths == 10 && selectors == 3 && pairs == 4);
      for (auto* child : editor.getChildren()) {
        if (auto* label = dynamic_cast<juce::Label*>(child)) {
          if (label->getText() == "Velocity Depth") velocityLabel = label->getBounds();
          if (label->getText() == "Pressure Depth") pressureLabel = label->getBounds();
          REQUIRE(editor.getLocalBounds().contains(label->getBounds()));
          for (auto other : occupied)
            if (label->getBounds().intersects(other))
              throw std::runtime_error((label->getText() + " at " + label->getBounds().toString() +
                                        " overlaps " + other.toString())
                                           .toStdString());
          occupied.push_back(label->getBounds());
        }
      }
      REQUIRE(pressureLabel.getX() - velocityLabel.getRight() >= 5);
    };
    for (auto [w, h] : {std::pair{1000, 700},
                        {800, 520},
                        {1600, 1040},
                        {1200, 520},
                        {800, 1040},
                        {1600, 520},
                        {913, 571}})
      check(w, h, true);
    // Exercise rounding at intermediate sizes while dragging the resize handle.
    for (int i = 1; i < 160; ++i) check(800 + i * 5, 520 + i * 3, false);
  });
  failures += test::run("every widget edits its own ID and follows the controller", [] {
    EditLog log;
    plugin::Vst3Controller controller;
    REQUIRE(controller.initialize(nullptr) == Steinberg::kResultOk);
    REQUIRE(controller.setComponentHandler(&log) == Steinberg::kResultOk);
    auto session = controller.session();
    {
      ui::PluginEditor editor(session, &controller);
      for (const auto& param : core::kParameterTable) {
        auto& widget = control(editor, param.id);
        float target = param.max;
        if (auto* slider = dynamic_cast<juce::Slider*>(&widget)) {
          slider->setValue(target, juce::sendNotificationSync);
        } else if (auto* combo = dynamic_cast<juce::ComboBox*>(&widget)) {
          if (param.def == param.max) target = param.min + 1;
          combo->setSelectedItemIndex(int(target - param.min), juce::sendNotificationSync);
        } else if (param.id == core::kEngineMode || param.id == core::kMpeMode) {
          button(widget, plugin::nativeDisplay(param.id, 1)).onClick();
        } else {
          target = param.def + 1;
          button(widget, "+").onClick();
        }
        REQUIRE(session->parameterValue(param.id) == target);
        REQUIRE(log.changed.size() == size_t(param.id + 1));
        REQUIRE(log.changed.back() == plugin::parameterId(param.id));
        REQUIRE(std::abs(log.lastValue - plugin::nativeToNormalized(param.id, target)) < 1e-6);
        REQUIRE(std::abs(controller.getParamNormalized(param.id) -
                         plugin::nativeToNormalized(param.id, target)) < 1e-6);
        controller.setParamNormalized(param.id, 0.0);
      }
      editor.refreshFromSession();
      for (const auto& param : core::kParameterTable) {
        auto& widget = control(editor, param.id);
        if (auto* slider = dynamic_cast<juce::Slider*>(&widget)) {
          if (slider->getValue() != param.min) throw std::runtime_error(param.name);
        } else if (auto* combo = dynamic_cast<juce::ComboBox*>(&widget)) {
          REQUIRE(combo->getSelectedItemIndex() == 0);
        } else if (param.id == core::kEngineMode || param.id == core::kMpeMode) {
          REQUIRE(button(widget, plugin::nativeDisplay(param.id, 0)).getToggleState());
        } else {
          REQUIRE(!button(widget, "-").isEnabled());
          controller.setParamNormalized(param.id, 1.0);
          editor.refreshFromSession();
          REQUIRE(!button(widget, "+").isEnabled());
        }
      }
      auto& model = control<juce::ComboBox>(editor, core::kResonatorModel);
      model.setSelectedItemIndex(1, juce::sendNotificationSync);
      REQUIRE(model.getText() == "String");
      REQUIRE(controller.getParamNormalized(core::kResonatorModel) == 0.5);
      presets::PatchState patch;
      for (const auto& param : core::kParameterTable) patch.values[param.id] = param.def;
      controller.applyPatchState(patch);
      editor.refreshFromSession();
      REQUIRE(model.getText() == "Modal");
      REQUIRE(log.changed.size() == core::kParameterCount + 1);
      REQUIRE(log.started == log.changed && log.ended == log.changed);
    }
    controller.setComponentHandler(nullptr);
    REQUIRE(controller.terminate() == Steinberg::kResultOk);
  });
  failures += test::run("Alternate mode ignores the static exciter reading at rest", [] {
    auto session = std::make_shared<plugin::PluginSession>();
    session->setParameterValue(core::kEngineMode, 1);
    ui::PluginEditor editor(session, nullptr);
    auto* view = editor.findChildWithID("facets");
    REQUIRE(view);
    auto rest = view->createComponentSnapshot(view->getLocalBounds());
    session->meter().publish({1, 1, 0});
    editor.refreshFromSession();
    auto silent = view->createComponentSnapshot(view->getLocalBounds());
    const auto differs = [&](const juce::Image& frame) {
      for (int y = 0; y < frame.getHeight(); y += 3)
        for (int x = 0; x < frame.getWidth(); x += 3)
          if (rest.getPixelAt(x, y) != frame.getPixelAt(x, y)) return true;
      return false;
    };
    REQUIRE(!differs(silent));
    session->meter().publish({1, 1, 0.9f});
    editor.refreshFromSession();
    capture(editor, "playing");
    auto active = view->createComponentSnapshot(view->getLocalBounds());
    REQUIRE(differs(active));
    session->meter().publish({});
    for (int i = 0; i < 20; ++i) editor.refreshFromSession();
    REQUIRE(!differs(view->createComponentSnapshot(view->getLocalBounds())));
    session->setParameterValue(core::kEngineMode, 0);
    session->meter().publish({1, 1, 0});
    editor.refreshFromSession();
    REQUIRE(differs(view->createComponentSnapshot(view->getLocalBounds())));
  });
  return failures ? 1 : 0;
}
