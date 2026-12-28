#pragma once
#include "owned_input_api.h"
#include <mutex>
#include <limits>
namespace full_auto::input_owner::wire {
class Registration {
 public:
  void AnnounceStarted(const void* input_system) {
    const std::lock_guard lock(mutex_);
    if (!live_) live_=input_system;
  }
  void AnnounceStopped(const void* input_system) {
    const std::lock_guard lock(mutex_);
    if (!live_||input_system!=live_) return;
    input_system_=nullptr; current_={}; current2_={}; active_=0; live_=nullptr;
  }
  // Owner must withdraw its token before freeing its context. Step is an
  // input-lane-only memory operation: no reentry, thread waits or real I/O.
  std::uint64_t Install(const void* input_system,const TitleProviderV1& p) {
    const std::lock_guard lock(mutex_);
    if(!input_system||input_system!=live_||active_||p.version!=kVersion||p.bytes!=sizeof(TitleProviderV1)||
       !p.owner||!p.step||(p.allowed_axes&~(WheelX|Pedals))||
       (p.allowed_frontend_bits&~kNativeFrontendBits)||
       serial_==std::numeric_limits<std::uint64_t>::max()) return 0;
    current_=p;input_system_=input_system;active_=++serial_;return active_;
  }
  std::uint64_t Install(const void* input_system,const TitleProviderV2& p) {
    const std::lock_guard lock(mutex_);
    if(!input_system||input_system!=live_||active_||p.version!=kVersion2||
       p.bytes!=sizeof(TitleProviderV2)||!p.owner||!p.step||
       (p.allowed_axes&~(WheelX|Pedals))||
       (p.allowed_frontend_bits&~kNativeFrontendBits)||
       serial_==std::numeric_limits<std::uint64_t>::max()) return 0;
    current2_=p;input_system_=input_system;active_=++serial_;return active_;
  }
  bool Withdraw(const void* input_system,std::uint64_t token) {
    const std::lock_guard lock(mutex_);
    if(!token||token!=active_||input_system!=input_system_)return false;
    current_={};current2_={};input_system_=nullptr;active_=0;return true;
  }
  bool Matches(const void* input_system) {
    const std::lock_guard lock(mutex_);
    return active_&&input_system==input_system_;
  }
  std::optional<InputSample> Apply(const void* input_system,const InputRead& read, InputSample raw,
                                   const void* source_identity=nullptr) {
    const std::lock_guard lock(mutex_);
    if(!active_||input_system!=input_system_||read.synthetic||!read.device)return {};
    const NativeReadV1 get{sizeof(NativeReadV1),kVersion,read.user,read.source_index,
      read.physical_count,(read.focused?Focused:0u)|(read.blocked?Blocked:0u)|
      (read.competing_keyboard?Keyboard:0u)|(read.Eligible()?Eligible:0u),
      read.topology,read.source_revision,read.device,raw.state.buttons,raw.presses,
      raw.state.thumb_lx,raw.state.left_trigger,raw.state.right_trigger};
    NativeEditsV1 put{};put.bytes=sizeof(NativeEditsV1);
    std::uint32_t allowed_axes{};
    std::uint16_t allowed_bits{};
    if(current2_.step) {
      if(!source_identity) return {};
      const NativeReadV2 packet{sizeof(NativeReadV2),kVersion2,get,source_identity};
      if(!current2_.step(current2_.owner,&packet,&put))return {};
      allowed_axes=current2_.allowed_axes; allowed_bits=current2_.allowed_frontend_bits;
    }else{
      if(!current_.step(current_.owner,&get,&put))return {};
      allowed_axes=current_.allowed_axes; allowed_bits=current_.allowed_frontend_bits;
    }
    if(!read.Eligible())return {};
    if(put.bytes!=sizeof(NativeEditsV1)||(put.axes&~allowed_axes)||
       (put.replace_mask&~allowed_bits)||(put.held&~put.replace_mask)||
       (put.pressed&~put.replace_mask))return {};
    if(put.replace_mask) {
      raw.state.buttons=static_cast<std::uint16_t>((raw.state.buttons&~put.replace_mask)|put.held);
      raw.presses=static_cast<std::uint16_t>((raw.presses&~put.replace_mask)|put.pressed);
    }
    if(put.axes&WheelX)raw.state.thumb_lx=put.x;
    if(put.axes&Pedals){raw.state.left_trigger=put.brake;raw.state.right_trigger=put.accelerator;}
    return raw;
  }
 private:
  inline static constexpr std::uint16_t kNativeFrontendBits=
      rex::hid::kPadA|rex::hid::kPadB|rex::hid::kPadBack|rex::hid::kPadRightShoulder|rex::hid::kPadX|rex::hid::kPadY;
  std::mutex mutex_;
  TitleProviderV1 current_{};
  TitleProviderV2 current2_{};
  const void* input_system_{};
  const void* live_{};
  std::uint64_t active_{},serial_{};
};
// This stays within a single privately linked module. Do not export test
// registration or depend on cross-DLL C++ singleton identity.
inline Registration core_registration;
}

