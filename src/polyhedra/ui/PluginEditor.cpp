// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/ui/PluginEditor.h"

#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/ui/EditorLayout.h"

namespace polyhedra::ui {
namespace {
using namespace core;

juce::Colour accentFor(int id) {
  if (id < kResonatorGeometry) return ink::coral;
  if (id < kModulationSpeed || id == kFineTune || id == kPitchFm) return ink::violet;
  if (id >= kSpace && id < kPolyphony) return ink::gold;
  return ink::mint;
}

// Both segments edit one parameter. Only an explicit click notifies the host.
class ButtonPair final : public juce::Component {
 public:
  ButtonPair(int id, std::function<void(float)> edit)
      : id_(id), numeric_(id == kCoarseTransposition || id == kPitchBendRange) {
    for (int i = 0; i < 2; ++i) {
      auto& button = buttons_[i];
      button.setButtonText(numeric_ ? (i == 0 ? "-" : "+")
                                    : juce::String(plugin::nativeDisplay(id, float(i))));
      button.setTitle(juce::String(plugin::parameterTitle(id)) + " " + button.getButtonText());
      button.onClick = [this, edit, i] {
        const float next = numeric_ ? value_ + (i == 0 ? -1 : 1) : float(i);
        if (next == value_) return;
        refresh(next);
        edit(next);
      };
      addAndMakeVisible(button);
    }
    if (numeric_) {
      valueLabel_.setJustificationType(juce::Justification::centred);
      valueLabel_.setBorderSize({});
      addAndMakeVisible(valueLabel_);
    }
  }

  void refresh(float value) {
    const auto& range = kParameterTable[id_];
    value = std::clamp(value, range.min, range.max);
    if (value == value_) return;
    value_ = value;
    if (numeric_) {
      buttons_[0].setEnabled(value > range.min);
      buttons_[1].setEnabled(value < range.max);
      auto text = juce::String(plugin::nativeDisplay(id_, value));
      valueLabel_.setText(text.replace("+/- ", juce::String::charToString(0xb1)),
                          juce::dontSendNotification);
    } else {
      for (int i = 0; i < 2; ++i)
        buttons_[i].setToggleState(value == i, juce::dontSendNotification);
    }
  }

  void resized() override {
    auto bounds = getLocalBounds();
    const int side = numeric_ ? std::max(24, getWidth() / 4) : (getWidth() - 2) / 2;
    buttons_[0].setBounds(bounds.removeFromLeft(side));
    buttons_[1].setBounds(bounds.removeFromRight(side));
    if (numeric_) {
      valueLabel_.setBounds(bounds);
      valueLabel_.setFont(juce::FontOptions(std::clamp(getHeight() * 0.5f, 12.0f, 17.0f)));
    }
  }

  void paint(juce::Graphics& g) override {
    if (numeric_) {
      g.setColour(ink::raised);
      g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1), 5.0f);
    }
  }

 private:
  const int id_;
  const bool numeric_;
  float value_{-100.0f};
  juce::TextButton buttons_[2];
  juce::Label valueLabel_;
};
}  // namespace

PluginEditor::PluginEditor(std::shared_ptr<plugin::PluginSession> session,
                           Steinberg::Vst::IEditController* controller)
    : session_(std::move(session)),
      controllerConcrete_(dynamic_cast<plugin::Vst3Controller*>(controller)),
      browser_(session_, controllerConcrete_, this) {
  setLookAndFeel(&style_);
  addAndMakeVisible(browser_);
  addAndMakeVisible(emblem_);
  emblem_.setComponentID("facets");
  addAndMakeVisible(panicButton_);
  panicButton_.setColour(juce::TextButton::textColourOffId, ink::coral);
  panicButton_.onClick = [this] {
    if (controllerConcrete_) controllerConcrete_->sendMessageID("Panic");
  };

  for (const auto& param : core::kParameterTable) bindParameter(param.id);
  addAndMakeVisible(polyphonyReadout_);
  polyphonyReadout_.setColour(juce::Label::textColourId, ink::mint);
  polyphonyReadout_.setBorderSize({});
  polyphonyReadout_.setJustificationType(juce::Justification::centredLeft);
  setSize(1000, 700);
  timerCallback();
  startTimerHz(30);
}

PluginEditor::~PluginEditor() {
  stopTimer();
  setLookAndFeel(nullptr);
}

void PluginEditor::bindParameter(int id) {
  using namespace core;
  auto& binding = controls_[id];
  const auto& param = kParameterTable[id];
  const auto edit = [this, id](float value) { notifyParameter(id, value); };
  if (id == kResonatorModel || id == kPolyphony || id == kModWheelRouting) {
    auto menu = std::make_unique<juce::ComboBox>();
    for (int i = 0; i <= plugin::parameterStepCount(id); ++i)
      menu->addItem(plugin::nativeDisplay(id, param.min + i), i + 1);
    menu->setJustificationType(juce::Justification::centred);
    if (id == kResonatorModel) menu->setColour(juce::ComboBox::textColourId, ink::violet);
    menu->onChange = [edit, raw = menu.get(), low = param.min] {
      if (raw->getSelectedItemIndex() >= 0) edit(low + raw->getSelectedItemIndex());
    };
    binding.refresh = [raw = menu.get(), low = param.min](float value) {
      raw->setSelectedItemIndex(int(value - low), juce::dontSendNotification);
    };
    binding.widget = std::move(menu);
  } else if (plugin::parameterIsStepped(id)) {
    auto pair = std::make_unique<ButtonPair>(id, edit);
    binding.refresh = [raw = pair.get()](float value) { raw->refresh(value); };
    binding.widget = std::move(pair);
  } else {
    auto slider = std::make_unique<juce::Slider>();
    const bool level = id == kBowLevel || id == kBlowLevel || id == kStrikeLevel;
    slider->setSliderStyle(level           ? juce::Slider::LinearVertical
                           : param.min == -1 ? juce::Slider::LinearHorizontal
                                           : juce::Slider::RotaryHorizontalVerticalDrag);
    slider->setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    slider->setRange(param.min, param.max);
    if (id == kFineTune || id == kPitchFm) {
      slider->setDoubleClickReturnValue(true, 0);
      slider->setPopupDisplayEnabled(true, false, this);
      slider->setTextValueSuffix(" st");
      slider->setNumDecimalPlacesToDisplay(2);
    }
    slider->setColour(juce::Slider::rotarySliderFillColourId, accentFor(id));
    slider->setColour(juce::Slider::trackColourId, accentFor(id));
    slider->onValueChange = [edit, raw = slider.get()] { edit(float(raw->getValue())); };
    binding.refresh = [raw = slider.get()](float value) {
      if (!raw->isMouseButtonDown()) raw->setValue(value, juce::dontSendNotification);
    };
    binding.widget = std::move(slider);
  }
  binding.widget->setComponentID(param.name);
  binding.widget->setName(param.name);
  binding.widget->setTitle(param.name);
  addAndMakeVisible(*binding.widget);
  binding.caption.setJustificationType(juce::Justification::centred);
  binding.caption.setBorderSize({});
  binding.caption.setInterceptsMouseClicks(false, false);
  addAndMakeVisible(binding.caption);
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
  if (controllerConcrete_) controllerConcrete_->sendMessageID("RequestMeter");
  refreshFromSession();
}

void PluginEditor::refreshFromSession() {
  for (const auto& param : core::kParameterTable)
    controls_[param.id].refresh(session_->parameterValue(param.id));

  const auto snapshot = session_->meter().latest();
  // Alternate reports the configured exciter mix even during silence.
  const float resonance = snapshot.resonatorLevel;
  const float drive =
      session_->parameterValue(core::kEngineMode) > 0.5f ? resonance : snapshot.exciterLevel;
  emblem_.setActivity({drive, resonance, std::max(drive, resonance)}, true);
  const int voices = int(session_->parameterValue(core::kPolyphony));
  const auto mpe = plugin::nativeDisplay(core::kMpeMode, session_->parameterValue(core::kMpeMode));
  polyphonyReadout_.setText(juce::String(voices) + (voices == 1 ? " voice" : " voices") +
                                "  ·  MPE " + juce::String(mpe) + (snapshot.error ? " !" : ""),
                            juce::dontSendNotification);
}

void PluginEditor::paint(juce::Graphics& g) {
  const EditorLayout l{getWidth(), getHeight()};
  g.fillAll(ink::background);
  const auto panel = [&](int x, int y, int w, int h, const char* title, juce::Colour accent) {
    auto area = juce::Rectangle<int>::leftTopRightBottom(l.x(x), l.y(y), l.x(x + w), l.y(y + h));
    g.setColour(ink::line);
    g.fillRoundedRectangle(area.toFloat(), 8);
    area.reduce(1, 1);
    g.setColour(ink::panel);
    g.fillRoundedRectangle(area.toFloat(), 7);
    auto header = area.removeFromTop(l.y(30));
    g.setColour(ink::raised);
    g.fillRoundedRectangle(header.toFloat(), 7);
    g.fillRect(header.withTrimmedTop(header.getHeight() / 2));
    g.setColour(accent);
    header.removeFromLeft(l.x(11));
    g.fillRect(header.removeFromLeft(3).reduced(0, l.y(8)));
    g.setFont(juce::Font(juce::FontOptions(l.fontSize(14), juce::Font::bold))
                  .withExtraKerningFactor(0.08f));
    g.drawText(title, header.withTrimmedLeft(l.x(8)), juce::Justification::centredLeft);
  };
  panel(12, 57, 744, 224, "EXCITER", ink::coral);
  panel(12, 291, 744, 215, "RESONATOR", ink::violet);
  panel(12, 516, 238, 172, "MODULATION", ink::mint);
  panel(260, 516, 496, 172, "SPACE", ink::gold);
  panel(766, 291, 222, 397, "PERFORMANCE", ink::mint);
  g.setColour(ink::line);
  for (int x : {120, 283, 517}) g.fillRect(l.x(x), l.y(98), 1, l.y(169));
  for (int x : {136, 260, 384, 508, 600}) g.fillRect(l.x(x), l.y(334), 1, l.y(156));
  g.fillRect(l.x(420), l.y(561), 1, l.y(111));
  g.fillRect(l.x(780), l.y(622), l.x(194), 1);
  g.fillRect(l.x(207), l.y(16), 1, l.y(26));
  g.setColour(ink::coral);
  g.setFont(juce::FontOptions(l.fontSize(14), juce::Font::bold));
  const auto group = [&](int x, const char* name) {
    g.drawText(name, l.x(x) - 45, l.y(106) - 10, 90, 20, juce::Justification::centred);
  };
  group(201, "BOW");
  group(400, "BLOW");
  group(637, "STRIKE");
  g.setColour(ink::text);
  g.setFont(juce::Font(juce::FontOptions(l.fontSize(17), juce::Font::bold))
                .withExtraKerningFactor(0.19f));
  g.drawText("POLYHEDRA", l.x(51), 0, l.x(148), l.y(57), juce::Justification::centred);
  GeometryView::drawMark(g, {float(l.x(31)), float(l.y(29))}, float(l.diameter(18)));
}

void PluginEditor::resized() {
  using namespace core;
  const EditorLayout l{getWidth(), getHeight()};
  browser_.setBounds(l.x(215), 0, l.x(776), l.y(57));
  emblem_.setBounds(l.x(766), l.y(57), l.x(222), l.y(224));
  const int labelHeight = std::max(14, l.y(17));
  const auto place = [&](int id, int x, int y, int w, int h) {
    controls_[id].widget->setBounds(l.x(x) - w / 2, l.y(y) - h / 2, w, h);
  };
  const auto caption = [&](int id, const char* text, int x, int centreY, int width,
                           bool primary = false) {
    auto& label = controls_[id].caption;
    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::FontOptions(l.fontSize(primary ? 14.5f : 13.5f),
                                    primary ? juce::Font::bold : juce::Font::plain));
    label.setColour(juce::Label::textColourId, primary ? ink::text : ink::muted);
    label.setBounds(l.x(x) - l.x(width) / 2, centreY - labelHeight / 2, l.x(width), labelHeight);
  };
  const auto knob = [&](int id, const char* name, int x, int y, int radius, int width) {
    const int size = l.diameter(2 * radius + 6);
    place(id, x, y, size, size);
    caption(id, name, x, controls_[id].widget->getBottom() + labelHeight / 2, width, true);
  };
  const auto depth = [&](int id, int x, int y, int width) {
    const int height = std::max(24, l.y(24));
    place(id, x, y, l.x(width), height);
    caption(id, "Depth", x, controls_[id].widget->getBottom() + labelHeight / 2, width);
  };
  const auto field = [&](int id, const char* text, int x, int y, int width) {
    place(id, x, y, l.x(width), l.rowHeight());
    caption(id, text, x, l.y(y) - l.rowHeight() / 2 - std::max(8, l.y(13)), width);
  };

  knob(kExciterEnvelopeShape, "Env Shape", 66, 119, 23, 102);
  knob(kSignature, "Signature", 66, 215, 23, 102);
  const auto source = [&](int level, int x, int timbre, int tx) {
    place(level, x, 172, l.x(42), l.y(108));
    caption(level, "Level", x, l.y(241), 52, true);
    if (level != kBowLevel) {
      const int meta = level == kBlowLevel ? kBlowMeta : kStrikeMeta;
      knob(meta, "Meta", x + 66, 154, 27, 78);
      depth(meta + 1, x + 66, 226, 78);
    }
    knob(timbre, "Timbre", tx, 154, 27, 78);
    depth(timbre + 1, tx, 226, 78);
  };
  source(kBowLevel, 148, kBowTimbre, 224);
  source(kBlowLevel, 315, kBlowTimbre, 469);
  source(kStrikeLevel, 551, kStrikeTimbre, 705);
  const auto resonator = [&](int id, const char* name, int x) {
    knob(id, name, x, 378, 38, 118);
    depth(id + 1, x, 461, 102);
  };
  resonator(kResonatorGeometry, "Geometry", 74);
  resonator(kResonatorBrightness, "Brightness", 198);
  resonator(kResonatorDamping, "Damping", 322);
  resonator(kResonatorPosition, "Position", 446);
  knob(kFineTune, "Fine Tune", 554, 360, 22, 86);
  knob(kPitchFm, "Pitch FM", 554, 444, 22, 86);
  field(kResonatorModel, "Model", 676, 376, 118);
  field(kCoarseTransposition, "Transpose", 676, 457, 128);

  knob(kModulationSpeed, "Speed", 73, 600, 30, 102);
  knob(kModulationStrength, "Strength", 185, 600, 30, 102);
  knob(kSpace, "Space", 342, 583, 25, 120);
  depth(kSpaceDepth, 342, 650, 104);
  knob(kReverbDiffusion, "Diffusion", 507, 600, 30, 146);
  knob(kReverbLowPass, "Low-Pass", 666, 600, 30, 146);

  field(kPolyphony, "Polyphony", 826, 371, 98);
  field(kPitchBendRange, "Bend range", 929, 371, 104);
  place(kEngineMode, 907, 411, l.x(146), l.rowHeight());
  caption(kEngineMode, "Engine", 802, l.y(411), 60);
  knob(kVelocityDepth, "Velocity Depth", 823, 468, 24, 100);
  knob(kPressureDepth, "Pressure Depth", 931, 468, 24, 100);
  place(kModWheelRouting, 919, 543, l.x(124), l.rowHeight());
  caption(kModWheelRouting, "Mod Wheel", 812, l.y(543), 86);
  place(kMpeMode, 907, 585, l.x(146), l.rowHeight());
  caption(kMpeMode, "MPE", 802, l.y(585), 60);
  polyphonyReadout_.setBounds(l.x(778), l.y(655) - l.rowHeight() / 2, l.x(128), l.rowHeight());
  polyphonyReadout_.setFont(juce::FontOptions(l.fontSize(13)));
  panicButton_.setBounds(l.x(909), l.y(655) - l.rowHeight() / 2, l.x(67), l.rowHeight());
}

}  // namespace polyhedra::ui
