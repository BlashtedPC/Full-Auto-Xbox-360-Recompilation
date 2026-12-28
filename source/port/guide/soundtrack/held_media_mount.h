#pragma once
#include "local_media_root.h"
#include <optional>
#include <vector>
namespace full_auto::music_guide {
namespace fs = std::filesystem;
struct MediaMountSnapshot {
  std::uint32_t title{};
  std::uint64_t local_profile{},generation{};
  fs::path app_config,user_mount;
  bool mounted{};
};
// Private integration candidate. Snapshot must come from the host's selected
// title/profile lifecycle; no XUID is needed for a local file-only preference.
class HeldMediaMount {
 public:
  static std::optional<HeldMediaMount> Open(const MediaMountSnapshot& snap) {
    using namespace full_auto::custom_music;
    if(!snap.mounted||snap.title!=0x534507D5||!snap.local_profile||!snap.generation)return {};
    auto rooted=full_auto::local_media::DataRoot(snap.app_config,snap.user_mount);
    if(!rooted)return {};
    auto current=rooted->root_path();
    HeldMediaMount m(snap);
    auto hold=[&](const fs::path& here){
      UniqueFile f(CreateFileW(here.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
          nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
      if(!f.valid()||!PlainDirectoryHandle(f.value))return false;
      m.chain_.push_back(std::move(f));return true;
    };
    if(!hold(current))return {};
    for(const auto& component:rooted->relative_path()){
      if(m.chain_.size()>=64||!SafeComponent(component.native()))return {};
      current/=component;
      if(!hold(current))return {};
    }
    m.root_=*rooted;
    m.mount_=snap.user_mount.lexically_normal().make_preferred();
    if(!hold(m.mount_))return {};
    const auto stamp=DiskId(m.chain_.back().value);
    if(!stamp)return {};
    m.id_=*stamp;
    return m;
  }
  bool Current(const MediaMountSnapshot& now)const {
    if(!now.mounted||now.title!=snap_.title||now.local_profile!=snap_.local_profile||
       now.generation!=snap_.generation||now.app_config.lexically_normal().make_preferred()!=
       snap_.app_config.lexically_normal().make_preferred()||
       now.user_mount.lexically_normal().make_preferred()!=mount_||chain_.empty())return false;
    return DiskId(chain_.back().value)==id_;
  }
  const fs::path& Root()const{return root_;}
  std::uint64_t Owner()const{return snap_.local_profile;}
  std::uint64_t Generation()const{return snap_.generation;}
 private:
  struct Identity{
    DWORD volume{}, hi{}, lo{};
    friend bool operator==(Identity,Identity)=default;
  };
  static std::optional<Identity> DiskId(HANDLE h) {
    BY_HANDLE_FILE_INFORMATION i{};
    if(!GetFileInformationByHandle(h,&i)||i.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT||
       !(i.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(!i.nFileIndexHigh&&!i.nFileIndexLow))return {};
    return Identity{i.dwVolumeSerialNumber,i.nFileIndexHigh,i.nFileIndexLow};
  }
  explicit HeldMediaMount(const MediaMountSnapshot& snap):snap_(snap){}
  MediaMountSnapshot snap_;
  std::vector<full_auto::custom_music::UniqueFile> chain_;
  fs::path root_,mount_;
  Identity id_{};
};
}

