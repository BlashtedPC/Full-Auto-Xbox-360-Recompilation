#pragma once
#include "accessory_owner_pump.h"
#include <algorithm>
namespace full_auto::wheel {
template<class Client> class IndependentAccessoryPump {
 public:
  void Reset(Client& client) {
    for(unsigned i=0;i<lanes_.size();++i) Drop(client,i,0);
    control_=last_sample_=0;wheel_={};
  }
  AccessoryOwnerSnapshot Tick(Client& client,const SavedAccessoryPairs& config,
      AccessoryOwnerFrame frame,std::uint64_t now,auto&& scan) {
    const auto& t=frame.wheel;
    if(!now||!frame.active||!frame.control_epoch||!client.Available()||!config.Valid()||
       t.bytes!=sizeof(t)||t.version!=kAccessoryAbi||t.reserved||
       !t.wheel_pad||!t.wheel_connection||!t.wheel_instance||
       (!config.pedals&&!config.shifter)){Reset(client);return {};}
    if(wheel_.wheel_pad!=t.wheel_pad||wheel_.wheel_connection!=t.wheel_connection||
       wheel_.wheel_instance!=t.wheel_instance||control_!=frame.control_epoch){
      Reset(client);wheel_=t;control_=frame.control_epoch;
    }
    if(now<=last_sample_)return {{},{},true};
    last_sample_=now;
    std::array<bool,2> want{bool(config.pedals),bool(config.shifter)};
    std::array<bool,2> due{};
    for(unsigned i=0;i<lanes_.size();++i){
      auto& l=lanes_[i];
      if(!want[i]){Drop(client,i,0);continue;}
      due[i]=!l.bound&&now>=l.retry;
    }
    if((due[0]||due[1])&&epoch_!=UINT64_MAX){
      const auto plan=PlanAccessoryBindings(config,t,scan(t.wheel_instance),++epoch_);
      const std::array selections{plan.pedals.selection,plan.shifter.selection};
      for(unsigned i=0;i<lanes_.size();++i)if(due[i]){
        auto& l=lanes_[i];
        l.retry=AfterRetry(now);
        if(selections[i])l.bound=client.BindLane(t,i,*selections[i]);
      }
    }
    std::array<std::optional<RawAccessoryReadingV1>,2> report;
    for(unsigned i=0;i<lanes_.size();++i)if(lanes_[i].bound){
      report[i]=client.Read(i);
      if(!report[i])Drop(client,i,AfterRetry(now));
      else last_sample_=std::max(last_sample_,report[i]->captured);
    }
    return {report[0],report[1]};
  }
 private:
  static std::uint64_t AfterRetry(std::uint64_t t)noexcept {return t<UINT64_MAX-500?t+500:UINT64_MAX;}
  void Drop(Client& client,unsigned i,std::uint64_t retry) {
    auto& lane=lanes_[i];
    if(lane.bound)client.ReleaseLane(i);
    lane={false,retry};
  }
  struct Lane {bool bound{};std::uint64_t retry{};};
  std::array<Lane,2> lanes_{};
  WheelAccessoryTicketV1 wheel_{};
  std::uint64_t control_{},epoch_{},last_sample_{};
};
}
