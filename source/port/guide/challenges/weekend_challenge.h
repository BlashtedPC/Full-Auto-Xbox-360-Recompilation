#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <optional>
#include <string_view>

namespace full_auto::weekend {
using namespace std::chrono;
enum class Goal { FinishOnline, WinOnline, WreckOpponents, PodiumOnline };
struct Challenge {Goal goal; unsigned target; std::string_view text;};
inline constexpr unsigned kRotationWeeks=10;
inline constexpr std::array<std::array<Challenge,kRotationWeeks>,3> kDays{{
  {{{Goal::FinishOnline,5,"Complete 5 online matches"},
    {Goal::WreckOpponents,50,"Wreck 50 opponents"},
    {Goal::WinOnline,2,"Win 2 online matches"},
    {Goal::PodiumOnline,3,"Finish on the podium 3 times online"},
    {Goal::FinishOnline,7,"Complete 7 online matches"},
    {Goal::WreckOpponents,20,"Wreck 20 opponents"},
    {Goal::PodiumOnline,5,"Finish on the podium 5 times online"},
    {Goal::WinOnline,3,"Win 3 online matches"},
    {Goal::WreckOpponents,35,"Wreck 35 opponents"},
    {Goal::FinishOnline,4,"Complete 4 online matches"}}},
  {{{Goal::WreckOpponents,50,"Wreck 50 opponents"},
    {Goal::WinOnline,3,"Win 3 online matches"},
    {Goal::FinishOnline,5,"Complete 5 online matches"},
    {Goal::WreckOpponents,60,"Wreck 60 opponents"},
    {Goal::PodiumOnline,4,"Finish on the podium 4 times online"},
    {Goal::WinOnline,4,"Win 4 online matches"},
    {Goal::FinishOnline,8,"Complete 8 online matches"},
    {Goal::PodiumOnline,6,"Finish on the podium 6 times online"},
    {Goal::WreckOpponents,30,"Wreck 30 opponents"},
    {Goal::WinOnline,2,"Win 2 online matches"}}},
  {{{Goal::WinOnline,2,"Win 2 online matches"},
    {Goal::FinishOnline,5,"Complete 5 online matches"},
    {Goal::WreckOpponents,50,"Wreck 50 opponents"},
    {Goal::PodiumOnline,2,"Finish on the podium twice online"},
    {Goal::FinishOnline,6,"Complete 6 online matches"},
    {Goal::WreckOpponents,25,"Wreck 25 opponents"},
    {Goal::WinOnline,3,"Win 3 online matches"},
    {Goal::PodiumOnline,4,"Finish on the podium 4 times online"},
    {Goal::WreckOpponents,40,"Wreck 40 opponents"},
    {Goal::FinishOnline,3,"Complete 3 online matches"}}},
}};
inline constexpr std::array<std::string_view,3> kDayNames{"Friday","Saturday","Sunday"};
struct Event {
  sys_days local_day{};
  const Challenge* challenge{};
  std::string_view day_name{};
  bool live{};
};
inline std::optional<Event> At(year_month_day date,unsigned hour,unsigned minute) {
  if(!date.ok() || hour>=24 || minute>=60) return {};
  const sys_days today{date};
  const auto w=weekday(today).c_encoding();
  constexpr sys_days first_friday=year{1970}/January/2;
  const bool event_day=w==5 || w==6 || w==0;
  // One edition ID for everyone, anchored to the Friday of that weekend.
  // Local time affects only the daily opening window, never the goal.
  const auto friday=event_day?today-days{(w+2)%7}:today+days{5-w};
  const auto week=floor<weeks>(friday-first_friday).count();
  constexpr std::int64_t n=3*kRotationWeeks;
  const auto rotated=static_cast<unsigned>((week%n+n)%n);
  const auto daily=event_day?(w+2)%7:0;
  return Event{friday,&kDays[rotated%3][rotated/3],kDayNames[daily],event_day && hour>=18};
}
// A retained callback may carry an old/configured goal alongside a
// valid Friday. Verify publisher-owned rotation before dereferencing it.
inline bool PublishedEdition(const Event& event) {
  if(!event.challenge||weekday(event.local_day)!=Friday)return false;
  const year_month_day d{event.local_day};
  if(!d.ok()||sys_days{d}!=event.local_day)return false;
  const auto edition=At(d,18,0);
  return edition&&edition->local_day==event.local_day&&edition->challenge==event.challenge;
}
inline std::optional<Event> Local(std::time_t now) {
  std::tm t{};
#ifdef _WIN32
  if(now==std::time_t(-1)||localtime_s(&t,&now)!=0)return {};
#else
  if(now==std::time_t(-1)||!localtime_r(&now,&t))return {};
#endif
  return At(year(t.tm_year+1900)/month(unsigned(t.tm_mon+1))/day(unsigned(t.tm_mday)),
            unsigned(t.tm_hour),unsigned(t.tm_min));
}
struct RaceResult {
  std::uint64_t viewer{}, owner{}, attempt{};
  bool native_result_verified{}, qualified{}, completed{}, won{}, online_match_confirmed{};
  // Count only title-attributed rival wrecks; never a count of general crashes.
  std::optional<unsigned> verified_opponent_wrecks;
  std::optional<unsigned> verified_placement,verified_racers;
};
inline unsigned Credit(const Event& event,const RaceResult& r) {
  if(!event.live || !PublishedEdition(event) || !r.viewer || r.viewer!=r.owner || !r.attempt ||
     !r.native_result_verified || !r.qualified || !r.completed || !r.online_match_confirmed) return 0;
  switch(event.challenge->goal) {
    case Goal::FinishOnline: return 1;
    case Goal::WinOnline: return r.won?1:0;
    case Goal::PodiumOnline:
      return r.verified_racers && *r.verified_racers>=4 && r.verified_placement &&
             *r.verified_placement>=1 && *r.verified_placement<=3?1:0;
    case Goal::WreckOpponents:
      return r.verified_opponent_wrecks
         ?(std::min)(event.challenge->target,*r.verified_opponent_wrecks):0;
  }
  return 0;
}
inline bool Qualifies(const Event& event,const RaceResult& r) {return Credit(event,r)!=0;}
// Active owner/day accumulator. Only a title-owned persistence adapter may
// import or store a checkpoint. An attempted replay gets no credit.
class Progress {
 public:
  bool Record(const Event& e,const RaceResult& race) {
    const unsigned gain=Credit(e,race);
    if (!gain) return false;
    if (owner_!=race.owner || day_!=e.local_day || challenge_!=e.challenge) {
      owner_=race.owner; day_=e.local_day; challenge_=e.challenge; attempts_={}; count_=0; used_=0;
    }
    if(count_>=challenge_->target || used_>=attempts_.size()) return false;
    for(unsigned i=0;i<used_;++i) if(attempts_[i]==race.attempt) return false;
    attempts_[used_++]=race.attempt;
    count_+=(std::min)(gain,challenge_->target-count_);
    return true;
  }
  std::optional<unsigned> For(std::uint64_t viewer,const Event& e) const {
    if(!viewer || viewer!=owner_ || day_!=e.local_day || challenge_!=e.challenge) return {};
    return count_;
  }
 private:
  std::uint64_t owner_{};
  sys_days day_{};
  const Challenge* challenge_{};
  std::array<std::uint64_t,64> attempts_{};
  unsigned count_{},used_{};
};
}
