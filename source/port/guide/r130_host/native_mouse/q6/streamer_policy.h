#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
#include <chrono>
namespace full_auto::streamer {
enum class Surface {Unknown, NonSocial, Social, PrivateLobby, Notification, TextEntry, GuideBackdrop};
inline bool Mask(bool enabled, Surface surface) { return enabled && surface != Surface::NonSocial; }
// Trusted phase only; Unknown is never inferred from menus, stats or a peer message.
enum class Phase {Unknown, MainMenu, Race};
using Clock = std::chrono::steady_clock;
struct Scene { std::uint64_t generation; Phase phase; Clock::time_point captured; };
struct Options { bool privacy{}, obs{}, discord{}, twitch{}, youtube{}, discordJoin{}; };
class Policy {
    Options options_{};
    std::uint64_t epoch_{};
    std::optional<Scene> scene_;
 public:
    void Configure(Options settings) { options_ = settings; scene_.reset(); }
    bool Transition(std::uint64_t generation) {
        if (!generation || generation <= epoch_) return false;
        epoch_ = generation; scene_.reset(); return true;
    }
    bool Observe(Scene scene) {
        if (!epoch_ || scene.generation != epoch_ || (scene_ && scene.captured <= scene_->captured)) return false;
        scene_ = scene; return true;
    }
    bool Redact(Surface surface) const { return Mask(options_.privacy,surface); }
    std::string_view Overlay(Clock::time_point now) const {
        if (!options_.privacy || !options_.obs || !scene_ || now < scene_->captured ||
            now - scene_->captured > std::chrono::seconds(1)) return R"({"schema":1,"activity":null})";
        switch (scene_->phase) {
          case Phase::MainMenu: return R"({"schema":1,"activity":"menu"})";
          case Phase::Race: return R"({"schema":1,"activity":"race"})";
          default: return R"({"schema":1,"activity":null})";
        }
    }
    std::string_view Presence() const {
        return options_.discord ? "Playing Full Auto (2006)" : "";
    }
    enum class Provider {Twitch, YouTube};
    enum class Poll {NextTrack, NextRules};
    struct Room {
        bool verified, localHost, privateRoom, casual, rankingExcluded;
        std::uint64_t generation;
    };
    bool AllowDiscordJoin(Room room, bool hostExplicitlyOpenedJoin) const {
        return options_.discord && options_.discordJoin && hostExplicitlyOpenedJoin && epoch_ &&
               room.generation == epoch_ && room.verified && room.localHost &&
               room.privateRoom && room.casual && room.rankingExcluded;
    }

    bool AllowPoll(Provider provider, Poll poll, Room room) const {
        if (!epoch_ || room.generation != epoch_ || !options_.privacy || !room.verified ||
            !room.localHost || !room.privateRoom || !room.casual || !room.rankingExcluded)
            return false;
        if (poll != Poll::NextTrack && poll != Poll::NextRules) return false;
        switch (provider) {
          case Provider::Twitch: return options_.twitch;
          case Provider::YouTube: return options_.youtube;
          default: return false;
        }
    }
};
}


