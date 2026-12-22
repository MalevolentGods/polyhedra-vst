// SPDX-License-Identifier: AGPL-3.0-only
#include <windows.h>

#include <algorithm>
#include <cstring>

#include "pluginterfaces/vst/vsttypes.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/common/pluginview.h"

#include "polyhedra/ui/PluginEditor.h"
#include "polyhedra/ui/PluginView.h"

namespace polyhedra::ui {
namespace {

using namespace Steinberg;

constexpr int kMinWidth = 800;
constexpr int kMinHeight = 520;
constexpr int kMaxWidth = 1600;
constexpr int kMaxHeight = 1040;

class PluginView final : public CPluginView {
 public:
  explicit PluginView(std::shared_ptr<plugin::PluginSession> session, Vst::IEditController* controller)
      : session_(std::move(session)), controller_(controller) {
    rect = {0, 0, 1000, 700};
  }
  ~PluginView() override { detach(); }

  bool onUiThread() const {
    return !systemWindow ||
           GetWindowThreadProcessId(static_cast<HWND>(systemWindow), nullptr) ==
               GetCurrentThreadId();
  }

  void resizeEditor() {
    if (!editor_ || !editor_->getPeer()) return;
    const double scale = editor_->getPeer()->getPlatformScaleFactor();
    editor_->setSize(juce::roundToInt(double(rect.getWidth()) / scale),
                     juce::roundToInt(double(rect.getHeight()) / scale));
  }

  tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override {
    return type && std::strcmp(type, kPlatformTypeHWND) == 0 ? kResultTrue : kResultFalse;
  }

  tresult PLUGIN_API attached(void* parent, FIDString type) override {
    try {
      if (!parent || isAttached() || isPlatformTypeSupported(type) != kResultTrue) {
        return kInvalidArgument;
      }
      if (!IsWindow(static_cast<HWND>(parent)) ||
          GetWindowThreadProcessId(static_cast<HWND>(parent), nullptr) != GetCurrentThreadId()) {
        return kInvalidArgument;
      }
      gui_ = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
      editor_ = std::make_unique<PluginEditor>(session_, controller_);
      editor_->addToDesktop(0, parent);
      if (!editor_->getPeer()) {
        detach();
        return kResultFalse;
      }
      resizeEditor();
      editor_->setVisible(true);
      systemWindow = parent;
      return kResultOk;
    } catch (...) {
      detach();
      return kResultFalse;
    }
  }

  void detach() {
    if (editor_) {
      editor_->setVisible(false);
      editor_->removeFromDesktop();
      editor_.reset();
    }
    systemWindow = nullptr;
    gui_.reset();
  }

  tresult PLUGIN_API removed() override {
    if (!onUiThread()) return kResultFalse;
    detach();
    return kResultOk;
  }

  tresult PLUGIN_API canResize() override { return kResultTrue; }

  tresult PLUGIN_API checkSizeConstraint(ViewRect* value) override {
    if (!value) return kInvalidArgument;
    value->right = value->left + std::clamp(value->getWidth(), kMinWidth, kMaxWidth);
    value->bottom = value->top + std::clamp(value->getHeight(), kMinHeight, kMaxHeight);
    return kResultOk;
  }

  tresult PLUGIN_API onSize(ViewRect* value) override {
    if (!onUiThread() || !value || value->getWidth() < kMinWidth ||
        value->getWidth() > kMaxWidth || value->getHeight() < kMinHeight ||
        value->getHeight() > kMaxHeight) {
      return kInvalidArgument;
    }
    rect = *value;
    if (editor_) resizeEditor();
    return kResultOk;
  }

 private:
  std::shared_ptr<plugin::PluginSession> session_;
  Vst::IEditController* controller_{nullptr};
  std::unique_ptr<juce::ScopedJuceInitialiser_GUI> gui_;
  std::unique_ptr<PluginEditor> editor_;
};

}  // namespace

IPlugView* makePluginView(std::shared_ptr<plugin::PluginSession> session,
                          Vst::IEditController* controller) {
  return session ? new PluginView(std::move(session), controller) : nullptr;
}

}  // namespace polyhedra::ui