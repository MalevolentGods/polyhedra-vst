// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/ui/PresetBrowser.h"

#include "polyhedra/ui/InstrumentStyle.h"

#include <cmath>

#include "polyhedra/plugin/Parameters.h"
#include "polyhedra/platform/Paths.h"
#include "polyhedra/presets/PortablePreset.h"
#include "polyhedra/presets/StateCodec.h"
#include "polyhedra/plugin/Vst3Controller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

namespace polyhedra::ui {

PresetBrowser::PresetBrowser(std::shared_ptr<plugin::PluginSession> session,
                             plugin::Vst3Controller* controller, juce::Component* editor)
    : session_(std::move(session)), controller_(controller), editor_(editor) {
  addAndMakeVisible(listBox_);
  listBox_.setJustificationType(juce::Justification::centred);
  listBox_.onChange = [this] { loadSelected(); };
  for (auto* button : {&loadButton_, &saveButton_, &deleteButton_, &exportButton_,
                       &importButton_}) {
    addAndMakeVisible(*button);
  }
  loadButton_.onClick = [this] { loadSelected(); };
  saveButton_.onClick = [this] { saveCurrent(false); };
  deleteButton_.onClick = [this] { deleteCurrent(); };
  exportButton_.onClick = [this] { saveCurrent(true); };
  importButton_.onClick = [this] { importFile(); };
  addAndMakeVisible(currentName_);
  currentName_.setColour(juce::Label::textColourId, ink::text);
  refresh();
  setCurrentName("Init", false);
  deleteButton_.setEnabled(false);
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
  auto bounds = getLocalBounds().withSizeKeepingCentre(getWidth(), std::max(26, getHeight()*10/19));
  const int actionWidth = getWidth() * 81 / 776;
  currentName_.setBounds(bounds.removeFromLeft(getWidth() * 90 / 776));
  listBox_.setBounds(bounds.removeFromLeft(bounds.getWidth() - 5 * actionWidth).reduced(5, 0));
  for (auto* button : {&loadButton_, &saveButton_, &deleteButton_, &exportButton_, &importButton_})
    button->setBounds(bounds.removeFromLeft(actionWidth).reduced(3, 0));
}

void PresetBrowser::notifyParameter(int index, float native) {
  if (controller_ && std::isfinite(native)) {
    controller_->beginGesture();
    controller_->setParamNormalized(plugin::parameterId(index),
                                    plugin::nativeToNormalized(index, native));
    controller_->endGesture();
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
  userPreset_ = entry.origin == presets::PresetOrigin::User;
  deleteButton_.setEnabled(userPreset_);
  setCurrentName(juce::String(entry.name), false);
}

presets::PatchState PresetBrowser::currentPatch() const {
  presets::PatchState patch;
  const auto origin = userPreset_ ? presets::PresetOrigin::User : presets::PresetOrigin::Factory;
  session_->bank().load(currentPresetName_.toStdString(), origin, patch);
  if (patch.name.empty()) patch.name = currentPresetName_.toStdString();
  for (int i = 0; i < core::kParameterCount; ++i)
    patch.values[i] = session_->parameterValue(i);
  return patch;
}

void PresetBrowser::saveCurrent(bool exportFile) {
  const juce::File bankDirectory(platform::userPresetDirectory());
  const auto directory = exportFile
      ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory) : bankDirectory;
  chooser_ = std::make_unique<juce::FileChooser>(
      exportFile ? "Export preset" : "Save user preset",
      directory.getChildFile(currentPresetName_ + ".phdpreset"), "*.phdpreset", true);
  // Owning the chooser cancels the pending callback when an editor closes.
  chooser_->launchAsync(juce::FileBrowserComponent::saveMode |
                            juce::FileBrowserComponent::canSelectFiles |
                            juce::FileBrowserComponent::warnAboutOverwriting,
                        [this, exportFile, bankDirectory](const juce::FileChooser& chooser) {
    const auto file = chooser.getResult();
    if (file == juce::File{}) return;
    auto patch = currentPatch();
    if (!exportFile) patch.name = file.getFileNameWithoutExtension().toStdString();
    std::string error;
    if (!exportFile && file.getParentDirectory() == bankDirectory &&
        file.getFileExtension() == ".phdpreset") {
      if (session_->bank().saveUser(patch.name, patch, error)) {
        refresh();
        setCurrentName(juce::String(patch.name), false);
        userPreset_ = true;
        deleteButton_.setEnabled(true);
      } else {
        currentName_.setText(error, juce::dontSendNotification);
      }
      return;
    }
    const auto path = file.getFullPathName().toStdString();
    if (presets::writeContainerFile(path, presets::encodeContainer(patch)) !=
        presets::PresetError::None)
      currentName_.setText("Preset write failed", juce::dontSendNotification);
  });
}

void PresetBrowser::importFile() {
  chooser_ = std::make_unique<juce::FileChooser>(
      "Import preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      "*.phdpreset", true);
  chooser_->launchAsync(juce::FileBrowserComponent::openMode |
                            juce::FileBrowserComponent::canSelectFiles,
                        [this](const juce::FileChooser& chooser) {
    const auto file = chooser.getResult();
    if (file == juce::File{}) return;
    std::string imported, error;
    if (!session_->bank().importPreset(file.getFullPathName().toStdString(), imported, error)) {
      currentName_.setText(error, juce::dontSendNotification);
      return;
    }
    refresh();
    int id = 1;
    for (const auto& entry : session_->bank().entries()) {
      if (entry.origin == presets::PresetOrigin::User && entry.name == imported) {
        listBox_.setSelectedId(id, juce::sendNotificationSync);
        break;
      }
      ++id;
    }
  });
}

void PresetBrowser::deleteCurrent() {
  if (!userPreset_) return;
  std::string error;
  if (!session_->bank().deleteUser(currentPresetName_.toStdString(), error)) {
    currentName_.setText(error, juce::dontSendNotification);
    return;
  }
  refresh();
  userPreset_ = false;
  deleteButton_.setEnabled(false);
  setCurrentName("Unsaved", true);
}

}  // namespace polyhedra::ui
