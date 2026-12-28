#pragma once
#include <windows.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace full_auto::custom_music {
namespace fs=std::filesystem;
struct UniqueFile {
  HANDLE value=INVALID_HANDLE_VALUE;
  explicit UniqueFile(HANDLE h=INVALID_HANDLE_VALUE):value(h){}
  ~UniqueFile(){if(valid())CloseHandle(value);}
  UniqueFile(const UniqueFile&)=delete;
  UniqueFile& operator=(const UniqueFile&)=delete;
  UniqueFile(UniqueFile&& from)noexcept:value(from.value){from.value=INVALID_HANDLE_VALUE;}
  bool valid()const{return value!=INVALID_HANDLE_VALUE;}
};
inline bool WindowsLocalRoot(const fs::path& p) {
  if(!p.is_absolute()||p.lexically_normal()!=p)return false;
  auto name=p.root_name().native();
  return name.size()==2&&name[1]==L':'&&((name[0]>=L'A'&&name[0]<=L'Z')||(name[0]>=L'a'&&name[0]<=L'z'))&&
         GetDriveTypeW(p.root_path().c_str())==DRIVE_FIXED;
}
inline bool SafeComponent(std::wstring_view s) {
  if(s.empty()||s==L"."||s==L".."||s.back()==L'.'||s.back()==L' '||s.size()>255)return false;
  for(auto ch:s)if(ch<32||std::wstring_view(L"<>:\"/\\|?*").find(ch)!=std::wstring_view::npos)return false;
  return true;
}
inline bool EqualWin(std::wstring_view a,std::wstring_view b){
  return a.size()<=32767&&b.size()<=32767&&
      CompareStringOrdinal(a.data(),static_cast<int>(a.size()),b.data(),static_cast<int>(b.size()),TRUE)==CSTR_EQUAL;
}
inline bool PlainDirectoryHandle(HANDLE h){
  BY_HANDLE_FILE_INFORMATION info{};
  return GetFileInformationByHandle(h,&info) &&
    (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) &&
    !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE));
}
inline std::optional<std::vector<std::uint8_t>> ReadMusicWav(const fs::path& profile,const fs::path& relative){
  constexpr std::uint64_t max_wav=128ull*1024*1024;
  if(!WindowsLocalRoot(profile)||relative.empty()||relative.has_root_path()||relative!=relative.lexically_normal())return {};
  std::vector<fs::path> route;
  for(const auto& q:relative){if(!SafeComponent(q.native()))return {};route.push_back(q);}
  // Only Music/<file.wav> or Music/Playlists/<name>/<file.wav>; no nested
  // traversal, links, alternate streams, UNC or path reopen by the decoder.
  if((route.size()!=2&&route.size()!=4)||!EqualWin(route[0].native(),L"Music")||
     (route.size()==4&&!EqualWin(route[1].native(),L"Playlists"))||
     !EqualWin(route.back().extension().native(),L".wav"))return {};
  fs::path current=profile.root_path();
  std::vector<UniqueFile> held;
  auto acquire_dir=[&](const fs::path& p){
    UniqueFile h(CreateFileW(p.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
    if(!h.valid()||!PlainDirectoryHandle(h.value))return false;
    held.push_back(std::move(h));return true;
  };
  if(!acquire_dir(current))return {};
  unsigned depth{};
  for(const auto& parent:profile.relative_path()){
    if(!SafeComponent(parent.native())||++depth>64)return {};
    current/=parent;
    if(!acquire_dir(current))return {};
  }
  for(std::size_t i=0;i+1<route.size();++i){
    current/=route[i];
    if(!acquire_dir(current))return {};
  }
  current/=route.back();
  UniqueFile f(CreateFileW(current.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
      OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  if(!f.valid())return {};
  BY_HANDLE_FILE_INFORMATION info{};
  if(!GetFileInformationByHandle(f.value,&info)||
     (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE))||
     info.nNumberOfLinks!=1)return {};
  LARGE_INTEGER size{};
  if(!GetFileSizeEx(f.value,&size)||size.QuadPart<44||std::uint64_t(size.QuadPart)>max_wav)return {};
  std::array<wchar_t,32768> final{};
  const auto n=GetFinalPathNameByHandleW(f.value,final.data(),static_cast<DWORD>(final.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
  auto native_expected=current;native_expected.make_preferred();
  const auto expected=std::wstring(L"\\\\?\\")+native_expected.native();
  if(!n||n>=final.size()||!EqualWin(std::wstring_view(final.data(),n),expected))return {};
  std::vector<std::uint8_t> bytes;
  try{bytes.resize(static_cast<std::size_t>(size.QuadPart));}catch(...){return {};}
  DWORD got{};
  if(!ReadFile(f.value,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr)||got!=bytes.size())return {};
  if(std::string_view(reinterpret_cast<const char*>(bytes.data()),4)!="RIFF"||
     std::string_view(reinterpret_cast<const char*>(bytes.data()+8),4)!="WAVE")return {};
  const auto payload=std::uint64_t(bytes[4])|(std::uint64_t(bytes[5])<<8)|
       (std::uint64_t(bytes[6])<<16)|(std::uint64_t(bytes[7])<<24);
  if(payload<36||payload+8>bytes.size())return {};
  return bytes;
}
}
