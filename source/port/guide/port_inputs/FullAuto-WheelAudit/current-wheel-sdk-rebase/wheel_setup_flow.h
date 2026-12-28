#pragma once
#include "wheel_setup_draft.h"
#include "wheel_setup_capture.h"
#include <variant>

namespace full_auto::wheel {
// UI actions and samples run on one owner lane. Begin never changes the
// saved preference; only Save can write it. Close/focus loss cancels capture.
template<class Sampler,class Inventory,class Store>
class WheelSetupFlow {
 public:
  WheelSetupFlow(Sampler& sampler,Inventory& inventory,Store& store)
      :sampler_(sampler),inventory_(inventory),store_(store){}
  ~WheelSetupFlow(){End();}
  WheelSetupFlow(const WheelSetupFlow&)=delete;
  WheelSetupFlow& operator=(const WheelSetupFlow&)=delete;
  void SetVisible(bool shown,bool focused) {
    if(!shown||!focused){End();return;}
    if(active_)return;
    if(auto saved=store_.Load()){base_=*saved;draft_=*saved;active_=true;}
  }
  bool Active()const noexcept{return active_;}
  const SavedAccessoryPairs& Draft()const noexcept{return draft_;}
  std::optional<PedalSetupCapture::Step> PedalStep()const noexcept {
    if(const auto* p=std::get_if<PedalSetupCapture>(&capture_))return p->Next();
    return {};
  }
  std::optional<ShifterSetupCapture::Step> ShifterStep()const noexcept {
    if(const auto* s=std::get_if<ShifterSetupCapture>(&capture_))return s->Next();
    return {};
  }
  bool BeginPedals(std::uint32_t row,unsigned brake,unsigned gas) {
    if(!active_||brake==gas||brake>=16||gas>=16)return false;
    auto id=Select(row);
    if(!id)return false;
    capture_.template emplace<PedalSetupCapture>(std::move(*id),row,epoch_,brake,gas);
    row_=row;return true;
  }
  bool BeginShifter(std::uint32_t row) {
    if(!active_)return false;
    auto id=Select(row);
    if(!id)return false;
    capture_.template emplace<ShifterSetupCapture>(std::move(*id),row,epoch_);
    row_=row;return true;
  }
  bool Capture(std::uint64_t now) {
    if(!active_||!row_)return false;
    const auto reading=sampler_.Sample(epoch_,now,true);
    if(!reading)return false;
    if(auto* p=std::get_if<PedalSetupCapture>(&capture_)){
      if(!p->Capture(*reading,now))return false;
      if(auto pair=p->Finish()){draft_.pedals=std::move(pair);rows_.pedals=row_;CancelCapture();}
      return true;
    }
    if(auto* s=std::get_if<ShifterSetupCapture>(&capture_)){
      if(!s->Capture(*reading,now))return false;
      if(auto pair=s->Finish()){draft_.shifter=std::move(pair);rows_.shifter=row_;CancelCapture();}
      return true;
    }
    return false;
  }
  void CancelCapture() {
    capture_.template emplace<std::monostate>();row_=0;sampler_.Close();
  }
  bool ClearPedals() {
    if(!active_)return false;
    CancelCapture();draft_.pedals.reset();rows_.pedals=0;return true;
  }
  bool ClearShifter() {
    if(!active_)return false;
    CancelCapture();draft_.shifter.reset();rows_.shifter=0;return true;
  }
  SetupResult Save() {
    if(!active_||row_)return SetupResult::Invalid;
    // Do not overwrite settings edited elsewhere since opening this screen.
    const auto on_disk=store_.Load();
    if(!on_disk||EncodeAccessoryPairs(*on_disk)!=EncodeAccessoryPairs(base_))
      return SetupResult::WriteFailed;
    const auto result=SaveSetupDraft(store_,base_,draft_,rows_,inventory_());
    if(result==SetupResult::Saved)base_=draft_;
    return result;
  }
 private:
  std::optional<SavedAccessoryIdentity> Select(std::uint32_t row){
    CancelCapture();
    if(epoch_==UINT64_MAX)return {};
    auto id=SetupIdentity(inventory_(),row);
    if(!id||!sampler_.Open(row,*id,++epoch_,true))return {};
    return id;
  }
  void End() {
    if(!active_)return;
    CancelCapture();active_=false;base_={};draft_={};rows_={};
  }
  Sampler& sampler_;Inventory& inventory_;Store& store_;
  SavedAccessoryPairs base_,draft_;
  SetupRows rows_;
  std::uint32_t row_{};
  std::uint64_t epoch_{};
  bool active_{};
  std::variant<std::monostate,PedalSetupCapture,ShifterSetupCapture> capture_;
};
}
