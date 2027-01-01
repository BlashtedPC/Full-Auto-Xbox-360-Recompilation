// Included in the RexLiveless network translation unit so it shares the peer table and relay.
// The same transport as UNO's and Heavy Weapon's voice chat, on a UDP port of its own that the title never sees.
#include "voice.h"
#include "voice_chat.h"

#include <map>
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
// When each player was last heard talking; 0 is this player.
std::mutex g_talking_mutex;
std::map<uint64_t, std::chrono::steady_clock::time_point> g_talking;
std::jthread g_voice_worker;

// Level cards: "FAC3", then gamertag and level, each a length byte and text.
std::mutex g_cards_mutex;
std::string g_own_card, g_own_name;
// The flag is its own packet ("FAF1" and one byte), which older versions pass over.
uint8_t g_own_flag = 0;
std::map<uint64_t, std::pair<std::chrono::steady_clock::time_point, uint8_t>> g_flags;
std::map<uint64_t, std::pair<std::chrono::steady_clock::time_point, chat::Card>> g_cards;

bool ReadCard(const uint8_t* p, size_t size, chat::Card& card) {
  if (size < 4 || std::memcmp(p, "FAC3", 4) != 0) return false;
  size_t at = 4;
  for (std::string* field : {&card.gamertag, &card.level}) {
    if (at >= size || p[at] > 24 || at + 1 + p[at] > size) return false;
    field->assign(reinterpret_cast<const char*>(p) + at + 1, p[at]);
    at += 1 + p[at];
  }
  return at == size;
}

// The other players of the match: a LIVE session key and game traffic in the last 30 seconds.
std::vector<std::pair<uint32_t, uint64_t>> VoicePlayers(uint64_t me, std::chrono::steady_clock::time_point now) {
  std::vector<std::pair<uint32_t, uint64_t>> playing;
  std::lock_guard lock(g_peers_mutex);
  for (const auto& [token, peer] : g_peers)
    if ((peer.kid[0] & 0xF0) == 0x80 && peer.addr.Xuid() && peer.addr.Xuid() != me &&
        (now - peer.voice_last_game_packet < std::chrono::seconds(30) || !peer.voice_tcp.expired()))
      playing.emplace_back(token, peer.addr.Xuid());
  return playing;
}

// Everyone this game holds a LIVE session key with.
std::vector<uint32_t> SessionPlayers() {
  const auto me = live::Snapshot();
  std::vector<uint32_t> players;
  std::lock_guard lock(g_peers_mutex);
  for (const auto& [token, peer] : g_peers)
    if ((peer.kid[0] & 0xF0) == 0x80 && peer.addr.Xuid() && peer.addr.Xuid() != me.me.xuid)
      players.push_back(token);
  return players;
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
    if (!header || port != kVoicePort) continue;
    chat::Card card;
    const bool carded = ReadCard(p + header, size - header, card);
    const bool flagged = size - header == 5 && std::memcmp(p + header, "FAF1", 4) == 0;
    if (!carded && !flagged && !voice::IsVoice(p + header, size - header)) continue;
    // Only from someone the title itself is in this match with, at the address it is heard from.
    uint32_t token = 0;
    {
      std::lock_guard lock(g_peers_mutex);
      for (const auto& [candidate, peer] : g_peers)
        if (peer.kid == kid && peer.addr.SameMachine(sender) && peer.addr.Xuid() == sender.Xuid() &&
            (relayed || (peer.observed_ip ? peer.observed_ip == source.sin_addr.s_addr
                                          : IsLocalAddress(source.sin_addr.s_addr)))) token = candidate;
    }
    if (!token || IsDuplicate(token, sequence)) continue;
    if (carded) {
      card.xuid = sender.Xuid();
      std::lock_guard lock(g_cards_mutex);
      g_cards[card.xuid] = {now, std::move(card)};
    } else if (flagged) {
      std::lock_guard lock(g_cards_mutex);
      g_flags[sender.Xuid()] = {now, p[header + 4]};
    } else {
      talk.Receive(token, p + header, size - header, now);
    }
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
  std::chrono::steady_clock::time_point next_register{}, next_members{}, next_card{};
  voice::Session talk;
  std::vector<voice::Session::Member> members;
  while (!stop.stop_requested()) {
    const auto now = std::chrono::steady_clock::now();
    const voice::Session::Config config{.enabled = chat::settings.voice_chat.Get(),
                                        .open_mic = chat::settings.voice_open_mic.Get(),
                                        .talk_held = chat::PttHeld(),
                                        .friends_only = chat::settings.voice_friends_only.Get(),
                                        .volume = chat::settings.voice_chat_volume.Get()};
    if (now >= next_register) {
      if (const Relay relay = CurrentRelay(); relay.ok) RegisterWithRelay(socket.fd, kVoicePort, relay);
      next_register = now + std::chrono::seconds(4);
    }
    if (now >= next_members) {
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
    // Cards go to every player of a session, not only those voice counts as playing: a player
    // who has only joined is reached over TCP, which that check does not see.
    if (now >= next_card) {
      next_card = now + std::chrono::seconds(1);
      std::string card;
      uint8_t flag[5] = {'F', 'A', 'F', '1', 0};
      {
        std::lock_guard lock(g_cards_mutex);
        card = g_own_card;
        flag[4] = g_own_flag;
      }
      if (!card.empty())
        for (const uint32_t token : SessionPlayers()) {
          SendDatagram(socket, reinterpret_cast<const uint8_t*>(card.data()), uint32_t(card.size()),
                       {kVoicePort, token});
          SendDatagram(socket, flag, uint32_t(sizeof(flag)), {kVoicePort, token});
        }
    }
    // Also when off: that is when it lets go of the microphone and speakers.
    talk.Tick(now, config, members, [&](uint32_t token, const uint8_t* data, size_t size) {
      SendDatagram(socket, data, uint32_t(size), {kVoicePort, token});
    });
    if (config.enabled) {
      std::vector<std::pair<uint32_t, uint64_t>> tokens = VoicePlayers(live::Snapshot().me.xuid, now);
      std::lock_guard lock(g_talking_mutex);
      if (talk.SelfTalking(now)) g_talking[0] = now;
      for (const auto& [token, xuid] : tokens)
        if (talk.Talking(token, now)) g_talking[xuid] = now;
    }
    // 20 ms voice frames need a short wait; idle does not.
    std::this_thread::sleep_for(std::chrono::milliseconds(config.enabled && !members.empty() ? 10 : 50));
  }
  CloseNative(socket.fd);
}
}  // namespace
}  // namespace rexglue_guide::net

namespace full_auto::voice_chat {
void Start() {
  std::lock_guard lock(rexglue_guide::net::g_voice_worker_mutex);
  if (!rexglue_guide::net::g_voice_worker.joinable())
    rexglue_guide::net::g_voice_worker = std::jthread(rexglue_guide::net::VoiceWorker);
}
void Stop() {
  std::lock_guard lock(rexglue_guide::net::g_voice_worker_mutex);
  rexglue_guide::net::g_voice_worker = {};
}
void SetOwnCard(const std::string& gamertag, const std::string& level, unsigned flag) {
  std::string card = "FAC3";
  for (const std::string* field : {&gamertag, &level}) {
    const size_t length = std::min<size_t>(field->size(), 24);
    card += char(length);
    card.append(*field, 0, length);
  }
  std::lock_guard lock(rexglue_guide::net::g_cards_mutex);
  rexglue_guide::net::g_own_card = std::move(card);
  rexglue_guide::net::g_own_name = gamertag;
  rexglue_guide::net::g_own_flag = uint8_t(flag < 256 ? flag : 0);
}
std::vector<Card> PeerCards() {
  const auto now = std::chrono::steady_clock::now();
  std::vector<Card> cards;
  std::lock_guard lock(rexglue_guide::net::g_cards_mutex);
  for (const auto& [xuid, entry] : rexglue_guide::net::g_cards)
    if (now - entry.first < std::chrono::seconds(6)) {
      cards.push_back(entry.second);
      if (const auto flag = rexglue_guide::net::g_flags.find(xuid);
          flag != rexglue_guide::net::g_flags.end() && now - flag->second.first < std::chrono::seconds(6))
        cards.back().flag = flag->second.second;
    }
  return cards;
}
bool Talking(std::uint64_t xuid) {
  std::lock_guard lock(rexglue_guide::net::g_talking_mutex);
  const auto found = rexglue_guide::net::g_talking.find(xuid);
  return found != rexglue_guide::net::g_talking.end() &&
         std::chrono::steady_clock::now() - found->second < std::chrono::milliseconds(200);
}
int LobbyIcon(const std::string& gamertag) {
  if (gamertag.empty() || !settings.voice_chat.Get()) return -1;
  bool own = false;
  {  // held only for the comparison: PeerCards below takes the same lock
    std::lock_guard lock(rexglue_guide::net::g_cards_mutex);
    own = gamertag == rexglue_guide::net::g_own_name;
  }
  if (own) return Talking(0) ? 1 : -1;
  std::uint64_t xuid = 0;
  for (const auto& card : PeerCards())
    if (card.gamertag == gamertag) xuid = card.xuid;
  if (!xuid) return -1;
  return Muted(xuid) ? 0 : Talking(xuid) ? 1 : -1;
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
