#pragma once
#include "challenge_home_layout.h"
#include <cmath>
#include <algorithm>
#include <string>
namespace full_auto::challenge_home {
struct PairLayout { Rect season, weekend, reward; };
inline std::optional<PairLayout> PlacePair(Rect viewport,Rect clock,float season_width,
                                          float weekend_width,float reward_width,
                                          float line_height,float gap,bool verified_home) {
  if (!verified_home) return {};
  for (float n : {season_width,weekend_width,reward_width,line_height,gap})
    if (!std::isfinite(n) || n<=0) return {};
  if (!(viewport.hi.x>viewport.lo.x && viewport.hi.y>viewport.lo.y &&
        clock.hi.x>viewport.lo.x && clock.hi.y>=viewport.lo.y)) return {};
  const float right=clock.hi.x;
  const float maximum_width=(viewport.hi.x-viewport.lo.x)*0.40f;
  const float top=clock.hi.y+gap;
  const auto line=[=](float width,int index){
    const float y=top+static_cast<float>(index)*(line_height+gap);
    return Rect{{right-width,y},{right,y+line_height}};
  };
  if (season_width>maximum_width || weekend_width>maximum_width ||
      reward_width>maximum_width) return {};
  const PairLayout p{line(season_width,0),line(weekend_width,1),line(reward_width,2)};
  for (const auto& box : {p.season,p.weekend,p.reward})
    if (!(box.lo.x>=viewport.lo.x+gap && box.lo.y>=viewport.lo.y+gap &&
          box.hi.x<=viewport.hi.x-gap && box.hi.y<=viewport.hi.y-gap)) return {};
  return p;
}
inline std::optional<PairLayout> PlaceAboveStatus(Rect viewport,Point anchor,float season_width,
                                                 float weekend_width,float reward_width,
                                                 float line_height,float gap,bool valid_home) {
  if(!valid_home||!std::isfinite(anchor.x)||!std::isfinite(anchor.y))return {};
  const auto maximum=(viewport.hi.x-viewport.lo.x)*.40f;
  for(float n:{season_width,weekend_width,reward_width})
    if(!std::isfinite(n)||n<=0||n>maximum)return {};
  if(!std::isfinite(line_height)||!std::isfinite(gap)||line_height<=0||gap<=0)return {};
  const auto box=[&](float w,float below){
    const float y=anchor.y-(below+1.f)*(line_height+gap);
    return Rect{{anchor.x-w,y},{anchor.x,y+line_height}};
  };
  const PairLayout result{box(season_width,1),box(weekend_width,0),box(reward_width,2)};
  for(const auto& card:{result.season,result.weekend,result.reward})
    if(!(card.lo.x>=viewport.lo.x+gap&&card.lo.y>=viewport.lo.y+gap&&
         card.hi.x<=viewport.hi.x-gap&&card.hi.y<=viewport.hi.y-gap))return {};
  return result;
}

struct SeasonMeterDisplay { std::string text; float fraction{}; };
inline SeasonMeterDisplay SeasonMeter(std::optional<unsigned> verified_season_wins){
  constexpr unsigned target=100;
  if(!verified_season_wins)return {"\xE2\x80\x94/100",0.f};
  const auto done=std::min(*verified_season_wins,target);
  return {std::to_string(done)+"/100",static_cast<float>(done)/target};
}
inline std::optional<PairLayout> PlaceMixedAboveStatus(Rect viewport,Point anchor,float season_width,
   float weekend_width,float reward_width,float season_height,float weekend_height,float reward_height,
   float gap,bool valid_home) {
  if(!valid_home||!std::isfinite(anchor.x)||!std::isfinite(anchor.y)||
     !(viewport.hi.x>viewport.lo.x&&viewport.hi.y>viewport.lo.y))return {};
  for(float n:{season_width,weekend_width,reward_width})
    if(!std::isfinite(n)||n<=0||n>(viewport.hi.x-viewport.lo.x)*.40f)return {};
  for(float n:{season_height,weekend_height,reward_height,gap})
    if(!std::isfinite(n)||n<=0)return {};
  const auto row=[&](float width,float height,float edge){
    return Rect{{anchor.x-width,edge-height},{anchor.x,edge}};
  };
  const auto weekend=row(weekend_width,weekend_height,anchor.y-gap);
  const auto season=row(season_width,season_height,weekend.lo.y-gap);
  const auto reward=row(reward_width,reward_height,season.lo.y-gap);
  for(const auto& box:{season,weekend,reward})
    if(!(box.lo.x>=viewport.lo.x+gap&&box.lo.y>=viewport.lo.y+gap&&
         box.hi.x<=viewport.hi.x-gap&&box.hi.y<=viewport.hi.y-gap))return {};
  return PairLayout{season,weekend,reward};
}
}
