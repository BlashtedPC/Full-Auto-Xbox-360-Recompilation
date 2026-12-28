#pragma once
#include "../car_footer_identity.h"
#include <array>
#include <cmath>
namespace full_auto::menu {
struct CarFooterScope {
  std::uint32_t receiver{},root{},ui_thread{};
  std::uint64_t generation{};
  friend bool operator==(const CarFooterScope&,const CarFooterScope&)=default;
};
struct CarFooterShape {
  CarFooterScope scope;
  std::uint32_t sender{},element{};
  std::uint64_t seen_ms{};
  std::array<float,4> rect;
  bool stock_enabled{}, stock_focus_owned{}, modal{};
};
struct CarFooterTarget {
  CarFooterIntent intent{};
  CarFooterScope scope{};
  uint32_t sender{}, element{};
  friend bool operator==(const CarFooterTarget&,const CarFooterTarget&)=default;
};
class CarFooterPick {
  std::array<std::optional<CarFooterShape>,4> shapes_{};
  CarFooterScope active_{};
  static bool Good(CarFooterScope s){return s.receiver&&s.root&&s.ui_thread&&s.generation;}
 public:
  void PublishScope(CarFooterScope exact){
    if(active_!=exact){active_=exact;shapes_={};}
  }
  bool Observe(CarFooterIntent action,CarFooterShape f) {
    const auto i=static_cast<unsigned>(action);
    if(i>=shapes_.size()||!Good(active_)||f.scope!=active_)return false;
    auto& slot=shapes_[i];
    if(slot&&f.seen_ms<slot->seen_ms)return false;
    const auto& b=f.rect;
    if(!f.stock_enabled||!f.stock_focus_owned||f.modal||!f.sender||!f.element||!f.seen_ms||
       !(b[0]>=0&&b[1]>=0&&b[2]<=1&&b[3]<=1&&b[0]<b[2]&&b[1]<b[3])) {
      slot.reset();
      return false;
    }
    slot=f;
    return true;
  }
  std::optional<CarFooterTarget> Current(CarFooterIntent intent,CarFooterScope confirmed,uint64_t now) const {
    const auto i=static_cast<unsigned>(intent);
    if(!Good(confirmed)||confirmed!=active_||i>=shapes_.size())return {};
    const auto& s=shapes_[i];
    if(!s||now<s->seen_ms||now-s->seen_ms>80)return {};
    return CarFooterTarget{intent,confirmed,s->sender,s->element};
  }
  std::optional<CarFooterTarget> PickTarget(CarFooterScope confirmed,uint64_t now,float x,float y) const {
    if(!Good(confirmed)||confirmed!=active_)return {};
    std::optional<CarFooterTarget> result;
    for(unsigned i=0;i<shapes_.size();++i) {
      const auto& s=shapes_[i];
      const auto hit=Current(static_cast<CarFooterIntent>(i),confirmed,now);
      if(!hit)continue;
      const auto& b=s->rect;
      if(!(x>=b[0]&&x<b[2]&&y>=b[1]&&y<b[3]))continue;
      if(result)return {};
      result=hit;
    }
    return result;
  }
  std::optional<CarFooterIntent> Pick(CarFooterScope confirmed,uint64_t now,float x,float y) const {
    const auto hit=PickTarget(confirmed,now,x,y);
    return hit?std::optional(hit->intent):std::nullopt;
  }
};
}