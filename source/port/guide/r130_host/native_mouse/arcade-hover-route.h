#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
namespace full_auto::arcade {
// One timing for every menu row that follows the mouse.
inline constexpr uint64_t kMenuDwellMs=40,kMenuStepMs=170;
// The row slides under a still pointer. After a hover lands, a new one needs
// a real movement, not a jitter over the card that slid into place.
struct HoverRest{
 std::array<float,2> point{};uint32_t root{};uint64_t view{};bool set{};
 void Arrive(std::array<float,2> p,uint32_t r,uint64_t v){point=p;root=r;view=v;set=true;}
 bool Holds(std::array<float,2> p,uint32_t r,uint64_t v){
  if(set&&(r!=root||v!=view||std::abs(p[0]-point[0])>=.02f||std::abs(p[1]-point[1])>=.03f))set=false;
  return set;
 }
};
enum class HoverStep : uint8_t { left, right };
struct HoverScope{
 uint32_t receiver{},root{},thread{};uint64_t generation{},view{};
 uint32_t cards{},table{},table_bytes{};uintptr_t title{};
 auto operator==(const HoverScope&)const->bool=default;
 explicit operator bool()const{return receiver&&root&&thread&&generation&&view&&cards&&table&&table_bytes&&title;}
};
struct HoverCard{
 uint32_t sender{},element{};
 uint8_t authored=UINT8_MAX; // Arcade Card enum.
 explicit operator bool()const{return sender&&element&&authored<5;}
 auto operator==(const HoverCard&)const->bool=default;
};
struct HoverView{
 HoverScope scope{};HoverCard active{},pointer{};
 bool stock_poll_free{},same_owner{},focus_inside{},target_visible{},latched_nav{};
};
class HoverRoute{
 public:
 static constexpr uint64_t kDwellMs=kMenuDwellMs,kStepMs=kMenuStepMs,kWindowMs=560;
 // Verified via live matrix: right runs PTP, Circuit, Lap, DownBack, Rampage.
 // Do not derive button direction from the animated screen positions.
 static constexpr std::array<uint8_t,5> kRightOrder{1,0,3,2,4};
 // The row does not wrap: it starts at DownAndBack and ends at LapKnockout,
 // so the direction comes from the place in the row, never the short way round.
 static constexpr unsigned kRowStart=3;
 static bool Rightward(unsigned here,unsigned there){return (there+5-kRowStart)%5>(here+5-kRowStart)%5;}
 bool Pending()const{return bool(scope_);}
 auto Point()const{return last_point_;}
 auto Goal()const{return goal_;}
 void Cancel(){scope_={};intent_={};from_={};goal_={};since_=moved_=0;expected_=UINT8_MAX;steps_=0;}
 void Reset(){Cancel();last_input_scope_={};rest_={};}
 void Move(HoverScope scope,std::array<float,2> p,uint64_t now){
  if(!scope||!now||!(p[0]>=0&&p[0]<=1&&p[1]>=0&&p[1]<=1)){Reset();return;}
  if(scope==last_input_scope_&&std::abs(p[0]-last_point_[0])<=.001f&&
      std::abs(p[1]-last_point_[1])<=.001f)return;
  // As on the main menu: a moving pointer keeps the hover it has, so the row
  // follows without waiting for the mouse to stop. Once a step is in flight the
  // cards are moving under the pointer, so finish it first.
  if(Pending()&&scope==scope_){last_point_=p;moved_=now;return;}
  if(scope==last_input_scope_&&rest_.Holds(p,scope.root,scope.view))return;
  Cancel();scope_=last_input_scope_=scope;last_point_=p;moved_=now;
 }
 std::optional<HoverStep> Poll(const HoverView& s,uint64_t now){
  if(!Pending())return {};
  if(!(s.scope==scope_)||!s.stock_poll_free||!s.same_owner||
     now<moved_||now-moved_>kWindowMs){Cancel();return {};}
  if(goal_){
    // Ignore changed geometry under a stationary pointer after the first
    // pulse. Exact same stock target must still live in this carousel.
    if(!s.latched_nav){Cancel();return {};}
    // Root, table and target are still pinned. Missing card evidence is
    // an inert wait, never authorization to emit or choose a new target.
    if(!s.focus_inside||!s.active||s.active.authored==from_.authored)return {};
    if(s.active.authored!=expected_){Cancel();return {};}
    if(s.active.authored==goal_.authored){
      // Count only the original sender+element identity, never an alias.
      rest_.Arrive(last_point_,scope_.root,scope_.view);Cancel();return {};
    }
    if(steps_>=2){Cancel();return {};}
  }else{
    if(!s.focus_inside||!s.active){Cancel();return {};}
    if(!s.pointer||!s.target_visible){intent_={};since_=0;return {};}
    if(s.pointer==s.active){Cancel();return {};}
    if(s.pointer!=intent_){intent_=s.pointer;since_=now;}
    if(now-since_<kDwellMs)return {};
  }
  if(last_step_&&(now<last_step_||now-last_step_<kStepMs))return {};
  const auto target=goal_?goal_:intent_;
  const auto here=Position(s.active.authored), there=Position(target.authored);
  if(here>=5||there>=5||here==there){Cancel();return {};}
  const bool right=Rightward(here,there);
  expected_=kRightOrder[(here+(right?1:4))%5];
  from_=s.active;goal_=target;last_step_=now;++steps_;
  return right?HoverStep::right:HoverStep::left;
 }
 private:
 static unsigned Position(uint8_t id){
  const auto it=std::ranges::find(kRightOrder,id);
  return static_cast<unsigned>(it-kRightOrder.begin());
 }
 HoverScope scope_{},last_input_scope_{};
 std::array<float,2> last_point_{};
 HoverCard intent_{},from_{},goal_{};
 HoverRest rest_{};
 uint64_t moved_{},since_{},last_step_{};
 uint8_t expected_=UINT8_MAX;unsigned steps_{};
};
}