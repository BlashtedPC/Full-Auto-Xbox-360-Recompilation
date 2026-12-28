#pragma once
#include <cmath>
namespace full_auto::mouse {
inline bool StillClick(float from_x,float from_y,float x,float y) noexcept {
  const float dx = (from_x-x)*(16.f/9.f), dy=from_y-y;
  // normalized 720p eight-ish pixel tolerance; compare to original down,
  // not each motion step; leaving the radius permanently invalidates the press.
  return dx*dx+dy*dy <= .012f*.012f;
}
}
