#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace full_auto::menu {
struct TrackSliderKey {
  uint32_t root{}, row{}, track{}, thread{}, viewport{};
  uint64_t generation{};
  friend bool operator==(const TrackSliderKey&,const TrackSliderKey&)=default;
};
struct TrackSliderLive {
  TrackSliderKey key;
  uint64_t now{}, draw{};
  int lo{}, hi{}, value{}, step{};
  float x0{}, x1{}, y0{}, y1{};
  bool owns_focus{}, interactive{}, modal{};
};
class TrackSliderTransaction {
  struct Sent { int before, after; uint64_t time; };
  std::optional<TrackSliderLive> origin_;
  std::optional<Sent> sent_;
  uint64_t last_{};
  int goal_{};
  bool pressed_{}, release_owed_{};
  static bool Valid(const TrackSliderLive& f) {
    const auto& id=f.key;
    return id.root&&id.row&&id.track&&id.thread&&id.viewport&&id.generation&&
      f.owns_focus&&f.interactive&&!f.modal&&f.draw&&f.now>=f.draw&&f.now-f.draw<=80&&
      f.lo>=0&&f.hi<=1024&&f.lo<f.hi&&f.step>0&&f.step<=f.hi-f.lo&&
      f.value>=f.lo&&f.value<=f.hi&&(f.value-f.lo)%f.step==0&&(f.hi-f.lo)%f.step==0&&
      f.x0>=0&&f.x0<f.x1&&f.x1<=1&&f.y0>=0&&f.y0<f.y1&&f.y1<=1;
  }
  bool Same(const TrackSliderLive& f) const {
    return origin_&&Valid(f)&&f.now>=last_&&f.key==origin_->key&&
      f.lo==origin_->lo&&f.hi==origin_->hi&&f.step==origin_->step&&
      std::abs(f.x0-origin_->x0)<=.002f&&std::abs(f.x1-origin_->x1)<=.002f&&
      std::abs(f.y0-origin_->y0)<=.002f&&std::abs(f.y1-origin_->y1)<=.002f;
  }
  static int Target(const TrackSliderLive& f,float x) {
    const auto u=std::clamp((x-f.x0)/(f.x1-f.x0),0.f,1.f);
    return f.lo+int(std::lround(u*((f.hi-f.lo)/f.step)))*f.step;
  }
 public:
  // Dropping the action never gives its matching release back to stock.
  void Cancel(){origin_.reset();sent_.reset();pressed_=false;last_=0;}
  bool Down(const TrackSliderLive& f,float x,float y){
    if(release_owed_)return true;
    if(!Valid(f)||!std::isfinite(x)||!std::isfinite(y)||
        x<f.x0||x>f.x1||y<f.y0||y>f.y1)return false;
    Cancel();
    origin_=f; last_=f.now; goal_=Target(f,x);
    pressed_=true;release_owed_=true;return true;
  }
  void Move(const TrackSliderLive& f,float x){
    if(!pressed_)return;
    if(!Same(f)||!std::isfinite(x)){Cancel();return;}
    last_=f.now;goal_=Target(f,x);
  }
  bool Up(const TrackSliderLive& f,float x){
    if(!release_owed_)return false;
    Move(f,x);
    release_owed_=false;pressed_=false;return true;
  }
  enum class Direction : int { left=-1,right=1 };
  std::optional<Direction> Poll(const TrackSliderLive& f,bool native_empty,bool real_input){
    if(!origin_)return {};
    if(!Same(f)||real_input){Cancel();return {};}
    last_=f.now;
    if(sent_){
      if(f.now<sent_->time||f.now-sent_->time>150){Cancel();return {};}
      if(f.value==sent_->before)return {};
      if(f.value!=sent_->after){Cancel();return {};}
      sent_.reset();
    }
    if(f.value==goal_){if(!pressed_)Cancel();return {};}
    if(!native_empty)return {};
    const bool right=goal_>f.value;
    sent_=Sent{f.value,f.value+(right?f.step:-f.step),f.now};
    return right?Direction::right:Direction::left;
  }
};
}
