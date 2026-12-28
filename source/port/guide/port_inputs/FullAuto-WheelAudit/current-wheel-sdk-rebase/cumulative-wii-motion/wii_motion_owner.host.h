#pragma once
#include "motion_registry.host.h"
#include <optional>
#include <utility>
namespace full_auto::sdl_origin {
// Called only on the application's input-owner lane. The transport is a
// checked SDK ticket call, not an SDL API and not a driver pointer.
template<class TicketTransport>
class WiiMotionOwner {
  static_assert(noexcept(std::declval<TicketTransport&>()(std::declval<MotionAccessV1&>())));
 public:
  explicit WiiMotionOwner(TicketTransport& sdk):sdk_(sdk){}
  ~WiiMotionOwner(){Withdraw();}
  WiiMotionOwner(const WiiMotionOwner&)=delete;
  WiiMotionOwner& operator=(const WiiMotionOwner&)=delete;
  bool Arm(MotionGrant g) noexcept {
    if(!g)return false;
    if(exact_&&(g.session<exact_->session||
       (g.session==exact_->session&&g.revision<=exact_->revision&&g!=exact_)))return false;
    MotionAccessV1 msg{sizeof(msg),kMotionApiVersion,MotionOperation::Arm,0,g,{}};
    if(!sdk_(msg))return false; // Rejected replacement does not clear a valid route.
    if(exact_&&g!=exact_)Withdraw();
    exact_=g;
    return true;
  }
  std::optional<MotionReport> Read(MotionGrant g,std::uint64_t at) noexcept {
    if(!exact_||*exact_!=g||!at)return {};
    MotionAccessV1 msg{sizeof(msg),kMotionApiVersion,MotionOperation::Read,0,g,{}};
    if(!sdk_(msg)||msg.response.exact!=g||!msg.response.event_ns||!msg.response.capture_ms||
       msg.response.capture_ms>at||at-msg.response.capture_ms>AttestedMotionLane::kFreshMs)return {};
    for(const auto a:msg.response.acceleration)if(!std::isfinite(a))return {};
    return msg.response;
  }
  void Withdraw() noexcept {
    if(!exact_)return;
    MotionAccessV1 msg{sizeof(msg),kMotionApiVersion,MotionOperation::Withdraw,0,*exact_,{}};
    exact_.reset();
    (void)sdk_(msg);
  }
 private:
  TicketTransport& sdk_;
  std::optional<MotionGrant> exact_;
};
}
