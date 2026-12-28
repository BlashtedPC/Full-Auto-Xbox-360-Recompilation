#pragma once
#include "fa_discord_bridge_v2.h"
#include <memory>
#include <optional>
namespace full_auto::discord_presence {
enum class NativeSessionState { none, waiting, running, ambiguous };
// Only verified native title observations, never sign-in or a discovery listing.
struct PhaseEvidence {
 bool exact_title{},native_menu{},native_home{},native_race{},verified_offline_race{};
 NativeSessionState session{};
};
inline fa_discord_activity_v2 ResolveActivity(PhaseEvidence f) noexcept {
 if(!f.exact_title)return {FA_DISCORD_GENERIC,0,0};
 if(f.session==NativeSessionState::running&&f.native_race&&!f.native_menu)
   return {FA_DISCORD_ONLINE,0,0};
 if(f.session==NativeSessionState::waiting&&f.native_menu&&!f.native_home&&!f.native_race)
   return {FA_DISCORD_LOBBY,0,0};
 if(f.session==NativeSessionState::none&&f.native_race&&!f.native_menu&&f.verified_offline_race)
   return {FA_DISCORD_SOLO,0,0};
 if(f.session==NativeSessionState::none&&f.native_menu&&!f.native_race)
   return {FA_DISCORD_MENUS,0,0};
 return {FA_DISCORD_GENERIC,0,0};
}
inline bool Allowed(bool exact_title,bool enabled,bool exclusive,bool streamer) noexcept {
 return exact_title&&enabled&&!exclusive&&!streamer; // background focus irrelevant
}
class ActivityOwner {
 public:
  template<class Provider>
  void Tick(Provider& provider,bool enabled,fa_discord_activity_v2 desired) {
   if(!enabled) {
    if(enabled_&&opened_)provider.Clear();
    enabled_=false;attempted_=false;last_.reset();
    if(opened_)provider.Pump();
    return;
   }
   if(!enabled_) {enabled_=true;attempted_=false;last_.reset();}
   if(!opened_&&!attempted_){attempted_=true;opened_=provider.Open();}
   if(!opened_)return;
   if(!last_||last_->phase!=desired.phase||last_->lap!=desired.lap||last_->total!=desired.total){
     (void)provider.Submit(desired);last_=desired; // never retry same failed submit each frame
   }
   provider.Pump();
  }
  template<class Provider> void Revoke(Provider& provider) {
   if(opened_)provider.Clear();
   enabled_=false;last_.reset();attempted_=false;
  }
  bool Opened()const noexcept{return opened_;}
 private:
  bool enabled_{},attempted_{},opened_{};
  std::optional<fa_discord_activity_v2> last_;
};
bool HasDynamicRuntime() noexcept;
bool HasVerifiedSoloRace(const void* runtime) noexcept;
class DynamicPresence {
 public:
  DynamicPresence();
  ~DynamicPresence();
  DynamicPresence(const DynamicPresence&)=delete;
  DynamicPresence& operator=(const DynamicPresence&)=delete;
  void Update(bool enabled,fa_discord_activity_v2 activity) noexcept;
 private:
  struct Impl;std::unique_ptr<Impl> impl_;
};
}
