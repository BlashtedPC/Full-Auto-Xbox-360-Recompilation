#pragma once
#include "canonical_challenge_card_preview.h"

namespace full_auto::challenge_preview {
struct DisplayCards {
  Card seasonal;
  WeekendCard weekend;
};

inline std::optional<DisplayCards> SelectCurrent(std::time_t time,
                                                Hemisphere hemisphere) {
  if(time==std::time_t(-1))return {};
  std::tm local{};
  if(localtime_s(&local,&time)!=0||local.tm_hour<0||local.tm_hour>=24||
      local.tm_min<0||local.tm_min>=60)return {};
  const auto today=recomp::season::LocalDate(time);
  const auto weather=CanonicalSeason(today,hemisphere);
  const auto weekend=CanonicalWeekend(today,unsigned(local.tm_hour),unsigned(local.tm_min));
  if(!weather||!weekend)return {};
  return DisplayCards{*weather,*weekend};
}
}

