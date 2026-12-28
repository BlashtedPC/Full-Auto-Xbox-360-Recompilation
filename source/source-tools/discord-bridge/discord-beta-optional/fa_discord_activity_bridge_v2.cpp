#define DISCORDPP_IMPLEMENTATION
#include <discordpp.h>
#include <atomic>
#include <memory>
#include "discord_activity_queue.h"
#include "discord_public_activity.h"
namespace {
using namespace full_auto::discord_presence;
ActivityQueue queue;
std::unique_ptr<discordpp::Client> client;
struct Acknowledgment {std::atomic<int> result{0};};
std::shared_ptr<Acknowledgment> active;
bool stopped=false;
int32_t submit(fa_discord_activity_v2 a) noexcept {
 if(stopped)return 0;
 return queue.Submit(a)?1:0;
}
void clear() noexcept {
 queue.Clear();
 try{if(client)client->ClearRichPresence();}catch(...){}
}
void shutdown() noexcept {
 clear();stopped=true;
 // Keep the SDK client until process end; caller never unloads the module.
}
void pump() noexcept {
 try{
  if(client)discordpp::RunCallbacks();
  if(active) {
   const auto result=active->result.load();
   if(!result)return;
   if(queue.Complete(result==1)&&client)client->ClearRichPresence();
   active.reset();
  }
  if(stopped)return;
  const auto next=queue.Next();
  if(!next)return;
  if(!client){client=std::make_unique<discordpp::Client>();client->SetApplicationId(1584398394133053633ULL);}
  discordpp::Activity a;
  a.SetType(discordpp::ActivityTypes::Playing);
  std::string detail(Label(static_cast<Phase>(next->phase)));
  if(next->lap)detail+=" (Lap "+std::to_string(next->lap)+"/"+std::to_string(next->total)+")";
  a.SetDetails(detail);
  active=std::make_shared<Acknowledgment>();
  client->UpdateRichPresence(a,[w=std::weak_ptr<Acknowledgment>(active)](discordpp::ClientResult r){
   if(auto result=w.lock())result->result.store(r.Successful()?1:-1);
  });
 }catch(...){clear();if(queue.Complete(false)&&client)try{client->ClearRichPresence();}catch(...){}active.reset();}
}
}
extern "C" __declspec(dllexport) int32_t fa_discord_get_api_v2(
 uint32_t version,uint32_t size,fa_discord_bridge_v2* out) noexcept {
 if(!out||version!=2||size!=sizeof(fa_discord_bridge_v2))return 0;
 *out={2,sizeof(fa_discord_bridge_v2),submit,pump,clear,shutdown};return 1;
}
