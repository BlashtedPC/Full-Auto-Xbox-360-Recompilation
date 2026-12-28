#pragma once
#include "accessory_pair_config.h"
#include "raw_accessory_census.h"

namespace full_auto::wheel {
struct AccessoryPairPlan {
  ResolvedAccessory pedals{PairState::Unconfigured,{}};
  ResolvedAccessory shifter{PairState::Unconfigured,{}};
  std::optional<full_auto::pedals::PedalCalibration> calibration;
  std::uint8_t shift_up{},shift_down{};
  bool scan_complete{};
};
inline AccessoryPairPlan PlanAccessoryBindings(const SavedAccessoryPairs& config,
    const WheelAccessoryTicketV1& wheel,const RawAccessoryCensus& scan,std::uint64_t epoch) {
  AccessoryPairPlan plan;
  if(!config.Valid() || !scan.complete || scan.count>scan.devices.size()){
    if(config.pedals)plan.pedals.state=PairState::Invalid;
    if(config.shifter)plan.shifter.state=PairState::Invalid;
    return plan;
  }
  plan.scan_complete=true;
  std::array<AccessoryCandidate,32> candidates{};
  for(unsigned i=0;i<scan.count;++i) {
    const auto& d=scan.devices[i];
    candidates[i]={d.instance,d.vendor,d.product,d.serial,true};
  }
  const std::span<const AccessoryCandidate> all(candidates.data(),scan.count);
  if(config.pedals)plan.pedals=ResolveAccessory(config.pedals->device,wheel,all,epoch,0);
  if(config.shifter)plan.shifter=ResolveAccessory(config.shifter->device,wheel,all,epoch,1);
  RejectSharedAccessory(plan.pedals,plan.shifter);
  const auto find=[&](std::uint32_t instance)->const RawAccessoryCandidate* {
    const RawAccessoryCandidate* found=nullptr;
    for(unsigned i=0;i<scan.count;++i)if(scan.devices[i].instance==instance) {
      if(found)return nullptr;
      found=&scan.devices[i];
    }
    return found;
  };
  if(plan.pedals.selection){
    const auto& p=*config.pedals; const auto& sel=*plan.pedals.selection;
    const auto* d=find(sel.accessory_instance);
    if(!d||p.brake_axis>=d->axes||p.gas_axis>=d->axes)plan.pedals={PairState::Invalid,{}};
    else plan.calibration=full_auto::pedals::PedalCalibration{
      {sel.accessory_instance,epoch},static_cast<std::uint8_t>(p.brake_axis),
      static_cast<std::uint8_t>(p.gas_axis),p.brake,p.gas};
  }
  if(plan.shifter.selection){
    const auto& s=*config.shifter;
    const auto* d=find(plan.shifter.selection->accessory_instance);
    if(!d||s.up>=d->buttons||s.down>=d->buttons)plan.shifter={PairState::Invalid,{}};
    else {plan.shift_up=static_cast<std::uint8_t>(s.up);plan.shift_down=static_cast<std::uint8_t>(s.down);}
  }
  return plan;
}
}
