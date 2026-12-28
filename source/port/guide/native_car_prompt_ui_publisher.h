#pragma once
#include "native_car_badge_wire.h"
#include "native_prompt_edge_picker.h"
#include <array>
#include <cstdint>
#include <mutex>
#include <optional>

namespace full_auto::menu {
struct NativeCarPromptFrame {
 NativePromptPoll poll{};
 std::array<NativeFaceLabel,4> faces{};
 CarPromptBindingRevision keyboard{};
 std::uint64_t typed_car_draw{};
 std::uint64_t artwork_catalog{};
 bool keyboard_selected{};  // UI family selection only; never an input/action.
};
class NativeCarPromptUiPublisher {
 public:
  static constexpr std::uint64_t lease_ms=125;
  void Publish(const NativeCarPromptFrame& frame,std::uint64_t now) {
    std::lock_guard lock(mu_);
    const auto& p=frame.poll;
    if(!now||now<last_||!p.focused||p.guide_open||!p.scope.Valid()||
       !frame.typed_car_draw||frame.typed_car_draw!=p.scope.scene||!frame.artwork_catalog) {
      Invalidate();return;
    }
    if(masked_&&(now-last_>lease_ms||!prior_scope_||*prior_scope_!=p.scope)){
      Invalidate();
    }
    masked_=false;prior_scope_=p.scope;
    if(active_&&(p.scope!=active_->edge.scope||p.selected_pad!=active_->observed_pad||
       p.family!=active_->observed_family||frame.faces!=active_->faces||
       frame.artwork_catalog!=active_->catalog||
       frame.typed_car_draw!=active_->draw))active_.reset();
    last_=now;
    auto e=edges_.Poll(p);
    // The render lease above must still be live for this exact new menu.
    // Last input mode can choose art, but cannot lend a previous draw scope.
    if(!e&&!active_&&frame.keyboard_selected)
      e=PromptEdge{p.scope,PromptDeviceFamily::keyboard,0};
    // The same for a controller, so a new menu does not wait for one more press.
    if(!e&&!active_&&!frame.keyboard_selected&&p.selected_pad){
      const auto pad=Family(p.family);
      if(pad!=BadgeFamily::unsupported&&pad!=BadgeFamily::stock)e=PromptEdge{p.scope,p.family,p.selected_pad};
    }
    if(e){
      if(sequence_==UINT64_MAX){Invalidate();return;}
      const auto f=Family(e->family);
      active_.reset();
      ++sequence_;
      if(f==BadgeFamily::unsupported||f==BadgeFamily::stock)return;
      active_=Published{*e,p.selected_pad,p.family,frame.faces,frame.keyboard,
        frame.typed_car_draw,frame.artwork_catalog,sequence_};
    }
  }
  // Observe actual current UI selection without manufacturing a renderer
  // presenter token. Only closes the bounded exact Home handoff.
  bool KeyboardPublishedFor(const NativePromptScope& scope,std::uint64_t now) const {
    std::lock_guard lock(mu_);
    return !masked_&&active_&&active_->edge.scope==scope&&
      active_->edge.family==PromptDeviceFamily::keyboard&&now>=last_&&now-last_<=lease_ms;
  }
  // A single missing typed draw can suppress rendering without making a
  // physically connected controller look unplugged. No query may succeed
  // until a new live poll of the same scope arrives.
  bool MaskForMissingDraw(std::uint64_t now,std::uint64_t title,std::uint64_t binding) {
    std::lock_guard lock(mu_);
    if(!prior_scope_||!now||now<last_||now-last_>lease_ms||
       prior_scope_->title!=title||prior_scope_->bindings!=binding) {
      Invalidate();return false;
    }
    masked_=true;return true;
  }
  void Reset() {
    std::lock_guard lock(mu_);
    Invalidate();
  }
  std::optional<NativePromptCarSelectionV2> Query(std::uint64_t window,std::uint64_t presenter,
        std::uint64_t now) const {
    std::lock_guard lock(mu_);
    if(masked_||!active_||!window||!presenter||active_->edge.scope.window!=window||now<last_||now-last_>lease_ms)return {};
    const auto& e=active_->edge;
    const auto& s=e.scope;
    const NativePromptSelectionV1 base{sizeof(NativePromptSelectionV1),1,s.title,s.scene,s.window,
       presenter,s.viewport,s.bindings,s.focus,e.selected_pad,active_->sequence,
       static_cast<std::uint32_t>(e.family),kVerifiedPromptEvent};
    const auto family=Family(e.family);
    return BuildCarBadgeIntent(base,family,active_->faces,
           family==BadgeFamily::keyboard?&active_->keyboard:nullptr,active_->draw,active_->catalog);
  }
 private:
  struct Published {
    PromptEdge edge;
    std::uint64_t observed_pad;
    PromptDeviceFamily observed_family;
    std::array<NativeFaceLabel,4> faces;
    CarPromptBindingRevision keyboard;
    std::uint64_t draw,catalog,sequence;
  };
  static BadgeFamily Family(PromptDeviceFamily e) {
    switch(e) {
      case PromptDeviceFamily::playstation:return BadgeFamily::playstation;
      case PromptDeviceFamily::nintendo:return BadgeFamily::nintendo;
      case PromptDeviceFamily::steam:return BadgeFamily::steam;
      case PromptDeviceFamily::keyboard:return BadgeFamily::keyboard;
      case PromptDeviceFamily::xbox:
      case PromptDeviceFamily::stock:return BadgeFamily::stock;
      default:return BadgeFamily::unsupported;
    }
  }
  void Invalidate() { edges_.Reset();active_.reset();prior_scope_.reset();masked_=false;last_=0; }
  mutable std::mutex mu_;
  NativePromptEdgePicker edges_;
  std::optional<NativePromptScope> prior_scope_;
  bool masked_{};
  std::optional<Published> active_;
  std::uint64_t sequence_{},last_{};
};
}

