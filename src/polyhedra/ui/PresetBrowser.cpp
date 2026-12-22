// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/ui/PresetBrowser.h"

#include "polyhedra/ui/InstrumentStyle.h"

#include <cmath>

#include "polyhedra/plugin/Parameters.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "polyhedra/presets/StateCodec.h"
#include "polyhedra/plugin/Vst3Controller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

namespace polyhedra::ui {

PresetBrowser::PresetBrowser(std::shared_ptr<plugin::PluginSession> session,
                             plugin::Vst3Controller* controller, juce::Component* editor)
    : session_(std::move(session)), controller_(controller), editor_(editor) {
  addAndMakeVisible(listBox_);
  listBox_.onChange = [this] { loadSelected(); };
  for (auto* button : {&loadButton_, &saveButton_, &deleteButton_, &exportButton_,
                       &importButton_}) {
    addAndMakeVisible(*button);
  }
  loadButton_.onClick = [this] { loadSelected(); };
  saveButton_.onClick = [this] { saveCurrent(); };
  deleteButton_.onClick = [this] { deleteCurrent(); };
  exportButton_.onClick = [this] { exportCurrent(); };
  importButton_.onClick = [this] { importFile(); };
  addAndMakeVisible(currentName_);
  currentName_.setColour(juce::Label::textColourId, ink::text);
  refresh();
  setSize(980, 40);
}

void PresetBrowser::refresh() {
  listBox_.clear(juce::dontSendNotification);
  int id = 1;
  const auto& entries = session_->bank().entries();
  juce::String lastGroup;
  for (const auto& entry : entries) {
    const juce::String group = entry.origin == presets::PresetOrigin::Factory
                                   ? "Factory"
                                   : "User";
    if (group != lastGroup) {
      listBox_.addSectionHeading(group);
      lastGroup = group;
    }
    listBox_.addItem(entry.name, id++);
  }
  listBox_.setTextWhenNothingSelected("Select preset...");
}

void PresetBrowser::setCurrentName(const juce::String& name, bool dirty) {
  currentPresetName_ = name;
  dirty_ = dirty;
  currentName_.setText(dirty ? name + " *" : name, juce::dontSendNotification);
  repaint();
}

void PresetBrowser::resized() {
  auto bounds = getLocalBounds();
  currentName_.setBounds(bounds.removeFromLeft(180).reduced(4, 8));
  listBox_.setBounds(bounds.removeFromLeft(240).reduced(4, 6));
  loadButton_.setBounds(bounds.removeFromLeft(64).reduced(3, 8));
  saveButton_.setBounds(bounds.removeFromLeft(64).reduced(3, 8));
  deleteButton_.setBounds(bounds.removeFromLeft(64).reduced(3, 8));
  exportButton_.setBounds(bounds.removeFromLeft(64).reduced(3, 8));
  importButton_.setBounds(bounds.removeFromLeft(64).reduced(3, 8));
}

void PresetBrowser::notifyParameter(int index, float native) {
  if (controller_ && std::isfinite(native)) {
    controller_->setParamNormalized(plugin::parameterId(index),
                                    plugin::nativeToNormalized(index, native));
  }
}

void PresetBrowser::loadSelected() {
  const int selected = listBox_.getSelectedId();
  if (selected <= 0) return;
  const auto& entries = session_->bank().entries();
  if (selected > int(entries.size())) return;
  const auto& entry = entries[size_t(selected - 1)];
  presets::PatchState state;
  if (!session_->bank().load(entry.name, entry.origin, state)) return;
  for (int i = 0; i < core::kParameterCount; ++i) {
    session_->setParameterValue(i, state.values[i]);
    notifyParameter(i, state.values[i]);
  }
  setCurrentName(juce::String(entry.name), false);
}

void PresetBrowser::saveCurrent() {
  auto* fileChooser = new juce::FileChooser(
      "Save user preset as...", juce::File(session_->bank().entries().empty()
                                               ? "~"
                                               : "~"),
      "*.phdpreset", true);
  // Name comes from a modal alert; keep the classic flow: ask for a name.
  auto apply = [this, fileChooser](const juce::FileChooser&) {
    const juce::File file = fileChooser->getResult();
    if (file.getFileName().isEmpty()) {
      delete fileChooser;
      return;
    }
    presets::PatchState state;
    for (int i = 0; i < core::kParameterCount; ++i) {
      state.values[i] = session_->parameterValue(i);
    }
    state.name = file.getFileNameWithoutExtension().toStdString();
    std::string error;
    const bool ok = session_->bank().saveUser(state.name, state, error);
    setCurrentName(juce::String(state.name), !ok);
    refresh();
    delete fileChooser;
  };
  fileChooser->launchAsync(juce::FileBrowserComponent::saveMode |
                               juce::FileBrowserComponent::canSelectFiles,
                           apply);
}

void PresetBrowser::exportCurrent() {
  auto* fileChooser = new juce::FileChooser(
      "Export preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      "*.phdpreset", true);
  auto apply = [this, fileChooser](const juce::FileChooser&) {
    const juce::File file = fileChooser->getResult();
    if (file.getFileName().isEmpty()) {
      delete fileChooser;
      return;
    }
    std::string error;
    session_->bank().exportPreset(currentPresetName_.toStdString(),
                                  file.getFullPathName().toStdString(), error);
    delete fileChooser;
  };
  fileChooser->launchAsync(juce::FileBrowserComponent::saveMode |
                               juce::FileBrowserComponent::canSelectFiles,
                           apply);
}

void PresetBrowser::importFile() {
  auto* fileChooser = new juce::FileChooser(
      "Import preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      "*.phdpreset", true);
  auto apply = [this, fileChooser](const juce::FileChooser&) {
    const juce::File file = fileChooser->getResult();
    if (file.getFileName().isEmpty()) {
      delete fileChooser;
      return;
    }
    std::string imported;
    std::string error;
    if (session_->bank().importPreset(file.getFullPathName().toStdString(), imported, error)) {
      refresh();
      setCurrentName(juce::String(imported), false);
    }
    delete fileChooser;
  };
  fileChooser->launchAsync(juce::FileBrowserComponent::openMode |
                               juce::FileBrowserComponent::canSelectFiles,
                           apply);
}

void PresetBrowser::deleteCurrent() {
  std::string error;
  session_->bank().deleteUser(currentPresetName_.toStdString(), error);
  refresh();
  setCurrentName("Init", false);
}

}  // namespace polyhedra::ui