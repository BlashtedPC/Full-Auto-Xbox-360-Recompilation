#pragma once
#include <bit>
#include "accessory_pair_config.h"
#include "sdl/raw_accessory_wire.h"
namespace full_auto::wheel {
// UI submits explicit "capture" actions after the player holds each position.
// The selector already attested the raw device. Do not try to infer an axis
// from a different controller or learn from game input during a race.
class PedalSetupCapture {
 public:
  enum class Step { Rest, Brake, Throttle, VerifyRest, Complete };
  PedalSetupCapture(SavedAccessoryIdentity id,std::uint32_t instance,std::uint64_t epoch,
      unsigned brake,unsigned throttle)
    :id_(std::move(id)),instance_(instance),epoch_(epoch),brake_(brake),throttle_(throttle){}
  Step Next()const noexcept{return stage_;}
  bool Capture(const RawAccessoryReadingV1& r,std::uint64_t now) noexcept {
    if(stage_==Step::Complete||!id_.Valid()||!instance_||!epoch_||
       r.bytes!=sizeof(r)||r.version!=kAccessoryAbi||
       r.instance!=instance_||r.epoch!=epoch_||!r.sequence||r.sequence<=last_seq_||
       !r.captured||r.captured<=last_capture_||r.captured>now||now-r.captured>70||
       brake_==throttle_||r.axes_count>r.axes.size()||brake_>=r.axes_count||throttle_>=r.axes_count)
      return false;
    last_seq_=r.sequence;last_capture_=r.captured;
    const auto brake=r.axes[brake_],gas=r.axes[throttle_];
    auto quiet=[](int resting,int actual){return std::abs(actual-resting)<=2048;};
    switch(stage_){
      case Step::Rest: brake_rest_=brake;gas_rest_=gas;stage_=Step::Brake;return true;
      case Step::Brake:
        if(!quiet(gas_rest_,gas)||!full_auto::pedals::AxisEndpoint{brake_rest_,brake}.Usable())return false;
        brake_pressed_=brake;stage_=Step::Throttle;return true;
      case Step::Throttle:
        if(!quiet(brake_rest_,brake)||!full_auto::pedals::AxisEndpoint{gas_rest_,gas}.Usable())return false;
        gas_pressed_=gas;stage_=Step::VerifyRest;return true;
      case Step::VerifyRest:
        if(!quiet(brake_rest_,brake)||!quiet(gas_rest_,gas))return false;
        stage_=Step::Complete;return true;
      case Step::Complete: return false;
    }
    return false;
  }
  std::optional<SavedPedalPair> Finish()const {
    if(stage_!=Step::Complete)return {};
    return SavedPedalPair{id_,brake_,throttle_,{brake_rest_,brake_pressed_},{gas_rest_,gas_pressed_}};
  }
 private:
  SavedAccessoryIdentity id_;
  std::uint32_t instance_{};
  std::uint64_t epoch_{},last_seq_{},last_capture_{};
  unsigned brake_{},throttle_{};
  std::int16_t brake_rest_{},gas_rest_{},brake_pressed_{},gas_pressed_{};
  Step stage_{Step::Rest};
};
// Sequential shifter setup requires an explicit neutral before each press.
// Capturing a held or multi-button report cannot silently map a gear action.
class ShifterSetupCapture {
 public:
  enum class Step { Rest, Upshift, Release, Downshift, Complete };
  ShifterSetupCapture(SavedAccessoryIdentity id,std::uint32_t instance,std::uint64_t epoch)
      :id_(std::move(id)),instance_(instance),epoch_(epoch){}
  Step Next()const noexcept{return stage_;}
  bool Capture(const RawAccessoryReadingV1& r,std::uint64_t now) noexcept {
    if(stage_==Step::Complete||!id_.Valid()||!instance_||!epoch_||
       r.bytes!=sizeof(r)||r.version!=kAccessoryAbi||r.instance!=instance_||
       r.epoch!=epoch_||!r.sequence||r.sequence<=seq_||!r.captured||
       r.captured<=at_||r.captured>now||now-r.captured>70||
       r.button_count<2||r.button_count>64||
       (r.button_count<64&&(r.buttons>>r.button_count)))return false;
    if(button_count_&&r.button_count!=button_count_)return false;
    seq_=r.sequence;at_=r.captured;button_count_=r.button_count;
    if(stage_==Step::Rest||stage_==Step::Release) {
      if(r.buttons)return false;
      stage_=stage_==Step::Rest?Step::Upshift:Step::Downshift;
      return true;
    }
    if(!std::has_single_bit(r.buttons))return false;
    const auto pressed=static_cast<unsigned>(std::countr_zero(r.buttons));
    if(stage_==Step::Upshift){up_=pressed;stage_=Step::Release;return true;}
    if(pressed==up_)return false;
    down_=pressed;stage_=Step::Complete;return true;
  }
  std::optional<SavedShifterPair> Finish()const {
    if(stage_!=Step::Complete)return {};
    return SavedShifterPair{id_,up_,down_};
  }
 private:
  SavedAccessoryIdentity id_;
  std::uint32_t instance_{};
  std::uint64_t epoch_{},seq_{},at_{};
  unsigned button_count_{},up_{},down_{};
  Step stage_{Step::Rest};
};
}
