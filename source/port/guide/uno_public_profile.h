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
}  // namespace rexglue_guide
