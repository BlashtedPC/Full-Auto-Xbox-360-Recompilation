#pragma once
#include "wav_handle_windows.h"
#include <string>
#include <string_view>
namespace full_auto::achievement_art {
namespace fs=std::filesystem;
inline bool ExactIconName(std::string_view relative) noexcept {
  if (!relative.starts_with("icons/") || !relative.ends_with(".png") ||
      relative.size()<11 || relative.size()>20) return false;
  relative.remove_prefix(6);relative.remove_suffix(4);
  return !relative.empty()&&relative.find_first_not_of("0123456789")==relative.npos;
}
inline std::optional<std::string> ReadOwnedIcon(const fs::path& expected, std::size_t limit=2*1024*1024, bool title_only=false) {
  using namespace custom_music;
  if(!WindowsLocalRoot(expected.parent_path().parent_path())||!limit||limit>2*1024*1024||expected.parent_path().filename()!=L"icons")return {};
  const auto leaf=expected.filename().u8string();
  if(title_only ? std::string(leaf.begin(),leaf.end())!="title.png" : !ExactIconName("icons/"+std::string(leaf.begin(),leaf.end())))return {};
  UniqueFile handle(CreateFileW(expected.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  if(!handle.valid())return {};
  BY_HANDLE_FILE_INFORMATION info{};
  if(!GetFileInformationByHandle(handle.value,&info)||info.nNumberOfLinks!=1||
      (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|
                             FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE)))return {};
  LARGE_INTEGER len{};
  if(!GetFileSizeEx(handle.value,&len)||len.QuadPart<33||std::uint64_t(len.QuadPart)>limit)return {};
  std::array<wchar_t,32768> path{};
  const auto n=GetFinalPathNameByHandleW(handle.value,path.data(),DWORD(path.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
  auto native=expected;
  native.make_preferred();
  if(!n||n>=path.size()||!EqualWin({path.data(),n},L"\\\\?\\"+native.native()))return {};
  std::string bytes(static_cast<std::size_t>(len.QuadPart),'\0');
  DWORD got{};
  if(!ReadFile(handle.value,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr)||got!=bytes.size()) return {};
  const auto view=std::string_view(bytes);
  if(!view.starts_with("\x89PNG\r\n\x1a\n")||view.substr(12,4)!="IHDR")return {};
  const auto octet=[&](std::size_t i){return static_cast<std::uint8_t>(view[i]);};
  const auto word=[&](std::size_t i){return std::uint32_t(octet(i))<<24|
    std::uint32_t(octet(i+1))<<16|std::uint32_t(octet(i+2))<<8|std::uint32_t(octet(i+3));};
  const auto w=word(16),h=word(20);
  if(word(8)!=13||!w||!h||w>256||h>256||octet(24)!=8||
     (octet(25)!=2&&octet(25)!=6)||octet(26)||octet(27)||octet(28))return {};
  return bytes;
}
}


