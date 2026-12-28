#pragma once
#include "music_guide_mailbox.h"
#include <cstdint>
namespace full_auto::music_guide {
struct MixEvidence {
  std::uint64_t runtime_epoch{},native_music_bank{},worker{},menu_readback_ms{},race_readback_ms{};
  bool menu_muted{},race_muted{},menu_returned{},race_returned{};
  bool Same(const MixEvidence& e) const {
    return runtime_epoch&&native_music_bank&&worker&&runtime_epoch==e.runtime_epoch&&native_music_bank==e.native_music_bank&&worker==e.worker;
  }
  bool Recent(std::uint64_t now) const {
    return menu_readback_ms&&race_readback_ms&&menu_readback_ms<=now&&race_readback_ms<=now&&
        now-menu_readback_ms<=200&&now-race_readback_ms<=200;
  }
};
// Retirement is separate from losing focus, a late/missing sample, or an
// elapsed timeout. The owning runtime must prove the exact previous bank
// worker was destroyed/quiesced before allowing a new engine to take over.
struct RetirementEvidence {
  MixEvidence retired;
  std::uint64_t successor_epoch{};
  bool exact_destruction_edge{}, audio_worker_joined{}, no_voices_from_old_bank{};
};
// Application audio lane only. Mixer snapshots contain attested native
// scope, not user data. Host performs no guest memory writes itself.
template<class Runtime>
class Handoff {
 public:
  explicit Handoff(Runtime& x):rt_(x){}
  Phase Current() const{return state_;}
  std::uint64_t ActiveSequence() const{return active_?active_->sequence:0;}
  void Select(Command command,const MixEvidence& route,std::uint64_t now){
    if(command.selection.kind==Kind::off){
      pending_.reset();Off(now);return;
    }
    if(state_==Phase::restoring||(state_==Phase::failed&&route_.Same(route_))){pending_=command;return;}
    if(!route.Same(route)||!route.Recent(now)||route.menu_muted!=route.race_muted||
       !rt_.PrepareSuspended(command)){if(state_!=Phase::playing)state_=Phase::failed;return;}
    if(state_==Phase::playing){
      if(!route_.Same(route)||!route.menu_muted||!route.race_muted||!rt_.SwitchPreparedStream()){
        pending_=command;Off(now);return;
      }
      active_=command;return;
    }
    if(state_==Phase::music_quiet_requested){pending_=command;Off(now);return;}
    active_=command;route_=route;begin_=now;
    if(rt_.RequestOriginalQuiet(route_))state_=Phase::music_quiet_requested;
    else{rt_.DiscardPrepared();state_=Phase::failed;}
  }
  void Tick(const MixEvidence& ev,std::uint64_t now){
    if(state_==Phase::music_quiet_requested){
      if(!route_.Same(ev)||now<begin_||now-begin_>350){Off(now);return;}
      if(ev.Recent(now)&&ev.menu_muted&&ev.race_muted){
        if(rt_.StartPreparedStream())state_=Phase::playing;
        else Off(now);
      }
      return;
    }
    if(state_==Phase::playing){
      if(!route_.Same(ev)||!ev.Recent(now)||!ev.menu_muted||!ev.race_muted||!rt_.IsStreamHealthy())Off(now);
      return;
    }
    if(state_==Phase::restoring||(state_==Phase::failed&&route_.Same(route_))){
      if(route_.Same(ev)&&ev.Recent(now)&&ev.menu_returned&&ev.race_returned&&!ev.menu_muted&&!ev.race_muted){
        state_=Phase::off;active_.reset();route_={};
        if(auto next=std::exchange(pending_,std::nullopt))Select(*next,ev,now);
      }else if(now>=begin_&&now-begin_>750)state_=Phase::failed; // not "restored"
    }
  }
  bool ConfirmNativeRetired(const RetirementEvidence& proof) {
    if((state_!=Phase::restoring&&state_!=Phase::failed)||!route_.Same(proof.retired)||
       proof.successor_epoch<=route_.runtime_epoch||!proof.exact_destruction_edge||
       !proof.audio_worker_joined||!proof.no_voices_from_old_bank)return false;
    rt_.StopPlayingAndDiscardPrepared();
    active_.reset();pending_.reset();route_={};begin_=0;state_=Phase::off;
    return true;
  }
  void CancelAll(std::uint64_t now){
    pending_.reset();
    Off(now);
  }
  void Off(std::uint64_t now){
    rt_.StopPlayingAndDiscardPrepared();
    if(state_==Phase::restoring)return; // Repeated Off cannot restart its deadline.
    if(state_==Phase::music_quiet_requested||state_==Phase::playing||
       (state_==Phase::failed&&route_.Same(route_))){
      begin_=now;state_=Phase::restoring;
      rt_.RequestOriginalRestore(route_);
    }else{state_=Phase::off;active_.reset();}
  }
 private:
  Runtime& rt_;Phase state_=Phase::off;
  MixEvidence route_{};
  std::uint64_t begin_{};
  std::optional<Command> active_,pending_;
};
}
