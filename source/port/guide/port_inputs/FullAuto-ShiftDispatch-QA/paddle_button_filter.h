#pragma once
#include <cstdint>
#include <optional>

namespace full_auto::driving {
struct PaddleBinding {
  std::uint64_t device_instance{}, connection{}, control_epoch{};
  std::uint8_t up{}, down{};
  constexpr bool Valid()const {return device_instance&&connection&&control_epoch&&up!=down&&up<64&&down<64;}
  friend constexpr bool operator==(const PaddleBinding&,const PaddleBinding&)=default;
};
struct PaddleSnapshot {
  std::uint64_t device_instance{}, connection{}, sequence{}, captured_ms{}, bits{};
  bool dedicated_selected_device{};
};
struct PaddleFrame {bool up{},down{};};
class PaddleButtons {
 public:
  static constexpr std::uint64_t kFreshMs=70;
  // Poll after acquiring both raw buttons together. Keyboard, SDL-mapped pads
  // and dedicated wheel paths must not all dispatch this same hardware event.
  std::optional<PaddleFrame> Sample(PaddleBinding binding,const PaddleSnapshot& s,
                                  std::uint64_t now,bool owns_input) {
    if(!binding.Valid()) {armed_=false;return {};}
    if(binding!=binding_){
      if(binding_.Valid()&&
         (binding.control_epoch<binding_.control_epoch||
          (binding.control_epoch==binding_.control_epoch&&binding.connection<=binding_.connection))){
        armed_=false;return {};
      }
      binding_=binding;armed_=false;serial_=last_capture_=0;
    }
    if(!Tick(now,owns_input))return {};
    if(!Owns(s)) return {}; // Other devices must not disrupt the selected controller.
    if(!s.sequence||s.captured_ms>now||now-s.captured_ms>kFreshMs||
       s.captured_ms<last_capture_||s.sequence<serial_){armed_=false;return {};}
    const auto buttons=s.bits&((std::uint64_t{1}<<binding.up)|(std::uint64_t{1}<<binding.down));
    if(s.sequence==serial_){
      if(s.captured_ms!=last_capture_||buttons!=last_bits_)armed_=false;
      return {}; // duplicate must never create a new input frame or edge
    }
    serial_=s.sequence;last_capture_=s.captured_ms;last_bits_=buttons;
    if(!armed_){
      if(!buttons){armed_=true;return PaddleFrame{};}
      return {};
    }
    const bool up=(buttons>>binding.up)&1, down=(buttons>>binding.down)&1;
    if(up&&down){armed_=false;return {};}
    return PaddleFrame{up,down};
  }
  bool Tick(std::uint64_t now,bool owns_input){
    if(now<last_poll_){armed_=false;return false;}
    last_poll_=now;
    if(!owns_input){armed_=false;return false;}
    if(last_capture_&&(now<last_capture_||now-last_capture_>kFreshMs))armed_=false;
    return true;
  }
  void Withdraw(){armed_=false;}
 private:
  bool Owns(const PaddleSnapshot& s)const{
    return s.dedicated_selected_device&&s.device_instance==binding_.device_instance&&
           s.connection==binding_.connection;
  }
  PaddleBinding binding_{};
  std::uint64_t serial_{},last_capture_{},last_poll_{},last_bits_{};
  bool armed_{};
};
}
