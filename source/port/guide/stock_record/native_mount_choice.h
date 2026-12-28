#pragma once
#include "stock_package_mount_policy.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace full_auto::progression_qa {
inline constexpr std::string_view kStockStatsLeaf="pprofilescript1.txt";
struct StockMountSnapshot {
  std::string guest_prefix;
  std::filesystem::path physical_source;
  bool direct_host{},no_overlays{};
};
inline std::optional<std::vector<std::string>> GuestSaveSegments(std::string_view name) {
  if(name.empty()||name.size()>512||name.find('\0')!=name.npos||
     (name.front()!='\\'&&name.front()!='/'))return {};
  std::vector<std::string> out;
  for(std::size_t at=0;at<name.size();){
    if(name[at]=='\\'||name[at]=='/'){++at;continue;}
    const auto end=name.find_first_of("\\/",at);
    const auto word=name.substr(at,end==name.npos?name.size()-at:end-at);
    if(word.empty()||word=="."||word==".."||word.size()>60||word.back()=='.'||word.back()==' ')return {};
    std::string ascii;
    for(unsigned char c:word){
      if(c<33||c>126||c==':'||c=='*'||c=='?')return {};
      ascii.push_back(c>='A'&&c<='Z'?char(c+('a'-'A')):char(c));
    }
    out.push_back(std::move(ascii));
    at=end==name.npos?name.size():end;
  }
  if(out.size()<2||out.size()>12)return {};
  return out;
}

class NativeSaveMountChoice {
 public:
  std::string guest_prefix;
  std::filesystem::path source;
  friend bool operator==(const NativeSaveMountChoice&,const NativeSaveMountChoice&)=default;
};

inline std::optional<NativeSaveMountChoice> SelectNativeSaveMount(
      std::string_view guest_file,std::span<const StockMountSnapshot> mounts,
      const std::filesystem::path& root,const StockPackageMountFacts& observed) {
  const auto units=GuestSaveSegments(guest_file);
  if(!units||units->back()!=kStockStatsLeaf||mounts.size()>128)return {};
  const StockMountSnapshot* best=nullptr;
  std::size_t depth=0;bool ambiguous=false;
  for(const auto& entry:mounts) {
    const auto parts=GuestSaveSegments(entry.guest_prefix);
    if(!parts||parts->size()>units->size()||
       !std::equal(parts->begin(),parts->end(),units->begin()))continue;
    if(parts->size()>depth){best=&entry;depth=parts->size();ambiguous=false;}
    else if(parts->size()==depth)ambiguous=true;
  }
  // The proven XAM content mount is the direct host folder for this leaf;
  // reject a provider/overlay, unrelated nested path, or duplicate mount.
  if(!best||ambiguous||depth+1!=units->size()||!best->direct_host||!best->no_overlays)return {};
  const auto leaf=std::filesystem::path(kStockStatsLeaf);
  // The stock XAM package directory itself uses the file-like save name.
  if(!MatchStockPackageMount(root,best->physical_source,leaf,observed))return {};
  const auto source=best->physical_source/leaf;
  std::string normalized;
  for(std::size_t i=0;i<depth;++i)normalized+='\\'+(*units)[i];
  return NativeSaveMountChoice{std::move(normalized),source};
}
#ifdef _WIN32
struct PhysicalFileStamp {
  std::uint64_t number{},bytes{},write_time{};
  std::uint32_t volume{};
  friend bool operator==(const PhysicalFileStamp&,const PhysicalFileStamp&)=default;
};
inline std::optional<PhysicalFileStamp> ReadPhysicalStockIdentity(const std::filesystem::path& source) {
  namespace fs=std::filesystem;
  if(!source.is_absolute()||source.native().size()>1024)return {};
  auto current=source.root_path();
  if(current.empty())return {};
  for(const auto& part:source.relative_path()){
    if(part=="."||part==".."||part.empty())return {};
    current/=part;
    const auto attr=GetFileAttributesW(current.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return {};
  }
  const auto handle=CreateFileW(source.c_str(),FILE_READ_ATTRIBUTES,
      FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
  if(handle==INVALID_HANDLE_VALUE)return {};
  BY_HANDLE_FILE_INFORMATION file{};
  const bool ok=GetFileInformationByHandle(handle,&file)!=0&&
      !(file.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
  CloseHandle(handle);
  if(!ok||(!file.nFileIndexHigh&&!file.nFileIndexLow))return {};
  return PhysicalFileStamp{(std::uint64_t(file.nFileIndexHigh)<<32)|file.nFileIndexLow,
      (std::uint64_t(file.nFileSizeHigh)<<32)|file.nFileSizeLow,
      (std::uint64_t(file.ftLastWriteTime.dwHighDateTime)<<32)|file.ftLastWriteTime.dwLowDateTime,
      file.dwVolumeSerialNumber};
}
#endif
}
