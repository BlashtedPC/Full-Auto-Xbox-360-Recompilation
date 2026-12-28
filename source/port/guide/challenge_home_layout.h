#pragma once
#include <cmath>
#include <optional>
namespace full_auto::challenge_home {
struct Point {float x{}, y{};};
struct Rect {
  Point lo,hi;
  bool Contains(Point p) const {
    return p.x>=lo.x && p.y>=lo.y && p.x<hi.x && p.y<hi.y;
  }
};
struct Layout {Rect card,reward;};
inline std::optional<Layout> Place(Rect viewport,Rect clock,float width,float height,float gap,
                                    bool verified_home,bool active) {
  if (!verified_home || !active || !std::isfinite(width) || !std::isfinite(height) ||
      !std::isfinite(gap) || width<=0 || height<=0 || gap<=0) return {};
  const float right=clock.hi.x, top=clock.hi.y+gap;
  const Layout boxes{{{right-width,top},{right,top+height}},
                     {{right-width,top+height+gap},{right,top+2*height+gap}}};
  if (!(boxes.card.lo.x>=viewport.lo.x+gap && boxes.card.lo.y>=viewport.lo.y+gap &&
        boxes.reward.hi.x<=viewport.hi.x-gap && boxes.reward.hi.y<=viewport.hi.y-gap))
    return {};
  return boxes;
}
}
