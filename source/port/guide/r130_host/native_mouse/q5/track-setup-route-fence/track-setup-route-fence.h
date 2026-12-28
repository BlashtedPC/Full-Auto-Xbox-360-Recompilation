#pragma once
#include <cstdint>
#include <optional>
namespace full_auto::menu {
enum class TrackSurface : std::uint8_t { parent, setup };
struct TrackScope {
  TrackSurface surface{};
  std::uint32_t receiver{}, root{}, ui_thread{};
  std::uint64_t generation{};
  friend bool operator==(const TrackScope&,const TrackScope&)=default;
};
struct TrackScopeFrame {
  TrackScope scope{};
  std::uint64_t sampled_ms{};
  bool exact{}, focused{}, active{}, blocked{};
};
// This dispatch fence stores identity receipts only. Native callers must still
// prove the actual selected control and dispatch on their exact UI thread.
class TrackSetupRouteFence {
  std::optional<TrackScopeFrame> current_;
  std::optional<TrackScope> held_, pending_;
  std::uint64_t serial_{}, pending_ms_{};
  static bool sane(const TrackScopeFrame& f) {
    return f.scope.receiver&&f.scope.root&&f.scope.ui_thread&&f.scope.generation&&
         f.sampled_ms&&f.exact&&f.focused&&f.active&&!f.blocked;
  }
  bool current(std::uint64_t now) const {
    return current_&&now>=current_->sampled_ms&&now-current_->sampled_ms<=80;
  }
 public:
  bool Publish(std::uint64_t serial,TrackScopeFrame f) {
    if(!serial||serial<=serial_)return false;
    serial_=serial;
    if(!sane(f)){Invalidate();return true;}
    if(current_&&f.sampled_ms<current_->sampled_ms){Invalidate();return false;}
    if(!current_||current_->scope!=f.scope)pending_.reset();
    current_=f;
    return true;
  }
  void Invalidate(){ current_.reset();pending_.reset(); }
  bool Down(std::uint64_t now,bool one_active_surface,bool affirmative_control) {
    if(held_)return true;
    pending_.reset();
    if(!one_active_surface||!current(now))return false;
    // Neutral capture has no pending stock route. Release is still consumed.
    held_=current_->scope;
    if(affirmative_control)pending_=held_;
    pending_ms_=0;
    return true;
  }
  bool Up(std::uint64_t now,bool same_control) {
    if(!held_)return false;
    if(!same_control||!pending_||*pending_!=*held_||!current(now)||
       current_->scope!=*held_)pending_.reset();
    else pending_ms_=now;
    held_.reset();
    return true;
  }
  bool Drain(TrackScopeFrame native,std::uint64_t now,bool exact_poll,bool competing) {
    if(!pending_ms_)return false;
    const bool okay=pending_&&now>=pending_ms_&&now-pending_ms_<=80&&
      current(now)&&sane(native)&&native.sampled_ms<=now&&now-native.sampled_ms<=80&&
      native.scope==*pending_&&current_->scope==*pending_&&exact_poll&&!competing;
    pending_.reset();pending_ms_=0;
    return okay;
  }
};
}