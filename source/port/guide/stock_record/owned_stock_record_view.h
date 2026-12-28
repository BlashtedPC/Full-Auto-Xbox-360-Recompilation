#pragma once
#include "profile_association_fence.h"
namespace full_auto::progression_qa {
struct StockRecordView {
  std::uint32_t completed_races{},wins{};
  // This card is expressly separate from authenticated level/ranked views.
  bool operator==(const StockRecordView&)const=default;
};
struct IdRevision {std::uint64_t value{};};
class OwnedStockRecordView {
 public:
  bool Refresh(const ProfileAssociationFence& authority,
      const ProfileAssociationFence::Ticket& viewer,IdRevision rev,
      std::string_view stock_bytes,NativeSaveRoute::SelectedLease&& exact,
      NativeSaveRoute::File file,std::uint64_t read_token,std::uint32_t buffer,
      NativeSaveRoute::Record active,std::optional<std::size_t> native_prefix={}){
    if(!authority.CurrentLocal(viewer)||!rev.value)return false;
    if(!ticket_||*ticket_!=viewer){ticket_=viewer;high_=0;last_finish_=0;visible_.reset();}
    if(rev.value<=high_)return false;
    high_=rev.value;
    auto row=TakeBoundStockStatistics(stock_bytes,std::move(exact),viewer.local.Native(),
                                   file,read_token,buffer,active,native_prefix);
    // Fail closed for the current reading, without accepting a stale
    // callback as permission to clear a newly selected person's card.
    visible_.reset();
    if(!row)return false;
    visible_=Visible{viewer,{row->races,row->wins},active};
    return true;
  }
  std::optional<StockRecordView> Get(const ProfileAssociationFence& authority,
                                    const ProfileAssociationFence::Ticket& viewer)const{
    if(!visible_||visible_->owner!=viewer||!authority.CurrentLocal(viewer))return {};
    return visible_->values;
  }
  bool Finish(const ProfileAssociationFence& authority,const ProfileAssociationFence::Ticket& viewer,
              NativeSaveRoute::Record record,std::uint64_t stock_attempt,
              StockRecordView before,StockRecordView after) {
    if(!visible_||visible_->owner!=viewer||!authority.CurrentLocal(viewer)||
       visible_->record!=record||!record.address||!record.collection_epoch||
       !stock_attempt||stock_attempt<=last_finish_||visible_->values!=before||
       before.completed_races==UINT32_MAX||after.completed_races!=before.completed_races+1||
       after.wins<before.wins||after.wins-before.wins>1||after.wins>after.completed_races)
      return false;
    last_finish_=stock_attempt;
    visible_->values=after;
    return true;
  }
  // Re-arm only the exact record retained after a previously accepted stock
  // finish. Equal counters on another row/profile are not sufficient.
  bool ConfirmContinuation(const ProfileAssociationFence& authority,
       const ProfileAssociationFence::Ticket& viewer,NativeSaveRoute::Record record,
       std::uint64_t prior_finish,std::uint64_t next_attempt,StockRecordView before)const {
    return visible_&&visible_->owner==viewer&&authority.CurrentLocal(viewer)&&
      visible_->record==record&&record.address&&record.collection_epoch&&
      prior_finish&&prior_finish==last_finish_&&next_attempt>prior_finish&&
      visible_->values==before;
  }
  void Withdraw(){visible_.reset();}
 private:
  struct Visible {
    ProfileAssociationFence::Ticket owner;
    StockRecordView values;
    NativeSaveRoute::Record record;
  };
  std::optional<ProfileAssociationFence::Ticket> ticket_;
  std::uint64_t high_{},last_finish_{};
  std::optional<Visible> visible_;
};
}

