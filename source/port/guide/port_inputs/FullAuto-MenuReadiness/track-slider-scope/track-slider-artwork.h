#pragma once
#include "track-slider-transaction.h"
#include <array>

namespace full_auto::menu {
using SliderPoint=std::array<float,2>;
using SliderQuad=std::array<SliderPoint,4>;
struct SliderArtwork {
  TrackSliderKey key;
  uint32_t leaf{}, parent{}, receiver{};
  uint64_t draw{};
  SliderQuad quad{};
  bool actual_background{}, visible{};
};
struct SliderNativeReadback {
  TrackSliderKey key;
  uint32_t receiver{};
  uint64_t now{};
  int low{},high{},value{},step{};
  bool owns_focus{}, enabled{}, modal{};
};

// The caller supplies exact original widget handles. A moving thumb, label or
// screen rectangle cannot claim that it is the current drawn background.
inline std::optional<TrackSliderLive> MakeTrackSliderLive(const SliderArtwork& art,
                                                          const SliderNativeReadback& native) {
  if (!(art.key==native.key)||!art.leaf||!art.parent||!art.receiver||
      art.receiver!=native.receiver||!art.actual_background||!art.visible||
      !art.draw||native.now<art.draw||native.now-art.draw>80||
      !native.owns_focus||!native.enabled||native.modal)return {};
  const auto& p=art.quad;
  for(const auto& a:p)
    for(float x:a)
      if(!std::isfinite(x)||x<0||x>1)return {};
  constexpr float tolerance=.0005f;
  if(std::abs(p[0][1]-p[1][1])>tolerance||std::abs(p[1][0]-p[2][0])>tolerance||
     std::abs(p[2][1]-p[3][1])>tolerance||std::abs(p[3][0]-p[0][0])>tolerance)return {};
  // Shrink to the innermost edges if rounding moved a projected corner.
  const auto x0=std::max(p[0][0],p[3][0]), x1=std::min(p[1][0],p[2][0]);
  const auto y0=std::max(p[0][1],p[1][1]), y1=std::min(p[2][1],p[3][1]);
  if(x1-x0<=.002f||y1-y0<=.002f)return {};
  return TrackSliderLive{art.key,native.now,art.draw,native.low,native.high,
    native.value,native.step,x0,x1,y0,y1,native.owns_focus,native.enabled,native.modal};
}
}
