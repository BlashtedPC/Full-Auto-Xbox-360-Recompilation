// Included in the generated live_sessions.cpp. A lobby left behind (the game closed or crashed while hosting) stays
// listed on the server, so a host is shown once and this account's own leftovers are deleted.

// The ids of the lobbies this copy hosts now.
std::set<std::string> HostedIds() {
  std::set<std::string> ids;
  std::lock_guard lock(g_mutex);
  for (const auto& [handle, s] : g_sessions)
    if (s.host) ids.insert(Hex(s.info, 8));
  return ids;
}

// Lobbies this device hosted and has not deleted yet, one "xuid id" per line. The server never expires a
// lobby and does not show an account its own, so one left by a crash can only be found again here.
std::mutex g_lobby_file_mutex;

std::filesystem::path LobbyFile() {
#ifdef _WIN32
  const wchar_t* base = _wgetenv(L"LOCALAPPDATA");
  if (!base) return {};
  return std::filesystem::path(base) / "RexLiveless" / "hosted-534507D5.txt";
#else
  const char* base = std::getenv("HOME");
  if (!base) return {};
  return std::filesystem::path(base) / ".local" / "share" / "rexliveless" / "hosted-534507D5.txt";
#endif
}

std::set<std::pair<std::string, std::string>> ReadLobbyFile() {
  std::set<std::pair<std::string, std::string>> lobbies;
  std::ifstream in(LobbyFile());
  for (std::string xuid, id; in >> xuid >> id;)
    if (id.size() == 16 && id.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos) lobbies.emplace(xuid, id);
  return lobbies;
}

void NoteLobby(uint64_t xuid, const std::string& id, bool listed) {
  std::lock_guard lock(g_lobby_file_mutex);
  const auto file = LobbyFile();
  if (file.empty() || !xuid) return;
  auto lobbies = ReadLobbyFile();
  const std::pair entry{std::to_string(xuid), id};
  if (listed ? !lobbies.insert(entry).second : !lobbies.erase(entry)) return;
  std::error_code ignored;
  std::filesystem::create_directories(file.parent_path(), ignored);
  std::ofstream out(file, std::ios::trunc);
  for (const auto& [owner, lobby] : lobbies) out << owner << ' ' << lobby << '\n';
}

void DeleteLobby(const std::string& id) {
  const auto gone = Api("DELETE", "/api/sessions/" + id);
  if (gone.status == 200 || gone.status == 204 || gone.status == 404) NoteLobby(live::Snapshot().me.xuid, id, false);
  REXKRNL_INFO("RexLiveless: removed lobby {} ({})", id, gone.status);
}

// Deletes this account's remembered lobbies other than the ones it hosts now.
void DeleteOldLobbies(const std::set<std::string>& hosting) {
  const auto account = live::Snapshot();
  if (!account.signed_in) return;
  std::set<std::pair<std::string, std::string>> lobbies;
  {
    std::lock_guard lock(g_lobby_file_mutex);
    lobbies = ReadLobbyFile();
  }
  for (const auto& [owner, id] : lobbies)
    if (owner == std::to_string(account.me.xuid) && !hosting.contains(id)) DeleteLobby(id);
}

// Keeps the newest lobby listed for each host (the server lists newest first) and never offers this account its own. `hosting` is what to keep
// listed on the server; anything else of this account's is deleted.
json OneLobbyPerHost(const json& sessions, const std::set<std::string>& hosting) {
  json kept = json::array();
  if (!sessions.is_array()) return kept;
  const auto account = live::Snapshot();
  std::set<uint64_t> hosts;
  for (const json& entry : sessions) {
    if (!entry.is_object()) continue;
    const auto host = entry.find("host");
    uint64_t xuid = 0;
    if (host != entry.end() && host->is_object()) {
      const auto field = host->find("xuid");
      if (field != host->end() && field->is_string())
        xuid = std::strtoull(field->get_ref<const std::string&>().c_str(), nullptr, 16);
    }
    if (xuid && account.signed_in && xuid == account.me.xuid) {
      const auto raw = entry.find("info");
      if (raw == entry.end() || !raw->is_string() || raw->get_ref<const std::string&>().size() != 120) continue;
      const auto& text = raw->get_ref<const std::string&>();
      if (text.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) continue;
      const auto info = Unhex(text);
      if (const auto id = Hex(info.data(), 8); !hosting.contains(id)) {
        const auto gone = Api("DELETE", "/api/sessions/" + id);
        REXKRNL_INFO("RexLiveless: removed a leftover lobby {} ({})", id, gone.status);
      }
      continue;
    }
    if (xuid) {
      if (!hosts.insert(xuid).second) continue;
    }
    kept.push_back(entry);
  }
  return kept;
}

