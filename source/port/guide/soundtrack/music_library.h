#pragma once
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif
namespace full_auto::custom_music::library {
namespace fs=std::filesystem;
inline constexpr unsigned kTrackCap=256, kListCap=64, kEntryBudget=8192;
inline constexpr std::uintmax_t kMaxWav=128u*1024u*1024u;
struct Playlist { std::u8string name; std::vector<fs::path> tracks; };
struct Library { std::vector<fs::path> tracks; std::vector<Playlist> playlists; };
enum class Status { ok, unavailable, limit };
struct ScanResult { Status status; Library items; };
inline bool Plain(const fs::path& p,fs::file_type type) {
  std::error_code e;
  if(fs::symlink_status(p,e).type()!=type||e) return false;
#ifdef _WIN32
  auto attrs=GetFileAttributesW(p.c_str());
  if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
#endif
  return true;
}
inline bool SafeDirectoryChain(const fs::path& path) {
  if(!path.is_absolute()||path!=path.lexically_normal()) return false;
#ifdef _WIN32
  // Reject UNC/device paths and relative drive syntax.
  auto drive=path.root_name().native();
  if(drive.size()!=2||drive[1]!=L':'||!((drive[0]>=L'A'&&drive[0]<=L'Z')||
        (drive[0]>=L'a'&&drive[0]<=L'z'))) return false;
  if(GetDriveTypeW(path.root_path().c_str())==DRIVE_REMOTE) return false;
#endif
  for(auto p=path; !p.empty();) {
    if(!Plain(p,fs::file_type::directory)) return false;
    auto up=p.parent_path(); if(up==p) break; p=std::move(up);
  }
  return true;
}
inline std::u8string Fold(std::u8string s) {
  for(auto& c:s) if(c>=u8'A'&&c<=u8'Z') c=static_cast<char8_t>(c-u8'A'+u8'a');
  return s;
}
inline bool IsWav(const fs::path& p) {
  if(Fold(p.extension().u8string())!=u8".wav"||!Plain(p,fs::file_type::regular)) return false;
  std::error_code e;
  const auto n=fs::file_size(p,e);
  if(e||n<44||n>kMaxWav||fs::hard_link_count(p,e)!=1||e) return false;
  std::array<unsigned char,12> b{};
  std::ifstream in(p,std::ios::binary);
  if(!in.read(reinterpret_cast<char*>(b.data()),b.size())||
     b[0]!='R'||b[1]!='I'||b[2]!='F'||b[3]!='F'||
     b[8]!='W'||b[9]!='A'||b[10]!='V'||b[11]!='E') return false;
  const auto size=std::uintmax_t(b[4])|(std::uintmax_t(b[5])<<8)|(std::uintmax_t(b[6])<<16)|(std::uintmax_t(b[7])<<24);
  return size>=36&&size+8<=n; // SDL still validates format and actual chunks before playing.
}
template<class Accept>
Status Visit(const fs::path& p,unsigned& budget,Accept accept) {
  using It=fs::directory_iterator;
  std::error_code e;
  auto it=It(p,e);
  for(;!e&&it!=It();it.increment(e)) {
    if(!budget) return Status::limit;
    --budget;
    auto s=accept(it->path()); if(s!=Status::ok) return s;
  }
  return e?Status::unavailable:Status::ok;
}
inline void SortTracks(std::vector<fs::path>& tracks) {
  auto key=[](const fs::path& p){auto n=p.filename().u8string();return std::pair{Fold(n),n};};
  std::sort(tracks.begin(),tracks.end(),[&](const auto& a,const auto& b){return key(a)<key(b);});
}
inline ScanResult Scan(const fs::path& profile) {
  const auto music=profile/"Music", lists=music/"Playlists";
  if(!SafeDirectoryChain(profile)) return {Status::unavailable,{}};
  auto missing=[](const fs::path& p) {
    std::error_code e; return fs::symlink_status(p,e).type()==fs::file_type::not_found;
  };
  if(missing(music)) return {Status::ok,{}};
  if(!SafeDirectoryChain(music)) return {Status::unavailable,{}};
  Library out;
  unsigned budget=kEntryBudget;
  auto scan=[&](const fs::path& p,std::vector<fs::path>& out_tracks) {
    auto s=Visit(p,budget,[&](const fs::path& x){
      if(!IsWav(x)) return Status::ok;
      if(out_tracks.size()==kTrackCap) return Status::limit;
      out_tracks.push_back(x); return Status::ok;
    });
    if(s==Status::ok) SortTracks(out_tracks);
    return s;
  };
  auto s=scan(music,out.tracks);
  if(s!=Status::ok) return {s,{}};
  if(!missing(lists)) {
    if(!SafeDirectoryChain(lists)) return {Status::unavailable,{}};
    unsigned dirs{};
    s=Visit(lists,budget,[&](const fs::path& p){
      if(!Plain(p,fs::file_type::directory)) return Status::ok;
      if(++dirs>kListCap) return Status::limit;
      Playlist list{p.filename().u8string(),{}};
      auto r=scan(p,list.tracks);
      if(r==Status::ok&&!list.tracks.empty()) out.playlists.push_back(std::move(list));
      return r;
    });
    if(s!=Status::ok) return {s,{}};
  }
  std::sort(out.playlists.begin(),out.playlists.end(),[](const auto& a,const auto& b){
    return std::pair{Fold(a.name),a.name}<std::pair{Fold(b.name),b.name};
  });
  return {Status::ok,std::move(out)};
}
// Recheck directory chain and candidate before handing it to the WAV player.
// A strong race-free open requires a held native handle; scanning does not
// authorize a later arbitrary path. This stage does not open any playback path.
}
