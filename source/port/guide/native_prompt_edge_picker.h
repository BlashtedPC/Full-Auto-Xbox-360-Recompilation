#pragma once
#include "native_prompt_input_intent.h"
#include <array>
#include <optional>

namespace full_auto::menu {
struct NativePromptPoll {
 NativePromptScope scope;
 std::uint64_t selected_pad{}, pad_buttons{};
 PromptDeviceFamily family{PromptDeviceFamily::stock};
 bool keyboard_pressed{}, mouse_pressed{}, focused{},guide_open{};
};
struct PromptEdge {
 NativePromptScope scope;
 PromptDeviceFamily family;
 std::uint64_t selected_pad;
};
// The Guide poll includes a sample after reconnect and after uncapturing on
// focus change. A held button in the first sample cannot select a prompt.
class NativePromptEdgePicker {
 public:
  std::optional<PromptEdge> Poll(const NativePromptPoll& now) {
    if(!now.focused||now.guide_open||!now.scope.Valid()){Reset();return {};}
    const bool same=prior_&&prior_->scope==now.scope&&prior_->selected_pad==now.selected_pad&&prior_->family==now.family;
    if(!same){previous_=now.pad_buttons;pad_ready_=now.pad_buttons==0;}
    const auto new_pad=now.pad_buttons & ~previous_;
    if(!now.pad_buttons)pad_ready_=true;
    previous_=now.pad_buttons;prior_=now;
    if(now.keyboard_pressed||now.mouse_pressed)
      return PromptEdge{now.scope,PromptDeviceFamily::keyboard,0};
    const auto family=static_cast<std::uint32_t>(now.family);
    if(same&&pad_ready_&&now.selected_pad&&new_pad&&family>=static_cast<std::uint32_t>(PromptDeviceFamily::xbox)&&
      family<=static_cast<std::uint32_t>(PromptDeviceFamily::adaptive))return PromptEdge{now.scope,now.family,now.selected_pad};
    return {};
  }
  void Reset() { prior_.reset();previous_=0;pad_ready_=false; }
 private:
  std::optional<NativePromptPoll> prior_;
  std::uint64_t previous_{};
  bool pad_ready_{};
};
}

