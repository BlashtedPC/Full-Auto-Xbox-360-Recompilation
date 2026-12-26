#pragma once
#include "track_setup_opener_identity.h"
#include <array>
#include <cmath>
#include <optional>
namespace full_auto::menu {
struct TrackSetupRenderSample {
  TrackSetupOpener owner;
  std::uint32_t element{}, artwork{};
  std::uint64_t generation{}, moment_ms{};
  bool exact_ancestry{};
  float authored_w{},authored_h{},effective_alpha{};
  std::array<float,4> bounds{};
};
class TrackSetupOpenProjection {
  std::optional<TrackSetupRenderSample> last_;
  unsigned stable_{};
 public:
  void Reset() {stable_=0;last_.reset();}
  bool Observe(const TrackSetupRenderSample& x) {
    const auto& q=x.bounds;
    const bool current=last_&&last_->owner==x.owner&&last_->element==x.element&&
                       last_->artwork==x.artwork&&last_->generation==x.generation&&
                       x.moment_ms>=last_->moment_ms;
    if(!x.owner.receiver||!x.owner.root||!x.owner.sender||!x.element||!x.artwork||!x.generation||
       !x.moment_ms||!x.exact_ancestry||x.authored_w!=234.f||x.authored_h!=50.f||
       !std::isfinite(x.effective_alpha)||x.effective_alpha<.125f||x.effective_alpha>1||
       !std::isfinite(q[0])||!std::isfinite(q[1])||!std::isfinite(q[2])||!std::isfinite(q[3])||
       q[0]<0||q[1]<0||q[2]>1||q[3]>1||q[0]>=q[2]||q[1]>=q[3]) { if(current)Reset(); return false; }
    bool same=false;
    if(last_) {
      if(x.moment_ms<last_->moment_ms)return false;
      same=last_->owner==x.owner&&last_->element==x.element&&last_->artwork==x.artwork&&
           last_->generation==x.generation&&x.moment_ms-last_->moment_ms<=80;
      for(unsigned i=0;i<4&&same;++i)same=std::abs(x.bounds[i]-last_->bounds[i])<.002f;
      if(same&&x.moment_ms-last_->moment_ms<5)return stable_>=2;
    }
    stable_=same?(stable_>=2?2:stable_+1):0;
    last_=x;
    return stable_>=2;
  }
  std::optional<TrackSetupRenderSample> Resolve(const TrackSetupOpener& current,std::uint32_t current_element,
                                               std::uint64_t generation,std::uint64_t now)const {
    if(!last_||stable_<2||last_->owner!=current||last_->element!=current_element||
       last_->generation!=generation||now<last_->moment_ms||now-last_->moment_ms>80)return {};
    return last_;
  }
};
}
