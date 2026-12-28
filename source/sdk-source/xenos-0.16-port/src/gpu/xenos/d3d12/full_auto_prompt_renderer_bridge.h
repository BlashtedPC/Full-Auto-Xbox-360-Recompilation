#pragma once
#include "native_prompt_input_intent.h"
#include <cstdint>
#include <optional>
#include <type_traits>

namespace full_auto::menu {
// Windows application/renderer exchange, no pointers to title object storage.
// Presenter surface epoch proves that a newly created swapchain cannot reuse
// an earlier native prompt request even with the same HWND.
struct NativePromptSelectionV1 {
 std::uint32_t size{sizeof(NativePromptSelectionV1)};
 std::uint32_t abi{1};
 std::uint64_t title{},scene{},window{},presenter{},viewport{},bindings{},focus{};
 std::uint64_t selected_device{}, sequence{};
 std::uint32_t family{},flags{};
};
static_assert(sizeof(NativePromptSelectionV1)==88);
static_assert(std::is_trivially_copyable_v<NativePromptSelectionV1>);
struct NativePromptRenderScope {
 NativePromptScope input;
 std::uint64_t presenter{};
 bool verified_native_menu{},focused{},overlay{};
};
constexpr std::uint32_t kVerifiedPromptEvent=1;
constexpr std::uint32_t kClearPromptOnBoundary=2;
inline bool MatchPromptScope(const NativePromptSelectionV1& e,const NativePromptRenderScope& draw) {
 const NativePromptScope s{e.title,e.scene,e.window,e.viewport,e.bindings,e.focus};
 return e.size==sizeof(e)&&e.abi==1&&s.Valid()&&s==draw.input&&
   draw.presenter&&e.presenter==draw.presenter&&draw.verified_native_menu&&draw.focused&&!draw.overlay;
}
// This adapter is intentionally opt-in even after a successful startup or UI
// artwork match. Only a verified menu draw of the exact scope may borrow it.
class NativePromptRendererBridge {
 public:
  bool Submit(const NativePromptSelectionV1& e,const NativePromptRenderScope& draw) {
    std::lock_guard lock(mutex_);
    if(!MatchPromptScope(e,draw)||!e.sequence||e.sequence<=watermark_)return false;
    if(e.flags==kClearPromptOnBoundary){
      if(e.family!=static_cast<std::uint32_t>(PromptDeviceFamily::stock)||e.selected_device)return false;
      live_.reset();watermark_=e.sequence;return true;
    }
    const bool keyboard=e.family==static_cast<std::uint32_t>(PromptDeviceFamily::keyboard);
    if(e.flags!=kVerifiedPromptEvent||e.family>static_cast<std::uint32_t>(PromptDeviceFamily::adaptive)||
       e.family==0||keyboard==bool(e.selected_device))return false;
    live_=e;watermark_=e.sequence;return true;
  }
  PromptDeviceFamily Borrow(const NativePromptRenderScope& draw,std::uint64_t selected_device)const {
    std::lock_guard lock(mutex_);
    if(!live_||!MatchPromptScope(*live_,draw))return PromptDeviceFamily::stock;
    const auto family=static_cast<PromptDeviceFamily>(live_->family);
    if(family!=PromptDeviceFamily::keyboard&&live_->selected_device!=selected_device)
      return PromptDeviceFamily::stock;
    return family;
  }
  void Retire(std::uint64_t presenter) {
    std::lock_guard lock(mutex_);
    if(live_&&live_->presenter==presenter)live_.reset();
  }
 private:
  mutable std::mutex mutex_;
  std::uint64_t watermark_{};
  std::optional<NativePromptSelectionV1> live_;
};
}

