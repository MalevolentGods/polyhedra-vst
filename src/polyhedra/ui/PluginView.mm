// SPDX-License-Identifier: AGPL-3.0-only
#include "polyhedra/ui/PluginView.h"

#import <Cocoa/Cocoa.h>

#include "pluginterfaces/vst/vsttypes.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "public.sdk/source/common/pluginview.h"

#include "polyhedra/ui/PluginEditor.h"

namespace polyhedra::ui {
namespace {

using namespace Steinberg;
using namespace Steinberg::Vst;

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

  tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override {
    return type && std::strcmp(type, kPlatformTypeNSView) == 0 ? kResultTrue : kResultFalse;
  }

  tresult PLUGIN_API attached(void* parent, FIDString type) override {
    try {
      if (![NSThread isMainThread] || !parent || isAttached() ||
          isPlatformTypeSupported(type) != kResultTrue) {
        return kInvalidArgument;
      }
      if (![(__bridge id)parent isKindOfClass:[NSView class]]) return kInvalidArgument;
      gui_ = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
      editor_ = std::make_unique<PluginEditor>(session_, controller_);
      editor_->setSize(rect.getWidth(), rect.getHeight());
      editor_->addToDesktop(0, parent);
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
    if (![NSThread isMainThread]) return kResultFalse;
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
    if (![NSThread isMainThread] || !value || value->getWidth() < kMinWidth ||
        value->getWidth() > kMaxWidth || value->getHeight() < kMinHeight ||
        value->getHeight() > kMaxHeight) {
      return kInvalidArgument;
    }
    rect = *value;
    if (editor_) editor_->setSize(rect.getWidth(), rect.getHeight());
    return kResultOk;
  }

 private:
  std::shared_ptr<plugin::PluginSession> session_;
  IEditController* controller_{nullptr};
  std::unique_ptr<juce::ScopedJuceInitialiser_GUI> gui_;
  std::unique_ptr<PluginEditor> editor_;
};

}  // namespace

IPlugView* makePluginView(std::shared_ptr<plugin::PluginSession> session,
                          Vst::IEditController* controller) {
  return session ? new PluginView(std::move(session), controller) : nullptr;
}

}  // namespace polyhedra::ui