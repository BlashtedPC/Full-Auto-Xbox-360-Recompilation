#pragma once
#include <chrono>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#elif defined(RECOMP_SEASON_SDL)
#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>
#endif

namespace recomp::season {
using Date = std::chrono::year_month_day;
enum class Hemisphere { north, south };
enum class Season { spring, summer, fall, winter };

constexpr std::optional<Hemisphere> FromCountry(std::string_view country) {
  if (country.size() != 2) return std::nullopt;
  const auto upper = [](char c) { return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c; };
  const auto a = upper(country[0]), b = upper(country[1]);
  if (a < 'A' || a > 'Z' || b < 'A' || b > 'Z') return std::nullopt;
  constexpr std::string_view south =
      " AO AQ AR AS AU BI BO BR BW CD CK CL CX FJ FK GS HM ID IO KE KI KM LS MG MW MZ "
      " NA NC NF NR NU NZ PE PF PG PN PY RE RW SB SC SH ST SZ TF TK TL TO TV TZ UY VU WF WS YT ZA ZM ZW ";
  const char key[]{' ', a, b, ' '};
  return south.find(std::string_view(key, sizeof key)) != std::string_view::npos
      ? Hemisphere::south : Hemisphere::north;
}
constexpr Hemisphere FromLatitude(std::wstring_view latitude) {
  return latitude.starts_with(L"-") ? Hemisphere::south : Hemisphere::north;
}
inline Hemisphere ReadOSHemisphere() {
#ifdef _WIN32
  wchar_t region[16]{}, latitude[40]{};
  if (GetUserDefaultGeoName(region, 16) > 0 &&
      GetGeoInfoEx(region, GEO_LATITUDE, latitude, 40) > 0) return FromLatitude(latitude);
#elif defined(RECOMP_SEASON_SDL)
  int count = 0;
  SDL_Locale** locales = SDL_GetPreferredLocales(&count);
  Hemisphere result = Hemisphere::north;
  for (int i = 0; locales && i < count; ++i) {
    if (!locales[i] || !locales[i]->country) continue;
    if (const auto h = FromCountry(locales[i]->country)) { result = *h; break; }
  }
  SDL_free(locales);
  return result;
#endif
  return Hemisphere::north;
}
inline Hemisphere OSHemisphere(std::chrono::steady_clock::time_point now =
                               std::chrono::steady_clock::now()) {
  struct Cache {
    Hemisphere hemisphere = Hemisphere::north;
    std::chrono::steady_clock::time_point refresh = (std::chrono::steady_clock::time_point::min)();
  };
  thread_local Cache cache;
  if (now >= cache.refresh) {
    cache.hemisphere = ReadOSHemisphere();
    cache.refresh = now + std::chrono::seconds{5};
  }
  return cache.hemisphere;
}

struct Period {
  Season season;
  Date start;
  Date end;  // exclusive
  constexpr auto Key() const {
    return int(start.year()) * 4 + static_cast<int>(season);  // mirrors UNO
  }
};
constexpr std::string_view Name(Season s) {
  switch (s) {
    case Season::spring: return "Spring";
    case Season::summer: return "Summer";
    case Season::fall: return "Fall";
    case Season::winter: return "Winter";
  }
  return {};
}
constexpr std::optional<Period> On(Date date, Hemisphere hemisphere) {
  using namespace std::chrono;
  if (!date.ok() || int(date.year()) <= 1 || date.year() == (year::max)()) return std::nullopt;
  const auto month_number = unsigned(date.month());
  const auto block = month_number % 12 / 3;
  const auto label = (block + (hemisphere == Hemisphere::south ? 1 : 3)) % 4;
  const year_month first{date.year() - years{month_number <= 2}, month{block ? block * 3 : 12}};
  return Period{static_cast<Season>(label), first / 1, (first + months{3}) / 1};
}
inline Date LocalDate(std::time_t now = std::time(nullptr)) {
  using namespace std::chrono;
  std::tm t{};
#ifdef _WIN32
  if (now == std::time_t(-1) || localtime_s(&t, &now)) return {};
#else
  if (now == std::time_t(-1) || !localtime_r(&now, &t)) return {};
#endif
  return year{t.tm_year + 1900} / month{unsigned(t.tm_mon + 1)} / day{unsigned(t.tm_mday)};
}
inline std::string Dates(const Period& period) {
  using namespace std::chrono;
  constexpr std::string_view months[]{"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
  const Date last{sys_days{period.end} - days{1}};
  return std::string(months[unsigned(period.start.month()) - 1]) + " 1, " +
      std::to_string(int(period.start.year())) + " - " +
      std::string(months[unsigned(last.month()) - 1]) + " " +
      std::to_string(unsigned(last.day())) + ", " + std::to_string(int(last.year()));
}
}


