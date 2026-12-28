#include "fa_discord_bridge_abi.h"
#include "../discord_desktop_presence.h"
#include <atomic>
#include <memory>
namespace ds=full_auto::streamer::discord_static;
namespace {
std::unique_ptr<ds::DesktopTransport> client;
struct Status { std::atomic<int32_t> value{FA_DISCORD_PENDING}; };
std::shared_ptr<Status> result;
int32_t begin() noexcept {
  if(client)return 0;
  try {
    auto candidate=ds::MakeOfficialDesktopTransport();
    auto reply=std::make_shared<Status>();
    if(!candidate||!candidate->Open(ds::ConfiguredProductAppId()))return 0;
    if(!candidate->PublishPlayingFullAuto([w=std::weak_ptr<Status>(reply)](bool success) noexcept {
      if(auto locked=w.lock())locked->value.store(success?FA_DISCORD_ACTIVE:FA_DISCORD_FAILED);
    })) {candidate->Clear();candidate->Close();return 0;}
    result=std::move(reply);client=std::move(candidate);return 1;
  } catch(...) { return 0; }
}
int32_t pump() noexcept {
  if(!client||!result)return FA_DISCORD_FAILED;
  client->PumpCallbacks();return result->value.load();
}
void clear() noexcept {if(client)client->Clear();}
void shutdown() noexcept {
  if(client){client->Clear();client->Close();client.reset();}result.reset();
}
}
extern "C" __declspec(dllexport) int32_t fa_discord_get_api_v1(
   uint32_t version,uint32_t out_size,fa_discord_bridge_v1* out) noexcept {
  if(version!=FA_DISCORD_BRIDGE_ABI_1||out_size!=sizeof(fa_discord_bridge_v1)||!out)return 0;
  *out={FA_DISCORD_BRIDGE_ABI_1,sizeof(fa_discord_bridge_v1),begin,pump,clear,shutdown};return 1;
}
