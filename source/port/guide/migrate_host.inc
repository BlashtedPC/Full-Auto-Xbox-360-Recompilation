// XSessionMigrateHost: {session, XSESSION_INFO*, user index}. The host left and another player
// takes over. The new host passes its own user index, gets the session info to hand to the
// others and lists the lobby; the others pass no user and the info they were given. The
// session ID and key stay the same. (From UNO's migrate240.py.)
uint32_t SessionMigrate(const uint8_t* buf) {
  std::lock_guard lock(g_mutex);
  const auto it = g_sessions.find(Load32(buf));
  uint8_t* info = At(Load32(buf + 4));
  if (it == g_sessions.end() || !info) return kSuccess;
  auto& session = it->second;
  if (Load32(buf + 8) < 4) {
    session.host = true;
    net::LocalXnAddr().Write(session.info + 8);
    std::memcpy(info, session.info, 60);
    if ((session.info[0] & 0xF0) == 0x80) {
      g_hosted_id = Hex(session.info, 8);
      PublishLocked(session);
    }
    REXSYS_INFO("Full Auto: this PC now hosts session {}", Hex(session.info, 8));
  } else {
    if (session.host && g_hosted_id == Hex(session.info, 8)) g_hosted_id.clear();
    session.host = false;
    std::memcpy(session.info, info, 60);
    REXSYS_INFO("Full Auto: session {} has a new host", Hex(session.info, 8));
  }
  return kSuccess;
}

