#pragma once
#include "wii_ir_calibration_flow.h"
#include <imgui.h>

namespace full_auto::wii {
// Original vector glove, with the index fingertip kept at the hit-test
// coordinate when the physical remote rolls. No copied assets.
inline bool PaintWiiGlove(ImDrawList& draw,WiiScreenPointer aim,WiiViewport view,float scale) {
  if(!std::isfinite(aim.x)||!std::isfinite(aim.y)||!std::isfinite(aim.angle)||
     !std::isfinite(scale)||!std::isfinite(view.x)||!std::isfinite(view.y)||
     !std::isfinite(view.width)||!std::isfinite(view.height)||
     view.width<320||view.height<240||
     aim.x<view.x||aim.y<view.y||aim.x>view.x+view.width||aim.y>view.y+view.height||
     std::abs(aim.angle)>50)return false;
  scale=std::clamp(scale,.65f,2.1f);
  constexpr std::array<ImVec2,25> contour{
    ImVec2{-2,3},ImVec2{-1,1},ImVec2{1,0},ImVec2{3,1},ImVec2{4,3},
    ImVec2{4,11},ImVec2{7,9},ImVec2{10,10},ImVec2{12,12},ImVec2{15,12},
    ImVec2{17,14},ImVec2{18,17},ImVec2{18,22},ImVec2{17,27},ImVec2{15,30},
    ImVec2{15,34},ImVec2{4,34},ImVec2{4,30},ImVec2{1,27},ImVec2{-1,24},
    ImVec2{-5,22},ImVec2{-7,18},ImVec2{-6,16},ImVec2{-4,16},ImVec2{-2,18}};
  const float rad=aim.angle*std::numbers::pi_v<float>/180.f;
  const float c=std::cos(rad),s=std::sin(rad);
  const auto origin=[&](ImVec2 local,float shift){
    return ImVec2{aim.x+scale*(c*local.x-s*local.y+shift),
                  aim.y+scale*(s*local.x+c*local.y+shift)};
  };
  std::array<ImVec2,contour.size()> face{},shadow{};
  for(std::size_t i=0;i<contour.size();++i){face[i]=origin(contour[i],0);shadow[i]=origin(contour[i],1.7f);}
  draw.PushClipRect(ImVec2(view.x,view.y),ImVec2(view.x+view.width,view.y+view.height),true);
  draw.AddConcavePolyFilled(shadow.data(),static_cast<int>(shadow.size()),IM_COL32(12,18,31,110));
  draw.AddConcavePolyFilled(face.data(),static_cast<int>(face.size()),IM_COL32(251,251,248,255));
  draw.AddPolyline(face.data(),static_cast<int>(face.size()),IM_COL32(27,38,54,255),ImDrawFlags_Closed,1.4f*scale);
  draw.AddLine(origin(ImVec2{5,29},0),origin(ImVec2{14,29},0),IM_COL32(93,111,129,255),1.2f*scale);
  draw.AddLine(origin(ImVec2{9,16},0),origin(ImVec2{9,22},0),IM_COL32(132,143,154,255),1.f*scale);
  draw.AddLine(origin(ImVec2{13,17},0),origin(ImVec2{13,22},0),IM_COL32(132,143,154,255),1.f*scale);
  draw.PopClipRect();
  return true;
}
}
