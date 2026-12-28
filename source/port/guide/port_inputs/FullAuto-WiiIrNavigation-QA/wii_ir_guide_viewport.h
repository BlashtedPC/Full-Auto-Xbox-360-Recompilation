#pragma once
#include "wii_ir_calibration_flow.h"
#include <algorithm>

namespace full_auto::wii {
struct GuideViewport {
  float x{},y{},w{},h{};
  bool Valid()const noexcept {
    return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(w)&&std::isfinite(h)&&w>=320&&h>=240&&
           std::isfinite(x+w)&&std::isfinite(y+h);
  }
};
struct GuidePointerFrame {
  struct Pos {float x{},y{},angle{};};
  std::optional<Pos> cursor,click;
  bool claim_a{}, stock_select{};
};
// Does not synthesize Home/D-pad: they already have a stock route in the
// Guide. Keep mouse clicks and stock select mutually exclusive.
inline GuidePointerFrame RouteToGuide(const IrGuideResult& frame,GuideViewport screen,bool guide_visible) {
  if(!guide_visible||!screen.Valid()||!frame.claim_remote_a)return {};
  const auto to_pixel=[&](const std::optional<IrPointer>& p)->std::optional<GuidePointerFrame::Pos>{
    if(!p||!std::isfinite(p->x)||!std::isfinite(p->y)||!std::isfinite(p->tilt_degrees)||
       p->x<0||p->x>1||p->y<0||p->y>1||std::abs(p->tilt_degrees)>50)return {};
    const auto mapped=ProjectWiiPointer(*p,{screen.x,screen.y,screen.w,screen.h});
    if(!mapped)return {};
    return GuidePointerFrame::Pos{mapped->x,mapped->y,mapped->angle};
  };
  GuidePointerFrame out;
  out.claim_a=true;
  out.cursor=to_pixel(frame.action.hover);
  out.click=to_pixel(frame.action.click);
  out.stock_select=frame.action.select&&!frame.action.click;
  return out;
}
}