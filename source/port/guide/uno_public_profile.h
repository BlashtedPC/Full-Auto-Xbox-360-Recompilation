// Another player's card: RexLiveless serves it at /api/users/<gamertag>.
#pragma once
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "backend.h"

namespace rexglue_guide {
struct PublicProfiles {
  std::mutex mutex;
  std::map<std::string, std::optional<Profile>> seen;
  std::vector<std::string> wanted;
};
inline PublicProfiles& PublicProfileStore() {
  static PublicProfiles store;
  return store;
}
// Empty until the server answers; asking starts the fetch.
inline std::optional<Profile> PublicProfile(const std::string& gamertag) {
  auto& store = PublicProfileStore();
  std::lock_guard lock(store.mutex);
  const auto [it, fresh] = store.seen.try_emplace(gamertag);
  if (fresh) store.wanted.push_back(gamertag);
  return it->second;
}
// Gamertags seen on the game's own leaderboards, so their cards can open for anyone listed.
struct SeenNames {
  std::mutex mutex;
  std::map<unsigned long long, std::string> names;
};
inline SeenNames& SeenNameStore() {
  static SeenNames store;
  return store;
}
inline void RememberGamertag(unsigned long long xuid, const std::string& gamertag) {
  if (!xuid || gamertag.empty()) return;
  auto& store = SeenNameStore();
  std::lock_guard lock(store.mutex);
  store.names[xuid] = gamertag;
}
inline std::string KnownGamertag(unsigned long long xuid) {
  auto& store = SeenNameStore();
  std::lock_guard lock(store.mutex);
  const auto it = store.names.find(xuid);
  return it == store.names.end() ? std::string() : it->second;
}
}  // namespace rexglue_guide
