#pragma once
#include <cstdint>
#include <mutex>
#include <optional>
#include <cmath>

namespace full_auto::presented_menu {
struct RectV1 {
 std::uint32_t size{sizeof(RectV1)},abi{1};
 std::uint64_t window{},surface{},generation{},shown_ms{};
 std::uint32_t buffer_w{},buffer_h{};
 std::int32_t x{},y{};
 std::uint32_t w{},h{};
};
constexpr std::uint64_t max_age_ms=120;
inline bool Geometry(const RectV1& q) {
 return q.size==sizeof(RectV1)&&q.abi==1&&q.window&&q.surface&&q.shown_ms&&
    q.buffer_w&&q.buffer_h&&q.buffer_w<=16384&&q.buffer_h<=16384&&
    q.x>=0&&q.y>=0&&q.w&&q.h&&static_cast<std::uint64_t>(q.x)+q.w<=q.buffer_w&&
    static_cast<std::uint64_t>(q.y)+q.h<=q.buffer_h;
}
inline bool SameGeometry(const RectV1& a,const RectV1& b) {
 return a.window==b.window&&a.surface==b.surface&&a.buffer_w==b.buffer_w&&a.buffer_h==b.buffer_h&&
     a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;
}
struct Point{float x,y;std::uint64_t generation;};
inline std::optional<Point> Project(const RectV1& q,std::uint64_t window,std::uint32_t client_w,
    std::uint32_t client_h,std::uint64_t now,float px,float py) {
 if(!Geometry(q)||!q.generation||q.window!=window||q.buffer_w!=client_w||q.buffer_h!=client_h||
    now<q.shown_ms||now-q.shown_ms>max_age_ms||!std::isfinite(px)||!std::isfinite(py))return {};
 const auto x=px-q.x,y=py-q.y;
 if(!(x>=0&&x<q.w&&y>=0&&y<q.h))return {};
 return Point{x/q.w,y/q.h,q.generation};
}
class Publication {
 public:
 void Publish(RectV1 candidate,bool successful_visible_present) {
   std::lock_guard lock(mutex_);
   if(!successful_visible_present||!Geometry(candidate)){
     if(!live_||!candidate.surface||live_->surface==candidate.surface)live_.reset();
     return;
   }
   if(live_&&candidate.shown_ms<live_->shown_ms)return;
   if(!live_||!SameGeometry(*live_,candidate)){
     if(generation_==UINT64_MAX){live_.reset();return;}
     ++generation_;
   }
   candidate.generation=generation_;
   live_=candidate;
 }
 void Retire(std::uint64_t surface) {
   std::lock_guard lock(mutex_);
   if(live_&&live_->surface==surface)live_.reset();
 }
 std::optional<RectV1> Read(std::uint64_t window,std::uint32_t w,std::uint32_t h,std::uint64_t now) {
   std::lock_guard lock(mutex_);
   if(!live_||live_->window!=window||live_->buffer_w!=w||live_->buffer_h!=h||
      now<live_->shown_ms||now-live_->shown_ms>max_age_ms)return {};
   return live_;
 }
 private:
 std::mutex mutex_;
 std::uint64_t generation_{};
 std::optional<RectV1> live_;
};
}

