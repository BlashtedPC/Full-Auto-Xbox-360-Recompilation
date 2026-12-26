#pragma once
#include "discord_desktop_presence.h"

namespace full_auto::streamer::discord_static {
// This is a title UI consent rule, not an account or lobby authorization.
struct PresenceContext {
  bool exact_title_running, user_opted_in, window_focused, exclusive_input, streamer_mode;
};
inline void UpdatePresence(Presence& owner,PresenceContext context,Presence::Clock::time_point now) {
  owner.SetOptIn(context.exact_title_running&&context.user_opted_in&&
                 !context.exclusive_input&&!context.streamer_mode,now);
  // Pump even when disallowed so a late acknowledgement is cleared; this
  // never opens a new client while disabled.
  owner.Tick(now);
}
}
