#pragma once

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

#include <nlohmann/json.hpp>

namespace full_auto {
inline std::optional<uint32_t> LauncherMappingId(const nlohmann::json& object, const char* key) {
  if (!object.is_object()) return {};
  const auto value = object.find(key);
  if (value == object.end() || !value->is_number_integer()) return {};
  const double number = value->get<double>();
  if (number < 0 || number > std::numeric_limits<uint32_t>::max()) return {};
  return static_cast<uint32_t>(number);
}

inline std::optional<int32_t> FindLauncherScore(
    const nlohmann::json& views, uint32_t view_id, uint32_t column_id) {
  if (!views.is_array()) return {};
  std::optional<int32_t> result;
  for (const auto& view : views) {
    if (LauncherMappingId(view, "id") != view_id) continue;
    const auto columns = view.find("columns");
    if (columns == view.end() || !columns->is_array()) continue;
    for (const auto& column : *columns) {
      if (LauncherMappingId(column, "attr") != column_id) continue;
      // RexLiveless emits a numeric zero placeholder for strings, blobs and
      // unsupported properties. Only the four numeric Xbox property types count.
      const auto type = LauncherMappingId(column, "type");
      if (type != 1u && type != 2u && type != 3u && type != 5u) continue;
      const auto value = column.find("value");
      if (value == column.end() || !value->is_number()) continue;
      const double number = value->get<double>();
      if (!std::isfinite(number) || std::trunc(number) != number ||
          number < std::numeric_limits<int32_t>::min() || number > std::numeric_limits<int32_t>::max()) continue;
      // Underspecified or ambiguous submissions must not create a leaderboard score.
      const auto score = static_cast<int32_t>(number);
      if (result && *result != score) return {};
      result = score;
    }
  }
  return result;
}

void ReportAcceptedLauncherScores(const nlohmann::json& views);
}
