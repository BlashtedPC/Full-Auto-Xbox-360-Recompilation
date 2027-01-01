#pragma once
// Gamer zones, as on the 360. The player's choice is kept on this device and sent with the
// profile; other players' zones show once the server returns them.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <system_error>

namespace rexglue_guide::zones {
inline constexpr const char* kNames[] = {"None", "Recreation", "Pro", "Family", "Underground"};
inline constexpr int kCount = 5;
inline int Index(const std::string& name) {
  for (int i = 1; i < kCount; ++i)
    if (name == kNames[i]) return i;
  return 0;
}
// What the server said about a player (network thread), and the UI thread asking.
inline std::mutex g_mutex;
inline std::map<uint64_t, int> g_remote, g_own;
inline void Remember(uint64_t xuid, const std::string& name) {
  std::lock_guard lock(g_mutex);
  g_remote[xuid] = Index(name);
}
inline int Remote(uint64_t xuid) {
  std::lock_guard lock(g_mutex);
  const auto found = g_remote.find(xuid);
  return found == g_remote.end() ? 0 : found->second;
}
inline std::filesystem::path File(const std::filesystem::path& dir, uint64_t xuid) {
  return dir / ("gamer_zone_" + std::to_string(xuid) + ".txt");
}
inline int Load(const std::filesystem::path& dir, uint64_t xuid) {
  std::lock_guard lock(g_mutex);
  if (const auto found = g_own.find(xuid); found != g_own.end()) return found->second;
  std::string name;
  std::ifstream(File(dir, xuid)) >> name;
  return g_own[xuid] = Index(name);
}
inline void Save(const std::filesystem::path& dir, uint64_t xuid, int zone) {
  std::lock_guard lock(g_mutex);
  g_own[xuid] = zone;
  std::error_code error;
  std::filesystem::create_directories(dir, error);
  std::ofstream(File(dir, xuid), std::ios::trunc) << kNames[zone];
}
}  // namespace rexglue_guide::zones
