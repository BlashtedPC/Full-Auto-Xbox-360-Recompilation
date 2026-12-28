#pragma once
#include "owned_music_lifecycle.h"
#include "local_media_root.h"
namespace full_auto::music_guide {
struct MountedTitleMusic {
  std::uint32_t title{};
  std::uint64_t owner{},runtime_generation{};
  std::filesystem::path config_file,local_save_mount;
  bool title_loaded{},mount_is_current{};
};
// Called by the title's verified mounted-user lifecycle, not a command from
// the Guide. The scope owner is for local title settings, never online proof.
class InstalledTitleMusic {
 public:
  explicit InstalledTitleMusic(StockPort native_stock):lifecycle_(native_stock){}
  bool Mount(const MountedTitleMusic& owned,std::uint64_t now){
    if(owned.title!=0x534507D5||!owned.title_loaded||!owned.mount_is_current||
       !owned.owner||owned.runtime_generation<=generation_)return false;
    auto media=full_auto::local_media::DataRoot(owned.config_file,owned.local_save_mount);
    if(!media)return false;
    if(!lifecycle_.Mount({owned.owner,owned.runtime_generation,1},*media,now))return false;
    generation_=owned.runtime_generation;
    return true;
  }
  void CompleteTitle(std::uint64_t verified_generation,std::uint64_t now) {
    lifecycle_.Unmount(verified_generation,now);
  }
  void Tick(const MixEvidence& stock_proof,std::uint64_t now){lifecycle_.Tick(stock_proof,now);}
  bool ConfirmNativeRetired(const RetirementEvidence& proof){return lifecycle_.ConfirmNativeRetired(proof);}
  CatalogStamp ViewScope()const{return lifecycle_.VisibleOwner();}
  Mailbox& Settings(){return lifecycle_.Settings();}
 private:
  OwnedMusicLifecycle lifecycle_;
  std::uint64_t generation_{};
};
}
