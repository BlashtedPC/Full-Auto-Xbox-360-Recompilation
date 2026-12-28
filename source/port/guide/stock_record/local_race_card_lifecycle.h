#pragma once
#include "local_race_card_bridge.h"
namespace full_auto::progression_qa {
// The app owns install/deinstall on its TitleApp lifecycle. The source
// function is process-stable and never closes over a destroyed app instance.
class LocalRaceCardLifecycle {
 public:
  bool Start(std::uint32_t title,std::uint64_t runtime_epoch) {
    const std::lock_guard lock(mutex_);
    if(title!=NativeSaveRoute::kTitle || !runtime_epoch ||
       runtime_epoch<=last_runtime_ || current_runtime_ || revision_==UINT64_MAX)
      return false;
    StockRecordReader expected=nullptr;
    if(!stock_record_source.compare_exchange_strong(expected,&Read,std::memory_order_release))
      return false;
    current_runtime_=runtime_epoch;
    last_runtime_=runtime_epoch;
    if(!bridge_.Rebind({}, {},++revision_)){
      current_runtime_=0;
      expected=&Read;
      (void)stock_record_source.compare_exchange_strong(expected,nullptr);
      return false;
    }
    return true;
  }
  bool SetSelectedLocal(std::uint64_t runtime,std::uint64_t owner,std::uint64_t local_epoch) {
    const std::lock_guard lock(mutex_);
    if(!runtime||runtime!=current_runtime_||!local_epoch||local_epoch<=local_epoch_||
       revision_==UINT64_MAX)return false;
    local_epoch_=local_epoch;
    return bridge_.Rebind({owner,local_epoch,runtime},{},++revision_);
  }
  std::optional<ProfileAssociationFence::Ticket> Ticket(std::uint64_t runtime)const {
    const std::lock_guard lock(mutex_);
    return runtime&&runtime==current_runtime_?bridge_.GetTicket():std::nullopt;
  }
  bool Deliver(const ProfileAssociationFence::Ticket& ticket,IdRevision read_receipt,
               std::string snapshot,NativeSaveRoute::SelectedLease lease,
               NativeSaveRoute::File file,std::uint64_t token,std::uint32_t buffer,
               NativeSaveRoute::Record rec,std::optional<std::size_t> prefix={}) {
    const std::lock_guard lock(mutex_);
    if(!current_runtime_||ticket.local.runtime_epoch!=current_runtime_)return false;
    return bridge_.Accept(ticket,read_receipt,std::move(snapshot),std::move(lease),file,token,buffer,rec,prefix);
  }
  bool Stop(std::uint64_t runtime) {
    const std::lock_guard lock(mutex_);
    if(!runtime||runtime!=current_runtime_)return false;
    current_runtime_=0;local_epoch_=0;
    if(revision_!=UINT64_MAX)(void)bridge_.Rebind({}, {},++revision_);
    StockRecordReader expected=&Read;
    (void)stock_record_source.compare_exchange_strong(expected,nullptr);
    return true;
  }
  bool Finish(const ProfileAssociationFence::Ticket& ticket,NativeSaveRoute::Record record,
              std::uint64_t attempt,StockRecordView before,StockRecordView after) {
    return bridge_.Finish(ticket,record,attempt,before,after);
  }
  bool ConfirmContinuation(const ProfileAssociationFence::Ticket& ticket,
       NativeSaveRoute::Record record,std::uint64_t prior_finish,
       std::uint64_t next_attempt,StockRecordView before)const {
    const std::lock_guard lock(mutex_);
    return current_runtime_&&ticket.local.runtime_epoch==current_runtime_&&
      bridge_.ConfirmContinuation(ticket,record,prior_finish,next_attempt,before);
  }
  static LocalRaceCardLifecycle& Get() {
    // No static-destruction order dependency when app shutdown stops the
    // renderer; owners must still call Stop when the title lifetime ends.
    static auto* const lifetime=new LocalRaceCardLifecycle;
    return *lifetime;
  }
 private:
  LocalRaceCardLifecycle()=default;
  static std::optional<StockRecordView> Read() {
    auto& self=Get();
    const std::lock_guard lock(self.mutex_);
    return self.current_runtime_ ? self.bridge_.View() : std::nullopt;
  }
  mutable std::mutex mutex_;
  LocalRaceCardBridge bridge_;
  std::uint64_t current_runtime_{},last_runtime_{},local_epoch_{},revision_{};
};
}