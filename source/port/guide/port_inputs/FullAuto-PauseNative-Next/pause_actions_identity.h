#pragma once
#include "pause-resume-identity.h"
#include <limits>

namespace pause_resume_qa {
enum class Action : std::uint8_t {resume,restart,settings,quit};
struct PauseRowBuild {
  Owner proof{};
  Action action{};
  std::uint32_t vector_offset{};
};
constexpr std::optional<Action> SelectableActionAt(std::uint32_t pc) {
  switch(pc) {
  case 0x8211DF58: return Action::resume;
  case 0x8211DFB4: return Action::restart;
  case 0x8211E034: return Action::settings;
  case 0x8211E05C: return Action::quit;
  default: return {};
  }
}
struct VectorView {std::uint32_t base{},used{};};
template<class Word>
constexpr std::optional<VectorView> PauseVector(Word word,std::uint32_t receiver) {
  if(!receiver||receiver>UINT32_MAX-16)return {};
  const auto p=word(receiver+16);
  if(!p||!*p||*p>UINT32_MAX-104)return {};
  const auto used=word(*p+4),capacity=word(*p);
  if(!used||!capacity||*used<12||*used>96||*used%12||*capacity<*used)return {};
  return VectorView{*p,*used};
}
template<class Word>
std::optional<PauseRowBuild> BindPauseSelectable(
    Word word,std::uint32_t pc,std::uint32_t receiver,std::uint32_t root,std::uint32_t result_slot,
    std::uint32_t result,std::uint32_t tid,std::uint64_t generation) {
  const auto action=SelectableActionAt(pc);
  if(!action||!root||result||!tid||!generation||receiver>UINT32_MAX-16||
     word(receiver+4)!=root)return {};
  const auto vec=PauseVector(word,receiver);
  if(!vec)return {};
  const auto offset=vec->used-12;
  if((*action==Action::resume&&offset!=0)||(*action!=Action::resume&&offset==0)||
     result_slot!=vec->base+8+offset)return {};
  const auto child=word(result_slot);
  if(!child||!*child||*child==root)return {};
  return PauseRowBuild{{receiver,root,*child,tid,generation},*action,offset};
}
template<class Word>
bool IsCurrentPauseSelectable(Word word,const PauseRowBuild& entry,
    std::uint32_t thread,std::uint64_t generation) {
  const auto& x=entry.proof;
  if(!thread||thread!=x.ctor_thread||!generation||generation!=x.generation||
     !x.root||!x.child||x.receiver>UINT32_MAX-16||word(x.receiver+4)!=x.root)return false;
  const auto vec=PauseVector(word,x.receiver);
  return vec&&entry.vector_offset%12==0&&entry.vector_offset<vec->used&&
         word(vec->base+8+entry.vector_offset)==x.child;
}
}
