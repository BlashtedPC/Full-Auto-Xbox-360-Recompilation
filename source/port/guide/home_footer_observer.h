#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace full_auto::menu {
struct HomeFooterOwner {
  std::uint32_t receiver{}, root{}, viewport{};
  std::uint64_t generation{};
  bool operator==(const HomeFooterOwner&) const = default;
};
struct HomeFooterNode {
  std::uint32_t id{};
  std::string_view name{};
};
struct HomeFooterLease {
  HomeFooterOwner scope;
  std::uint32_t roles{};
};
// Guest draw thread provides the full ancestry. Host reads do not dereference
// guest pointers. Only both stock labels and both stock backgrounds qualify.
class HomeFooterObserver {
 public:
  constexpr void Invalidate() { *this={}; }
  constexpr bool Observe(HomeFooterOwner owner, const std::array<HomeFooterNode,4>& graph,
                         std::uint64_t time, bool visible) {
    using namespace std::literals;
    if (!owner.receiver || !owner.root || !owner.viewport || !owner.generation ||
        !visible || !time || graph[3].id!=owner.root || graph[3].name!="mainmenu"sv) return false;
    for (unsigned a=0;a<graph.size();++a) {
      if(!graph[a].id || graph[a].id==owner.receiver) return false;
      for(unsigned b=0;b<a;++b) if(graph[a].id==graph[b].id) return false;
    }
    const unsigned kind=graph[0].name=="imgButtonBG"sv?0u:graph[0].name=="text_ButtonText"sv?1u:2u;
    const unsigned role=graph[1].name=="A_Button1"sv&&graph[2].name=="btnAccept"sv?0u:
                       graph[1].name=="RB_Button"sv&&graph[2].name=="btnRB"sv?1u:2u;
    if(kind==2 || role==2) return false;
    if (owner_!=owner) {
      // A new root only binds after a known Home ownership epoch change.
      // Two competing roots within the same owner epoch fail closed.
      if (owner_.receiver==owner.receiver && owner_.viewport==owner.viewport &&
          owner_.generation==owner.generation) { conflict_=true; return false; }
      Invalidate();
      owner_=owner;
    }
    auto& seen=draws_[role*2+kind];
    if ((seen.time && (seen.leaf!=graph[0].id || seen.group!=graph[1].id ||
                      seen.control!=graph[2].id || seen.time>time))) {
      conflict_=true; return false;
    }
    seen={graph[0].id,graph[1].id,graph[2].id,time};
    return !conflict_;
  }
  constexpr std::optional<HomeFooterLease> Current(std::uint32_t receiver,
        std::uint32_t viewport, std::uint64_t generation,
        std::uint64_t home_tick, std::uint64_t now, bool permitted) const {
    auto fresh=[now](std::uint64_t t){ return t && t<=now && now-t<=100; };
    if (!permitted || conflict_ || !owner_.root || owner_.receiver!=receiver ||
        owner_.viewport!=viewport || owner_.generation!=generation || !fresh(home_tick)) return {};
    for (const auto& o:draws_) if(!fresh(o.time)) return {};
    for (unsigned i=0;i<draws_.size();++i)
      for (unsigned j=0;j<i;++j)if(draws_[i].leaf==draws_[j].leaf)return {};
    if (draws_[0].group!=draws_[1].group || draws_[0].control!=draws_[1].control ||
        draws_[2].group!=draws_[3].group || draws_[2].control!=draws_[3].control ||
        draws_[0].group==draws_[2].group || draws_[0].control==draws_[2].control) return {};
    return HomeFooterLease{owner_,0b01001};
  }
 private:
  struct Draw { std::uint32_t leaf{},group{},control{}; std::uint64_t time{}; };
  HomeFooterOwner owner_{};
  std::array<Draw,4> draws_{};
  bool conflict_{};
};
}

