#pragma once
#include "accessory_pair_config.h"
#include "sdl/raw_accessory_wire.h"

namespace full_auto::wheel {
// Run calibration on the application lane, with the exact saved mapping and
// only a current, attested raw pedal report returned by the owner pump.
inline std::optional<full_auto::pedals::IndependentPedalAxes> NormalizeOwnerPedals(
    const SavedPedalPair& map,const RawAccessoryReadingV1& raw) noexcept {
  using namespace full_auto::pedals;
  if(!map.Valid()||raw.bytes!=sizeof(raw)||raw.version!=kAccessoryAbi||
      !raw.instance||!raw.epoch||!raw.sequence||!raw.captured)return {};
  const RawPedalOwner id{raw.instance,raw.epoch};
  return ReadIndependentRawPedals({id,static_cast<std::uint8_t>(map.brake_axis),
      static_cast<std::uint8_t>(map.gas_axis),map.brake,map.gas},id,raw.axes,raw.axes_count,true);
}
struct ScopedPedalValue {
  std::uint64_t epoch{},sequence{},captured{};
  std::uint32_t instance{};
  full_auto::pedals::IndependentPedalAxes axes;
};
// State belongs to the serialized input callback. A held pedal cannot drive
// after a scope or device change until two distinct neutral reports arrive.
class FreshPedalGate {
 public:
  std::optional<full_auto::pedals::IndependentPedalAxes> Apply(
      std::uint64_t scope,const std::optional<ScopedPedalValue>& v,std::uint64_t now) noexcept {
    if(!scope){Disarm();return {};}
    if(scope<scope_)return {};
    if(scope!=scope_){scope_=scope;epoch_=seq_=capture_=0;instance_=0;Disarm();}
    if(!scope||!v||!v->epoch||!v->sequence||!v->instance||!v->captured||
       v->captured>now||now-v->captured>70){Disarm();return {};}
    if(v->epoch<epoch_)return {};
    if(v->epoch>epoch_){
      epoch_=v->epoch;instance_=v->instance;seq_=capture_=0;Disarm();
    }
    if(instance_!=v->instance||v->sequence<seq_||v->captured<capture_)return {};
    if(v->sequence==seq_){
      if(v->captured!=capture_||v->axes.brake!=last_.brake||v->axes.throttle!=last_.throttle){
        Disarm();return {};
      }
      if(neutral_<2)return {};
      return last_;
    }
    if(v->captured<=capture_)return {};
    seq_=v->sequence;capture_=v->captured;last_=v->axes;
    if(neutral_<2){
      if(last_.brake||last_.throttle){Disarm();return {};}
      if(++neutral_<2)return {};
    }
    return last_;
  }
  void Disarm() noexcept {neutral_=0;}
 private:
  std::uint64_t scope_{},epoch_{},seq_{},capture_{};
  std::uint32_t instance_{};
  unsigned neutral_{};
  full_auto::pedals::IndependentPedalAxes last_{};
};
}


