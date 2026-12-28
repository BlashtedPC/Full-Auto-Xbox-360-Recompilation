#pragma once
#include "arcade-card-catalog.h"
#include <algorithm>
#include <cmath>

namespace full_auto::arcade {
struct CardVertex {float x{},y{};};
using CardQuad=std::array<CardVertex,4>;
struct CardProjection {
  OwnedCard slot;
  CardQuad control,visual;
  std::uint64_t sampled{};
};
enum class ArcadePickState { missed, found, ambiguous };
struct ArcadePickResult {ArcadePickState state{};std::optional<OwnedCard> card;};
class ArcadeProjectionSet {
 public:
  explicit ArcadeProjectionSet(std::uint32_t scene,std::uint32_t root,std::uint64_t generation)
     : scene_(scene),root_(root),generation_(generation) {}
  bool Observe(const CardProjection& next,std::uint64_t now) {
    const auto idx=static_cast<unsigned>(next.slot.card);
    if(idx>=seen_.size()||!Scoped(next.slot)||!Fresh(next.sampled,now)||
       !sane(next.control)||!sane(next.visual))return false;
    const auto outer=area(next.control), leaf=area(next.visual);
    if(outer<.0001f||leaf<outer*.55f||leaf>outer*1.20f)return false;
    const bool full=leaf>=outer*.90f;
    for(unsigned i=0;i<seen_.size();++i)if(i!=idx&&seen_[i].stable&&
        (seen_[i].frame.slot.sender==next.slot.sender||seen_[i].frame.slot.element==next.slot.element))return false;
    auto& cell=seen_[idx];
    if(cell.stable&&next.sampled<=cell.frame.sampled)return false;
    const bool same_control=cell.stable&&next.slot.sender==cell.frame.slot.sender&&
      next.slot.element==cell.frame.slot.element&&equal(next.control,cell.owner_quad);
    const bool full_owner=same_control&&cell.owner_stamp&&now>=cell.owner_stamp&&now-cell.owner_stamp<=2000;
    if(!full&&(!full_owner||!std::ranges::all_of(next.visual,[&](auto point){
                  return inside(cell.owner_quad,point,.001f)&&inside(next.control,point,.001f);
                }))) return false;
    const bool same=full_owner&&Fresh(cell.frame.sampled,now)&&
       equal(next.control,cell.frame.control)&&(!full||equal(next.visual,cell.owner_visual));
    if(same&&next.sampled-cell.frame.sampled<5)return false;
    const auto stable=same?std::min<unsigned>(3,cell.stable+1):1;
    if(full){cell.owner_quad=next.control;cell.owner_visual=next.visual;cell.owner_stamp=next.sampled;}
    cell.frame=next;
    cell.stable=stable;
    return true;
  }
  // Read-only footer evidence. The matching sender and control must be from
  // a recent validated draw in this exact scene, root and generation.
  bool CurrentFooterCard(const OwnedCard& expected,std::uint64_t now) const {
    const auto index=static_cast<unsigned>(expected.card);
    if(index>=seen_.size()||!Scoped(expected))return false;
    const auto& row=seen_[index];const auto& actual=row.frame.slot;
    return row.stable>=3&&Fresh(row.frame.sampled,now)&&Scoped(actual)&&
      actual.card==expected.card&&actual.sender==expected.sender&&actual.element==expected.element;
  }
  ArcadePickResult Pick(CardVertex point,std::uint64_t now)const {
    if(!sane(point))return {};
    ArcadePickResult result;
    for(const auto& card:seen_){
      if(!card.stable||!Fresh(card.frame.sampled,now))continue;
      const bool contact=inside(card.frame.control,point)||inside(card.frame.visual,point);
      if(!contact)continue;
      if(result.state==ArcadePickState::found||card.stable<3||
         !inside(card.frame.control,point,.004f)||!inside(card.frame.visual,point,.008f))
        return {ArcadePickState::ambiguous,{}};
      result={ArcadePickState::found,card.frame.slot};
    }
    return result;
  }
 private:
  struct Seen{CardProjection frame{};unsigned stable{};CardQuad owner_quad{},owner_visual{};std::uint64_t owner_stamp{};};
  bool Scoped(const OwnedCard& s)const {
    return s.scene&&s.scene==scene_&&s.cards_root&&s.cards_root==root_&&s.sender&&s.element&&
           s.generation&&s.generation==generation_;
  }
  static bool Fresh(std::uint64_t t,std::uint64_t now){return t&&t<=now&&now-t<=100;}
  static bool sane(CardVertex p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::abs(p.x)<=2&&std::abs(p.y)<=2;}
  static bool sane(const CardQuad& q){
    if(!std::ranges::all_of(q,[](auto p){return sane(p);}))return false;
    const auto d=cross(q[0],q[1],q[2]);
    if(std::abs(d)<.000001f)return false;
    for(unsigned i=1;i<q.size();++i){
      const auto other=cross(q[i],q[(i+1)%q.size()],q[(i+2)%q.size()]);
      if(std::abs(other)<.000001f||(other>0)!=(d>0))return false;
    }
    return true;
  }
  static bool equal(const CardQuad&a,const CardQuad&b){
    for(unsigned i=0;i<a.size();++i)if(std::abs(a[i].x-b[i].x)>=.002f||std::abs(a[i].y-b[i].y)>=.002f)return false;
    return true;
  }
  static float cross(CardVertex a,CardVertex b,CardVertex c) {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
  }
  static float area(const CardQuad& q) {
    return std::abs(cross(q[0],q[1],q[2]))+std::abs(cross(q[0],q[2],q[3]));
  }
  static bool inside(const CardQuad& q,CardVertex p,float inset=0) {
    bool pos=false,neg=false;
    for(unsigned i=0;i<q.size();++i){
      const auto a=q[i],b=q[(i+1)%q.size()];
      const auto d=cross(a,b,p);
      if(std::abs(d)<inset*std::hypot(b.x-a.x,b.y-a.y))return false;
      pos|=d>0;neg|=d<0;
    }
    return pos!=neg;
  }
  std::uint32_t scene_,root_;
  std::uint64_t generation_;
  std::array<Seen,rules.size()> seen_{};
};
}