// SPDX-License-Identifier: AGPL-3.0-only
// In-editor preset browser (FR-009, FR-010): factory/user listing, save/
// rename/overwrite/delete, portable export/import dialogs.
#pragma once
#include "juce_gui_basics/juce_gui_basics.h"

#include "polyhedra/plugin/PluginSession.h"

namespace polyhedra::plugin { class Vst3Controller; }

namespace polyhedra::ui {

class PresetBrowser final : public juce::Component {
 public:
  PresetBrowser(std::shared_ptr<plugin::PluginSession> session,
                plugin::Vst3Controller* controller, juce::Component* editor);
  void resized() override;

  // Reload the listing from the bank (after import/delete/save).
  void refresh();
  // Display a loaded preset name and dirty state.
  void setCurrentName(const juce::String& name, bool dirty);

 private:
  void loadSelected();
  void saveCurrent(bool exportFile);
  presets::PatchState currentPatch() const;
  void importFile();
  void deleteCurrent();
  void notifyParameter(int index, float native);

  std::shared_ptr<plugin::PluginSession> session_;
  polyhedra::plugin::Vst3Controller* controller_;
  [[maybe_unused]] juce::Component* editor_;

  juce::ComboBox listBox_;
  juce::TextButton loadButton_{"Load"}, saveButton_{"Save"}, deleteButton_{"Delete"};
  juce::TextButton exportButton_{"Export"}, importButton_{"Import"};
  juce::Label currentName_;
  juce::String currentPresetName_{"Init"};
  bool dirty_{false};
  bool userPreset_{false};
  std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace polyhedra::ui
