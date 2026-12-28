// RexLiveless does not list the requests you sent, so this device remembers
// them, per account.
#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace rexglue_guide::sent_requests {
inline nlohmann::json Load(const std::filesystem::path& dir) {
  std::ifstream file(dir / "sent_requests.json");
  auto j = file ? nlohmann::json::parse(file, nullptr, false) : nlohmann::json::object();
  return j.is_object() ? j : nlohmann::json::object();
}
inline std::vector<std::string> List(const std::filesystem::path& dir, uint64_t me) {
  std::vector<std::string> names;
  const auto j = Load(dir);
  if (const auto it = j.find(std::to_string(me)); it != j.end() && it->is_array())
    for (const auto& name : *it)
      if (name.is_string()) names.push_back(name.get<std::string>());
  return names;
}
inline void Set(const std::filesystem::path& dir, uint64_t me, const std::string& name, bool present) {
  if (!me || name.empty()) return;
  auto names = List(dir, me);
  std::erase(names, name);
  if (present) names.push_back(name);
  auto j = Load(dir);
  j[std::to_string(me)] = names;
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  std::ofstream(dir / "sent_requests.json", std::ios::trunc) << j.dump(2);
}
}  // namespace rexglue_guide::sent_requests
