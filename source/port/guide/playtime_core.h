#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace recomp::playtime {
using Millis = std::uint64_t;
inline constexpr Millis minute = 60000, hour = 60*minute;
inline constexpr Millis max_duration = 1000ull * 366 * 24 * hour;
inline constexpr Millis max_sample_gap = 10000;
inline constexpr Millis save_period = 30000;

inline Millis Add(Millis a, Millis b) {
  a=std::min(a,max_duration);
  return a+std::min(b,max_duration-a);
}
inline std::string Format(Millis value) {
  value=std::min(value,max_duration);
  if(value<hour) {
    auto n=value/minute;
    return std::to_string(n)+(n==1 ? " minute" : " minutes");
  }
  const auto tenths=value/(hour/10);
  auto text=std::to_string(tenths/10);
  if(tenths%10) text += "."+std::to_string(tenths%10);
  return text+(tenths==10 ? " hour" : " hours");
}
inline constexpr std::string_view schema="recomp-playtime-v1\n";
inline std::string Encode(Millis value) { return std::string(schema)+std::to_string(std::min(value,max_duration))+"\n"; }
inline std::optional<Millis> Decode(std::string_view value) {
  if(value.size()>64||!value.starts_with(schema)||!value.ends_with('\n'))return {};
  value.remove_prefix(schema.size()); value.remove_suffix(1);
  if(value.empty()||(value.size()>1&&value.front()=='0')) return {};
  Millis n{};
  auto parsed=std::from_chars(value.data(),value.data()+value.size(),n);
  return parsed.ec==std::errc{}&&parsed.ptr==value.data()+value.size()&&n<=max_duration
      ? std::optional<Millis>{n} : std::nullopt;
}

// Time belongs to a title/app-verified local player lease. Changes in runtime,
// account, selection generation or focus never lend time to the next sample.
struct Lease {
  std::uint64_t owner{},generation{},runtime{};
  bool Valid()const {return owner&&generation&&runtime;}
  friend bool operator==(Lease,Lease)=default;
};
struct Increment { std::uint64_t owner{}; Millis elapsed{}; };
class Counter {
 public:
  std::optional<Increment> Sample(Lease next, Millis now, bool active) {
    const auto prior=previous_; const auto before=stamp_;
    stamp_=now;
    previous_=active&&next.Valid()?next:Lease{};
    if(!previous_.Valid()||prior!=previous_||now<=before||now-before>max_sample_gap) return {};
    return Increment{previous_.owner,now-before};
  }
 private:
  Lease previous_{};
  Millis stamp_{};
};
}
