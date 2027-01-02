#pragma once
// Voice chat (voice.h does the talking; voice_chat.inc carries it). On by default; the player can turn it off in the Guide
// or the launcher settings.
#include <rex/settings_registry.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace full_auto::voice_chat {
class Settings final : public rex::SettingOwner {
 public:
  Settings() : SettingOwner("full_auto") {}
  REX_SETTING(bool, voice_chat, true, "Enable online voice chat");
  REX_SETTING(bool, voice_open_mic, false, "Transmit without holding the talk key");
  REX_SETTING(bool, voice_friends_only, false, "Limit voice chat to RexLiveless friends");
  REX_SETTING(rex::i32, voice_chat_volume, 100, "Incoming voice volume", rex::Range{0, 100});
  REX_SETTING(std::string, push_to_talk_key, "G", "Hold this key to transmit voice");
};
inline Settings settings;

// The talk key is read on the UI thread and used on the network thread; a lease, so a stalled UI stops transmitting.
inline std::atomic<std::int64_t> ptt_lease{0};
inline std::int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline void SamplePtt(bool held) { ptt_lease.store(held ? NowMs() : 0, std::memory_order_release); }
inline bool PttHeld() {
  const auto then = ptt_lease.load(std::memory_order_acquire), now = NowMs();
  return then > 0 && now >= then && now - then <= 200;
}

// Who is at what level, for the lobby list. The same socket carries it, so the transport runs
// for this even with voice chat off.
struct Card {
  std::uint64_t xuid = 0;
  std::string gamertag, level;
  unsigned flag = 0;  // one-based country flag, 0 for none
};
void SetOwnCard(const std::string& gamertag, const std::string& level, unsigned flag);
std::vector<Card> PeerCards();  // the other players of the match heard from lately

// Defined in voice_chat.inc, part of the network translation unit. Start is cheap to call every frame.
void Start();
void Stop();
// Heard talking just now? 0 asks about this player's own microphone.
bool Talking(std::uint64_t xuid);
// What the game's own lobby speaker should show for this gamertag: 1 talking, 0 muted, -1 leave it alone.
int LobbyIcon(const std::string& gamertag);
bool Muted(std::uint64_t xuid);
void SetMuted(std::uint64_t xuid, bool muted);
}  // namespace full_auto::voice_chat
