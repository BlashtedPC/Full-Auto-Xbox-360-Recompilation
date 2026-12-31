// Levels, Prestige, play streaks, weekend, season and holiday rewards.
// Counted from the running totals the game keeps in its own save (races, wins, rival cars wrecked):
// the difference since the last look is what was just played. Plain logic and one small file.
#pragma once
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <utility>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "award_schedule.h"
#include "recomp_season.h"
#include "weekend_challenge.h"

namespace full_auto::career {
using namespace std::chrono;

inline constexpr int kMaxLevel = 100, kMaxPrestige = 10;
inline constexpr unsigned kSeasonWins = 100;
// XP to go from this level to the next: about a hundred races to each Prestige.
inline std::int64_t LevelCost(int level) { return 2500 + 25ll * level; }

struct Totals {
  std::uint64_t id = 0;  // the game's own profile
  std::int64_t races = 0, wins = 0, kills = 0;
};

// The "Name = value;" lines of the save's Player block.
inline std::optional<Totals> ParseSave(std::string_view text) {
  Totals out;
  unsigned found = 0;
  while (!text.empty()) {
    const auto end = text.find('\n');
    auto line = text.substr(0, end);
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    const auto eq = line.find('=');
    if (eq == std::string_view::npos) continue;
    const auto trim = [](std::string_view v) {
      while (!v.empty() && (v.front() == ' ' || v.front() == '\t' || v.front() == '"')) v.remove_prefix(1);
      while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r' || v.back() == ';' || v.back() == '"'))
        v.remove_suffix(1);
      return v;
    };
    const auto key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
    const auto number = [&](std::int64_t& to, unsigned bit, int base = 10) {
      std::uint64_t n = 0;
      const auto [last, error] = std::from_chars(value.data(), value.data() + value.size(), n, base);
      if (error != std::errc{} || last != value.data() + value.size()) return;
      to = static_cast<std::int64_t>(n);
      found |= bit;
    };
    std::int64_t id = 0;
    if (key == "Uniqueidentifier") {
      number(id, 1, 16);
      out.id = static_cast<std::uint64_t>(id);
    } else if (key == "TotalRaces") {
      number(out.races, 2);
    } else if (key == "TotalWins") {
      number(out.wins, 4);
    } else if (key == "TotalKills") {
      number(out.kills, 8);
    }
    if (found == 15) return out;  // the first player in the file
  }
  return std::nullopt;
}

struct Today {
  sys_days day{};
  unsigned year = 0, month = 0, date = 0, hour = 0, minute = 0;
  recomp::season::Hemisphere hemisphere = recomp::season::Hemisphere::north;
};

inline Today Now(recomp::season::Hemisphere hemisphere, std::time_t now = std::time(nullptr)) {
  std::tm t{};
#ifdef _WIN32
  localtime_s(&t, &now);
#else
  localtime_r(&now, &t);
#endif
  const sys_days day{std::chrono::year{t.tm_year + 1900} / std::chrono::month{unsigned(t.tm_mon + 1)} /
                     std::chrono::day{unsigned(t.tm_mday)}};
  return {day, unsigned(t.tm_year + 1900), unsigned(t.tm_mon + 1), unsigned(t.tm_mday), unsigned(t.tm_hour),
          unsigned(t.tm_min), hemisphere};
}

// Easter Sunday (Gregorian).
constexpr sys_days Easter(int y) {
  const int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, g = (8 * b + 13) / 25,
            h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7,
            m = (a + 11 * h + 19 * l) / 433, month = (h + l - 7 * m + 90) / 25, day = (h + l - 7 * m + 33 * month + 19) % 32;
  return sys_days{std::chrono::year{y} / std::chrono::month{unsigned(month)} / std::chrono::day{unsigned(day)}};
}

// The cosmetic given for playing on this date, or empty.
inline std::string_view HolidayItem(const Today& t) {
  const unsigned d = t.month * 100 + t.date;
  const sys_days thanksgiving{year_month_weekday{std::chrono::year{int(t.year)}, November, Thursday[4]}};
  const sys_days easter = Easter(int(t.year));
  if (d >= 101 && d <= 103) return "holiday-new-year-decal";
  if (d >= 210 && d <= 214) return "holiday-valentine-decal";
  if (d >= 315 && d <= 317) return "holiday-st-patrick-decal";
  if (t.day >= easter - days{2} && t.day <= easter + days{1}) return "holiday-easter-decal";
  if (d >= 501 && d <= 515) return "spring-flower-decal";
  if (d >= 620 && d <= 630) return "summer-bee-decal";
  if (d >= 701 && d <= 707) return "holiday-independence-decal";
  if (d >= 1025 && d <= 1031) return "holiday-halloween-decal";
  if (t.day >= thanksgiving - days{3} && t.day <= thanksgiving + days{3}) return "holiday-thanksgiving-decal";
  if (d >= 1201 && d <= 1231) return "holiday-christmas-paint";
  return {};
}

struct Record {
  std::int64_t xp = 0;  // inside the current level
  int level = 1, prestige = 0;
  bool master = false;
  std::int64_t races = 0, wins = 0, kills = 0;  // counted here
  int streak = 0;
  std::int64_t last_day = 0;
  std::int64_t weekend = 0, weekend_count = 0;  // which weekend the count belongs to
  bool weekend_done = false;
  std::int64_t season = 0, season_wins = 0;
  std::set<std::string> owned;
  std::map<std::uint64_t, Totals> seen;  // the save's totals when last looked at
};

struct News {
  enum class Kind { item, level, prestige, master } kind;
  std::string id;  // the cosmetic, for Kind::item
  int value = 0;
};

class Career {
 public:
  void Load(const std::filesystem::path& file) {
    file_ = file;
    r_ = {};
    news_.clear();
    std::ifstream in(file_);
    for (std::string line; std::getline(in, line);) {
      const auto at = line.find('=');
      if (at == std::string::npos) continue;
      const auto key = line.substr(0, at);
      const auto value = line.substr(at + 1);
      const auto n = std::strtoll(value.c_str(), nullptr, 10);
      if (key == "xp") r_.xp = std::max<std::int64_t>(0, n);
      else if (key == "level") r_.level = int(std::clamp<std::int64_t>(n, 1, kMaxLevel));
      else if (key == "prestige") r_.prestige = int(std::clamp<std::int64_t>(n, 0, kMaxPrestige));
      else if (key == "master") r_.master = n != 0;
      else if (key == "races") r_.races = n;
      else if (key == "wins") r_.wins = n;
      else if (key == "kills") r_.kills = n;
      else if (key == "streak") r_.streak = int(n);
      else if (key == "last_day") r_.last_day = n;
      else if (key == "weekend") r_.weekend = n;
      else if (key == "weekend_count") r_.weekend_count = n;
      else if (key == "weekend_done") r_.weekend_done = n != 0;
      else if (key == "season") r_.season = n;
      else if (key == "season_wins") r_.season_wins = n;
      else if (key == "own") r_.owned.insert(value);
      else if (key == "seen") {
        Totals t;
        char* next = nullptr;
        t.id = std::strtoull(value.c_str(), &next, 16);
        t.races = std::strtoll(next, &next, 10);
        t.wins = std::strtoll(next, &next, 10);
        t.kills = std::strtoll(next, &next, 10);
        r_.seen[t.id] = t;
      }
    }
    LevelRewards();  // levels already reached get theirs, without a pop-up each
    news_.clear();
  }

  const Record& record() const { return r_; }
  bool Owns(std::string_view id) const { return r_.owned.contains(std::string(id)); }
  std::vector<News> TakeNews() { return std::exchange(news_, {}); }

  // Once a day and at start: holiday gifts.
  void Visit(const Today& t) {
    const auto item = HolidayItem(t);
    if (!item.empty() && Give(item)) Save();
  }

  // The save's totals as they are now. `online` says the races just finished were online ones.
  void Observe(const Today& t, const Totals& now, bool online) {
    const auto found = r_.seen.find(now.id);
    if (found == r_.seen.end()) {  // progress counts from the first time the Guide sees a profile
      r_.seen[now.id] = now;
      Save();
      return;
    }
    const Totals before = found->second;
    if (before.races == now.races && before.wins == now.wins && before.kills == now.kills) return;
    found->second = now;
    // A save that went backwards (restored or reset) only moves the mark.
    const auto races = now.races - before.races, wins = now.wins - before.wins, kills = now.kills - before.kills;
    if (races < 0 || wins < 0 || kills < 0 || races > 50 || wins > races + 1 || kills > 2000) {
      Save();
      return;
    }
    r_.races += races;
    r_.wins += wins;
    r_.kills += kills;
    std::int64_t gain = 1500 * races + 1500 * wins + 250 * kills;
    if (races) Streak(t);
    gain += Weekend(t, races, wins, kills, online);
    gain += Season(t, wins);
    r_.xp += gain;
    Level();
    Save();
  }

  // How far tonight's challenge is, for the Guide.
  std::int64_t WeekendCount(const Today& t) const {
    const auto event = EventFor(t);
    return event && r_.weekend == event->local_day.time_since_epoch().count() ? r_.weekend_count : 0;
  }
  std::int64_t SeasonWins(const Today& t) const { return r_.season == SeasonKey(t) ? r_.season_wins : 0; }

 private:
  static std::optional<weekend::Event> EventFor(const Today& t) {
    return weekend::At(std::chrono::year{int(t.year)} / std::chrono::month{t.month} / std::chrono::day{t.date},
                       t.hour, t.minute);
  }
  static std::optional<recomp::season::Period> PeriodFor(const Today& t) {
    return recomp::season::On(std::chrono::year{int(t.year)} / std::chrono::month{t.month} / std::chrono::day{t.date},
                              t.hemisphere);
  }
  static std::int64_t SeasonKey(const Today& t) {
    const auto period = PeriodFor(t);
    return period ? std::int64_t(period->Key()) : 0;
  }
  void Streak(const Today& t) {
    const auto day = std::int64_t(t.day.time_since_epoch().count());
    if (day != r_.last_day) {
      r_.streak = r_.last_day == day - 1 ? r_.streak + 1 : 1;
      r_.last_day = day;
    }
    if (r_.streak >= 7) Give("streak-week-decal");
    if (r_.streak >= 30) Give("streak-month-livery");
  }
  std::int64_t Weekend(const Today& t, std::int64_t races, std::int64_t wins, std::int64_t kills, bool online) {
    const auto event = EventFor(t);
    if (!event || !event->live || !event->challenge) return 0;
    const auto key = std::int64_t(event->local_day.time_since_epoch().count());
    if (r_.weekend != key) {
      r_.weekend = key;
      r_.weekend_count = 0;
      r_.weekend_done = false;
    }
    switch (event->challenge->goal) {
      case weekend::Goal::FinishOnline: r_.weekend_count += online ? races : 0; break;
      case weekend::Goal::WinOnline: r_.weekend_count += online ? wins : 0; break;
      case weekend::Goal::WreckOpponents: r_.weekend_count += kills; break;
      default: break;
    }
    if (r_.weekend_done || r_.weekend_count < std::int64_t(event->challenge->target)) return 0;
    r_.weekend_done = true;
    if (const auto award = award_schedule::Weekend(*event)) Give(award->id);
    return 5000;
  }
  std::int64_t Season(const Today& t, std::int64_t wins) {
    const auto key = SeasonKey(t);
    if (!key) return 0;
    if (r_.season != key) {
      r_.season = key;
      r_.season_wins = 0;
    }
    const auto before = r_.season_wins;
    r_.season_wins += wins;
    if (before >= kSeasonWins || r_.season_wins < kSeasonWins) return 0;
    const auto period = PeriodFor(t);
    if (period) Give(award_schedule::Season(*period).id);
    return 10000;
  }
  bool Give(std::string_view id) {
    if (id.empty() || !r_.owned.insert(std::string(id)).second) return false;
    news_.push_back({News::Kind::item, std::string(id), 0});
    return true;
  }
  // Bright paints and decals, one every 5 levels up to 60. Anyone already past a level has it.
  void LevelRewards() {
    for (int at = 5; at <= 60; at += 5)
      if (r_.master || r_.prestige > 0 || r_.level >= at)
        Give(std::string(at < 10 ? "level-0" : "level-") + std::to_string(at) + (at % 10 ? "-decal" : "-paint"));
  }
  // Level 100 starts the next Prestige by itself; level 100 at Prestige 10 is Master Prestige.
  void Level() {
    const int level = r_.level, prestige = r_.prestige;
    while (r_.level < kMaxLevel && r_.xp >= LevelCost(r_.level)) {
      r_.xp -= LevelCost(r_.level++);
      if (r_.level == kMaxLevel && r_.prestige < kMaxPrestige) {
        r_.level = 1;
        ++r_.prestige;
        news_.push_back({News::Kind::prestige, {}, r_.prestige});
        const std::string base = (r_.prestige < 10 ? "prestige-0" : "prestige-") + std::to_string(r_.prestige);
        Give(base + "-decal");
      }
    }
    if (r_.level == kMaxLevel) {
      r_.xp = 0;
      if (!r_.master) {
        r_.master = true;
        news_.push_back({News::Kind::master, {}, 0});
        Give("master-prestige-paint");
      }
    } else if (r_.level != level && r_.prestige == prestige) {
      news_.push_back({News::Kind::level, {}, r_.level});
    }
    LevelRewards();
  }
  void Save() const {
    if (file_.empty()) return;
    std::error_code ignored;
    std::filesystem::create_directories(file_.parent_path(), ignored);
    auto temp = file_;
    temp += ".new";
    {
      std::ofstream out(temp, std::ios::trunc);
      out << "xp=" << r_.xp << "\nlevel=" << r_.level << "\nprestige=" << r_.prestige << "\nmaster=" << r_.master
          << "\nraces=" << r_.races << "\nwins=" << r_.wins << "\nkills=" << r_.kills << "\nstreak=" << r_.streak
          << "\nlast_day=" << r_.last_day << "\nweekend=" << r_.weekend << "\nweekend_count=" << r_.weekend_count
          << "\nweekend_done=" << r_.weekend_done << "\nseason=" << r_.season << "\nseason_wins=" << r_.season_wins << '\n';
      for (const auto& id : r_.owned) out << "own=" << id << '\n';
      for (const auto& [id, t] : r_.seen)
        out << "seen=" << std::hex << id << std::dec << ' ' << t.races << ' ' << t.wins << ' ' << t.kills << '\n';
      out.close();
      if (out.fail()) return;  // a full disk must not cost the player the old record
    }
    std::filesystem::rename(temp, file_, ignored);
  }

  std::filesystem::path file_;
  Record r_;
  std::vector<News> news_;
};

// The Guide's one record; the main menu's challenge cards read it too.
inline Career& Store() {
  static Career career;
  return career;
}

}  // namespace full_auto::career
