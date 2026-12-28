#pragma once
#include "music_guide_mailbox.h"
#include "music_library.h"
#include <array>
#include <memory>
#include <optional>
#include <random>
#include <span>
namespace full_auto::music_guide {
namespace files=full_auto::custom_music::library;
struct Catalog {
  std::uint64_t owner{},session{},revision{};
  std::filesystem::path profile;
  files::Library on_disk;
};
inline std::optional<Catalog> ScanOwnedCatalog(std::uint64_t owner,std::uint64_t session,
        std::uint64_t revision,const std::filesystem::path& profile){
  if(!owner||!session||!revision)return {};
  auto scanned=files::Scan(profile);
  if(scanned.status!=files::Status::ok)return {};
  return Catalog{owner,session,revision,profile,std::move(scanned.items)};
}
inline std::string LabelFrom(std::u8string_view utf8){
  return std::string(reinterpret_cast<const char*>(utf8.data()),utf8.size());
}
inline Library MenuLabels(const Catalog& c){
  Library menu{c.revision,{},{}};
  for(const auto& path:c.on_disk.tracks)
    menu.tracks.push_back(LabelFrom(path.stem().u8string()));
  for(const auto& list:c.on_disk.playlists)menu.playlists.push_back(LabelFrom(list.name));
  return menu;
}
class PlaybackQueue {
 public:
  bool Assign(const Catalog& catalog,Command command,std::uint32_t shuffle_seed){
    if(catalog.owner!=command.owner||catalog.session!=command.session||
       catalog.revision!=command.revision||!command.sequence)return false;
    std::vector<std::filesystem::path> chosen;
    switch(command.selection.kind){
      case Kind::track:
        if(command.selection.index>=catalog.on_disk.tracks.size())return false;
        chosen.push_back(catalog.on_disk.tracks[command.selection.index]);break;
      case Kind::playlist:
        if(command.selection.index>=catalog.on_disk.playlists.size())return false;
        chosen=catalog.on_disk.playlists[command.selection.index].tracks;break;
      case Kind::shuffle:chosen=catalog.on_disk.tracks;break;
      case Kind::off:return false;
    }
    if(chosen.empty()||chosen.size()>files::kTrackCap)return false;
    for(auto& path:chosen){
      if(!path.is_absolute()||path!=path.lexically_normal())return false;
      path=path.lexically_relative(catalog.profile);
      if(path.empty()||path.is_absolute()||path.begin()->native()!=L"Music")return false;
    }
    rng_.seed(shuffle_seed);
    mode_=command.selection.kind;
    items_=std::move(chosen);
    index_=0;
    if(mode_==Kind::shuffle)std::shuffle(items_.begin(),items_.end(),rng_);
    return true;
  }
  std::optional<std::filesystem::path> Next(){
    if(items_.empty())return {};
    if(index_==items_.size()){
      index_=0;
      if(mode_==Kind::shuffle&&items_.size()>1){
        const auto last=items_.back();
        std::shuffle(items_.begin(),items_.end(),rng_);
        if(last==items_.front())std::swap(items_[0],items_[1]);
      }
    }
    return items_[index_++];
  }
 private:
  Kind mode_=Kind::off;
  std::vector<std::filesystem::path> items_;
  std::size_t index_{};
  std::mt19937 rng_;
};
}
