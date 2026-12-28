#pragma once
#include "accessory_pair_plan.h"
namespace full_auto::wheel {
// UI passes an explicit row selection from its inventory. Never auto-select
// a USB device and never expose/persist temporary SDL handles.
inline std::optional<SavedAccessoryIdentity> SetupIdentity(
    const RawAccessoryCensus& scan, std::uint32_t selected) {
  if(!scan.complete||!selected||scan.count>scan.devices.size())return {};
  std::optional<SavedAccessoryIdentity> id;
  for(unsigned i=0;i<scan.count;++i){
    const auto& d=scan.devices[i];
    if(d.instance!=selected)continue;
    if(id)return {};
    id=SavedAccessoryIdentity{d.vendor,d.product,d.serial};
  }
  if(!id||!id->Valid())return {};
  unsigned count=0;
  for(unsigned i=0;i<scan.count;++i){
    const auto& d=scan.devices[i];
    if(d.vendor==id->vendor&&d.product==id->product&&d.serial==id->serial)++count;
  }
  return count==1?id:std::nullopt;
}
enum class SetupResult { Saved, NoChange, Invalid, DeviceChanged, WriteFailed };
struct SetupRows { std::uint32_t pedals{},shifter{}; };
// Saving a draft is separate from driving authorization. Changed mappings
// must still belong to the exact rows the player saw, at their original
// connection IDs. Explicitly removing an offline pair remains possible.
template<class Store>
SetupResult SaveSetupDraft(Store& file,const SavedAccessoryPairs& prior,const SavedAccessoryPairs& draft,
    SetupRows rows,const RawAccessoryCensus& fresh_scan) {
  if(!draft.Valid())return SetupResult::Invalid;
  const auto before=EncodeAccessoryPairs(prior),next=EncodeAccessoryPairs(draft);
  if(next==before)return SetupResult::NoChange;
  const auto one=[](auto lane){SavedAccessoryPairs single;
    if constexpr(std::is_same_v<decltype(lane),std::optional<SavedPedalPair>>)single.pedals=lane;
    else single.shifter=lane;
    return EncodeAccessoryPairs(single);
  };
  const auto selected=[&](std::uint32_t row,const SavedAccessoryIdentity& expected)
      ->const RawAccessoryCandidate*{
    const auto current=SetupIdentity(fresh_scan,row);
    if(!current||current->vendor!=expected.vendor||current->product!=expected.product||
       current->serial!=expected.serial)return nullptr;
    for(unsigned i=0;i<fresh_scan.count;++i)
      if(fresh_scan.devices[i].instance==row)return &fresh_scan.devices[i];
    return nullptr;
  };
  if(draft.pedals&&one(prior.pedals)!=one(draft.pedals)){
    const auto& p=*draft.pedals;const auto* d=selected(rows.pedals,p.device);
    if(!d||p.brake_axis>=d->axes||p.gas_axis>=d->axes)return SetupResult::DeviceChanged;
  }
  if(draft.shifter&&one(prior.shifter)!=one(draft.shifter)){
    const auto& s=*draft.shifter;const auto* d=selected(rows.shifter,s.device);
    if(!d||s.up>=d->buttons||s.down>=d->buttons)return SetupResult::DeviceChanged;
  }
  return file.Save(draft)?SetupResult::Saved:SetupResult::WriteFailed;
}
}
