#pragma once
#include <string>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace full_auto {
inline std::string SessionIdentity(const nlohmann::json& row) {
  if (!row.is_object()) return {};
  auto normalize = [](std::string value) -> std::string {
    if (value.size() != 16 || value.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
        value.find_first_not_of('0') == std::string::npos) return {};
    std::transform(value.begin(), value.end(), value.begin(), [](char c) {
      return c >= 'A' && c <= 'F' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return value;
  };
  for (const auto* key : {"info", "session_id", "id"}) {
    const auto field = row.find(key);
    if (field == row.end() || !field->is_string()) continue;
    const auto& value = field->get_ref<const std::string&>();
    const auto id = normalize(std::string(key) == "info" ? value.substr(0, 16) : value);
    if (!id.empty()) return id;
  }
  return {};
}

inline bool IsFullAutoSession(const nlohmann::json& row) {
  if (!row.is_object()) return false;
  const auto title = row.find("title_id");
  return title == row.end() ||
      (title->is_string() && title->get_ref<const std::string&>() == "534507D5") ||
      (title->is_number_unsigned() && title->get<uint64_t>() == 0x534507D5u);
}
}
