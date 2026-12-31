// Cross-game invites (uno_cross_game.h); the bodies are added to live_sessions.cpp by cross_game.cmake.
#pragma once
#include <string>
namespace rexglue_guide::sessions {
// The title id of the game an invite is for when it is not this one, else empty.
std::string OtherGameOfInvite(const std::string& session_id, const std::string& inviter_playing);
// Joins the invite another game left for this one. Call while at the main menu.
void ResumeCrossGameInvite();
}
