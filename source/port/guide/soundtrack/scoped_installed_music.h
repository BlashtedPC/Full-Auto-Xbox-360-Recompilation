#pragma once
#include "held_media_mount.h"
#include "installed_music_mount.h"
namespace full_auto::music_guide {
class ScopedInstalledMusic {
 public:
  explicit ScopedInstalledMusic(StockPort native_stock):music_(native_stock){}
  // Only call with an app-owned selected mount snapshot, not UI, config
  // file contents, account tokens or a path reported by network clients.
  bool Mount(const MediaMountSnapshot& snapshot,std::uint64_t now) {
    auto proof=HeldMediaMount::Open(snapshot);
    if(!proof||!proof->Current(snapshot))return false;
    if(!music_.Mount({snapshot.title,proof->Owner(),proof->Generation(),
       snapshot.app_config,snapshot.user_mount,true,true},now))return false;
    active_.emplace(std::move(*proof));
    return true;
  }
  void Tick(const MediaMountSnapshot& checked,const MixEvidence& native,
            std::uint64_t now) {
    if(active_&&!active_->Current(checked)) {
      // Revoke display/action scope immediately. Pump music_.Tick below even
      // with no active mount so original soundtrack restoration can drain.
      music_.CompleteTitle(active_->Generation(),now);
      active_.reset();
    }
    music_.Tick(native,now);
  }
  // Unified host tick: never skip revoking/draining the former scope just
  // because a replacement directory cannot be held yet. Try filesystem
  // acquisition at most twice per second for the same app-issued generation.
  bool Reconcile(const MediaMountSnapshot& current,const MixEvidence& native,std::uint64_t now) {
    const bool ours=current.mounted&&current.title==0x534507D5&&current.local_profile;
    if(ours&&current.generation<highest_checked_) {
      music_.Tick(native,now); // a late snapshot does not retire the current scope
      return false;
    }
    if(ours&&current.generation>highest_checked_) {
      highest_checked_=current.generation;
      attempted_at_=0;
    }
    Tick(current,native,now);
    if(!ours||!current.generation||!now)return false;
    if(active_)return true;
    if(attempted_at_&&(now<attempted_at_||now-attempted_at_<500))return false;
    attempted_at_=now;
    return Mount(current,now);
  }
  void CompleteTitle(std::uint64_t incarnation,std::uint64_t now) {
    if(!active_||incarnation!=active_->Generation())return;
    music_.CompleteTitle(incarnation,now);
    active_.reset();
  }
  bool ConfirmNativeRetired(const RetirementEvidence& proof){return music_.ConfirmNativeRetired(proof);}
  CatalogStamp ViewScope()const{return music_.ViewScope();}
  Mailbox& Settings(){return music_.Settings();}
 private:
  InstalledTitleMusic music_;
  std::optional<HeldMediaMount> active_;
  std::uint64_t highest_checked_{},attempted_at_{};
};
}

