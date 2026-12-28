#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace full_auto::custom_music {
struct WorkerScope {
  std::uint64_t engine{}, settings_generation{}, verified_bank{}, worker{};
  friend bool operator==(WorkerScope,WorkerScope)=default;
  bool valid() const {return engine&&settings_generation&&verified_bank&&worker;}
};
struct StockProposal {
  WorkerScope scope{};
  std::uint64_t serial{}, time_ms{};
  std::uint32_t caller{};
  unsigned category{};
  float gain_before{}, argument{};
  bool music_substitution{};
};
enum class HandoverState { idle, waiting, playback, restoring, blocked };
class StockMusicHandover {
 public:
  // Audio owner only, or serialized by the owner. No guest address access.
  void ObserveEngine(WorkerScope next) {
    if(next==scope_)return;
    scope_=next; AdvanceSerial(); covered_={}; seen_={}; off_seen_={}; mask_=0; touched_=0;
    state_=scope_.valid()?HandoverState::idle:HandoverState::blocked;
  }
  bool Select(bool replace,bool prepared_track,bool menu,bool race,std::uint64_t now){
    Update(now);
    if(!replace){BeginReturn(now);return true;}
    if(!prepared_track||!scope_.valid()||!now||(!menu&&!race)||
        (state_!=HandoverState::idle&&state_!=HandoverState::playback))return false;
    const unsigned wanted=(menu?1u:0u)|(race?2u:0u);
    if(state_==HandoverState::playback){
      if(mask_==wanted)return true;
      // Re-arm on the new scene only after the exact old lease restored.
      BeginReturn(now);
      return false;
    }
    for(unsigned i=0;i<2;++i)
      if((wanted&(1u<<i))&&(!seen_[i]||seen_[i]>now||now-seen_[i]>120))return false;
    AdvanceSerial();covered_={};off_seen_={};mask_=wanted;touched_=0;started_=now;
    state_=HandoverState::waiting;
    return true;
  }
  StockProposal Permit(WorkerScope actual,std::uint32_t caller,unsigned category,float stock,std::uint64_t now) {
    Update(now);
    StockProposal p{actual,serial_,now,caller,category,stock,stock,false};
    const auto slot=Slot(caller,category);
    if(!slot||actual!=scope_||!scope_.valid()||!now||!ValidGain(stock))return p;
    if(seen_[*slot]&&now<seen_[*slot])return p;
    seen_[*slot]=now;
    if((state_==HandoverState::waiting||state_==HandoverState::playback)&&(mask_&(1u<<*slot))){
      p.argument=0;p.music_substitution=true;touched_|=1u<<*slot;
    }
    return p;
  }
  bool Readback(StockProposal p,float readback_argument,std::uint64_t now,bool exact_stock_result) {
    Update(now);
    const auto slot=Slot(p.caller,p.category);
    if(!slot||p.scope!=scope_||p.serial!=serial_||!exact_stock_result||p.time_ms>now||
       now-p.time_ms>80||!ValidGain(readback_argument)||!(mask_&(1u<<*slot)))return false;
    if(state_==HandoverState::waiting||state_==HandoverState::playback){
      if(!p.music_substitution||readback_argument!=0.f)return false;
      covered_[*slot]=now;
      if(state_==HandoverState::waiting&&Complete(covered_))state_=HandoverState::playback;
      return true;
    }
    if(state_==HandoverState::restoring){
      if(p.music_substitution||readback_argument!=p.gain_before)return false;
      off_seen_[*slot]=now;
      if(Complete(off_seen_)){mask_=0;touched_=0;state_=HandoverState::idle;}
      return true;
    }
    return false;
  }
  void Update(std::uint64_t now) {
    if(!now)return;
    if(state_==HandoverState::waiting&&(now<started_||now-started_>280)){
      BeginReturn(now);return;
    }
    if(state_==HandoverState::playback){
      for(unsigned i=0;i<2;++i)if((mask_&(1u<<i))&&
          (!covered_[i]||now<covered_[i]||now-covered_[i]>180)){
          BeginReturn(now);return;
      }
    }
    if(state_==HandoverState::restoring&&(now<started_||now-started_>500)){
      mask_=0;touched_=0;state_=HandoverState::blocked;
    }
  }
  HandoverState State() const {return state_;}
  std::uint64_t CurrentSerial() const {return serial_;}
  bool PlayCustom() const {return state_==HandoverState::playback;}
 private:
  static bool ValidGain(float g){return std::isfinite(g)&&g>=0&&g<=1;}
  static std::optional<unsigned> Slot(std::uint32_t lr,unsigned cat){
    if(lr==0x82188444&&cat==3)return 0;
    if(lr==0x82188114&&cat==8)return 1;
    return {};
  }
  bool Complete(const std::array<std::uint64_t,2>& v) const {
    return (!(mask_&1)||v[0])&&(!(mask_&2)||v[1]);
  }
  void BeginReturn(std::uint64_t now){
    if(state_!=HandoverState::waiting&&state_!=HandoverState::playback)return;
    AdvanceSerial();off_seen_={};mask_=touched_;started_=now;
    // An applied substitution may be missing readback; treat every offered zero
    // gain as possibly applied. If not one was offered do not wait for a reset.
    state_=mask_?HandoverState::restoring:HandoverState::idle;
  }
  void AdvanceSerial(){if(++serial_==0)++serial_;}
  WorkerScope scope_{};
  HandoverState state_{HandoverState::idle};
  unsigned mask_{},touched_{};
  std::uint64_t serial_{1},started_{};
  std::array<std::uint64_t,2> covered_{},seen_{},off_seen_{};
};
}

