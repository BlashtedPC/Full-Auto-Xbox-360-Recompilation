#pragma once
#include "music_handoff_coordinator.h"
#include "stock_music_handover.h"
#include <array>
#include <mutex>
#include <optional>
namespace full_auto::music_guide {
using full_auto::custom_music::WorkerScope;
using full_auto::custom_music::StockProposal;
using full_auto::custom_music::StockMusicHandover;
class NativeLeasePort {
 public:
  // Caller must already have attested the exact title's loaded native bank,
  // live audio engine, and owning stock mixer thread. An empty value clears.
  void BindNative(WorkerScope scope){
    std::lock_guard lock(m_);
    if(scope_==scope)return;
    scope_=scope;latest_={};live_offer_={};epoch_=Next(epoch_);
    lease_.ObserveEngine(scope);
  }
  struct NativeTicket {StockProposal proposal;std::uint64_t epoch{},native_attempt{};};
  NativeTicket BeforeStockWrite(WorkerScope scope,std::uint32_t caller,unsigned category,float input,
                                std::uint64_t at,bool exact_vetted_call) {
    std::lock_guard lock(m_);
    if(!exact_vetted_call||scope!=scope_||!scope_.valid()||!Slot(caller,category)||
       !std::isfinite(input)||input<0||input>1||!at) {
      return {{scope,0,at,caller,category,input,input,false},epoch_,0};
    }
    const auto next=Next(native_attempt_);
    // Only use the substitution from this exact native call. Its held-lock
    // readback and stock return will arrive on that same native thread.
    auto offer=lease_.Permit(scope,caller,category,input,at);
    native_attempt_=next;
    live_offer_[*Slot(caller,category)]=next;
    return {offer,epoch_,next};
  }
  bool AfterStockReturn(NativeTicket t,float applied,std::uint64_t now,bool native_code_success,
                        bool exact_locked_write_verified) {
    std::lock_guard lock(m_);
    const auto& p=t.proposal;
    const auto i=Slot(p.caller,p.category);
    if(!i||!t.native_attempt||live_offer_[*i]!=t.native_attempt||t.epoch!=epoch_||p.scope!=scope_||
       p.time_ms>now||now-p.time_ms>80||!native_code_success||!exact_locked_write_verified||
       !std::isfinite(applied)||applied!=p.argument)return false;
    live_offer_[*i]=0;
    if(p.serial!=lease_.CurrentSerial())return false;
    const auto previous=latest_[*i];
    const auto state=lease_.State();
    const bool requires_proof=state==full_auto::custom_music::HandoverState::waiting||
        state==full_auto::custom_music::HandoverState::playback||
        state==full_auto::custom_music::HandoverState::restoring;
    if(requires_proof&&!lease_.Readback(p,applied,now,true))return false;
    if(previous.at&&now<previous.at)return false;
    latest_[*i]={now,p.music_substitution,!p.music_substitution};
    return true;
  }
  bool RequestQuiet(const MixEvidence& ev,std::uint64_t now){
    std::lock_guard lock(m_);
    if(!scope_.valid()||!ev.Same(ViewLocked())||!ViewLocked().Recent(now))return false;
    return lease_.Select(true,true,true,true,now);
  }
  bool RequestRestore(const MixEvidence& ev,std::uint64_t now){
    std::lock_guard lock(m_);
    if(!scope_.valid()||!ev.Same(ViewLocked()))return false;
    return lease_.Select(false,false,false,false,now);
  }
  MixEvidence Evidence(std::uint64_t now){
    std::lock_guard lock(m_);
    lease_.Update(now);
    return ViewLocked();
  }
 private:
  struct RouteRead {std::uint64_t at{};bool quiet{},returned{};};
  static std::optional<unsigned> Slot(std::uint32_t lr,unsigned cat){
    if(lr==0x82188444&&cat==3)return 0;
    if(lr==0x82188114&&cat==8)return 1;
    return {};
  }
  static std::uint64_t Next(std::uint64_t n){return n==UINT64_MAX?1:n+1;}
  MixEvidence ViewLocked()const {
    return {scope_.valid()?epoch_:0,scope_.verified_bank,scope_.worker,latest_[0].at,latest_[1].at,
          latest_[0].quiet,latest_[1].quiet,latest_[0].returned,latest_[1].returned};
  }
  std::mutex m_;
  WorkerScope scope_{};
  StockMusicHandover lease_;
  std::array<RouteRead,2> latest_{};
  std::array<std::uint64_t,2> live_offer_{};
  std::uint64_t native_attempt_{},epoch_{};
};
}
