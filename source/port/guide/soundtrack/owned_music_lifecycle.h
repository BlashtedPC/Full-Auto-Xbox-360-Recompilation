#pragma once
#include "async_music_catalog.h"
#include "sdl_music_service.h"
namespace full_auto::music_guide {
// All methods except VisibleOwner/Settings are called by a single app lane.
// The mount/identity provider supplies this scope after the title resolves its
// active, local user-data root. The RestorePort supplies real mixer readbacks.
class OwnedMusicLifecycle {
 public:
  explicit OwnedMusicLifecycle(StockPort stock):service_(stock){}
  bool Mount(CatalogStamp next,const std::filesystem::path& root,std::uint64_t now){
    if(!next||next.generation<=generation_||!scanner_.Prepare(next,root))return false;
    // Fence the view before detaching its catalog. Already drawn Guide rows
    // carry old scope tokens, so their late selections cannot submit.
    Publish({});
    service_.DetachProfile(now);
    generation_=next.generation;
    pending_=next;
    ready_.reset();
    return true;
  }
  void Unmount(std::uint64_t scope,std::uint64_t now){
    if(!scope||scope!=generation_)return; // Old title-exit callback is ignored.
    if(pending_)scanner_.Revoke(*pending_);
    Publish({});
    service_.DetachProfile(now);
    ready_.reset();
    pending_.reset();
  }
  void Tick(const MixEvidence& mix,std::uint64_t now){
    service_.Tick(mix,now);
    if(!pending_)return;
    if(!ready_){
      auto result=scanner_.Take(*pending_);
      if(!result)return;
      if(!result->data){pending_.reset();return;} // Keep stock audio and hide the library.
      ready_=std::move(result->data);
    }
    if(service_.Status()!=Phase::off)return;
    // Do not block waiting for audio to be safe, and do not move the Catalog
    // until its bind prerequisites are ready.
    if(service_.BindCatalog(std::move(*ready_)))Publish({pending_->owner,pending_->generation,pending_->revision});
    ready_.reset();
    pending_.reset();
  }
  bool ConfirmNativeRetired(const RetirementEvidence& proof){return service_.ConfirmNativeRetired(proof);}
  Mailbox& Settings(){return service_.SettingsPort();}
  CatalogStamp VisibleOwner()const{
    std::lock_guard guard(m_);
    return visible_;
  }
 private:
  void Publish(CatalogStamp x){
    std::lock_guard guard(m_);
    visible_=x;
  }
  mutable std::mutex m_;
  CatalogStamp visible_{};
  AsyncCatalog scanner_;
  SdlMusicService service_;
  std::uint64_t generation_{};
  std::optional<CatalogStamp> pending_;
  std::optional<Catalog> ready_;
};
}
