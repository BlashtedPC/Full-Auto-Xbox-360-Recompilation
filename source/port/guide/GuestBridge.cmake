# Port the pinned RexLiveless session and socket sources against the 0.14 ABI.
# Keep the checkout clean and regenerate when the upstream sources change.
function(full_auto_attach_guest_bridge target backend here)
  set(output "${CMAKE_CURRENT_BINARY_DIR}/rexliveless-014")
  file(MAKE_DIRECTORY "${output}")
  foreach(name IN ITEMS guest.h net.cpp live_sessions.cpp live_stats.cpp)
    set(path "${backend}/${name}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" source)
    string(REPLACE "#include <rex/system/kernel_state.h>" "#include \"guest_bridge.h\"" source "${source}")
    string(REPLACE "#include <rex/system/xevent.h>" "#include \"guest_bridge.h\"" source "${source}")
    string(REPLACE "#include <rex/system/util/xdbf_utils.h>" "#include <rex/filesystem/xdbf.h>" source "${source}")
    string(REPLACE "#include <rex/system/xenumerator.h>" "#include \"guest_enumerator.h\"" source "${source}")
    string(REPLACE "#include <rex/memory/utils.h>" "#include <rex/memory/endian.h>" source "${source}")
    string(REPLACE "REX_KERNEL_MEMORY()->TranslateVirtual(address)" "full_auto::GuestAddress(address)" source "${source}")
    string(REPLACE "REX_KERNEL_MEMORY()->SystemHeapAlloc(" "full_auto::GuestAllocate(" source "${source}")
    string(REPLACE "REX_KERNEL_MEMORY()->SystemHeapFree(" "full_auto::GuestFree(" source "${source}")
    string(REPLACE "REX_KERNEL_STATE()->title_id()" "full_auto::GuestTitleId()" source "${source}")
    string(REPLACE "REX_KERNEL_STATE()->BroadcastNotification(" "full_auto::GuestNotify(" source "${source}")
    string(REPLACE "REX_KERNEL_STATE()->CompleteOverlappedImmediate(overlapped, result)" "full_auto::GuestComplete(ctx, overlapped, result)" source "${source}")
    string(REPLACE "if (auto ev = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XEvent>(event)) ev->Set(0, false);" "full_auto::GuestSignalEvent(event);" source "${source}")
    string(REPLACE "REX_KERNEL_STATE()->title_xdbf()" "rex::kernel::GetProcessRuntime()->GetTitleXDBF()" source "${source}")
    string(REPLACE "!xdbf.is_valid()" "!xdbf || !xdbf->IsValid()" source "${source}")
    string(REPLACE "xdbf.GetEntry(rex::system::util::XdbfSection::" "xdbf->GetEntry(rex::filesystem::XDBFSection::" source "${source}")
    string(REPLACE "xdbf.GetStringTableEntry(xdbf.default_language()," "xdbf->GetStringTableEntry(xdbf->GetDefaultLanguage()," source "${source}")
    string(REPLACE "public rex::system::XEnumerator" "public full_auto::GuestEnumerator" source "${source}")
    string(REPLACE "rex::system::KernelState* kernel, uint32_t size" "uint32_t size" source "${source}")
    string(REPLACE "XEnumerator(kernel, 1, size)" "GuestEnumerator(size)" source "${source}")
    string(REPLACE "auto e = rex::system::object_ref<StatsEnumerator>(\n      new StatsEnumerator(REX_KERNEL_STATE(), size, std::move(query), std::move(specs)));\n  if (XFAILED(e->Initialize(0, 0xFB, 0, 0, 0)))" "auto e = std::make_unique<StatsEnumerator>(size, std::move(query), std::move(specs));\n  const auto handle = full_auto::AddGuestEnumerator(std::move(e));\n  if (!handle)" source "${source}")
    string(REPLACE "e->handle()" "handle" source "${source}")
    if(name STREQUAL "live_sessions.cpp")
      # Match history is driven by validated title membership and explicit
      # XSessionStart/End, never the discovery list or raw packet senders.
      # The three matchmaking flaws found in UNO (AGENTS.md). 1: with no OVERLAPPED the result also has to be the
      # calling thread's last error, or a successful join reads as failed.
      string(PREPEND source "#include <rex/kernel/thread_registry.h>\n#include <filesystem>\n#include <fstream>\n#include <set>\n")
      # The newest lobby of a host is the live one, also for joining through the friends list.
      string(REPLACE "        joinable[xuid] = kid;\n" "        joinable.emplace(xuid, kid);\n" source "${source}")
      string(REPLACE "void PublishLocked(const Session& s) {" "void NoteLobby(uint64_t xuid, const std::string& id, bool listed);\nvoid PublishLocked(const Session& s) {" source "${source}")
      string(REPLACE "couldn't publish session ({} {})\", r.status, r.error);\n" "couldn't publish session ({} {})\", r.status, r.error);\n  else if (s.host) NoteLobby(live::Snapshot().me.xuid, Hex(s.info, 8), true);\n" source "${source}")
      string(REPLACE "    Api(\"DELETE\", \"/api/sessions/\" + Hex(it->second.info, 8));\n" "    DeleteLobby(Hex(it->second.info, 8));\n" source "${source}")
      string(REPLACE "    return Return(ctx, kIoPending);\n  }\n  Return(ctx, result);" "    return Return(ctx, kIoPending);\n  }\n  if (auto* threads = REX_INTERFACE(rex::kernel::IThreadRegistry)) threads->GetCallingThread()->SetLastError(result);\n  Return(ctx, result);" source "${source}")
      # 2: one lobby per host, and no leftovers of our own.
      string(REPLACE "uint32_t SessionCreate(const uint8_t* buf) {" "#include \"matchmaking.inc\"\nuint32_t SessionCreate(const uint8_t* buf) {" source "${source}")
      string(REPLACE "  const uint32_t count = std::min<uint32_t>(uint32_t(sessions.size()), max_results);" "  DeleteOldLobbies(HostedIds());\n  sessions = OneLobbyPerHost(sessions, HostedIds());\n  const uint32_t count = std::min<uint32_t>(uint32_t(sessions.size()), max_results);" source "${source}")
      string(REPLACE "    PublishLocked(s);\n  }\n" "    PublishLocked(s);\n    std::set<std::string> hosting{g_hosted_id};\n    for (const auto& [other, session] : g_sessions)\n      if (session.host) hosting.insert(Hex(session.info, 8));\n    DeleteOldLobbies(hosting);\n    const auto listed = Api(\"GET\", \"/api/sessions?title_id=\" + TitleId());\n    const json body = json::parse(listed.body, nullptr, false);\n    if (listed.status == 200 && body.is_object()) OneLobbyPerHost(body.value(\"sessions\", json::array()), hosting);\n  }\n" source "${source}")
      string(APPEND source "\nnamespace full_auto {\nbool InOnlineSession() {\n  std::lock_guard lock(rexglue_guide::sessions::g_mutex);\n  return !rexglue_guide::sessions::g_sessions.empty();\n}\nvoid CloseHostedLobby() {\n  using namespace rexglue_guide::sessions;\n  std::set<std::string> ids = HostedIds();\n  for (const auto& id : ids) DeleteLobby(id);\n}\n}\n")
      if(NOT source MATCHES "GetCallingThread\\(\\)->SetLastError" OR NOT source MATCHES "sessions = OneLobbyPerHost" OR NOT source MATCHES "hosting\\{g_hosted_id\\}" OR NOT source MATCHES "joinable.emplace" OR NOT source MATCHES "else if \\(s.host\\) NoteLobby" OR NOT source MATCHES "DeleteLobby\\(Hex" OR NOT source MATCHES "matchmaking.inc")
        message(FATAL_ERROR "Could not apply Full Auto's matchmaking fixes")
      endif()
      # Host handover: the SDK source answered success and did nothing, so the lobby vanished.
      string(REPLACE "uint32_t SessionDelete(const uint8_t* buf) {" "#include \"migrate_host.inc\"\nuint32_t SessionDelete(const uint8_t* buf) {" source "${source}")
      string(REPLACE "      case 0x000B001E:  // migrate host\n        if (signed_in) return Complete(ctx, overlapped, 0);" "      case 0x000B001E:  // migrate host\n        if (signed_in) return Complete(ctx, overlapped, SessionMigrate(buf));" source "${source}")
      if(NOT source MATCHES "SessionMigrate\\(buf\\)" OR NOT source MATCHES "migrate_host.inc")
        message(FATAL_ERROR "Could not apply Full Auto's host handover")
      endif()
      string(PREPEND source "#include \"recent_players.h\"\n")
      string(PREPEND source "#include \"rich_presence.h\"\n")
      string(REPLACE "  g_sessions[handle] = s;" [=[  g_sessions[handle] = s;
  const auto owner = rexglue_guide::live::Snapshot();
  full_auto::recent_players::Store().Create(
      owner.connected ? full_auto::recent_players::ScopeOf(owner) : full_auto::recent_players::Scope{},
      handle, s.info[0]);
]=] source "${source}")

      string(REPLACE "  bool host = false;" "  bool host = false;\n  bool in_progress = false;" source "${source}")
      string(REPLACE "               {\"flags\", s.flags}," "               {\"flags\", s.flags},\n               {\"in_progress\", s.in_progress}," source "${source}")
      string(REPLACE "uint32_t SessionDelete(const uint8_t* buf) {" "uint32_t SetSessionInProgress(const uint8_t* buf, bool started) {\n  std::lock_guard lock(g_mutex);\n  const auto session = g_sessions.find(Load32(buf));\n  if (session != g_sessions.end()) {\n    full_auto::recent_players::Store().Race(full_auto::recent_players::ScopeOf(rexglue_guide::live::Snapshot()), Load32(buf), started);\n  }\n  if (session != g_sessions.end() && session->second.host) {\n    session->second.in_progress = started;\n    PublishLocked(session->second);\n  }\n  return kSuccess;\n}\n\nuint32_t SessionDelete(const uint8_t* buf) {" source "${source}")
      string(REPLACE "extern \"C\" REX_FUNC(__imp__XMsgStartIORequest) {" "static void DispatchSessionRequest(PPCContext& ctx, uint8_t* base, const char* original) {" source "${source}")
      string(REPLACE "CallOriginal(\"__imp__XMsgStartIORequest\", ctx, base);" "CallOriginal(original, ctx, base);" source "${source}")
      string(REPLACE "      case 0x000B001C:" "      case 0x000B0016:  // XSessionSearch (same prefix, no num_users)\n      case 0x000B001C:" source "${source}")
      string(REPLACE "      case 0x000B0014:  // start\n      case 0x000B0015:  // end" "      case 0x000B0014:  // start\n      case 0x000B0015:  // end\n        if (signed_in) return Complete(ctx, overlapped, ctx.r7.u32 == 16 && full_auto::GuestAddress(ctx.r6.u32, 16) ? SetSessionInProgress(buf, message == 0x000B0014) : 0x80070057u);\n        break;" source "${source}")
      string(REPLACE "  if (app == 0xFB && buf) {" "  if (app == 0xFB && buf) {\n    if (std::getenv(\"FULL_AUTO_LIVE_TRACE\")) REXKRNL_INFO(\"Full Auto XGI request {:08X} ({} bytes)\", message, ctx.r7.u32);\n    if (message == 0x000B0006 && ctx.r7.u32 >= 24 && full_auto::rich::Set(Load32(buf + 16), Load32(buf + 20))) REXKRNL_INFO(\"Full Auto presence context {:X} = {}\", Load32(buf + 16), Load32(buf + 20));" source "${source}")
      string(REPLACE "  uint8_t* out = At(out_ptr);\n  if (!out) return kSuccess;\n  Store32(out, 0);\n  Store32(out + 4, 0);" "  if (!out_ptr) return kSuccess;\n  uint8_t* out = out_size >= 8 ? full_auto::GuestOutput(out_ptr, out_size) : nullptr;\n  if (!out) return 0x8007007A;\n  Store32(out, 0);\n  Store32(out + 4, 0);" source "${source}")
      string(REPLACE "std::min<uint32_t>(uint32_t(sessions.size()), max_results)" "std::min({uint32_t(sessions.size()), max_results, (out_size - 8) / 0x5C})" source "${source}")
      string(REPLACE "uint32_t SessionSearch(const uint8_t* buf) {" "#include \"session_match.inc\"\n\nuint32_t SessionSearch(const uint8_t* buf, uint32_t io_size) {" source "${source}")
      string(REPLACE "const uint8_t* filter_ctx = At(Load32(buf + 20));" "const uint8_t* filter_ctx = full_auto::GuestAddress(Load32(buf + 20), std::min(num_ctx, 32u) * 8);" source "${source}")
      string(REPLACE "      sessions = json::parse(r.body).value(\"sessions\", json::array());" "      sessions = json::parse(r.body).value(\"sessions\", json::array());\n      if (!sessions.is_array()) sessions = json::array();\n      sessions.erase(std::remove_if(sessions.begin(), sessions.end(), [&](const auto& entry) {\n        if (!entry.is_object()) return true;\n        const auto info = entry.find(\"info\");\n        return info == entry.end() || !info->is_string() || info->template get_ref<const std::string&>().size() != 120 ||\n               !MatchesSearchContexts(entry, filter_ctx, std::min(num_ctx, 32u), io_size == 36 ? std::clamp(Load32(buf + 32), 1u, 8u) : 1u);\n      }), sessions.end());" source "${source}")
      string(REPLACE "return Complete(ctx, overlapped, 0);\n  }\n  CallOriginal(original" "return Complete(ctx, overlapped, 0x80004001);\n  }\n  CallOriginal(original" source "${source}")
      # A typed decoder already validates and returns exactly 60 bytes.
      string(FIND "${source}" "DecodeInviteSessionInfo(session_id," typed_invite_decoder)
      if(typed_invite_decoder EQUAL -1)
        string(REPLACE "    const auto info = Unhex(json::parse(r.body).at(\"session\").value(\"info\", \"\"));" "    const auto encoded = json::parse(r.body).at(\"session\").value(\"info\", \"\");\n    if (encoded.size() != 120 || encoded.find_first_not_of(\"0123456789abcdefABCDEF\") != std::string::npos || Unhex(encoded.substr(0, 16)) != Unhex(session_id)) {\n      if (error) *error = \"The invite does not contain the requested Full Auto session.\";\n      return false;\n    }\n    const auto info = Unhex(encoded);" source "${source}")
        string(REPLACE "    std::lock_guard lock(g_mutex);\n    g_invite = {};" "    if (info.size() != 60) {\n      if (error) *error = \"The invite did not contain a valid Full Auto session.\";\n      return false;\n    }\n    std::lock_guard lock(g_mutex);\n    g_invite = {};" source "${source}")
      endif()
      string(APPEND source [=[

extern "C" REX_FUNC(__imp__XMsgStartIORequest) {
  try {
    DispatchSessionRequest(ctx, base, "__imp__XMsgStartIORequest");
  } catch (const std::exception& error) {
    REXKRNL_WARN("RexLiveless session request failed: {}", error.what());
    Complete(ctx, ctx.r5.u32, 0x80004005);
  }
}

extern "C" REX_FUNC(__imp__XMsgStartIORequestEx) {
  try {
    DispatchSessionRequest(ctx, base, "__imp__XMsgStartIORequestEx");
  } catch (const std::exception& error) {
    REXKRNL_WARN("RexLiveless session request failed: {}", error.what());
    Complete(ctx, ctx.r5.u32, 0x80004005);
  }
}
]=])
      string(REPLACE "it->second.slots_private = Load32(buf + 0xC) & 0xFFFF;" "it->second.slots_private = Load16(buf + 0xC);" source "${source}")
      string(REPLACE "  const int count = int(Load32(buf + 4));\n  it->second.filled_public = std::max(0, it->second.filled_public + sign * count);" [=[  const auto count = std::min(Load32(buf + 4), 8u);
  const auto private_address = sign > 0 ? Load32(buf + 16) : 0;
  const auto* private_slots = private_address ? full_auto::GuestAddress(private_address, count * 4) : nullptr;
  if (private_address && !private_slots) return 0x80070057u;
  int private_count = 0;
  for (uint32_t i = 0; private_slots && i < count; ++i) private_count += Load32(private_slots + i * 4) != 0;
  if (sign > 0) {
    it->second.filled_private = std::min<int>(it->second.slots_private, it->second.filled_private + private_count);
    it->second.filled_public = std::min<int>(it->second.slots_public, it->second.filled_public + int(count) - private_count);
  } else {
    const int public_departures = std::min(it->second.filled_public, int(count));
    it->second.filled_public -= public_departures;
    it->second.filled_private = std::max(0, it->second.filled_private - int(count) + public_departures);
  }
  // TU1 native joins/leaves use the 20-byte XGI_SESSION_MANAGE message.
  // Remote XUIDs at +8 and local controller indices at +12 are exclusive.
  const auto remote_count = Load32(buf + 4);
  const auto remote_xuids = Load32(buf + 8);
  const auto local_indices = Load32(buf + 12);
  if (remote_count && remote_count <= full_auto::recent_players::kMaxSessionPlayers &&
      remote_xuids && !local_indices) {
    if (const auto* bytes = full_auto::GuestAddress(remote_xuids, remote_count * 8)) {
      const auto peers = full_auto::recent_players::DecodeRemoteMembers({bytes, remote_count * 8}, remote_count);
      const auto owner = full_auto::recent_players::ScopeOf(rexglue_guide::live::Snapshot());
      full_auto::recent_players::Store().Members(owner, Load32(buf), sign > 0, peers);
    }
  }]=] source "${source}")
      string(REPLACE "if (signed_in) return Complete(ctx, overlapped, SessionMembers(buf, 1));" "if (signed_in) return Complete(ctx, overlapped, ctx.r7.u32 == 20 && full_auto::GuestAddress(ctx.r6.u32, 20) ? SessionMembers(buf, 1) : 0x80070057u);" source "${source}")
      string(REPLACE "if (signed_in) return Complete(ctx, overlapped, SessionMembers(buf, -1));" "if (signed_in) return Complete(ctx, overlapped, ctx.r7.u32 == 20 && full_auto::GuestAddress(ctx.r6.u32, 20) ? SessionMembers(buf, -1) : 0x80070057u);" source "${source}")
      if(NOT source MATCHES "Store\\(\\).Create" OR NOT source MATCHES "DecodeRemoteMembers" OR NOT source MATCHES "Store\\(\\).Race")
        message(FATAL_ERROR "Could not apply Full Auto's XGI recent-player hooks")
      endif()
      string(REPLACE "uint32_t SessionSearchById(const uint8_t* buf) {" "#include \"session_abi014.inc\"\n\nuint32_t SessionSearchById(const uint8_t* buf) {" source "${source}")
      string(REPLACE "SessionSearch(buf)" "SessionSearch(buf, ctx.r7.u32)" source "${source}")
      string(REPLACE "SessionSearchById(buf)" "ctx.r7.u32 == 32 ? SessionSearchById014(buf) : (ctx.r7.u32 == 20 ? SessionSearchById(buf) : 0x80070057u)" source "${source}")
      string(REPLACE "if (!args) return false;\n  uint8_t* out = At(uint32_t(Load64(args + 16 + 8)));" "if (!args || !full_auto::GuestAddress(args_ptr, 32)) return false;\n  uint8_t* out = full_auto::GuestOutput(uint32_t(Load64(args + 16 + 8)), 0x54);" source "${source}")
      string(REPLACE "#include <nlohmann/json.hpp>" "#include <chrono>\n#include <nlohmann/json.hpp>" source "${source}")
      string(REPLACE "  bool in_progress = false;" "  bool in_progress = false;\n  uint32_t ranked_guest_buffer = 0;" source "${source}")
      string(REPLACE "  g_sessions.erase(it);" "  full_auto::recent_players::Store().Delete(Load32(buf));\n  full_auto::GuestFree(it->second.ranked_guest_buffer);\n  g_sessions.erase(it);" source "${source}")
      string(REPLACE "static void DispatchSessionRequest(" "#include \"ranked_registration.inc\"\n\nstatic void DispatchSessionRequest(" source "${source}")
      string(REPLACE "      case 0x000B001B:  // XSessionSearchByID" "      case 0x000B001A:  // XSessionArbitrationRegister\n        if (signed_in && (ctx.r7.u32 == 28 || ctx.r7.u32 == 32)) {\n          const auto* request = full_auto::GuestAddress(ctx.r6.u32, 28);\n          return Complete(ctx, overlapped, request ? RegisterRankedSession(request) : 0x80070057u);\n        }\n        if (signed_in) return Complete(ctx, overlapped, 0x80070057u);\n        break;\n      case 0x000B001B:  // XSessionSearchByID" source "${source}")
    elseif(name STREQUAL "net.cpp")
      string(REPLACE "native_t ReservePort(uint16_t port) {" "uint32_t BindAddress() {\n  const auto account = live::Snapshot();\n  return htonl(account.server_host == \"127.0.0.1\" || account.server_host == \"localhost\"\n                   ? INADDR_LOOPBACK : INADDR_ANY);\n}\n\nnative_t ReservePort(uint16_t port) {" source "${source}")
      string(REPLACE "  addr.sin_port = htons(port);\n  if (bind(s," "  addr.sin_port = htons(port);\n  addr.sin_addr.s_addr = BindAddress();\n  if (bind(s," source "${source}")
      string(REPLACE "  const sockaddr_in addr = Native(htonl(INADDR_ANY), port);" "  const sockaddr_in addr = Native(BindAddress(), port);" source "${source}")
      string(REPLACE "  const uint32_t lan = LanAddress();\n  a.ina = lan ? lan : htonl(INADDR_LOOPBACK);" "  const uint32_t lan = BindAddress() ? BindAddress() : LanAddress();\n  a.ina = lan ? lan : htonl(INADDR_LOOPBACK);" source "${source}")
      # Voice chat (voice_chat.inc) talks to the players the title has heard from recently.
      string(REPLACE "  std::array<ObservedPort, 4> observed_ports{};\n};" "  std::array<ObservedPort, 4> observed_ports{};\n  std::chrono::steady_clock::time_point voice_last_game_packet{};\n  std::weak_ptr<void> voice_tcp{};\n};" source "${source}")
      string(REPLACE "        const uint32_t token = TokenForReceived(sender, kid);" [=[        const uint32_t token = TokenForReceived(sender, kid);
        if (kid[0] && sender.Xuid()) {
          std::lock_guard lock(g_peers_mutex);
          const auto peer = g_peers.find(token);
          if (peer != g_peers.end() && peer->second.kid == kid) peer->second.voice_last_game_packet = std::chrono::steady_clock::now();
        }]=] source "${source}")
      if(NOT source MATCHES "voice_last_game_packet{};" OR NOT source MATCHES "peer->second.voice_last_game_packet")
        message(FATAL_ERROR "Could not apply Full Auto's voice chat hooks")
      endif()
      string(APPEND source "\n#include \"net_tcp.inc\"\n")
      string(APPEND source "#include \"voice_chat.inc\"\n")
      include("${here}/net_fixes.cmake")
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${here}/net_fixes.cmake")
    elseif(name STREQUAL "live_stats.cpp")
      # XPBM can contain contextual IDs as well as properties. Advance by the
      # bounded record length instead of assuming the property list comes first.
      string(REPLACE "    const uint32_t properties = Load32(p + 16);\n    if (!have(20 + size_t(properties) * 4)) return;\n    p += 20 + properties * 4;" [=[
    const size_t xpbm_bytes = size_t(Load32(p + 8)) + 4;
    const size_t contexts = Load32(p + 12);
    const size_t properties = Load32(p + 16);
    if (xpbm_bytes < 20 || !have(xpbm_bytes) || (xpbm_bytes - 20) % 4 ||
        contexts > (xpbm_bytes - 20) / 4 ||
        properties > (xpbm_bytes - 20) / 4 - contexts) return;
    p += xpbm_bytes;
]=] source "${source}")
      if(NOT source MATCHES "const size_t xpbm_bytes")
        message(FATAL_ERROR "Could not apply Full Auto's XVC2 metadata handling")
      endif()
      string(REPLACE "#include \"live_stats.h\"" "#include \"live_stats.h\"\n#include \"launcher_scores.h\"\n#include \"${here}/uno_public_profile.h\"" source "${source}")
      # Keep the gamertag from every leaderboard read for the player's gamercard.
      string(REPLACE "    return json::parse(r.body).value(\"views\", json::array());" [=[
    const json views = json::parse(r.body).value("views", json::array());
    for (const auto& view : views)
      for (const auto& row : view.value("rows", json::array()))
        rexglue_guide::RememberGamertag(std::strtoull(row.value("xuid", std::string("0")).c_str(), nullptr, 16),
                                        row.value("gamertag", std::string()));
    return views;]=] source "${source}")
      if(NOT source MATCHES "RememberGamertag")
        message(FATAL_ERROR "Could not keep leaderboard gamertags")
      endif()
      string(REPLACE "  std::thread([body = std::move(body)] {\n    const auto r = Api(\"/api/leaderboards/write\", body);\n    if (r.status == 200) return;" [=[
  // Bind the request and its acknowledgement to the player who earned the score.
  if (!s.signed_in || !s.connected || !s.me.xuid || s.token.empty()) return kFunctionFailed;
  std::thread([body = std::move(body), s] {
    const http::Endpoint endpoint{s.server_host, s.server_port, s.server_tls};
    const auto r = http::Request(endpoint, "POST", "/api/leaderboards/write",
                                 body.dump(), s.token, "application/json", 5000);
    if (r.status >= 200 && r.status < 300) {
      live::Post([views = body.at("views"), s](Backend& backend) {
        const auto current = backend.Snapshot();
        if (current.signed_in && current.me.xuid == s.me.xuid && current.token == s.token &&
            current.server_host == s.server_host && current.server_port == s.server_port &&
            current.server_tls == s.server_tls) {
          full_auto::ReportAcceptedLauncherScores(views);
        }
      });
      return;
    }
]=] source "${source}")
      if(NOT source MATCHES "Bind the request and its acknowledgement")
        message(FATAL_ERROR "Could not apply Full Auto's account-bound stats submission hook")
      endif()
    endif()
    if(source MATCHES "REX_KERNEL_|rex::system::")
      message(FATAL_ERROR "Unported RexLiveless kernel API in ${path}")
    endif()
    if(name STREQUAL "live_sessions.cpp")
      include("${here}/VersionGate.cmake")
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${here}/VersionGate.cmake")
      full_auto_patch_version_gate(source)
      include("${here}/cross_game.cmake")
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${here}/cross_game.cmake")
      full_auto_patch_cross_game(source)
    endif()
    file(CONFIGURE OUTPUT "${output}/${name}" CONTENT "${source}" @ONLY)
  endforeach()
  target_sources(${target} PRIVATE "${here}/guest_bridge.cpp" "${here}/guest_enumerator.cpp" "${here}/one_pass_race.cpp" "${here}/smooth_slowmo.cpp"
    "${output}/net.cpp" "${output}/live_sessions.cpp" "${output}/live_stats.cpp")
  target_include_directories(${target} BEFORE PRIVATE "${output}")
endfunction()
