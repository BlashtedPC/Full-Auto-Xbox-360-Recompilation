#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace full_auto::menu {
struct SettingsRowScope {
 std::uint32_t receiver{},root{},thread{},viewport{};
 std::uint64_t generation{};
 std::array<std::uint32_t,9> bound{};
 bool Valid()const{
   if(!receiver||!root||!thread||!viewport||!generation)return false;
   for(unsigned i=0;i<bound.size();++i){
     if(!bound[i])return false;
     for(unsigned j=0;j<i;++j)if(bound[j]==bound[i])return false;
   }
   return true;
 }
 bool operator==(const SettingsRowScope&)const=default;
};
struct SettingsRowProof {
 SettingsRowScope owner{};
 std::uint64_t painted{};
 unsigned selected{9};
 bool interactive{},blocked{};
 bool Current(std::uint64_t now)const{
  return owner.Valid()&&interactive&&!blocked&&selected<owner.bound.size()&&painted&&now>=painted&&now-painted<=75;
 }
};

// Direction only. A separate title-specific observer must verify a control's
// actual action and current row before any select/toggle can be emitted.
class SettingsRowNavigator {
 struct Route {
  SettingsRowScope scope;
  unsigned target, observed;
  std::optional<unsigned> waiting_for;
  std::uint64_t started,last_step;
 };
 std::optional<Route> pending_;
 public:
 enum class Pulse {up,down,focused};
 bool Busy()const{return pending_.has_value();}
 void Cancel(){pending_.reset();}
 bool Begin(const SettingsRowProof& f,unsigned target,std::uint64_t now) {
  if(Busy()||!f.Current(now)||target>=f.owner.bound.size())return false;
  pending_=Route{f.owner,target,f.selected,{},now,now};
  return true;
 }
 // Selected-row animation can invalidate one projected frame after a stock step.
 // While it settles we issue no key and keep the same already-verified receiver only.
 bool WaitForDraw(const std::optional<SettingsRowScope>& scope,std::uint64_t now,bool original_native_input){
   if(!pending_||!pending_->waiting_for||original_native_input||!scope||!scope->Valid()||
      *scope!=pending_->scope||now<pending_->last_step||now<pending_->started||
      now-pending_->last_step>175||now-pending_->started>900){Cancel();return false;}
   return true;
 }
 std::optional<Pulse> Poll(const SettingsRowProof& f,std::uint64_t now,bool original_native_input){
  if(!pending_)return {};
  auto& r=*pending_;
  if(original_native_input||!f.Current(now)||f.owner!=r.scope||now<r.last_step||now<r.started||now-r.started>900){
    Cancel();return {};
  }
  if(r.waiting_for){
    if(now-r.last_step>175){Cancel();return {};}
    if(f.selected==r.observed)return {};
    if(f.selected!=*r.waiting_for){Cancel();return {};}
    r.observed=f.selected;
    r.waiting_for.reset();
  } else if(f.selected!=r.observed){Cancel();return {};}
  if(f.selected==r.target){Cancel();return Pulse::focused;}
  const bool down=f.selected<r.target;
  r.waiting_for=down?f.selected+1:f.selected-1;
  r.last_step=now;
  return down?Pulse::down:Pulse::up;
 }
};
}

