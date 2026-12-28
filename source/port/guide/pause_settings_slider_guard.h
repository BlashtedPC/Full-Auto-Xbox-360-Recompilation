#pragma once
#include "pause_settings_slots.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <optional>

namespace full_auto::qa {
struct NativeSliderOwner {
 uint32_t scene{},receiver{},tid{},sender{},track{};
 uint64_t generation{};
 SettingsSlotID slot{};
 uint32_t viewport_epoch{1};
 bool operator==(const NativeSliderOwner&)const=default;
};
struct NativeSliderFrame {
 NativeSliderOwner owner{};
 uint64_t now{},sample{};
 float left{},top{},right{},bottom{};
 unsigned min{},max{},value{},step{};
 bool front{},focused_row{},interactive{},host_focus{},modal{};
};
class NativeSliderDrag {
 std::optional<NativeSliderOwner> owner_;
 std::optional<unsigned> goal_;
 std::optional<NativeSliderFrame> origin_;
 uint64_t last_frame_{};
 struct Sent {unsigned before{},expected{};uint64_t time{};};
 std::optional<Sent> sent_;
 bool held_{};
 static bool Current(const NativeSliderFrame& f) {
   const auto& o=f.owner;
   return o.scene&&o.receiver&&o.tid&&o.sender&&o.track&&o.generation&&o.viewport_epoch&&
     (o.slot==SettingsSlotID::music||o.slot==SettingsSlotID::sfx)&&
     f.front&&f.focused_row&&f.interactive&&f.host_focus&&!f.modal&&
     f.sample&&f.now>=f.sample&&f.now-f.sample<=80&&f.max<=1000&&f.min<f.max&&
     f.value>=f.min&&f.value<=f.max&&f.step&&f.step<=f.max-f.min&&
     (f.value-f.min)%f.step==0&&(f.max-f.min)%f.step==0&&
     f.left>=0&&f.left<f.right&&f.right<=1&&f.top>=0&&f.top<f.bottom&&f.bottom<=1;
 }
 bool Same(const NativeSliderFrame& f) const {
   if(!owner_||*owner_!=f.owner||!origin_||f.now<last_frame_||!Current(f))return false;
   const auto& o=*origin_;
   return f.min==o.min&&f.max==o.max&&f.step==o.step&&
     std::abs(f.left-o.left)<=.002f&&std::abs(f.right-o.right)<=.002f&&
     std::abs(f.top-o.top)<=.002f&&std::abs(f.bottom-o.bottom)<=.002f;
 }
 static unsigned Pick(const NativeSliderFrame& f,float x) {
   const float u=std::clamp((x-f.left)/(f.right-f.left),0.0f,1.0f);
   return f.min+static_cast<unsigned>(std::lround(u*((f.max-f.min)/f.step)))*f.step;
 }
 public:
 void Cancel(){owner_.reset();goal_.reset();origin_.reset();sent_.reset();held_=false;last_frame_=0;}
 bool Down(const NativeSliderFrame& f,float x,float y) {
   Cancel();
   if(!Current(f)||!std::isfinite(x)||!std::isfinite(y)||
      x<f.left||x>f.right||y<f.top||y>f.bottom)return false;
   held_=true;owner_=f.owner;origin_=f;goal_=Pick(f,x);last_frame_=f.now;return true;
 }
 bool Move(const NativeSliderFrame& f,float x) {
   if(!held_)return false;
   if(!Same(f)||!std::isfinite(x)){Cancel();return false;}
   goal_=Pick(f,x);last_frame_=f.now;return true;
 }
 bool Up(const NativeSliderFrame& f,float x) {
   if(!Move(f,x))return false;
   held_=false;return true; // complete verified one-step transactions toward the last drag point
 }
 enum class Arrow {left,right};
 std::optional<Arrow> Poll(const NativeSliderFrame& f,bool exact,bool physical_input) {
   if(!goal_)return {};
   if(!Same(f)||physical_input){Cancel();return {};}
   last_frame_=f.now;
   if(sent_) {
     if(f.now<sent_->time||f.now-sent_->time>150){Cancel();return {};}
     if(f.value==sent_->before)return {};
     if(f.value!=sent_->expected){Cancel();return {};}
     sent_.reset();
   }
   if(*goal_==f.value){if(!held_)Cancel();return {};}
   if(!exact)return {};
   if(*goal_>f.value){sent_={f.value,f.value+f.step,f.now};return Arrow::right;}
   sent_={f.value,f.value-f.step,f.now};return Arrow::left;
 }
};
}
