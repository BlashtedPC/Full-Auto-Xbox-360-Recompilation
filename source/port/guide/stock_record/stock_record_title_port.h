#pragma once
#include "stock_record_ingress.h"
#include "seasonal_stock_worker.h"
#include <utility>

namespace full_auto::progression_qa {
// Title-lifecycle owner for read-only local display. A Runtime is an opaque,
// exact app-issued epoch, not a guessed address/identity from render state.
class StockRecordTitlePort {
 public:
  struct Scope {
    std::uint64_t epoch{};
    const void* instance{};
    friend bool operator==(const Scope&,const Scope&)=default;
  };
  std::optional<Scope> Start(std::uint32_t title,const void* instance) {
    const std::lock_guard lock(m_);
    if(!instance||current_.epoch||next_==UINT64_MAX||title!=NativeSaveRoute::kTitle)return {};
    Scope key{++next_,instance};
    if(!Life().Start(title,key.epoch))return {};
    current_=key;
    seasonal_stock::NativeOwnerChanged(); // start worker before any native race callback
    return key;
  }
  bool Stop(Scope key) {
    const std::lock_guard lock(m_);
    if(!Current(key))return false;
    current_={};owner_=0;identity_generation_=0;
    seasonal_stock::NativeOwnerChanged();
    ingress_.Withdraw();
    return Life().Stop(key.epoch);
  }
  // Observe only an original, successful SDK primary identity result; pass
  // zero on its explicit loss. Never feed account/remote identities here.
  bool ObserveLocalOwner(Scope key,std::uint64_t observed_owner) {
    const std::lock_guard lock(m_);
    if(!Current(key))return false;
    if(owner_==observed_owner)return true;
    if(identity_generation_==UINT64_MAX)return false;
    const auto generation=identity_generation_+1;
    if(!Life().SetSelectedLocal(key.epoch,observed_owner,generation))return false;
    owner_=observed_owner;
    identity_generation_=generation;
    seasonal_stock::NativeOwnerChanged();
    ingress_.Withdraw();
    return true;
  }
  std::optional<ProfileAssociationFence::Ticket> Ticket(Scope key) const {
    const std::lock_guard lock(m_);
    if(!Current(key)||!owner_)return {};
    const auto active=Life().Ticket(key.epoch);
    return active&&active->local.stock_owner==owner_?active:std::nullopt;
  }
  bool Read(Scope key,const StockRecordIngress::ReadStage& read) {
    const std::lock_guard lock(m_);
    return Current(key)&&owner_&&read.viewer.local.stock_owner==owner_&&
        read.viewer.local.runtime_epoch==key.epoch&&ingress_.ObserveRead(Life(), read);
  }
  bool Parser(Scope key,const ProfileAssociationFence::Ticket& reader,
              BoundStockCollection::Parsed proof,std::uint64_t at,
              std::uint64_t io_token,std::uint32_t buffer,std::string_view bytes) {
    const std::lock_guard lock(m_);
    return Current(key)&&reader.local.stock_owner==owner_&&
        reader.local.runtime_epoch==key.epoch&&
        ingress_.ObserveParser(Life(),reader,proof,at,io_token,buffer,bytes);
  }
  bool Selected(Scope key,const ProfileAssociationFence::Ticket& reader,
                BoundStockCollection::Activated proof,std::uint64_t at) {
    const std::lock_guard lock(m_);
    return Current(key)&&reader.local.stock_owner==owner_&&
        reader.local.runtime_epoch==key.epoch&&ingress_.ObservePrimaryStart(Life(),reader,proof,at);
  }
  bool Finish(Scope key,const ProfileAssociationFence::Ticket& reader,
              NativeSaveRoute::Record record,std::uint64_t attempt,
              StockRecordView before,StockRecordView after) {
    const std::lock_guard lock(m_);
    return Current(key)&&reader.local.stock_owner==owner_&&
      reader.local.runtime_epoch==key.epoch&&Life().Finish(reader,record,attempt,before,after);
  }
  bool ConfirmContinuation(Scope key,const ProfileAssociationFence::Ticket& reader,
       NativeSaveRoute::Record record,std::uint64_t prior_finish,
       std::uint64_t next_attempt,StockRecordView before)const {
    const std::lock_guard lock(m_);
    return Current(key)&&owner_&&reader.local.stock_owner==owner_&&
      reader.local.runtime_epoch==key.epoch&&
      ingress_.IdleForContinuation(Life(),reader)&&
      Life().ConfirmContinuation(reader,record,prior_finish,next_attempt,before);
  }
  bool FinishContinuation(Scope key,const ProfileAssociationFence::Ticket& reader,
       NativeSaveRoute::Record record,std::uint64_t prior_finish,
       std::uint64_t next_attempt,StockRecordView before,StockRecordView after) {
    const std::lock_guard lock(m_);
    return Current(key)&&owner_&&reader.local.stock_owner==owner_&&
      reader.local.runtime_epoch==key.epoch&&ingress_.IdleForContinuation(Life(),reader)&&
      Life().ConfirmContinuation(reader,record,prior_finish,next_attempt,before)&&
      Life().Finish(reader,record,next_attempt,before,after);
  }
 private:
  bool Current(Scope key)const {return key.epoch&&key==current_;}
  static LocalRaceCardLifecycle& Life(){return LocalRaceCardLifecycle::Get();}
  mutable std::mutex m_;
  StockRecordIngress ingress_;
  Scope current_{};
  std::uint64_t next_{},owner_{},identity_generation_{};
};
}

