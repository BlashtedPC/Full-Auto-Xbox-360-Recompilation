#pragma once
// Full Auto's exact native catalogue identity. The player's locally extracted
// XDBF metadata is the sole source of labels, descriptions, artwork and awards.
// Never synthesize missing achievement definitions or unlock state.
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace full_auto::native_achievements {
inline constexpr std::array<std::pair<std::uint32_t,std::uint32_t>,50> kNativeIdsScores{{
  {1,10},
  {2,10},
  {3,10},
  {4,10},
  {6,10},
  {7,5},
  {8,25},
  {9,75},
  {10,100},
  {11,20},
  {12,20},
  {13,20},
  {14,20},
  {15,20},
  {16,20},
  {17,20},
  {18,20},
  {19,20},
  {20,20},
  {21,20},
  {22,20},
  {23,30},
  {24,25},
  {25,75},
  {26,10},
  {27,15},
  {28,25},
  {29,10},
  {30,10},
  {31,10},
  {32,10},
  {35,15},
  {36,15},
  {37,15},
  {38,40},
  {39,5},
  {41,10},
  {42,10},
  {43,15},
  {44,40},
  {45,5},
  {46,5},
  {47,5},
  {48,10},
  {49,10},
  {50,10},
  {51,15},
  {52,15},
  {53,15},
  {54,30},
}};
inline constexpr std::uint32_t kMaxNativeId=54;
inline constexpr std::uint32_t ExpectedScore(std::uint32_t id) noexcept {
  for (const auto& [native_id,score] : kNativeIdsScores)
    if (id==native_id) return score;
  return 0;
}

template<class Achievement>
bool Known(const Achievement& a) {
  const auto score=ExpectedScore(a.id);
  return score && score==a.gamerscore && !a.label.empty();
}

template<class Achievement>
std::string_view Description(const Achievement& a, bool unlocked) {
  // An original placeholder is not a useful locked description. Retain the
  // original earned text in that case, rather than inventing a new description.
  const std::string_view locked=a.unachieved_description;
  return unlocked || locked.empty() || locked=="<Insert display string text>"
    ? std::string_view(a.description) : locked;
}

template<class Range>
bool Complete(const Range& rows) {
  if (rows.size()!=kNativeIdsScores.size()) return false;
  std::array<bool,kMaxNativeId+1> seen{};
  std::uint32_t total=0;
  for (const auto& a : rows) {
    if (!Known(a) || a.id>kMaxNativeId || seen[a.id]) return false;
    seen[a.id]=true;
    total+=a.gamerscore;
  }
  return total==1000;
}

// This state is scoped to one title runtime and reset only on unload. A complete
// catalogue is registered before initializing the achievement SDK so its first
// native_list is complete, instead of 50 partial/increasing messages.
class LauncherCatalog {
 public:
  bool Started() const noexcept { return started_; }
  void Reset() noexcept { started_=false; reported_={}; }
  template<class Range,class IsUnlocked,class Define,class Init,class Earlier>
  bool Start(const Range& rows,IsUnlocked&& is_unlocked,Define&& define,
             Init&& init,Earlier&& earlier) {
    if(started_) return true;
    if(!Complete(rows)) return false;
    // Stable native-ID order even when the SDK manager enumerates in a different order.
    for(const auto& [id,score] : kNativeIdsScores)
      for(const auto& a : rows)
        if(a.id==id) {
          const std::string description(Description(a,false));
          define(a.id,a.label.c_str(),description.c_str(),score);
          break;
        }
    init();  // sends complete native_list (or retains it for a later connection)
    started_=true;
    for(const auto& [id,score] : kNativeIdsScores)
      if(is_unlocked(id)) { reported_[id]=true; earlier(id); }
    return true;
  }
  template<class Range,class IsUnlocked,class Notify>
  void Poll(const Range& rows,IsUnlocked&& is_unlocked,Notify&& notify) {
    if(!started_ || !Complete(rows)) return;
    for(const auto& [id,score] : kNativeIdsScores)
      if(!reported_[id] && is_unlocked(id)) { reported_[id]=true; notify(id); }
  }
 private:
  bool started_=false;
  std::array<bool,kMaxNativeId+1> reported_{};
};
} // namespace full_auto::native_achievements
