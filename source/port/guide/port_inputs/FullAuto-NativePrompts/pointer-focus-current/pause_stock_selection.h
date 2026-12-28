#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace full_auto::menu {
template<class Parent>
bool InSelectedPauseRow(Parent parent,std::uint32_t live,std::uint32_t row,std::uint32_t root) {
  if (!live || !row || !root || row==root || live==root) return false;
  std::array<std::uint32_t,24> seen{};
  bool found=false;
  for(auto& item:seen) {
    if (!live) return false;
    for (const auto prior:seen) if (prior==live) return false;
    item=live;
    if(live==root) return found;
    if(live==row) found=true;
    const auto next=parent(live);
    if(!next) return false;
    live=*next;
  }
  return false;
}
}
