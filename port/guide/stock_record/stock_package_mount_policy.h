#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace full_auto::progression_qa {
struct StockPackageMountFacts {
  std::uint32_t title{};
  std::uint64_t primary_offline_owner{};
  bool original_owner_lookup_verified{},ordinary_host_directory{},no_overlays{},
       held_read_access{},same_stock_file_before_after{};
};
// Root is the pinned stock user-save root, not the separate custom-data root.
// The native provider owns verification at the exact file/mount operation.
inline bool MatchStockPackageMount(const std::filesystem::path& content_root,
    const std::filesystem::path& physical_source,
    const std::filesystem::path& stock_file_leaf,const StockPackageMountFacts& f) {
  namespace fs=std::filesystem;
  if(f.title!=0x534507D5||!f.primary_offline_owner||!f.original_owner_lookup_verified||
     !f.ordinary_host_directory||!f.no_overlays||!f.held_read_access||!f.same_stock_file_before_after)
    return false;
  auto same=[](const fs::path& a,const fs::path& b) {
#ifdef _WIN32
    const auto& z=a.native();const auto& w=b.native();
    return z.size()<=32767&&w.size()<=32767&&
        CompareStringOrdinal(z.c_str(),int(z.size()),w.c_str(),int(w.size()),TRUE)==CSTR_EQUAL;
#else
    return a==b;
#endif
  };
  auto safe=[](const fs::path& part) {
    const auto raw=part.generic_u8string();
    return !raw.empty()&&part!="."&&part!=".."&&raw.back()!=u8'.'&&raw.back()!=u8' '&&
       raw.find(u8':')==std::u8string::npos&&raw.find(u8'\0')==std::u8string::npos;
  };
  if(!content_root.is_absolute()||!physical_source.is_absolute()||
     !same(content_root.root_name(),physical_source.root_name())||
     !stock_file_leaf.has_filename()||stock_file_leaf.has_parent_path()||!safe(stock_file_leaf))
    return false;
#ifdef _WIN32
  const auto anchor=content_root.root_name().native();
  if(anchor.size()!=2||anchor[1]!=L':'||
     !((anchor[0]>=L'A'&&anchor[0]<=L'Z')||(anchor[0]>=L'a'&&anchor[0]<=L'z')))
    return false;  // Reject UNC and device namespaces for this local display adapter.
#endif
  const auto ri=content_root.relative_path(), si=physical_source.relative_path();
  if (ri.empty()) return false;
  auto at=si.begin();
  for(const auto& component:ri){
    if(at==si.end()||!safe(component)||!safe(*at)||!same(component,*at))return false;
    ++at;
  }
  std::array<fs::path,4> tail;
  for(auto& part:tail) {
    if(at==si.end()||!safe(*at))return false;
    part=*at++;
  }
  if(at!=si.end())return false;
  auto xuid=f.primary_offline_owner;
  std::array<char,16> hex{};
  for(int i=15;i>=0;--i){hex[i]="0123456789ABCDEF"[xuid&15];xuid>>=4;}
  return same(tail[0],std::string(hex.begin(),hex.end()))&&
         same(tail[1],"534507D5")&&same(tail[2],"00000001")&&
         same(tail[3],"pprofilescript1.txt")&&same(stock_file_leaf,"pprofilescript1.txt");
}
}