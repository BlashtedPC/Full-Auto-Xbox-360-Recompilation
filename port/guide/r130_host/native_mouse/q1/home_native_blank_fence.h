#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
namespace full_auto::menu {
struct HomeNativeBlankFence {
  using Point=std::array<float,2>;
  struct Box{float l{},t{},r{},b{};
    constexpr bool Valid()const{return l>=0&&t>=0&&r<=1&&b<=1&&l<r&&t<b;}
    constexpr bool Contains(Point p)const{return p[0]>=l&&p[0]<=r&&p[1]>=t&&p[1]<=b;}
  };
  struct Paint{std::uint32_t owner{};std::uint64_t at{};Box box{};};
  struct Selection{std::uint32_t owner{};std::uint64_t at{},previous{};};
  std::uint32_t owner{},root{},thread{};
  std::uint64_t view{},focus_at{};
  std::array<Paint,5> cards{},card_faces{};
  std::array<Selection,5> selections{};
  std::array<Paint,4> footer{}; // A/RB artwork and captions
  bool held=false;
  constexpr void Clear(){owner=root=thread=0;view=focus_at=0;cards={};card_faces={};footer={};selections={};}
  constexpr void SetScope(std::uint32_t o,std::uint32_t r,std::uint32_t t,std::uint64_t v,
      std::uint64_t now){
    if(o!=owner||r!=root||t!=thread||v!=view)Clear();
    owner=o;root=r;thread=t;view=v;focus_at=now;
  }
  constexpr void ObserveSelection(unsigned i,std::uint32_t card,std::uint64_t at){
    if(i>=selections.size()||!card||!at)return;
    auto& x=selections[i];
    if(x.owner!=card||!x.at||at<x.at||at-x.at>80){x={card,at,0};return;}
    if(at-x.at>=8){x.previous=x.at;x.at=at;}
  }
  static constexpr bool Fresh(Paint p,std::uint64_t now){
    return p.owner&&p.at&&now>=p.at&&now-p.at<=80&&p.box.Valid();
  }
  // Conservatively reserve the whole top band through the third Home HUD
  // panel. Exact DrawHomeChallenge geometry: 31*scale clock baseline,
  // 6*scale gutter, three 21*scale lines with two intervening 6*scale gaps.
  static constexpr float HudTopReserve(float client_height){
    return client_height>0?112.f*std::clamp(client_height/540.f,.6f,4.f)/client_height:1.f;
  }
  constexpr bool Edge(bool down,bool usable,Point point,std::uint32_t o,std::uint64_t v,
                      std::uint64_t now,float height){
    if(!down){const bool had=held;held=false;return had;}
    if(held)return true;
    if(!usable||!owner||owner!=o||!root||!thread||!view||view!=v||
       !focus_at||now<focus_at||now-focus_at>80||
       !(point[0]>=0&&point[0]<=1&&point[1]>HudTopReserve(height)&&point[1]<=1))return false;
    unsigned found=0,settled=0;
    for(unsigned i=0;i<cards.size();++i){
      const auto& p=cards[i];
      const auto& face=card_faces[i];
      if(!Fresh(p,now)||!Fresh(face,now)||p.owner!=face.owner||
         p.box.Contains(point)||face.box.Contains(point))return false;
      // Keep the complete visual hull (including space between the
      // opaque icon and its authored face) on the original input path.
      const Box union_box{std::min(p.box.l,face.box.l),std::min(p.box.t,face.box.t),
        std::max(p.box.r,face.box.r),std::max(p.box.b,face.box.b)};
      if(union_box.Contains(point))return false;

      for(unsigned j=0;j<i;++j)if(cards[j].owner==p.owner)return false;
      const auto& sel=selections[i];
      if(sel.owner==p.owner&&sel.at&&sel.at<=now&&now-sel.at<=80){
        ++found;
        if(sel.previous&&sel.previous<=sel.at&&sel.at-sel.previous>=8&&sel.at-sel.previous<=80)++settled;
      }
    }
    if(found!=1||settled!=1||footer[0].owner!=footer[1].owner||footer[2].owner!=footer[3].owner||
       footer[0].owner==footer[2].owner)return false;
    for(const auto& p:footer)if(!Fresh(p,now)||p.box.Contains(point))return false;
    return held=true;
  }
};
}
