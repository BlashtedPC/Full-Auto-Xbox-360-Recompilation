#pragma once
#include "accessory_pair_plan.h"

namespace full_auto::wheel {
struct AccessoryOwnerFrame {
  WheelAccessoryTicketV1 wheel{};
  std::uint64_t control_epoch{};
  bool active{};
};
struct AccessoryOwnerSnapshot {
  std::optional<RawAccessoryReadingV1> pedals,shifter;
  bool unchanged_tick{};
};
// All operations on the application owner lane; not a callback under HID locks.
template<class Client> class AccessoryOwnerPump {
 public:
  void Reset(Client& client) {
    if(bound_)client.Disarm();
    bound_=false; wheel_={}; control_=0; last_sample_=next_attempt_=0;
  }
  AccessoryOwnerSnapshot Tick(Client& client,const SavedAccessoryPairs& config,
      AccessoryOwnerFrame frame,std::uint64_t now,auto&& scan) {
    const auto& t=frame.wheel;
    if(!now||!frame.active||!frame.control_epoch||!client.Available()||
        !t.wheel_pad||!t.wheel_connection||!t.wheel_instance||
        (!config.pedals&&!config.shifter)) { Reset(client); return {}; }
    const bool changed=wheel_.wheel_pad!=t.wheel_pad||wheel_.wheel_connection!=t.wheel_connection||
        wheel_.wheel_instance!=t.wheel_instance||control_!=frame.control_epoch;
    if(changed){Reset(client);wheel_=t;control_=frame.control_epoch;}
    if(!bound_) {
      if((next_attempt_&&now<next_attempt_)||epoch_==UINT64_MAX)return {};
      next_attempt_=now<UINT64_MAX-500?now+500:UINT64_MAX;
      const auto plan=PlanAccessoryBindings(config,t,scan(t.wheel_instance),++epoch_);
      const auto p=plan.pedals.selection, s=plan.shifter.selection;
      if((!p&&!s)||!client.Bind(t,p,s))return {};
      bound_=true; pedals_=bool(p); shifter_=bool(s);
    }
    if(now<=last_sample_)return {};
    last_sample_=now;
    AccessoryOwnerSnapshot result{pedals_?client.Read(0):std::nullopt,
                                 shifter_?client.Read(1):std::nullopt};
    if((pedals_&&!result.pedals)||(shifter_&&!result.shifter)) {
      client.Disarm(); bound_=false;
      next_attempt_=now<UINT64_MAX-500?now+500:UINT64_MAX;
    }
    return result;
  }
 private:
  WheelAccessoryTicketV1 wheel_{};
  std::uint64_t control_{},epoch_{},last_sample_{},next_attempt_{};
  bool bound_{},pedals_{},shifter_{};
};
}
