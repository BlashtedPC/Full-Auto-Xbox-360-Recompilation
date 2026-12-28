#pragma once
#include "stock_display_publisher.h"
#include <mutex>
namespace full_auto::progression_qa {
// Adapts only the proven native retail read -> parser -> stock activation
// sequence. This layer owns no file API, guest hook, ranking, or winner state.
class StockRecordIngress {
 public:
  using Route=NativeSaveRoute;
  struct ReadStage {
    ProfileAssociationFence::Ticket viewer;
    Route::Mount mount;
    Route::Read read;
    std::uint64_t monotonic_ms{},publisher_receipt{};
  };
  bool ObserveRead(LocalRaceCardLifecycle& destination,const ReadStage& r) {
    const std::lock_guard lock(mutex_);
    if(!r.publisher_receipt||!r.monotonic_ms||
       !r.mount.owned_content||!r.mount.open_existing_succeeded||!r.mount.device||
       !r.mount.generation||!r.read.file.object||!r.read.file.object_epoch||
       !r.viewer.local.Ready()||r.mount.effective_owner!=r.viewer.local.stock_owner||
       r.mount.title!=Route::kTitle||!r.read.token||!r.read.start_at_zero||!r.read.complete||
       r.read.file.device!=r.mount.device||r.read.file.generation!=r.mount.generation||
       !r.read.buffer||r.read.transferred!=r.read.requested||!r.read.transferred||
       r.read.transferred>1024*1024||!r.read.file.exact_leaf||!r.read.file.read_access)
      return false;
    if(!Current(destination,r.viewer))return false;
    if(r.viewer.authority_revision>viewer_epoch_){
      viewer_epoch_=r.viewer.authority_revision;
      high_=0;
    }
    if(r.publisher_receipt<=high_)return false;
    high_=r.publisher_receipt;
    parsed_.Clear(); state_.reset();
    accepted_at_=0;
    state_=r;
    return true;
  }
  bool ObserveParser(LocalRaceCardLifecycle& destination,const ProfileAssociationFence::Ticket& viewer, BoundStockCollection::Parsed native,
                     std::uint64_t parser_at,std::uint64_t io_token,std::uint32_t parser_buffer,
                     std::string_view bytes) {
    const std::lock_guard lock(mutex_);
    if(!state_||viewer!=state_->viewer||!Current(destination,viewer)||io_token!=state_->read.token||
       parser_buffer!=state_->read.buffer||accepted_at_||parser_at<state_->monotonic_ms||
       bytes.size()!=state_->read.transferred)
      return false;
    if(parser_at-state_->monotonic_ms>kParserWindowMs){state_.reset();return false;}
    const bool captured=parsed_.Capture(viewer.local.Native(),state_->mount,state_->read,native,
                                      std::string(bytes));
    if(!captured)state_.reset();
    else accepted_at_=parser_at;
    return captured;
  }
  bool ObservePrimaryStart(LocalRaceCardLifecycle& destination,
        const ProfileAssociationFence::Ticket& viewer,BoundStockCollection::Activated native,
        std::uint64_t activation_at) {
    const std::lock_guard lock(mutex_);
    if(!state_||viewer!=state_->viewer||!Current(destination,viewer)||!accepted_at_||activation_at<accepted_at_||
       !native.actual_stock_primary_start||!native.current_owner_verified)return false;
    if(activation_at-accepted_at_>kActivationWindowMs){
      state_.reset();accepted_at_=0;parsed_.Clear();return false;
    }
    const auto receipt=std::exchange(state_,std::nullopt)->publisher_receipt;
    accepted_at_=0;
    return PublishOwnedStockDisplay(destination,viewer,IdRevision{receipt},parsed_,native);
  }
  // The old read lease is consumed. A new read/parser in progress supersedes
  // any continuation of the previously visible native record.
  bool IdleForContinuation(LocalRaceCardLifecycle& destination,
       const ProfileAssociationFence::Ticket& viewer) const {
    const std::lock_guard lock(mutex_);
    return Current(destination,viewer)&&viewer.authority_revision==viewer_epoch_&&
       !state_&&!accepted_at_;
  }
  void Withdraw() {
    const std::lock_guard lock(mutex_);
    state_.reset();accepted_at_=0;parsed_.Clear();
  }
 private:
  bool Current(LocalRaceCardLifecycle& destination,const ProfileAssociationFence::Ticket& viewer) const {
    if(!viewer.authority_revision||viewer.authority_revision<viewer_epoch_)return false;
    const auto active=destination.Ticket(viewer.local.runtime_epoch);
    return active&&*active==viewer;
  }
  static constexpr std::uint64_t kParserWindowMs=750;
  static constexpr std::uint64_t kActivationWindowMs=120000;
  mutable std::mutex mutex_;
  std::optional<ReadStage> state_;
  std::uint64_t viewer_epoch_{},high_{},accepted_at_{};
  BoundStockCollection parsed_;
};
}