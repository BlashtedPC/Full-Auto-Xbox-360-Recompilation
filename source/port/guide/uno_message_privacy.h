// "Messages From: Friends Only". RexLiveless has no such setting, so the
// receiving game hides what non-friends send.
#pragma once
#include <atomic>

namespace rexglue_guide {
inline std::atomic_bool g_messages_friends_only{false};
}
