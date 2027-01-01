# Generated from UNO's ping240.py and qos240.py: measured ping, one copy once the direct path is proven,
# 24-byte lobby results fetched together, and no peer token ending in .255.
set(net_find [==[
#include "live_sessions.h"
]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 0")
endif()
string(REPLACE "${net_find}" [==[
#include "live_sessions.h"
#include "uno_path_probe.h"
#include <chrono>
#include <thread>
]==] source "${source}")
set(net_find [==[
// A datagram for a peer, a broadcast, or a plain address.
int SendDatagram(]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 1")
endif()
string(REPLACE "${net_find}" [==[
// ---------------------------------------------------------------- probes --

path_probe::Paths g_paths;
// In abOnline after the account: this build reads probes.
constexpr uint8_t kReadsProbesTag[8] = {'F', 'A', 'P', 'R', 0, 0, 0, 1};

int64_t NowUs() {
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// One instance of the game, whichever session key it is using.
uint64_t MachineKey(const XnAddr& a) {
  uint64_t key = 0;
  for (uint8_t b : a.enet) key = (key << 8) | b;
  return (key << 16) | a.port_online;
}

// Only builds that mark themselves read probes; an older one would hand a probe
// to the game.
bool ReadsProbes(const XnAddr& a) {
  return full_auto::GuestTitleId() == 0x534507D5u && a.Xuid() &&
         std::memcmp(a.online + 12, kReadsProbesTag, sizeof(kReadsProbesTag)) == 0;
}

void SendProbe(native_t fd, path_probe::Probe probe, const sockaddr_in& to) {
  uint8_t guest[path_probe::kAddressSize] = {};
  LocalXnAddr().Write(guest);
  std::memcpy(probe.sender.data(), guest, sizeof(guest));
  const auto bytes = path_probe::Write(probe);
  SendNative(fd, bytes.data(), bytes.size(), to);
}

// Takes a probe off a title socket: answers a ping, records a pong. Only ones
// from a player already known are heeded.
bool HandleProbe(Sock& s, const uint8_t* data, size_t size, const sockaddr_in& src) {
  auto probe = path_probe::Read(data, size);
  if (!probe) return false;
  XnAddr sender;
  sender.Read(probe->sender.data());
  uint32_t token = 0;
  {
    std::lock_guard lock(g_peers_mutex);
    for (const auto& [t, peer] : g_peers) {
      if (peer.addr.SameMachine(sender)) {
        token = t;
        break;
      }
    }
  }
  if (!token || !ReadsProbes(sender)) return true;
  if (!IsLocalAddress(src.sin_addr.s_addr)) {
    NoteObserved(token, src.sin_addr.s_addr, probe->title_port, ntohs(src.sin_port));
  }
  if (probe->type == path_probe::Type::kPing) {
    probe->type = path_probe::Type::kPong;
    probe->title_port = s.title_port;  // the port the ping reached
    SendProbe(s.fd, *probe, src);
  } else if (g_paths.Answered(MachineKey(sender), path_probe::Ports(s.title_port, probe->title_port), probe->nonce, probe->sent_us, NowUs())) {
    static std::atomic<int> logged{0};
    if (logged.fetch_add(1) < 4) {
      REXSYS_INFO("RexLiveless: direct path to a player confirmed, {} ms",
                  g_paths.PingMs(MachineKey(sender), NowUs()).value_or(0));
    }
  }
  return true;
}

// A datagram for a peer, a broadcast, or a plain address.
int SendDatagram(]==] source "${source}")
set(net_find [==[
    const bool relayed = UseRelay(peer, relay);
    if (!(relayed && ForceRelay()) &&]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 2")
endif()
string(REPLACE "${net_find}" [==[
    bool relayed = UseRelay(peer, relay);
    // The game's own sockets only: probe the address these packets go to, and
    // once it has answered, send them there alone.
    if (ReadsProbes(peer.addr) && !(relayed && ForceRelay())) {
      const uint64_t machine = MachineKey(peer.addr);
      const int64_t now = NowUs();
      uint32_t nonce = 0;
      if (g_paths.Due(machine, path_probe::Ports(s.title_port, to.port), now, &nonce)) {
        SendProbe(s.fd, {path_probe::Type::kPing, nonce, now, s.title_port, {}}, Native(ip, port));
      }
      if (relayed && g_paths.Direct(machine, path_probe::Ports(s.title_port, to.port), now)) relayed = false;
    }
    if (!(relayed && ForceRelay()) &&]==] source "${source}")
set(net_find [==[
    uint16_t sender_title_port = 0;
    const size_t header_size = ParseHeader(payload, payload_size, &sender, &kid, &sequence, &sender_title_port);
    const bool from_peer = header_size != 0;]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 3")
endif()
string(REPLACE "${net_find}" [==[
    if (!relayed && HandleProbe(s, payload, payload_size, src)) {
      if (Readable(s.fd, 0)) continue;
      WriteAddr(from_ptr, 0, 0);
      if (uint8_t* fl = At(fromlen_ptr)) Store32(fl, 16);
      return 0;
    }
    uint16_t sender_title_port = 0;
    const size_t header_size = ParseHeader(payload, payload_size, &sender, &kid, &sequence, &sender_title_port);
    const bool from_peer = header_size != 0;]==] source "${source}")
set(net_find [==[
    Store16(info + 12, 30);  // rtt min
    Store16(info + 14, 50);  // rtt median]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 4")
endif()
string(REPLACE "${net_find}" [==[
    // Measured for a player we're already exchanging packets with; a host not
    // yet connected to can't be timed, and gets the old figures.
    std::optional<int> ping;
    if (const uint8_t* guest = i < consoles && Arg(ctx, 2) ? At(Load32(At(Arg(ctx, 2)) + 4 * i)) : nullptr) {
      XnAddr host;
      host.Read(guest);
      ping = g_paths.PingMs(MachineKey(host), NowUs());
    }
    Store16(info + 12, uint16_t(ping.value_or(30)));  // rtt min
    Store16(info + 14, uint16_t(ping.value_or(50)));  // rtt median]==] source "${source}")
set(net_find [==[
    for (int i = 0; i < 8; ++i) a.online[4 + i] = uint8_t(live.me.xuid >> (56 - 8 * i));
]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 5")
endif()
string(REPLACE "${net_find}" [==[
    for (int i = 0; i < 8; ++i) a.online[4 + i] = uint8_t(live.me.xuid >> (56 - 8 * i));
    std::memcpy(a.online + 12, kReadsProbesTag, sizeof(kReadsProbesTag));
]==] source "${source}")
set(net_find [==[
  for (uint32_t i = 0; i < consoles && kids; ++i) {
    if (const uint8_t* kid = At(Load32(kids + 4 * i))) rexglue_guide::sessions::FetchQos(kid, &data[i]);
  }
  uint32_t size = 8 + 32 * count;
]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 6")
endif()
string(REPLACE "${net_find}" [==[
  // Fetched together: the game waits for this call, however many lobbies it found.
  std::vector<std::thread> fetches;
  for (uint32_t i = 0; i < consoles && kids; ++i) {
    if (const uint8_t* kid = At(Load32(kids + 4 * i)))
      fetches.emplace_back([kid, out = &data[i]] { rexglue_guide::sessions::FetchQos(kid, out); });
  }
  for (auto& fetch : fetches) fetch.join();
  uint32_t size = 8 + 24 * count;  // XNQOS header, then one XNQOSINFO of 24 bytes each
]==] source "${source}")
set(net_find [==[
uint32_t data_at = qos + 8 + 32 * count;]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 7")
endif()
string(REPLACE "${net_find}" [==[
uint32_t data_at = qos + 8 + 24 * count;]==] source "${source}")
set(net_find [==[
uint8_t* info = q + 8 + 32 * i;]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 8")
endif()
string(REPLACE "${net_find}" [==[
uint8_t* info = q + 8 + 24 * i;]==] source "${source}")
set(net_find [==[
  const uint32_t token = g_next_token++;
]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 9")
endif()
string(REPLACE "${net_find}" [==[
  while ((g_next_token & 0xFFu) == 0xFFu || (g_next_token & 0xFFu) == 0) ++g_next_token;
  const uint32_t token = g_next_token++;
]==] source "${source}")
# TCP to another player: the title connects to the peer's token address, which only the
# datagram path used to translate. Without this the host never reaches the joiner.
set(net_find [==[
  if (connect(s->fd, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) != 0) {
    t_last_error = NativeError();
]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 10")
endif()
string(REPLACE "${net_find}" [==[
  if (Peer peer; LookupToken(name.addr, &peer)) {
    const uint16_t offset = peer.addr.port_online >= kBasePort ? uint16_t(peer.addr.port_online - kBasePort) : 0;
    uint32_t ip = peer.observed_ip ? peer.observed_ip : (peer.addr.ina ? peer.addr.ina : peer.addr.ina_online);
    if (IsLocalAddress(ip) || IsLocalAddress(peer.addr.ina)) ip = htonl(INADDR_LOOPBACK);
    const auto live = rexglue_guide::live::Snapshot();
    if (!IsLocalAddress(ip) && peer.addr.ina && peer.addr.ina_online && !peer.observed_ip &&
        peer.addr.ina_online != peer.addr.ina) {
      uint32_t mine = 0;
      inet_pton(AF_INET, live.public_ip.c_str(), &mine);
      ip = peer.addr.ina_online == mine ? peer.addr.ina : peer.addr.ina_online;
    }
    to = Native(ip, uint16_t(name.port + offset));
    // The lobby talks over TCP only, so voice counts a live connection as playing together.
    std::lock_guard peers_lock(g_peers_mutex);
    if (const auto other = g_peers.find(name.addr); other != g_peers.end()) other->second.voice_tcp = s;
  }
  if (connect(s->fd, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) != 0) {
    t_last_error = NativeError();
]==] source "${source}")
# A failed connect shows only in the except set; the title waits on the write set with no time limit.
set(net_find [==[
  const int n = select(int(top) + 1, ptrs[0] ? &native[0] : nullptr, ptrs[1] ? &native[1] : nullptr,
                       ptrs[2] ? &native[2] : nullptr, timeout);
]==])
string(FIND "${source}" "${net_find}" net_at)
if(net_at EQUAL -1)
  message(FATAL_ERROR "Could not apply Full Auto's network fix 11")
endif()
string(REPLACE "${net_find}" [==[
  fd_set failed = native[2];
  std::vector<native_t> connecting;
  if (ptrs[1]) {
    for (uint32_t h : sets[1].handles) {
      if (auto s = FindSock(h); s && s->type == 1) {
        FD_SET(s->fd, &failed);
        connecting.push_back(s->fd);
      }
    }
  }
  const bool only_connect = !connecting.empty() && !ptrs[0] && !ptrs[2];
  timeval limit{10, 0};
  int n = select(int(top) + 1, ptrs[0] ? &native[0] : nullptr, ptrs[1] ? &native[1] : nullptr,
                 !connecting.empty() || ptrs[2] ? &failed : nullptr,
                 !timeout && only_connect ? &limit : timeout);
  if (n >= 0) {
    // Report a failed or hopeless connect as writable: the next send returns the error.
    for (const native_t fd : connecting) {
      if ((FD_ISSET(fd, &failed) || (n == 0 && !timeout && only_connect)) && !FD_ISSET(fd, &native[1])) {
        FD_SET(fd, &native[1]);
        ++n;
      }
    }
    if (ptrs[2]) native[2] = failed;
  }
]==] source "${source}")

# 12. A dropped datagram or a path probe was handed to the title as an empty one. Full Auto's reader
#     takes that for a real packet and parses whatever is left in its buffer (the last TCP lobby
#     message), which crashed the host as a two-player race loaded. It reads "would block" properly.
foreach(net_find IN ITEMS
    [==[      if (Readable(s.fd, 0)) continue;
      WriteAddr(from_ptr, 0, 0);
      if (uint8_t* fl = At(fromlen_ptr)) Store32(fl, 16);
      return 0;]==]
    [==[    if (!Readable(s.fd, 0)) {
      WriteAddr(from_ptr, 0, 0);
      if (uint8_t* fl = At(fromlen_ptr)) Store32(fl, 16);
      return 0;
    }]==])
  string(FIND "${source}" "${net_find}" net_at)
  if(net_at EQUAL -1)
    message(FATAL_ERROR "Could not apply Full Auto's network fix 12")
  endif()
  if(net_find MATCHES "continue")
    set(net_new [==[      if (Readable(s.fd, 0)) continue;
      t_last_error = kWsaEWouldBlock;
      return -1;]==])
  else()
    set(net_new [==[    if (!Readable(s.fd, 0)) {
      t_last_error = kWsaEWouldBlock;
      return -1;
    }]==])
  endif()
  string(REPLACE "${net_find}" "${net_new}" source "${source}")
endforeach()
