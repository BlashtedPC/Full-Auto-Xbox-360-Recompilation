# Blocked name, "Messages From: Friends Only", player cards, no custom gamerpics.
macro(fa_hook old new)
  string(FIND "${server}" "${old}" at)
  if(at LESS 0)
    message(FATAL_ERROR "Pinned RexLiveless hook changed: ${old}")
  endif()
  string(REPLACE "${old}" "${new}" server "${server}")
endmacro()
string(PREPEND server "#include \"uno_public_profile.h\"\n#include \"uno_name_filter.h\"\n#include \"uno_message_privacy.h\"\n")
fa_hook([=[p.gamertag = j.value("gamertag", "");]=] [=[p.gamertag = j.value("gamertag", "");
  if (names::IsBlockedPlayer(p.gamertag)) p.gamertag = names::kBlockedName;]=])
fa_hook([=[images_.Pump();]=] [=[images_.Pump();
    if (signed_in_) {
      std::vector<std::string> wanted;
      { auto& store = PublicProfileStore(); std::lock_guard lock(store.mutex); wanted.swap(store.wanted); }
      for (const std::string& tag : wanted)
        worker_.Post(endpoint_, "GET", "/api/users/" + PathSegment(tag), "", token_, [tag](const http::Response& r) {
          if (r.status != 200) return;
          try {
            const Profile found = ParseProfile(json::parse(r.body).at("profile"));
            auto& store = PublicProfileStore();
            std::lock_guard lock(store.mutex);
            store.seen[tag] = found;
          } catch (...) {
          }
        });
    }]=])
fa_hook([=[const std::vector<Notification>& notifications() const override { return notifications_; }]=]
[=[const std::vector<Notification>& notifications() const override {
    if (!g_messages_friends_only) return notifications_;
    std::vector<Notification> keep;
    for (const auto& n : notifications_)
      if (n.kind != NotificationKind::kMessage || n.from.empty() || HasFriend(n.from)) keep.push_back(n);
    friends_notifications_ = std::move(keep);
    return friends_notifications_;
  }]=])
fa_hook([=[const std::vector<Message>& messages() const override { return messages_; }]=]
[=[const std::vector<Message>& messages() const override {
    if (!g_messages_friends_only) return messages_;
    std::vector<Message> keep;
    for (const auto& m : messages_) {
      bool wanted = HasFriend(m.with);
      for (const auto& other : messages_) wanted = wanted || (other.sent && other.with == m.with);
      if (wanted) keep.push_back(m);
    }
    if (keep.size() != friends_messages_.size()) friends_messages_ = std::move(keep);
    else for (size_t i = 0; i < keep.size(); ++i) friends_messages_[i] = keep[i];
    return friends_messages_;
  }
  bool HasFriend(const std::string& gamertag) const {
    for (const auto& f : friends_)
      if (f.profile.gamertag == gamertag) return true;
    return false;
  }
  mutable std::vector<Message> friends_messages_;
  mutable std::vector<Notification> friends_notifications_;]=])
fa_hook([=[if (own_photo_) choices.push_back(own_photo_);]=] [=[]=])
