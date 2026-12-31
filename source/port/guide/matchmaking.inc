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

// Keeps the last lobby listed for each host and never offers this account its own. `hosting` is what to keep
// listed on the server; anything else of this account's is deleted.
json OneLobbyPerHost(const json& sessions, const std::set<std::string>& hosting) {
  json kept = json::array();
  if (!sessions.is_array()) return kept;
  const auto account = live::Snapshot();
  std::map<uint64_t, size_t> hosts;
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
      if (const auto it = hosts.find(xuid); it != hosts.end()) {
        kept[it->second] = entry;
        continue;
      }
      hosts.emplace(xuid, kept.size());
    }
    kept.push_back(entry);
  }
  return kept;
}

