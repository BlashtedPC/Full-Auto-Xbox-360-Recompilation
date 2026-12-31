#pragma once
// Voice chat between the players of one online match, as UNO does it. Off by default, and the Guide shows it as
// Disabled: RexLiveless does not support voice chat, so this is the players' end kept ready.
//
// 16-bit mono in 20 ms frames. A "UNV2" hello is sent beside the old "UNV1" one: a peer that sends "UNV2" gets 24 kHz
// frames, any other gets 16 kHz made from the same capture. Only SDL and the standard library, so it can be tested alone.
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <vector>

namespace rexglue_guide::voice {

inline constexpr std::array<std::uint8_t, 4> kHello{'U', 'N', 'V', '1'};
inline constexpr std::array<std::uint8_t, 4> kWideHello{'U', 'N', 'V', '2'};
inline constexpr SDL_AudioSpec kLegacyFormat{SDL_AUDIO_S16LE, 1, 16000};
inline constexpr SDL_AudioSpec kWideFormat{SDL_AUDIO_S16LE, 1, 24000};
inline constexpr int kFramesPerSecond = 50;
inline constexpr int kLegacyBytes = kLegacyFormat.freq * 2 / kFramesPerSecond;
inline constexpr int kWideBytes = kWideFormat.freq * 2 / kFramesPerSecond;
inline constexpr std::size_t kLargestPacket = kWideHello.size() + kWideBytes;
inline constexpr auto kPeerTimeout = std::chrono::seconds(8);

inline bool IsVoice(const std::uint8_t* data, std::size_t size) {
  return size >= kHello.size() &&
         (std::equal(kHello.begin(), kHello.end(), data) || std::equal(kWideHello.begin(), kWideHello.end(), data));
}

class Session {
 public:
  using Time = std::chrono::steady_clock::time_point;
  struct Config {
    bool enabled = false, open_mic = false, talk_held = false, friends_only = false;
    int volume = 100;
  };
  // Another player in the match.
  struct Member {
    std::uint32_t token = 0;
    bool is_friend = false, muted = false;
  };
  struct Counts {
    int sent_wide = 0, sent_legacy = 0, played_wide = 0, played_legacy = 0;
  } counts;

  ~Session() { Release(); }

  // Call often (every 10 ms while there is anyone to talk to). `send(token, data, size)` puts one datagram on the wire.
  template <class Send>
  void Tick(Time now, const Config& config, const std::vector<Member>& members, Send&& send) {
    if (!config.enabled) return Release();
    if (!audio_ && now >= next_try_) {
      audio_ = SDL_InitSubSystem(SDL_INIT_AUDIO);
      if (audio_) legacy_.reset(SDL_CreateAudioStream(&kWideFormat, &kLegacyFormat));
      next_try_ = audio_ ? Time{} : now + std::chrono::seconds(3);
    }
    if (!audio_) return;
    volume_ = std::clamp(config.volume, 0, 100);
    for (auto it = peers_.begin(); it != peers_.end();) it->second.allowed = false, ++it;
    for (const auto& member : members) {
      if (config.friends_only && !member.is_friend) continue;
      auto& peer = peers_[member.token];
      peer.allowed = true;
      peer.muted = member.muted;
    }
    for (auto it = peers_.begin(); it != peers_.end();) {
      if (!it->second.allowed) {
        it = peers_.erase(it);
        continue;
      }
      if (it->second.muted || !volume_ || now - it->second.last_hello >= kPeerTimeout) it->second.playback.reset();
      ++it;
    }
    if (now >= next_hello_) {
      for (const auto& [token, peer] : peers_) {
        send(token, kHello.data(), kHello.size());
        send(token, kWideHello.data(), kWideHello.size());
      }
      next_hello_ = now + std::chrono::seconds(1);
    }

    const bool heard = std::any_of(peers_.begin(), peers_.end(),
                                   [&](const auto& p) { return now - p.second.last_hello < kPeerTimeout; });
    const bool transmit = heard && (config.open_mic || config.talk_held);
    if (!transmit) {
      capture_.reset();  // the microphone is open only while talking
      if (legacy_) SDL_ClearAudioStream(legacy_.get());
      return;
    }
    if (!capture_ && now >= next_try_) {
      capture_ = Open(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, kWideFormat);
      if (!capture_) next_try_ = now + std::chrono::seconds(3);
    }
    std::array<std::uint8_t, kLargestPacket> wide{};
    std::array<std::uint8_t, kHello.size() + kLegacyBytes> old{};
    std::copy(kWideHello.begin(), kWideHello.end(), wide.begin());
    std::copy(kHello.begin(), kHello.end(), old.begin());
    for (int frame = 0; frame < 4 && capture_ && SDL_GetAudioStreamAvailable(capture_.get()) >= kWideBytes; ++frame) {
      if (SDL_GetAudioStreamData(capture_.get(), wide.data() + kWideHello.size(), kWideBytes) != kWideBytes) break;
      const bool have_old = legacy_ && SDL_PutAudioStreamData(legacy_.get(), wide.data() + kWideHello.size(), kWideBytes) &&
                            SDL_GetAudioStreamAvailable(legacy_.get()) >= kLegacyBytes &&
                            SDL_GetAudioStreamData(legacy_.get(), old.data() + kHello.size(), kLegacyBytes) == kLegacyBytes;
      for (const auto& [token, peer] : peers_) {
        if (now - peer.last_hello >= kPeerTimeout) continue;
        if (now - peer.last_wide_hello < kPeerTimeout) {
          send(token, wide.data(), wide.size());
          ++counts.sent_wide;
        } else if (have_old) {
          send(token, old.data(), old.size());
          ++counts.sent_legacy;
        }
      }
    }
  }

  // A voice datagram from a member; the caller has checked who sent it.
  void Receive(std::uint32_t token, const std::uint8_t* data, std::size_t size, Time now) {
    const auto found = peers_.find(token);
    if (found == peers_.end() || !IsVoice(data, size)) return;
    auto& peer = found->second;
    const bool wide = std::equal(kWideHello.begin(), kWideHello.end(), data);
    const int bytes = wide ? kWideBytes : kLegacyBytes;
    if (size == kHello.size()) {
      peer.last_hello = now;
      if (wide) peer.last_wide_hello = now;
      return;
    }
    if (size != kHello.size() + bytes || peer.muted || !volume_ || now - peer.last_hello >= kPeerTimeout ||
        (wide && now - peer.last_wide_hello >= kPeerTimeout))
      return;
    if (peer.wide_playback != wide) {
      peer.playback.reset();
      peer.wide_playback = wide;
      peer.next_try = {};
    }
    if (!peer.playback && now >= peer.next_try) {
      peer.playback = Open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, wide ? kWideFormat : kLegacyFormat);
      peer.next_try = now + std::chrono::seconds(3);
    }
    if (!peer.playback) return;
    SDL_SetAudioStreamGain(peer.playback.get(), volume_ / 100.0f);
    if (SDL_GetAudioStreamQueued(peer.playback.get()) > 5 * bytes) SDL_ClearAudioStream(peer.playback.get());
    if (SDL_PutAudioStreamData(peer.playback.get(), data + kHello.size(), bytes)) ++(wide ? counts.played_wide : counts.played_legacy);
  }

 private:
  using Stream = std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)>;
  struct Peer {
    Time last_hello{}, last_wide_hello{}, next_try{};
    Stream playback{nullptr, &SDL_DestroyAudioStream};
    bool wide_playback = false, allowed = false, muted = false;
  };

  static Stream Open(SDL_AudioDeviceID device, const SDL_AudioSpec& format) {
    Stream stream{SDL_OpenAudioDeviceStream(device, &format, nullptr, nullptr), &SDL_DestroyAudioStream};
    if (stream && !SDL_ResumeAudioStreamDevice(stream.get())) stream.reset();
    return stream;
  }
  void Release() {
    peers_.clear();
    capture_.reset();
    legacy_.reset();
    if (audio_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    audio_ = false;
    next_hello_ = next_try_ = {};
  }

  std::unordered_map<std::uint32_t, Peer> peers_;
  Stream capture_{nullptr, &SDL_DestroyAudioStream}, legacy_{nullptr, &SDL_DestroyAudioStream};
  Time next_hello_{}, next_try_{};
  int volume_ = 100;
  bool audio_ = false;
};
}  // namespace rexglue_guide::voice
