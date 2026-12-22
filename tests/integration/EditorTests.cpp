// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"

#include <cstdlib>
#include "polyhedra/ui/PluginEditor.h"

int main() {
  juce::ScopedJuceInitialiser_GUI gui;
  int failures = polyhedra::test::run("delete is disabled without a user preset", [] {
    auto session = std::make_shared<polyhedra::plugin::PluginSession>();
    polyhedra::ui::PresetBrowser browser(session, nullptr, nullptr);
    for (auto* child : browser.getChildren()) {
      auto* button = dynamic_cast<juce::TextButton*>(child);
      if (button && button->getButtonText() == "Delete") {
        REQUIRE(!button->isEnabled());
        return;
      }
    }
    REQUIRE(false);
  });
  failures += polyhedra::test::run("rotary needle points to the end of the fill arc", [] {
    polyhedra::ui::PolyhedraStyle style;
    juce::Slider knob;
    juce::Image image(juce::Image::ARGB, 100, 100, true);
    {
      juce::Graphics g(image);
      style.drawRotarySlider(g, 0, 0, 100, 100, 0.5f, -1, 1, knob);
    }  // Finish the Direct2D drawing pass before reading back pixels.
    REQUIRE(image.getPixelAt(50, 24).getAlpha() > 200);
  });
  failures += polyhedra::test::run("the meter rim spans the emblem and strands are distinct", [] {
    polyhedra::ui::GeometryView view(polyhedra::ui::GeometryView::Design::emblem);
    view.setSize(160, 160);
    view.setActivity({1, 1, 1}, false);
    auto image = view.createComponentSnapshot(view.getLocalBounds());
    int extent = 0, coral = 0, mint = 0;
    for (int y = 0; y < 160; ++y) {
      for (int x = 0; x < 160; ++x) {
        const auto colour = image.getPixelAt(x, y);
        if (colour.getAlpha() < 180) continue;
        extent = std::max(extent, std::max(std::abs(x - 80), std::abs(y - 80)));
        if (colour.getRed() > colour.getBlue() + 50) ++coral;
        if (colour.getGreen() > colour.getRed() + 50) ++mint;
      }
    }
    REQUIRE(extent >= 70);
    REQUIRE(coral > 20 && mint > 20);
  });
  failures += polyhedra::test::run("all controls remain visible at supported editor sizes", [] {
    auto session = std::make_shared<polyhedra::plugin::PluginSession>();
    polyhedra::ui::PluginEditor editor(session, nullptr);
    for (auto [w, h] : {std::pair{1000, 700}, {800, 520}, {1600, 1040}, {1200, 520}}) {
      editor.setSize(w, h);
      if (const char* path = std::getenv("POLYHEDRA_SCREENSHOTS")) {
        auto file = juce::File(path).getChildFile(juce::String(w) + ".png");
        juce::FileOutputStream output(file);
        REQUIRE(output.openedOk());
        output.setPosition(0);
        output.truncate();
        REQUIRE(juce::PNGImageFormat().writeImageToStream(
            editor.createComponentSnapshot(editor.getLocalBounds()), output));
      }
      int knobs = 0;
      for (auto* child : editor.getChildren()) {
        if (dynamic_cast<juce::Slider*>(child)) {
          ++knobs;
          REQUIRE(editor.getLocalBounds().contains(child->getBounds()));
          REQUIRE(child->getWidth() >= 24 && child->getHeight() >= 24);
        }
      }
      REQUIRE(knobs == polyhedra::core::kParameterCount);
    }
  });
  return failures ? 1 : 0;
}
