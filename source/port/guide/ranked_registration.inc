// Guest ABI reference: Xenia Canary netplay, src/xenia/kernel/xnet.h,
// XSESSION_REGISTRANT and XSESSION_REGISTRATION_RESULTS. This client does not
// synthesize registration from lobby counts or trust peer-supplied rosters.
uint64_t RankedHexId(const json& value) {
  if (!value.is_string()) return 0;
  const auto& text = value.get_ref<const std::string&>();
  if (text.size() != 16 || text.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return 0;
  return std::strtoull(text.c_str(), nullptr, 16);
}

uint32_t RegisterRankedSession(const uint8_t* args) {
  constexpr uint32_t kInvalid = 0x80070057u, kUnavailable = 0x80004001u;
  constexpr uint32_t kInsufficientBuffer = 0x8007007Au;
  constexpr uint32_t kRanked = 0x10, kResultHeader = 8, kRegistrant = 24;
  const auto handle = Load32(args);
  const auto nonce = Load64(args + 8);
  const auto result_size = Load32(args + 20);
  const auto result_ptr = Load32(args + 24);
  if (result_size < kResultHeader) return kInsufficientBuffer;
  auto* result = full_auto::GuestOutput(result_ptr, kResultHeader);
  if (!result || !nonce) return kInvalid;
  Store32(result, 0);
  Store32(result + 4, 0);
  std::string id;
  {
    std::lock_guard lock(g_mutex);
    const auto s = g_sessions.find(handle);
    if (s == g_sessions.end() || !(s->second.flags & kRanked) || s->second.in_progress) return kInvalid;
    id = Hex(s->second.info, 8);
  }
  const auto account = rexglue_guide::live::Snapshot();
  if (!account.signed_in || !account.connected || account.token.empty() ||
      (!account.server_tls && account.server_host != "localhost" &&
       account.server_host != "127.0.0.1" && account.server_host != "::1")) return kUnavailable;
  const auto response = Api("GET", "/api/sessions/" + id);
  if (response.status != 200) return kUnavailable;
  struct Machine { uint64_t id; uint32_t trust; std::vector<uint64_t> users; };
  std::vector<Machine> roster;
  std::vector<uint64_t> users_seen;
  try {
    const auto session = json::parse(response.body).at("session");
    const auto info = session.value("info", "");
    if (info.size() != 120 || Unhex(info.substr(0, 16)) != Unhex(id) ||
        !(session.value("flags", 0u) & kRanked)) return kInvalid;
    const auto registration = session.find("arbitration");
    if (registration == session.end()) return kUnavailable;
    if (!registration->is_object() || !registration->value("registered", false) ||
        RankedHexId(registration->at("nonce")) != nonce) return kInvalid;
    const auto& expiry = registration->at("expires_at");
    if (!expiry.is_number_unsigned()) return kInvalid;
    const auto expiration = expiry.get<uint64_t>();
    const auto now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
    if (expiration <= now || expiration - now > 900) return kInvalid;
    const auto& machines = registration->at("machines");
    if (!machines.is_array() || machines.empty() || machines.size() > 8) return kInvalid;
    for (const auto& row : machines) {
      const auto machine_id = RankedHexId(row.at("id"));
      const auto& trust = row.at("trust");
      const auto& users = row.at("players");
      if (!machine_id || !trust.is_number_unsigned() || trust.get<uint64_t>() > UINT32_MAX ||
          !users.is_array() || users.empty() || users.size() > 4 || users_seen.size() + users.size() > 8 ||
          std::any_of(roster.begin(), roster.end(), [=](const auto& m) { return m.id == machine_id; })) return kInvalid;
      Machine m{machine_id, trust.get<uint32_t>(), {}};
      for (const auto& user : users) {
        const auto xuid = RankedHexId(user);
        if (!xuid || std::find(users_seen.begin(), users_seen.end(), xuid) != users_seen.end()) return kInvalid;
        users_seen.push_back(xuid);
        m.users.push_back(xuid);
      }
      roster.push_back(std::move(m));
    }
  } catch (const json::exception&) { return kInvalid; }
  const auto current = rexglue_guide::live::Snapshot();
  if (!current.signed_in || current.me.xuid != account.me.xuid || current.token != account.token ||
      current.server_host != account.server_host || current.server_port != account.server_port ||
      current.server_tls != account.server_tls ||
      std::find(users_seen.begin(), users_seen.end(), account.me.xuid) == users_seen.end()) return kInvalid;
  const auto count = static_cast<uint32_t>(roster.size());
  const auto bytes = count * kRegistrant + static_cast<uint32_t>(users_seen.size()) * 8;
  std::lock_guard lock(g_mutex);
  const auto s = g_sessions.find(handle);
  if (s == g_sessions.end() || Hex(s->second.info, 8) != id ||
      !(s->second.flags & kRanked) || s->second.in_progress) return kInvalid;
  const auto heap = full_auto::GuestAllocate(bytes);
  if (!heap) return 0x8007000Eu;
  auto* allocation = full_auto::GuestOutput(heap, bytes);
  if (!allocation) { full_auto::GuestFree(heap); return kInvalid; }
  std::memset(allocation, 0, bytes);
  auto off = count * kRegistrant;
  for (uint32_t i = 0; i < count; ++i) {
    auto* machine = allocation + i * kRegistrant;
    Store64(machine, roster[i].id);
    Store32(machine + 8, roster[i].trust);
    Store32(machine + 12, static_cast<uint32_t>(roster[i].users.size()));
    Store32(machine + 16, heap + off);
    for (auto xuid : roster[i].users) {
      Store64(allocation + off, xuid);
      off += 8;
    }
  }
  full_auto::GuestFree(s->second.ranked_guest_buffer);
  s->second.ranked_guest_buffer = heap;
  Store32(result, count);
  Store32(result + 4, heap);
  return kSuccess;
}
