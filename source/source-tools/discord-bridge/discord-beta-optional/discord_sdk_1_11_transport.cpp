#include "../discord_desktop_presence.h"

#if defined(FULL_AUTO_ENABLE_DISCORD_SOCIAL_SDK)
# if !defined(_WIN32)
#  error This Full Auto provider is for Windows desktop only.
# endif
// Exactly one Social SDK wrapper implementation in the title. If the title
// already supplies it, set FULL_AUTO_DISCORD_SDK_IMPLEMENTATION_ELSEWHERE.
# if !defined(FULL_AUTO_DISCORD_SDK_IMPLEMENTATION_ELSEWHERE)
#  define DISCORDPP_IMPLEMENTATION
# endif
# include <discordpp.h>
#endif

namespace full_auto::streamer::discord_static {
#if defined(FULL_AUTO_ENABLE_DISCORD_SOCIAL_SDK)
namespace {
class SocialSdkDesktop final : public DesktopTransport {
 public:
  bool Open(std::uint64_t id) noexcept override {
    if (!id || client_)return false;
    try {
      auto client=std::make_unique<discordpp::Client>();
      client->SetApplicationId(id);
      client_=std::move(client);
      // The supported unauthenticated desktop rich-presence path deliberately
      // never calls Connect(), Authorize(), UpdateToken(), or probes IPC.
      return true;
    } catch (...) { return false; }
  }
  bool PublishPlayingFullAuto(Completion completion) noexcept override {
    if(!client_)return false;
    try {
      discordpp::Activity activity;
      activity.SetType(discordpp::ActivityTypes::Playing);
      activity.SetDetails(std::string(kPublicGameLabel));
      client_->UpdateRichPresence(activity,
        [done=std::move(completion)](discordpp::ClientResult result) {
          if(done)done(result.Successful());
        });
      return true;
    } catch (...) { return false; }
  }
  void PumpCallbacks() noexcept override {
    if(client_) {
      try { discordpp::RunCallbacks(); } catch (...) {}
    }
  }
  void Clear() noexcept override {
    if(client_) {
      try { client_->ClearRichPresence(); } catch (...) {}
    }
  }
  void Close() noexcept override { client_.reset(); }
 private:
  std::unique_ptr<discordpp::Client> client_;
};
}
#endif

std::uint64_t ConfiguredProductAppId() noexcept {
#if defined(FULL_AUTO_ENABLE_DISCORD_SOCIAL_SDK) && defined(FULL_AUTO_DISCORD_APPROVED_PRODUCT_APP_ID)
  return FULL_AUTO_DISCORD_APPROVED_PRODUCT_APP_ID;
#else
  return 0;
#endif
}
std::unique_ptr<DesktopTransport> MakeOfficialDesktopTransport() {
#if defined(FULL_AUTO_ENABLE_DISCORD_SOCIAL_SDK)
  return std::make_unique<SocialSdkDesktop>();
#else
  return nullptr;
#endif
}
}


