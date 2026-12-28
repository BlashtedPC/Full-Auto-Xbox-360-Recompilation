#pragma once

#include <algorithm>
#include <compare>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace full_auto::recent_players {

inline constexpr size_t kHistoryLimit = 50;
inline constexpr size_t kMaxAccounts = 12;
inline constexpr size_t kMaxSessionPlayers = 8;
inline constexpr size_t kMaxSessions = 16;

inline bool IsOnlineXuid(uint64_t xuid) {
  return xuid != 0x0009000000000000ULL && (xuid >> 48) == 0x0009;
}

inline bool ValidTag(std::string_view name) {
  if (name.empty() || name.size() > 15) return false;
  const auto letter = [](char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'); };
  if (!letter(name.front()) || name.back() == ' ') return false;
  bool space = false;
  for (char ch : name) {
    if (!letter(ch) && !(ch >= '0' && ch <= '9') && ch != ' ') return false;
    if (ch == ' ' && space) return false;
    space = ch == ' ';
  }
  return true;
}

struct Scope {
  uint64_t viewer = 0;
  std::string realm;
  auto operator<=>(const Scope&) const = default;
  explicit operator bool() const {
    return IsOnlineXuid(viewer) && !realm.empty() && realm.size() <= 256;
  }
};

template <typename Account>
Scope ScopeOf(const Account& account) {
  if (!account.signed_in || account.token.empty() || account.server_host.empty() ||
      !account.server_port || !IsOnlineXuid(account.me.xuid)) return {};
  return {account.me.xuid,
          std::string(account.server_tls ? "https://" : "http://") + account.server_host + ":" +
              std::to_string(account.server_port)};
}

struct Peer {
  uint64_t xuid = 0;
  int64_t seen = 0;
  std::string gamertag;  // empty if current account has no verified name for this XUID
};

inline uint64_t ReadNetworkXuid(std::span<const uint8_t, 8> bytes) {
  uint64_t xuid = 0;
  for (uint8_t byte : bytes) xuid = (xuid << 8) | byte;
  return xuid;
}

// Payload validation stays separate from native counters/status. Never infer
// participants from slot counts, LAN discovery, or unauthenticated datagrams.
inline std::vector<uint64_t> DecodeRemoteMembers(std::span<const uint8_t> bytes, uint32_t count) {
  std::vector<uint64_t> result;
  if (!count || count > kMaxSessionPlayers || bytes.size() != size_t(count) * 8) return result;
  for (uint32_t i = 0; i < count; ++i) {
    const auto xuid = ReadNetworkXuid(std::span<const uint8_t, 8>(bytes.data() + size_t(i) * 8, 8));
    if (IsOnlineXuid(xuid) && std::find(result.begin(), result.end(), xuid) == result.end())
      result.push_back(xuid);
  }
  return result;
}

enum class PublicSessionPhase { none, waiting, running, ambiguous };
class History {
 public:
  // Read only the native XGI Create/Start/End/Delete lifecycle; expose no IDs.
  PublicSessionPhase ActivityPhase(const Scope& owner) const {
    std::lock_guard lock(mutex_);
    if(!owner)return PublicSessionPhase::ambiguous;
    PublicSessionPhase phase=PublicSessionPhase::none;
    for(const auto& [handle,match]:sessions_) {
      if(match.owner!=owner)continue;
      if(phase!=PublicSessionPhase::none)return PublicSessionPhase::ambiguous;
      phase=match.running?PublicSessionPhase::running:PublicSessionPhase::waiting;
    }
    return phase;
  }
  // The Guide owns the private destination. No I/O is done in the XGI callbacks.
  void Configure(std::filesystem::path file) {
    std::lock_guard lock(mutex_);
    if (file.empty() || file == file_) return;
    file_ = std::move(file);
    records_.clear();
    dirty_ = false;
    ReadLocked();
  }

  void Create(const Scope& owner, uint32_t handle, uint8_t kid_kind) {
    std::lock_guard lock(mutex_);
    sessions_.erase(handle);  // Native handle reuse cannot inherit an older roster.
    if (!owner || !handle || (kid_kind & 0xF0) != 0x80 ||
        sessions_.size() >= kMaxSessions) return;
    sessions_.emplace(handle, Match{owner});
  }

  void Members(const Scope& owner, uint32_t handle, bool joined, std::span<const uint64_t> remote,
               int64_t now = std::time(nullptr)) {
    std::lock_guard lock(mutex_);
    auto session = sessions_.find(handle);
    if (!owner || session == sessions_.end() || session->second.owner != owner) return;
    auto& match = session->second;
    for (const uint64_t xuid : remote) {
      if (xuid == owner.viewer || !IsOnlineXuid(xuid)) continue;
      const auto found = std::find(match.roster.begin(), match.roster.end(), xuid);
      if (joined) {
        if (found == match.roster.end() && match.roster.size() < kMaxSessionPlayers) {
          match.roster.push_back(xuid);
          if (match.running) SawLocked(owner, xuid, now);
        }
      } else if (found != match.roster.end()) {
        match.roster.erase(found);
      }
    }
  }

  void Race(const Scope& owner, uint32_t handle, bool started, int64_t now = std::time(nullptr)) {
    std::lock_guard lock(mutex_);
    auto session = sessions_.find(handle);
    if (!owner || session == sessions_.end() || session->second.owner != owner) return;
    auto& match = session->second;
    if (match.running == started) return;
    match.running = started;
    if (started) {
      for (const auto xuid : match.roster) SawLocked(owner, xuid, now);
    }
  }

  void Delete(uint32_t handle) {
    std::lock_guard lock(mutex_);
    sessions_.erase(handle);
  }

  void ResetSessions() {
    std::lock_guard lock(mutex_);
    sessions_.clear();
  }

  std::vector<Peer> List(const Scope& owner) const {
    std::lock_guard lock(mutex_);
    if (!owner) return {};
    const auto found = records_.find(owner);
    return found == records_.end() ? std::vector<Peer>{} : found->second;
  }

  // Names enrich a known record; they cannot create encounters.
  void RememberName(const Scope& owner, uint64_t peer, std::string_view verified_name) {
    if (!owner || !ValidTag(verified_name)) return;
    std::lock_guard lock(mutex_);
    const auto found = records_.find(owner);
    if (found == records_.end()) return;
    const auto user = std::ranges::find(found->second, peer, &Peer::xuid);
    if (user == found->second.end() || user->gamertag == verified_name) return;
    user->gamertag = verified_name;
    dirty_ = true;
  }

  bool Flush() {
    std::lock_guard lock(mutex_);
    if (!dirty_) return true;
    if (file_.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(file_.parent_path(), error);
    if (error) return false;
    nlohmann::json accounts = nlohmann::json::array();
    for (const auto& [owner, peers] : records_) {
      nlohmann::json history = nlohmann::json::array();
      for (const auto& peer : peers)
        history.push_back({{"xuid", peer.xuid}, {"seen", peer.seen}, {"gamertag", peer.gamertag}});
      accounts.push_back({{"viewer", owner.viewer}, {"realm", owner.realm}, {"peers", std::move(history)}});
    }
    auto temp = file_;
    temp += ".tmp";
    {
      std::ofstream output(temp, std::ios::binary | std::ios::trunc);
      const auto data = nlohmann::json{{"version", 1}, {"accounts", std::move(accounts)}}.dump();
      if (!output.write(data.data(), data.size()).flush()) return false;
    }
    // MSVC implements rename as a single replace-existing filesystem operation.
    std::filesystem::rename(temp, file_, error);
    if (error) return false;
    dirty_ = false;
    return true;
  }

 private:
  struct Match {
    Scope owner;
    bool running = false;
    std::vector<uint64_t> roster;
  };

  void SawLocked(const Scope& owner, uint64_t xuid, int64_t now) {
    if (now <= 0) return;
    if (!records_.contains(owner) && records_.size() >= kMaxAccounts) {
      const auto last_seen = [](const auto& row) {
        return row.second.empty() ? int64_t{0} : row.second.front().seen;
      };
      records_.erase(std::min_element(records_.begin(), records_.end(),
          [&](const auto& a, const auto& b) { return last_seen(a) < last_seen(b); }));
    }
    auto& peers = records_[owner];
    const auto found = std::ranges::find(peers, xuid, &Peer::xuid);
    if (found != peers.end() && now < found->seen) return;
    std::string name;
    if (found != peers.end()) {
      name = std::move(found->gamertag);
      peers.erase(found);
    }
    const auto insert = std::find_if(peers.begin(), peers.end(),
        [&](const auto& peer) { return peer.seen <= now; });
    peers.insert(insert, Peer{xuid, now, std::move(name)});
    if (peers.size() > kHistoryLimit) peers.resize(kHistoryLimit);
    dirty_ = true;
  }

  void ReadLocked() {
    std::error_code error;
    const auto size = std::filesystem::file_size(file_, error);
    if (error || size == 0 || size > 384 * 1024) return;
    std::ifstream input(file_, std::ios::binary);
    std::string bytes(static_cast<size_t>(size), '\0');
    if (!input.read(bytes.data(), bytes.size())) return;
    const auto unpack = nlohmann::json::parse(bytes, nullptr, false);
    if (!unpack.is_object() || !unpack.contains("version") || unpack["version"] != 1 ||
        !unpack.contains("accounts") || !unpack["accounts"].is_array()) return;
    const auto now = std::time(nullptr);
    const auto unsigned_field = [](const auto& obj, const char* key) -> uint64_t {
      auto f = obj.find(key);
      return f != obj.end() && f->is_number_unsigned() ? f->template get<uint64_t>() : 0;
    };
    for (const auto& entry : unpack["accounts"]) {
      if (records_.size() >= kMaxAccounts) break;
      if (!entry.is_object() || !entry.contains("realm") || !entry["realm"].is_string() ||
          !entry.contains("peers") || !entry["peers"].is_array()) continue;
      Scope owner{unsigned_field(entry, "viewer"), entry["realm"].get<std::string>()};
      if (!owner || records_.contains(owner)) continue;
      std::vector<Peer> peers;
      for (const auto& value : entry["peers"]) {
        if (peers.size() >= kHistoryLimit) break;
        if (!value.is_object()) continue;
        const auto xuid = unsigned_field(value, "xuid");
        const auto seen = unsigned_field(value, "seen");
        if (!IsOnlineXuid(xuid) || xuid == owner.viewer || !seen || now <= 0 ||
            seen > uint64_t(now) || std::ranges::find(peers, xuid, &Peer::xuid) != peers.end()) continue;
        std::string name;
        const auto tag = value.find("gamertag");
        if (tag != value.end() && tag->is_string() && ValidTag(tag->get_ref<const std::string&>()))
          name = tag->get<std::string>();
        peers.push_back({xuid, static_cast<int64_t>(seen), std::move(name)});
      }
      std::ranges::stable_sort(peers, std::greater<>{}, &Peer::seen);
      if (!peers.empty()) records_.emplace(std::move(owner), std::move(peers));
    }
  }

  mutable std::mutex mutex_;
  std::filesystem::path file_;
  std::map<uint32_t, Match> sessions_;
  std::map<Scope, std::vector<Peer>> records_;
  bool dirty_ = false;
};

inline History& Store() {
  static History history;
  return history;
}

}  // namespace full_auto::recent_players

