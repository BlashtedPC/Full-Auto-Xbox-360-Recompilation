#pragma once
#include <algorithm>
#include <array>
#include <string_view>
#include <cstddef>
#include <cstdint>
namespace full_auto::ticker {
inline float Scale(float h) { return std::clamp(h/540.f,.6f,4.f); }
inline bool Fits(float x1,float x2,float s) { return x2-x1>=240*s; }
inline bool VerifiedViewport(float w,float h,float work_w,float work_h) {
 // ImGui is in logical pixels (640x360 at measured 1280x720 physical).
 // Native Home and focus remain verified by the caller; this gate only checks usable drawing bounds.
 return w>=240 && h>=135 && work_w>=240 && work_h>=135 &&
        work_w<=w && work_h<=h && w-work_w<=1.f && h-work_h<=1.f &&
        work_w>=work_h*1.5f && work_w<=work_h*2.4f;
}
inline constexpr std::string_view kFeedbackText="Leave feedback on RecompLauncher or GitHub!";
inline constexpr double kFeedbackSeconds=75.;
template<std::size_t N> constexpr auto DailyOrder(std::uint32_t day) {
 std::array<std::size_t,N> out{};
 for(std::size_t i=0;i<N;++i)out[i]=i;
 auto seed=day^0x738e98abU;
 for(std::size_t remaining=N;remaining>1;--remaining){
   seed=seed*1664525u+1013904223u;
   std::swap(out[remaining-1],out[seed%remaining]);
 }
 return out;
}
struct Time {
 double last=-1, visible=0, next_feedback=kFeedbackSeconds;
 bool first_feedback=true;
 float distance=0;
 void Hide(){last=-1;}
 void Update(double now) {
  const auto d=now-last;
  if(last>=0 && d>0 && d<.5) { visible+=d; distance+=float(34*d); }
  last=now;
 }
 bool Feedback(std::size_t fact_index){
   if(first_feedback){if(fact_index<2)return false;first_feedback=false;}
   else if(visible<next_feedback)return false;
   next_feedback=visible+kFeedbackSeconds;
   return true;
 }
};
inline std::size_t First(std::uint32_t day,std::size_t n) {
 return n ? ((day ^ (day >> 10))*2654435761u)%n : 0;
}
}
