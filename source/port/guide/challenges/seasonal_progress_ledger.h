#pragma once
#include "recomp_season.h"
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <utility>

namespace full_auto::seasonal_local {
using recomp::season::Date;
using recomp::season::Hemisphere;
using recomp::season::Period;
using std::chrono::sys_days;
using U64 = std::uint64_t;
using U32 = std::uint32_t;
struct Owner {
  U64 stock{}, profile{};
  friend bool operator==(const Owner&, const Owner&) = default;
  explicit operator bool() const { return stock && profile; }
};
struct Lease {
  Owner owner{};
  U64 runtime{}, selection{}, confirmation{};
  friend bool operator==(const Lease&, const Lease&) = default;
  explicit operator bool() const { return bool(owner) && runtime && selection && confirmation; }
};
struct Calendar {
  Date date{};
  Hemisphere hemisphere{};
};
inline bool Valid(Calendar c) {
  const int y=int(c.date.year());
  return y>=2005 && y<=9999 && c.date.ok() &&
    (c.hemisphere==Hemisphere::north || c.hemisphere==Hemisphere::south);
}
inline auto Days(Date d) { return sys_days{d}.time_since_epoch().count(); }
struct State {
  Owner owner{};
  Calendar latest{};
  U32 high_water{}, count{};
};
inline bool Valid(const State& s) {
  return bool(s.owner) && Valid(s.latest) && s.count<=100 && s.count<=s.high_water;
}
inline std::string Encode(const State& s) {
  if (!Valid(s)) return {};
  std::string b="FA-SEASON-LOCAL-1\n";
  auto put=[&](auto v){ b+=std::to_string(v); b+='\n'; };
  put(s.owner.stock); put(s.owner.profile); put(int(s.latest.date.year()));
  put(unsigned(s.latest.date.month())); put(unsigned(s.latest.date.day()));
  put(s.latest.hemisphere==Hemisphere::south?1:0); put(s.high_water); put(s.count);
  return b;
}
inline std::optional<State> Decode(Owner owner, std::string_view b) {
  constexpr std::string_view prefix="FA-SEASON-LOCAL-1\n";
  if (b.size()>128 || !b.starts_with(prefix)) return {};
  b.remove_prefix(prefix.size());
  std::array<U64,8> v{};
  for (auto& x:v) {
    const auto n=b.find('\n');
    if (!n || n==b.npos || (n>1 && b.front()=='0')) return {};
    const auto end=b.data()+n;
    auto [p,ec]=std::from_chars(b.data(),end,x);
    if (ec!=std::errc{} || p!=end) return {};
    b.remove_prefix(n+1);
  }
  if (!b.empty() || Owner{v[0],v[1]}!=owner || v[2]<2005 || v[2]>9999 ||
      v[3]<1 || v[3]>12 || v[4]<1 || v[4]>31 || v[5]>1 ||
      v[6]>std::numeric_limits<U32>::max() || v[7]>100) return {};
  using namespace std::chrono;
  State s{owner,{year{int(v[2])}/month{unsigned(v[3])}/day{unsigned(v[4])},
                v[5]?Hemisphere::south:Hemisphere::north},U32(v[6]),U32(v[7])};
  return Valid(s)?std::optional{s}:std::nullopt;
}
// Serialized worker only. Enter is permitted exclusively after independently
// confirmed profile/selection and exclusive validated owner-store load. A
// missing file must be positively known missing; corrupt/unreadable is not empty.
class Ledger {
  Lease active_{};
  std::optional<State> state_;
  U64 pending_{}, seen_{}, last_confirmation_{};
  bool storage_fault_{};
 public:
  template<class Commit> bool Enter(Lease l, Calendar c, std::optional<State> from_store, U32 observed_stock_wins, Commit&& commit) {
    Withdraw();
    if (storage_fault_ || !l || l.confirmation<=last_confirmation_ || !Valid(c) ||
        (from_store && (!Valid(*from_store) || from_store->owner!=l.owner ||
         c.hemisphere!=from_store->latest.hemisphere ||
         Days(c.date)<Days(from_store->latest.date) ||
         observed_stock_wins<from_store->high_water))) return false;
    State opening=from_store.value_or(State{l.owner,c,observed_stock_wins,0});
    if (EarlierPeriod(opening.latest,c)) opening.count=0;
    opening.latest=c;
    opening.high_water=observed_stock_wins; // no recovery credit for unobserved wins
    if (!Write(opening,std::forward<Commit>(commit))) return false;
    last_confirmation_=l.confirmation;
    active_=l;
    return true;
  }
  void Withdraw() { active_={}; state_.reset(); pending_=seen_=0; }
  bool Start(Lease live,U64 attempt) {
    if (!active_ || live!=active_ || !attempt || attempt<=seen_ || pending_) return false;
    seen_=pending_=attempt;
    return true;
  }
  void Cancel(Lease live,U64 attempt) {
    if (active_ && live==active_ && attempt==pending_) pending_=0;
  }
  struct Finish {
    Lease lease{};
    U64 attempt{};
    U32 completed_before{}, completed_after{}, wins_before{}, wins_after{};
    Calendar at_finish{};
  };
  // Commit must atomically replace the validated specific owner store, report
  // success only after durable completion, and never invoke gameplay/RPC.
  template<class Commit> bool Accept(const Finish& f, Commit&& commit) {
    if (!active_ || f.lease!=active_ || !f.attempt || f.attempt!=pending_) return false;
    pending_=0;
    if (f.completed_before==std::numeric_limits<U32>::max() ||
        f.completed_after!=f.completed_before+1 ||
        f.wins_before==std::numeric_limits<U32>::max() ||
        f.wins_before>f.completed_before || f.wins_after!=f.wins_before+1 ||
        f.wins_after>f.completed_after || f.wins_after<=state_->high_water ||
        !Valid(f.at_finish) || f.at_finish.hemisphere!=state_->latest.hemisphere ||
        Days(f.at_finish.date)<Days(state_->latest.date)) return false;
    State next=*state_;
    if (EarlierPeriod(next.latest,f.at_finish)) next.count=0;
    next.latest=f.at_finish;
    next.high_water=f.wins_after; // gaps earn nothing; count this exact finish only
    if (next.count<100) ++next.count;
    return Write(next,std::forward<Commit>(commit));
  }
  // Verified worker calendar tick; rollover and date floor persist even
  // before the next win, preventing a clock rollback resurfacing old progress.
  template<class Commit> bool Advance(Lease live, Calendar now, Commit&& commit) {
    if (!active_ || live!=active_ || !Valid(now) ||
        now.hemisphere!=state_->latest.hemisphere ||
        Days(now.date)<Days(state_->latest.date)) return false;
    if (now.date==state_->latest.date) return true;
    State next=*state_;
    if (EarlierPeriod(next.latest,now)) next.count=0;
    next.latest=now;
    return Write(next,std::forward<Commit>(commit));
  }
  std::optional<unsigned> Visible(Lease live, Calendar now) const {
    if (!active_ || live!=active_ || !Valid(now) ||
        now.hemisphere!=state_->latest.hemisphere ||
        Days(now.date)<Days(state_->latest.date)) return {};
    if (EarlierPeriod(state_->latest,now)) return {}; // worker must durably advance first
    return state_->count;
  }
 private:
  template<class Commit> bool Write(const State& next, Commit&& commit) {
    bool written=false;
    try { written=std::forward<Commit>(commit)(next); } catch (...) {}
    if (!written) { storage_fault_=true; Withdraw(); return false; }
    state_=next;
    return true;
  }
  static bool EarlierPeriod(Calendar from,Calendar to) {
    return recomp::season::On(from.date,from.hemisphere)->start!=
           recomp::season::On(to.date,to.hemisphere)->start;
  }
};
}

