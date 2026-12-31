#pragma once
// Proves that datagrams sent straight to a player arrive, and times them.
//
// Now and then a probe goes to the same address the game's own packets go to,
// and the other side answers. An answer within the last two seconds means the
// direct path works, so the relayed copy can be left out; without one the
// packets go both ways again. Only sent to builds that read probes.
//
// "RXDP" type(1) nonce(4) sent_us(8) title_port(2) sender_xnaddr(36)

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <utility>

namespace rexglue_guide::path_probe {

inline constexpr std::size_t kSize = 55;
inline constexpr std::size_t kAddressSize = 36;
inline constexpr int64_t kEveryUs = 500'000;
inline constexpr int64_t kConfirmedForUs = 2'000'000;
inline constexpr int64_t kStaleUs = 5'000'000;
enum class Type : uint8_t { kPing = 1, kPong = 2 };

struct Probe {
  Type type = Type::kPing;
  uint32_t nonce = 0;
  int64_t sent_us = 0;
  uint16_t title_port = 0;
  std::array<uint8_t, kAddressSize> sender{};
};

inline constexpr uint32_t Ports(uint16_t ours, uint16_t theirs) { return (uint32_t(ours) << 16) | theirs; }

inline std::array<uint8_t, kSize> Write(const Probe& p) {
  std::array<uint8_t, kSize> out{};
  std::memcpy(out.data(), "RXDP", 4);
  out[4] = uint8_t(p.type);
  for (int i = 0; i < 4; ++i) out[5 + i] = uint8_t(p.nonce >> (24 - 8 * i));
  for (int i = 0; i < 8; ++i) out[9 + i] = uint8_t(uint64_t(p.sent_us) >> (56 - 8 * i));
  out[17] = uint8_t(p.title_port >> 8);
  out[18] = uint8_t(p.title_port);
  std::memcpy(out.data() + 19, p.sender.data(), kAddressSize);
  return out;
}

inline std::optional<Probe> Read(const uint8_t* data, std::size_t size) {
  if (size != kSize || std::memcmp(data, "RXDP", 4) != 0 || data[4] < 1 || data[4] > 2) return std::nullopt;
  Probe p;
  p.type = Type(data[4]);
  for (int i = 0; i < 4; ++i) p.nonce = (p.nonce << 8) | data[5 + i];
  uint64_t sent = 0;
  for (int i = 0; i < 8; ++i) sent = (sent << 8) | data[9 + i];
  p.sent_us = int64_t(sent);
  p.title_port = uint16_t((data[17] << 8) | data[18]);
  std::memcpy(p.sender.data(), data + 19, kAddressSize);
  return p;
}

// One per process. `machine` names the other instance; `ports` is our title
// port and theirs, each pair having router mappings of its own.
class Paths {
 public:
  // True when a probe is due; fills its nonce.
  bool Due(uint64_t machine, uint32_t ports, int64_t now_us, uint32_t* nonce) {
    std::lock_guard lock(mutex_);
    State& s = states_[{machine, ports}];
    if (s.sent_us && now_us - s.sent_us < kEveryUs) return false;
    if (!s.nonce) s.nonce = std::random_device{}() | 1u;
    s.sent_us = now_us;
    *nonce = s.nonce;
    return true;
  }

  // An answer. False when it isn't one to a probe of ours.
  bool Answered(uint64_t machine, uint32_t ports, uint32_t nonce, int64_t sent_us, int64_t now_us) {
    std::lock_guard lock(mutex_);
    const auto found = states_.find({machine, ports});
    if (found == states_.end() || found->second.nonce != nonce) return false;
    const int64_t took = now_us - sent_us;
    if (took < 0 || took > kStaleUs) return false;
    State& s = found->second;
    s.answered_us = now_us;
    s.samples[s.next++ % s.samples.size()] = int(std::max<int64_t>(1, (took + 500) / 1000));
    return true;
  }

  bool Direct(uint64_t machine, uint32_t ports, int64_t now_us) {
    std::lock_guard lock(mutex_);
    const auto found = states_.find({machine, ports});
    return found != states_.end() && found->second.answered_us && now_us - found->second.answered_us < kConfirmedForUs;
  }

  // Milliseconds there and back: the best of the last few answers, so the
  // wait for the game to read its socket counts as little as it can.
  std::optional<int> PingMs(uint64_t machine, int64_t now_us) {
    std::lock_guard lock(mutex_);
    std::optional<int> best;
    for (const auto& [key, s] : states_) {
      if (key.first != machine || !s.answered_us || now_us - s.answered_us > kStaleUs) continue;
      for (int ms : s.samples) {
        if (ms && (!best || ms < *best)) best = ms;
      }
    }
    return best;
  }

 private:
  struct State {
    uint32_t nonce = 0;
    int64_t sent_us = 0;
    int64_t answered_us = 0;
    std::array<int, 8> samples{};
    std::size_t next = 0;
  };
  std::mutex mutex_;
  std::map<std::pair<uint64_t, uint32_t>, State> states_;
};

}  // namespace rexglue_guide::path_probe
