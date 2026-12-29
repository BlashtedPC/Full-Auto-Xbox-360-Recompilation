#pragma once
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <string_view>
#include <nlohmann/json.hpp>

// Shared UNO date parser. This badge uses only authenticated self data.
namespace full_auto::account_age {
inline int64_t ParseAccountCreation(const nlohmann::json& value, int64_t now = std::time(nullptr)) {
  constexpr int64_t kEarliestRexLiveless = 946684800;
  const auto valid = [&](int64_t n) { return n >= kEarliestRexLiveless && n <= now ? n : 0; };
  if (value.is_number_integer()) {
    if (value.is_number_unsigned() && value.get<uint64_t>() > uint64_t(std::numeric_limits<int64_t>::max()))
      return 0;
    const auto stamp = value.get<int64_t>();
    return valid(stamp > 99999999999LL ? stamp / 1000 : stamp);
  }
  if (!value.is_string()) return 0;
  const auto& storage = value.get_ref<const std::string&>();
  const std::string_view s(storage);
  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  const auto num = [&](size_t start, size_t width, int& out) {
    if (start > s.size() || s.size() - start < width) return false;
    const auto field = s.substr(start, width);
    if (!std::all_of(field.begin(), field.end(), digit)) return false;
    const auto [end, error] = std::from_chars(field.data(), field.data() + field.size(), out);
    return error == std::errc() && end == field.data() + field.size();
  };
  int y = 0, m = 0, d = 0;
  if (s.size() < 10 || s.size() > 36 || s[4] != '-' || s[7] != '-' ||
      !num(0, 4, y) || !num(5, 2, m) || !num(8, 2, d)) return 0;
  using namespace std::chrono;
  const year_month_day day{year(y), month(unsigned(m)), std::chrono::day(unsigned(d))};
  if (!day.ok()) return 0;
  const auto midnight = duration_cast<seconds>(sys_days(day).time_since_epoch()).count();
  if (s.size() == 10) return valid(midnight);

  int hour = 0, minute = 0, second = 0;
  if (s.size() < 19 || (s[10] != 'T' && s[10] != ' ') || s[13] != ':' || s[16] != ':' ||
      !num(11, 2, hour) || !num(14, 2, minute) || !num(17, 2, second) ||
      hour > 23 || minute > 59 || second > 59) return 0;
  size_t pos = 19;
  if (pos < s.size() && s[pos] == '.') {
    const size_t start = ++pos;
    while (pos < s.size() && digit(s[pos])) ++pos;
    if (pos == start || pos - start > 9) return 0;
  }
  int offset_minutes = 0;
  if (pos < s.size() && s[pos] == 'Z') {
    ++pos;
  } else if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) {
    const bool west = s[pos++] == '-';
    int h = 0, min = 0;
    if (!num(pos, 2, h)) return 0;
    pos += 2;
    if (pos < s.size()) {
      if (s[pos] == ':') ++pos;
      if (!num(pos, 2, min)) return 0;
      pos += 2;
    }
    if (h > 14 || min > 59 || (h == 14 && min)) return 0;
    offset_minutes = (h * 60 + min) * (west ? -1 : 1);
  }
  if (pos != s.size()) return 0;
  return valid(midnight + hour * 3600 + minute * 60 + second - offset_minutes * 60);
}


struct SelfAge {
  const void* backend = nullptr;
  uint64_t xuid = 0;
  int64_t created = 0;
};
inline std::mutex mutex;
inline SelfAge self;
inline void Reset(const void* backend) {
  std::lock_guard lock(mutex);
  if (self.backend == backend) self = {};
}
inline void Observe(const void* backend, uint64_t xuid, const nlohmann::json& profile) {
  int64_t created = 0;
  for (const char* key : {"created_at", "created", "account_created_at"}) {
    if (const auto field = profile.find(key); field != profile.end()) created = ParseAccountCreation(*field);
    if (created) break;
  }
  std::lock_guard lock(mutex);
  if (self.backend != backend || self.xuid != xuid) self = {backend, xuid, 0};
  if (xuid && created) self.created = created;
}
inline int YearsSince(int64_t created, int64_t now) {
  using namespace std::chrono;
  const year_month_day joined{floor<days>(sys_seconds(seconds(created)))};
  const year_month_day today{floor<days>(sys_seconds(seconds(now)))};
  int years = int(today.year()) - int(joined.year());
  const auto anniversary = today.year() / joined.month() / joined.day();
  const auto anniversary_day = anniversary.ok() ? sys_days(anniversary) :
      sys_days(today.year() / joined.month() / last);
  if (sys_days(today) < anniversary_day) --years;
  return std::max(0, years);
}
inline std::optional<int> CompletedYears(const void* backend, uint64_t xuid,
                                         int64_t now = std::time(nullptr)) {
  std::lock_guard lock(mutex);
  if (!xuid || self.backend != backend || self.xuid != xuid || self.created <= 0 ||
      self.created > now) return std::nullopt;
  return YearsSince(self.created, now);
}
// Other players' creation dates, from any profile the server sends with one.
inline std::map<uint64_t, int64_t> others;
inline void Remember(uint64_t xuid, const nlohmann::json& profile) {
  int64_t created = 0;
  for (const char* key : {"created_at", "created", "account_created_at"}) {
    if (const auto field = profile.find(key); field != profile.end()) created = ParseAccountCreation(*field);
    if (created) break;
  }
  if (!xuid || !created) return;
  std::lock_guard lock(mutex);
  others[xuid] = created;
}
inline std::optional<int> KnownYears(uint64_t xuid, int64_t now = std::time(nullptr)) {
  std::lock_guard lock(mutex);
  const auto found = others.find(xuid);
  if (found == others.end() || found->second > now) return std::nullopt;
  return YearsSince(found->second, now);
}
}  // namespace full_auto::account_age
