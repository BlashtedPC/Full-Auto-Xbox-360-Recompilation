#pragma once
#include "local_race_card_port.h"
#include <mutex>
#include <string>
namespace full_auto::progression_qa {
// One lifetime owner; no file opens, SDK pointers, Windows paths, or raw save
// data cross this UI boundary. Producers prove the underlying receipt.
class LocalRaceCardBridge {
 public:
  bool Rebind(LocalProfileLease current,std::optional<OnlineAssociation> remote,
              std::uint64_t authority_revision) {
    const std::lock_guard lock(mutex_);
    if(!authority_.Update(current,remote,authority_revision))return false;
    reader_.Withdraw();
    return true;
  }
  std::optional<ProfileAssociationFence::Ticket> GetTicket()const{
    const std::lock_guard lock(mutex_);
    return authority_.Current();
  }
  bool Accept(const ProfileAssociationFence::Ticket& ticket,IdRevision rev,
              std::string snapshot,NativeSaveRoute::SelectedLease lease,
              NativeSaveRoute::File pinned_file,std::uint64_t read_token,std::uint32_t buffer,
              NativeSaveRoute::Record record,std::optional<std::size_t> parsed_prefix={}) {
    const std::lock_guard lock(mutex_);
    return reader_.Refresh(authority_,ticket,rev,snapshot,std::move(lease),
                           pinned_file,read_token,buffer,record,parsed_prefix);
  }
  bool Finish(const ProfileAssociationFence::Ticket& ticket,NativeSaveRoute::Record record,
              std::uint64_t attempt,StockRecordView before,StockRecordView after) {
    const std::lock_guard lock(mutex_);
    return reader_.Finish(authority_,ticket,record,attempt,before,after);
  }
  bool ConfirmContinuation(const ProfileAssociationFence::Ticket& ticket,
       NativeSaveRoute::Record record,std::uint64_t prior_finish,
       std::uint64_t next_attempt,StockRecordView before)const {
    const std::lock_guard lock(mutex_);
    return reader_.ConfirmContinuation(authority_,ticket,record,prior_finish,next_attempt,before);
  }
  std::optional<StockRecordView> View()const{
    const std::lock_guard lock(mutex_);
    const auto current=authority_.Current();
    return current?reader_.Get(authority_,*current):std::nullopt;
  }
 private:
  ProfileAssociationFence authority_;
  OwnedStockRecordView reader_;
  mutable std::mutex mutex_;
};
}