// Included in the RexLiveless network translation unit so it shares the peer table and relay.
// The same transport as UNO's and Heavy Weapon's voice chat, on a UDP port of its own that the title never sees.
#include "voice.h"
#include "voice_chat.h"

#include <thread>
#include <unordered_set>

namespace rexglue_guide::net {
namespace {
namespace voice = rexglue_guide::voice;
namespace chat = full_auto::voice_chat;

constexpr uint16_t kVoicePort = 61021;
constexpr int kVoiceDatagram = 1200;
static_assert(voice::kLargestPacket + kHeaderSize + kRelayHeaderSize <= kVoiceDatagram);
std::mutex g_voice_mutes_mutex;
std::unordered_set<uint64_t> g_voice_mutes;
std::mutex g_voice_worker_mutex;
std::jthread g_voice_worker;

// The other players of the match: a LIVE session key and game traffic in the last 30 seconds.
std::vector<std::pair<uint32_t, uint64_t>> VoicePlayers(uint64_t me, std::chrono::steady_clock::time_point now) {
  std::vector<std::pair<uint32_t, uint64_t>> playing;
  std::lock_guard lock(g_peers_mutex);
  for (const auto& [token, peer] : g_peers)
    if ((peer.kid[0] & 0xF0) == 0x80 && peer.addr.Xuid() && peer.addr.Xuid() != me &&
        now - peer.voice_last_game_packet < std::chrono::seconds(30))
      playing.emplace_back(token, peer.addr.Xuid());
  return playing;
}

void ReceiveVoice(Sock& socket, voice::Session& talk, std::chrono::steady_clock::time_point now) {
  for (int i = 0; i < 48; ++i) {
    uint8_t buffer[kVoiceDatagram];
    sockaddr_in source{};
    socklen_t source_size = sizeof(source);
    const int got = int(recvfrom(socket.fd, reinterpret_cast<char*>(buffer), int(sizeof(buffer)), 0,
                                 reinterpret_cast<sockaddr*>(&source), &source_size));
    if (got <= 0) return;
    const uint8_t* p = buffer;
    size_t size = size_t(got);
    const bool relayed = size >= kRelayHeaderSize && std::memcmp(p, "RXRL", 4) == 0;
    if (relayed) {
      const Relay relay = CurrentRelay();
      if (!relay.ok || source.sin_addr.s_addr != relay.addr.sin_addr.s_addr ||
          source.sin_port != relay.addr.sin_port) continue;
      p += kRelayHeaderSize;
      size -= kRelayHeaderSize;
    }
    XnAddr sender;
    Kid kid{};
    uint32_t sequence = 0;
    uint16_t port = 0;
    const size_t header = ParseHeader(p, size, &sender, &kid, &sequence, &port);
    if (!header || port != kVoicePort || !voice::IsVoice(p + header, size - header)) continue;
    // Only from someone the title itself is in this match with, at the address it is heard from.
    uint32_t token = 0;
    {
      std::lock_guard lock(g_peers_mutex);
      for (const auto& [candidate, peer] : g_peers)
        if (peer.kid == kid && peer.addr.SameMachine(sender) && peer.addr.Xuid() == sender.Xuid() &&
            (relayed || (peer.observed_ip ? peer.observed_ip == source.sin_addr.s_addr
                                          : IsLocalAddress(source.sin_addr.s_addr)))) token = candidate;
    }
    if (token && !IsDuplicate(token, sequence)) talk.Receive(token, p + header, size - header, now);
  }
}

void VoiceWorker(std::stop_token stop) {
  EnsureWinsock();
  Sock socket;
  socket.fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket.fd == kBadNative) return;
  socket.type = 2;
  socket.title_port = kVoicePort;
  socket.host_port = uint16_t(kVoicePort + PortOffset());
  SetNonBlocking(socket.fd, true);
  const sockaddr_in here = Native(BindAddress(), socket.host_port);
  if (bind(socket.fd, reinterpret_cast<const sockaddr*>(&here), sizeof(here)) != 0) {
    REXKRNL_WARN("Full Auto voice chat could not open port {}", socket.host_port);
    CloseNative(socket.fd);
    return;
  }
  REXKRNL_INFO("Full Auto voice chat listening on port {}", socket.host_port);
  std::chrono::steady_clock::time_point next_register{}, next_members{};
  voice::Session talk;
  std::vector<voice::Session::Member> members;
  while (!stop.stop_requested()) {
    const auto now = std::chrono::steady_clock::now();
    const voice::Session::Config config{.enabled = chat::settings.voice_chat.Get(),
                                        .open_mic = chat::settings.voice_open_mic.Get(),
                                        .talk_held = chat::PttHeld(),
                                        .friends_only = chat::settings.voice_friends_only.Get(),
                                        .volume = chat::settings.voice_chat_volume.Get()};
    if (config.enabled && now >= next_register) {
      if (const Relay relay = CurrentRelay(); relay.ok) RegisterWithRelay(socket.fd, kVoicePort, relay);
      next_register = now + std::chrono::seconds(4);
    }
    if (config.enabled && now >= next_members) {
      next_members = now + std::chrono::milliseconds(500);
      members.clear();
      const auto me = live::Snapshot();
      if (me.signed_in) {
        for (const auto& [token, xuid] : VoicePlayers(me.me.xuid, now))
          members.push_back({token,
                             std::any_of(me.friends.begin(), me.friends.end(),
                                         [xuid = xuid](const auto& f) { return f.profile.xuid == xuid; }),
                             chat::Muted(xuid)});
      }
    }
    ReceiveVoice(socket, talk, now);
    talk.Tick(now, config, members, [&](uint32_t token, const uint8_t* data, size_t size) {
      SendDatagram(socket, data, uint32_t(size), {kVoicePort, token});
    });
    // 20 ms voice frames need a short wait; idle does not.
    std::this_thread::sleep_for(std::chrono::milliseconds(config.enabled && !members.empty() ? 10 : 100));
  }
  CloseNative(socket.fd);
}
}  // namespace
}  // namespace rexglue_guide::net

namespace full_auto::voice_chat {
void Start() {
  if (!settings.voice_chat.Get()) return;
  std::lock_guard lock(rexglue_guide::net::g_voice_worker_mutex);
  if (!rexglue_guide::net::g_voice_worker.joinable())
    rexglue_guide::net::g_voice_worker = std::jthread(rexglue_guide::net::VoiceWorker);
}
void Stop() {
  std::lock_guard lock(rexglue_guide::net::g_voice_worker_mutex);
  rexglue_guide::net::g_voice_worker = {};
}
bool Muted(std::uint64_t xuid) {
  std::lock_guard lock(rexglue_guide::net::g_voice_mutes_mutex);
  return rexglue_guide::net::g_voice_mutes.contains(xuid);
}
void SetMuted(std::uint64_t xuid, bool muted) {
  if (!xuid) return;
  std::lock_guard lock(rexglue_guide::net::g_voice_mutes_mutex);
  if (muted) rexglue_guide::net::g_voice_mutes.insert(xuid);
  else rexglue_guide::net::g_voice_mutes.erase(xuid);
}
}  // namespace full_auto::voice_chat
