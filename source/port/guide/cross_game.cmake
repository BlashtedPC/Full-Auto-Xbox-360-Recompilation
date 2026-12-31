# Cross-game invites in the generated copy of live_sessions.cpp.
function(full_auto_patch_cross_game var)
  set(source "${${var}}")
  set(anchor [==[bool AcceptInvite(const std::string& session_id, uint64_t inviter, std::string* error) {]==])
  string(FIND "${source}" "${anchor}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "Could not add Full Auto's cross-game invites")
  endif()
  set(added [==[std::string OtherGameOfInvite(const std::string& session_id, const std::string& inviter_playing) {
  const auto upper = [](std::string text) {
    for (char& c : text) c = char(std::toupper(static_cast<unsigned char>(c)));
    return text;
  };
  if (!ValidInviteSessionId(session_id)) return {};
  const auto r = Api("GET", "/api/sessions/" + session_id);
  if (r.status != 200) return {};
  std::string title;
  const auto doc = json::parse(r.body, nullptr, false);
  if (doc.is_object() && doc.contains("session") && doc["session"].contains("title_id") &&
      doc["session"]["title_id"].is_string())
    title = doc["session"]["title_id"].get<std::string>();
  // A server that doesn't say: the friend list says what the inviter plays.
  if (title.empty()) title = inviter_playing;
  const std::string own = TitleId();
  return title.empty() || upper(title) == upper(own) ? std::string() : upper(title);
}

bool AcceptInvite(const std::string& session_id, uint64_t inviter, std::string* error);

void ResumeCrossGameInvite() {
  const auto account = live::Snapshot();
  if (!account.signed_in || !account.connected) return;
  const auto invite = rexglue_guide::cross_game::Take(TitleId(), account.me.xuid);
  if (!invite) return;
  std::string error;
  if (!AcceptInvite(invite->session, invite->inviter, &error))
    REXSYS_WARN("RexLiveless: couldn't join the invite from another game ({})", error);
}

]==])
  string(REPLACE "${anchor}" "${added}${anchor}" source "${source}")
  set(${var} "#include \"uno_cross_game.h\"\n${source}" PARENT_SCOPE)
endfunction()
