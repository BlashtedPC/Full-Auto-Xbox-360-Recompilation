#pragma once
#include "pause_audio_registry.h"
#include <array>
#include <cmath>
#include <optional>

namespace full_auto::menu {
struct AdjacentAudioPick {
 struct Box {
   float left{},top{},right{},bottom{};
   bool valid()const {
     return std::isfinite(left)&&std::isfinite(top)&&std::isfinite(right)&&std::isfinite(bottom)&&
       left>=0&&left<right&&right<=1&&top>=0&&top<bottom&&bottom<=1;
   }
   bool has(float x,float y)const{return valid()&&x>left+.002f&&x<right-.002f&&y>top+.002f&&y<bottom-.002f;}
 };
 AudioMenuOwner owner{};
 std::array<unsigned,2> rows{};
 std::array<Box,2> boxes{};
 uint64_t stamped{};
 unsigned focused=2;
 bool usable(uint64_t now)const {
   return owner.valid()&&stamped&&now>=stamped&&now-stamped<=75&&focused<2&&
     rows[0]&&rows[1]&&rows[0]!=rows[1]&&boxes[0].valid()&&boxes[1].valid()&&boxes[0].bottom<boxes[1].top;
 }
};
class AdjacentAudioClick {
 using Family=AdjacentAudioPick;
 struct Pending{Family origin;unsigned target;float x,y;uint64_t start;};
 std::optional<Pending> pending_;
 enum class Phase{idle,pressed,ready,waiting};
 Phase phase_=Phase::idle;
 bool capt_{}; // Even invalidated capture consumes its original release.
 bool Same(const Family& now,uint64_t tick)const {
   return pending_&&now.usable(tick)&&pending_->origin.owner==now.owner&&pending_->origin.rows==now.rows&&
     tick>=pending_->start&&tick-pending_->start<=500;
 }
 public:
 enum class Kind{up,down,apply};
 struct Pulse{Kind kind;float x,y;unsigned target;};
 void Cancel(){pending_.reset();phase_=Phase::idle;}
 bool Captured()const{return capt_;}
 bool Down(const Family& f,uint64_t t,float x,float y){
   if(capt_)return true;
   Cancel();
   if(!f.usable(t))return false;
   const auto to=1u-f.focused;
   if(!f.boxes[to].has(x,y))return false;
   capt_=true;phase_=Phase::pressed;pending_=Pending{f,to,x,y,t};return true;
 }
 void Move(const std::optional<Family>& f,uint64_t t,float x,float y) {
   if(!capt_||phase_!=Phase::pressed||!pending_)return;
   if(!f||!Same(*f,t)||f->focused!=pending_->origin.focused||
      !f->boxes[pending_->target].has(x,y)||std::abs(x-pending_->x)>.012f||std::abs(y-pending_->y)>.012f)
     Cancel();
 }
 bool Up(const std::optional<Family>& f,uint64_t t,float x,float y){
   if(!capt_)return false;
   Move(f,t,x,y);
   capt_=false;
   if(phase_==Phase::pressed&&pending_){phase_=Phase::ready;pending_->x=x;pending_->y=y;}
   return true;
 }
 std::optional<Pulse> Poll(const std::optional<Family>& f,uint64_t t,bool physical_input,bool focused_frame_ready=true) {
   if(!pending_)return {};
   if(physical_input||!f||!Same(*f,t)){Cancel();return {};}
   if(phase_==Phase::pressed){
     if(f->focused!=pending_->origin.focused)Cancel();
     return {};
   }
   if(phase_==Phase::ready){
     if(f->focused!=pending_->origin.focused||!f->boxes[pending_->target].has(pending_->x,pending_->y)){
       Cancel();return {};
     }
     phase_=Phase::waiting;
     return Pulse{pending_->target==0?Kind::up:Kind::down,pending_->x,pending_->y,pending_->target};
   }
   if(phase_!=Phase::waiting||f->focused!=pending_->target||!focused_frame_ready)return {};
   if(!f->boxes[pending_->target].has(pending_->x,pending_->y)){Cancel();return {};}
   const auto p=*pending_;Cancel();
   return Pulse{Kind::apply,p.x,p.y,p.target};
 }
};
}

