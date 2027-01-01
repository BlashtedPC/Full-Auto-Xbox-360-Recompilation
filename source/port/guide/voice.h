#pragma once
// Voice chat between the players of one online match, as UNO does it.
//
// 48 kHz Opus with echo cancellation, noise suppression and automatic volume (voice_dsp/) between updated copies.
// A "UNV3" hello is sent beside the older "UNV2" and "UNV1" ones, so older copies are still sent 24 or 16 kHz PCM
// made from the same capture.
#include <SDL3/SDL.h>

#include "uno_voice_dsp.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

namespace rexglue_guide::voice {

inline constexpr std::array<std::uint8_t, 4> kHello{'U', 'N', 'V', '1'};
inline constexpr std::array<std::uint8_t, 4> kWideHello{'U', 'N', 'V', '2'};
inline constexpr std::array<std::uint8_t, 4> kOpusHello{'U', 'N', 'V', '3'};
inline constexpr std::size_t kOpusHeader = kOpusHello.size() + 2;  // and a sequence number
inline constexpr SDL_AudioSpec kFullFormat{SDL_AUDIO_S16LE, 1, uno::voice::kRate};
inline constexpr SDL_AudioSpec kLegacyFormat{SDL_AUDIO_S16LE, 1, 16000};
inline constexpr SDL_AudioSpec kWideFormat{SDL_AUDIO_S16LE, 1, 24000};
inline constexpr int kFramesPerSecond = 50;
inline constexpr int kLegacyBytes = kLegacyFormat.freq * 2 / kFramesPerSecond;
inline constexpr int kWideBytes = kWideFormat.freq * 2 / kFramesPerSecond;
inline constexpr std::size_t kLargestPacket = kWideHello.size() + kWideBytes;
static_assert(kOpusHeader + uno::voice::kMaxOpus <= kLargestPacket);
inline constexpr auto kPeerTimeout = std::chrono::seconds(8);

inline bool IsVoice(const std::uint8_t* data, std::size_t size) {
  return size >= kHello.size() &&
         (std::equal(kHello.begin(), kHello.end(), data) || std::equal(kWideHello.begin(), kWideHello.end(), data) ||
          std::equal(kOpusHello.begin(), kOpusHello.end(), data));
}

class Session {
 public:
  using Time = std::chrono::steady_clock::time_point;
  struct Config {
    bool enabled = false, open_mic = false, talk_held = false, friends_only = false;
    int volume = 100;
    bool gate = true;  // an open microphone sends only while there is something to hear
  };
  // Another player in the match.
  struct Member {
    std::uint32_t token = 0;
    bool is_friend = false, muted = false;
  };
  struct Counts {
    int sent_wide = 0, sent_legacy = 0, played_wide = 0, played_legacy = 0, sent_opus = 0, played_opus = 0;
  } counts;

  ~Session() { Release(); }

  // Heard talking just now?
  bool Talking(std::uint32_t token, Time now) const {
    const auto found = peers_.find(token);
    return found != peers_.end() && now - found->second.talked < kTalkShown;
  }
  bool SelfTalking(Time now) const { return now - self_talked_ < kTalkShown; }

  // Call often (every 10 ms while there is anyone to talk to). `send(token, data, size)` puts one datagram on the wire.
  template <class Send>
  void Tick(Time now, const Config& config, const std::vector<Member>& members, Send&& send) {
    if (!config.enabled) return Release();
    if (!audio_ && now >= next_try_) {
      audio_ = SDL_InitSubSystem(SDL_INIT_AUDIO);
      if (audio_) {
        wide_.reset(SDL_CreateAudioStream(&kFullFormat, &kWideFormat));
        legacy_.reset(SDL_CreateAudioStream(&kFullFormat, &kLegacyFormat));
        sender_ = std::make_unique<uno::voice::Sender>();
      }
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
      ++it;
    }
    if (now >= next_hello_) {
      for (const auto& [token, peer] : peers_) {
        send(token, kHello.data(), kHello.size());
        send(token, kWideHello.data(), kWideHello.size());
        send(token, kOpusHello.data(), kOpusHello.size());
      }
      next_hello_ = now + std::chrono::seconds(1);
    }

    Play(now);
    const bool heard = std::any_of(peers_.begin(), peers_.end(),
                                   [&](const auto& p) { return now - p.second.last_hello < kPeerTimeout; });
    const bool transmit = heard && sender_ && (config.open_mic || config.talk_held);
    if (!transmit) {
      capture_.reset();  // the microphone is open only while talking
      if (wide_) SDL_ClearAudioStream(wide_.get());
      if (legacy_) SDL_ClearAudioStream(legacy_.get());
      if (sender_) sender_->Reset();
      return;
    }
    if (!capture_ && now >= next_try_) {
      capture_ = Open(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, kFullFormat);
      if (!capture_) next_try_ = now + std::chrono::seconds(3);
    }
    if (!capture_) return;
    std::array<std::int16_t, uno::voice::kFrame * 2> raw;
    for (int bytes; (bytes = SDL_GetAudioStreamData(capture_.get(), raw.data(), int(raw.size() * 2))) > 0;)
      sender_->Captured({raw.data(), std::size_t(bytes) / 2});

    std::array<std::uint8_t, kLargestPacket> wide{};
    std::array<std::uint8_t, kHello.size() + kLegacyBytes> old{};
    std::array<std::uint8_t, kOpusHeader + uno::voice::kMaxOpus> opus{};
    std::copy(kWideHello.begin(), kWideHello.end(), wide.begin());
    std::copy(kHello.begin(), kHello.end(), old.begin());
    std::copy(kOpusHello.begin(), kOpusHello.end(), opus.begin());
    while (sender_->Take(frame_)) {
      if (uno::voice::Speaking(frame_)) {
        talk_until_ = now + std::chrono::milliseconds(400);
        self_talked_ = now;
      }
      if (config.open_mic && !config.talk_held && config.gate && now >= talk_until_) continue;
      const std::size_t coded = sender_->Encode(frame_, std::span(opus).subspan(kOpusHeader));
      ++sequence_;
      opus[4] = std::uint8_t(sequence_);
      opus[5] = std::uint8_t(sequence_ >> 8);
      const int frame_bytes = int(frame_.size() * 2);
      const bool have_wide = wide_ && SDL_PutAudioStreamData(wide_.get(), frame_.data(), frame_bytes) &&
                             SDL_GetAudioStreamAvailable(wide_.get()) >= kWideBytes &&
                             SDL_GetAudioStreamData(wide_.get(), wide.data() + kWideHello.size(), kWideBytes) == kWideBytes;
      const bool have_old = legacy_ && SDL_PutAudioStreamData(legacy_.get(), frame_.data(), frame_bytes) &&
                            SDL_GetAudioStreamAvailable(legacy_.get()) >= kLegacyBytes &&
                            SDL_GetAudioStreamData(legacy_.get(), old.data() + kHello.size(), kLegacyBytes) == kLegacyBytes;
      for (const auto& [token, peer] : peers_) {
        if (now - peer.last_hello >= kPeerTimeout) continue;
        if (now - peer.last_opus_hello < kPeerTimeout) {
          if (coded) {
            send(token, opus.data(), kOpusHeader + coded);
            ++counts.sent_opus;
          }
        } else if (now - peer.last_wide_hello < kPeerTimeout) {
          if (have_wide) {
            send(token, wide.data(), wide.size());
            ++counts.sent_wide;
          }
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
    const bool coded = std::equal(kOpusHello.begin(), kOpusHello.end(), data);
    const bool wide = std::equal(kWideHello.begin(), kWideHello.end(), data);
    if (size == kHello.size()) {
      peer.last_hello = now;
      if (wide) peer.last_wide_hello = now;
      if (coded) peer.last_opus_hello = now;
      return;
    }
    if (peer.muted || !volume_ || now - peer.last_hello >= kPeerTimeout) return;
    if (coded) {
      if (size <= kOpusHeader || size > kOpusHeader + uno::voice::kMaxOpus || now - peer.last_opus_hello >= kPeerTimeout)
        return;
      if (peer.receiver.Opus(std::uint16_t(data[4] | data[5] << 8), {data + kOpusHeader, size - kOpusHeader}))
        peer.talked = now;
      ++counts.played_opus;
      return;
    }
    const int bytes = wide ? kWideBytes : kLegacyBytes;
    if (size != kHello.size() + bytes || (wide && now - peer.last_wide_hello >= kPeerTimeout)) return;
    // An older copy's PCM, brought up to 48 kHz.
    if (!peer.upsample || peer.upsample_wide != wide) {
      peer.upsample.reset(SDL_CreateAudioStream(wide ? &kWideFormat : &kLegacyFormat, &kFullFormat));
      peer.upsample_wide = wide;
    }
    if (!peer.upsample || !SDL_PutAudioStreamData(peer.upsample.get(), data + kHello.size(), bytes)) return;
    std::array<std::int16_t, uno::voice::kFrame * 2> pcm;
    const int got = SDL_GetAudioStreamData(peer.upsample.get(), pcm.data(), int(pcm.size() * 2));
    if (got <= 0) return;
    if (peer.receiver.Samples({pcm.data(), std::size_t(got) / 2})) peer.talked = now;
    ++(wide ? counts.played_wide : counts.played_legacy);
  }

 private:
  using Stream = std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)>;
  static constexpr auto kTalkShown = std::chrono::milliseconds(350);
  struct Peer {
    Time last_hello{}, last_wide_hello{}, last_opus_hello{}, talked{};
    uno::voice::Receiver receiver;
    Stream upsample{nullptr, &SDL_DestroyAudioStream};
    bool upsample_wide = false, allowed = false, muted = false;
  };

  // Everyone together into one speaker stream, which is also what the echo canceller is shown.
  void Play(Time now) {
    if (!volume_ || !sender_ || peers_.empty()) {
      speaker_.reset();
      return;
    }
    if (!speaker_ && now >= next_speaker_try_) {
      speaker_ = Open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, kFullFormat);
      next_speaker_try_ = now + std::chrono::seconds(3);
    }
    for (int tick = 0; speaker_ && tick < 8 && SDL_GetAudioStreamQueued(speaker_.get()) < uno::voice::kTick * 2 * 4;
         ++tick) {
      std::array<std::int32_t, uno::voice::kTick> mix{};
      for (auto& [token, peer] : peers_)
        if (!peer.muted) peer.receiver.Mix(mix.data());
      std::array<std::int16_t, uno::voice::kTick> out;
      for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = std::int16_t(std::clamp(mix[i] * volume_ / 100, -32768, 32767));
      sender_->Heard(out.data());
      if (!SDL_PutAudioStreamData(speaker_.get(), out.data(), int(out.size() * 2))) break;
    }
  }

  static Stream Open(SDL_AudioDeviceID device, const SDL_AudioSpec& format) {
    Stream stream{SDL_OpenAudioDeviceStream(device, &format, nullptr, nullptr), &SDL_DestroyAudioStream};
    if (stream && !SDL_ResumeAudioStreamDevice(stream.get())) stream.reset();
    return stream;
  }
  void Release() {
    peers_.clear();
    capture_.reset();
    speaker_.reset();
    wide_.reset();
    legacy_.reset();
    sender_.reset();
    if (audio_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    audio_ = false;
    next_hello_ = next_try_ = next_speaker_try_ = self_talked_ = talk_until_ = {};
  }

  std::unordered_map<std::uint32_t, Peer> peers_;
  Stream capture_{nullptr, &SDL_DestroyAudioStream}, speaker_{nullptr, &SDL_DestroyAudioStream};
  Stream wide_{nullptr, &SDL_DestroyAudioStream}, legacy_{nullptr, &SDL_DestroyAudioStream};
  std::unique_ptr<uno::voice::Sender> sender_;
  std::vector<std::int16_t> frame_;
  std::uint16_t sequence_ = 0;
  Time next_hello_{}, next_try_{}, next_speaker_try_{}, self_talked_{}, talk_until_{};
  int volume_ = 100;
  bool audio_ = false;
};
}  // namespace rexglue_guide::voice
