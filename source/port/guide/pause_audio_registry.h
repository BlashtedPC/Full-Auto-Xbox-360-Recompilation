#pragma once
#include "pause_settings_slider_guard.h"
#include <array>
#include <cstdint>
#include <optional>
#include <utility>
namespace full_auto::menu {
using AudioSetting=full_auto::qa::SettingsSlotID;
using AudioFrame=full_auto::qa::NativeSliderFrame;
struct AudioMenuOwner {
 uint32_t receiver{},root{},tid{},viewport{};
 uint64_t generation{};
 bool valid() const {return receiver&&root&&tid&&viewport&&generation;}
 bool operator==(const AudioMenuOwner&)const=default;
};
class PauseAudioRegistry {
 struct Row{uint32_t sender{},registry{},object{},typed{};};
 AudioMenuOwner owner_{};
 uint64_t first_fresh_frame_{};
 std::array<Row,2> rows_{};
 static std::optional<size_t> Role(AudioSetting s){
  if(s==AudioSetting::music)return 0;
  if(s==AudioSetting::sfx)return 1;
  return {};
 }
 public:
 void Invalidate(){owner_={};rows_={};first_fresh_frame_=0;}
 bool Begin(AudioMenuOwner o){
  Invalidate();
  if(!o.valid())return false;
  owner_=o;return true;
 }
 template<class Word,class Resolve,class Registry>
 bool RevalidateViewport(AudioMenuOwner before,AudioMenuOwner now,uint64_t sample_time,
      bool real_focus,bool no_modal,Word word,Resolve resolve,Registry registry) {
  if(!before.valid()||!now.valid()||before!=owner_||!sample_time||sample_time<=first_fresh_frame_||
     !real_focus||!no_modal||now.viewport<=before.viewport||
     before.root!=now.root||before.receiver!=now.receiver||before.tid!=now.tid||
     before.generation!=now.generation||now.receiver>UINT32_MAX-296||
     word(now.receiver+4)!=now.root)return false;
  for(uint32_t i=0;i<rows_.size();++i){
   const auto& w=rows_[i];
   if(!w.sender)continue;
   if(word(now.receiver+292+4*i)!=w.sender||
      (w.registry&&registry(w.sender)!=w.registry)||
      (w.object&&resolve(w.sender)!=w.object)){
     Invalidate();
     return false;
   }
  }
  owner_=now;
  first_fresh_frame_=sample_time;
  return true;
 }
 bool Bind(AudioMenuOwner o,AudioSetting id,uint32_t sender){
  const auto i=Role(id);
  if(!o.valid()||o!=owner_||!i||!sender||sender==o.root)return false;
  auto& dst=rows_[*i];
  if((dst.sender&&dst.sender!=sender)||rows_[1-*i].sender==sender){Invalidate();return false;}
  dst.sender=sender;
  return true;
 }
 bool Typed(AudioMenuOwner o,AudioSetting id,uint32_t sender,uint32_t registry,uint32_t object,uint32_t typed){
  const auto i=Role(id);
  if(!o.valid()||o!=owner_||!i||!sender||!registry||!object||!typed||typed>UINT32_MAX-24)return false;
  auto& dst=rows_[*i];
  if(dst.sender!=sender)return false;
  if((dst.registry&&dst.registry!=registry)||(dst.object&&dst.object!=object)||
     (dst.typed&&dst.typed!=typed)||rows_[1-*i].typed==typed){Invalidate();return false;}
  dst={sender,registry,object,typed};return true;
 }
 template<class Word,class Resolve,class Registry>
 std::optional<AudioFrame> Sample(AudioMenuOwner o,AudioSetting id,uint32_t art,
     uint64_t now,uint64_t drawn,const std::array<float,4>& rect,
     bool focus,bool inside_owned_menu,bool visible,bool busy,Word word,Resolve resolve,Registry registry)const{
  const auto i=Role(id);
  if(!o.valid()||o!=owner_||!i||!art||!focus||!inside_owned_menu||!visible||busy||
     o.receiver>UINT32_MAX-296||!drawn||drawn<=first_fresh_frame_||now<drawn||now-drawn>75)return {};
  const auto& w=rows_[*i];
  if(!w.sender||!w.registry||!w.object||!w.typed||
     word(o.receiver+4)!=o.root||word(o.receiver+292+4*static_cast<uint32_t>(*i))!=w.sender||
     resolve(w.sender)!=w.object||registry(w.sender)!=w.registry)return {};
  const auto lo=word(w.typed+16),hi=word(w.typed+20),value=word(w.typed+24);
  const auto [l,t,r,b]=rect;
  if(!lo||!hi||!value||*lo!=0||*hi!=10||*value>10||
     !(l>=0&&r<=1&&t>=0&&b<=1&&r-l>.08f&&b-t>.016f))return {};
  return AudioFrame{{o.root,o.receiver,o.tid,w.sender,art,o.generation,id,o.viewport},
    now,drawn,l,t,r,b,*lo,*hi,*value,1,true,true,true,true,false};
 }
};
}

