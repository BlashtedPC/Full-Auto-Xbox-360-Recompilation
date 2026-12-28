#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
namespace full_auto::streamer::discord_static::provenance {
class Handle {
 public:
  Handle(HANDLE h=INVALID_HANDLE_VALUE) noexcept:handle_(h){}
  ~Handle(){if(*this)CloseHandle(handle_);}
  Handle(const Handle&)=delete;
  Handle& operator=(const Handle&)=delete;
  explicit operator bool()const noexcept{return handle_!=INVALID_HANDLE_VALUE;}
  HANDLE get()const noexcept{return handle_;}
 private: HANDLE handle_;
};
inline std::filesystem::path Canonical(HANDLE f) {
  std::array<wchar_t,32768> name{};
  const auto len=GetFinalPathNameByHandleW(f,name.data(),static_cast<DWORD>(name.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
  if(!len||len>=name.size())return {};
  return std::filesystem::path(std::wstring_view(name.data(),len));
}
inline bool IsExpectedFile(HANDLE f,BY_HANDLE_FILE_INFORMATION& info) noexcept {
  return GetFileType(f)==FILE_TYPE_DISK && GetFileInformationByHandle(f,&info) &&
      !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
inline bool IsExpectedDirectory(HANDLE f) noexcept {
  BY_HANDLE_FILE_INFORMATION info{};
  return GetFileType(f)==FILE_TYPE_DISK && GetFileInformationByHandle(f,&info) &&
      (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool MatchesSha256(HANDLE f,std::uint64_t exact_size,std::string_view expected) {
  if(expected.size()!=64)return false;
  LARGE_INTEGER size{};
  if(!GetFileSizeEx(f,&size)||size.QuadPart<0||static_cast<std::uint64_t>(size.QuadPart)!=exact_size)return false;
  struct Provider {
    BCRYPT_ALG_HANDLE h{};
    ~Provider(){if(h)BCryptCloseAlgorithmProvider(h,0);}
  } alg;
  if(BCryptOpenAlgorithmProvider(&alg.h,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
  ULONG len=0,got=0;
  if(BCryptGetProperty(alg.h,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&len),sizeof(len),&got,0)<0||
       got!=sizeof(len)||!len||len>1024*1024)return false;
  std::vector<UCHAR> object(len);
  struct Hash {
    BCRYPT_HASH_HANDLE h{};
    ~Hash(){if(h)BCryptDestroyHash(h);}
  } hash;
  if(BCryptCreateHash(alg.h,&hash.h,object.data(),len,nullptr,0,0)<0)return false;
  std::array<UCHAR,65536> buffer{};
  std::uint64_t total=0;
  while(total<exact_size){
    const auto remaining=exact_size-total;
    const auto want=static_cast<DWORD>(remaining<buffer.size()?remaining:buffer.size());
    DWORD read=0;
    if(!ReadFile(f,buffer.data(),want,&read,nullptr)||!read||read>want||
       BCryptHashData(hash.h,buffer.data(),read,0)<0)return false;
    total+=read;
  }
  std::array<UCHAR,32> result{};
  if(BCryptFinishHash(hash.h,result.data(),static_cast<ULONG>(result.size()),0)<0)return false;
  static constexpr std::string_view digits="0123456789abcdef";
  for(std::size_t i=0;i<result.size();++i)
    if(digits[result[i]>>4]!=expected[2*i]||digits[result[i]&15]!=expected[2*i+1])return false;
  return true;
}
class FilePin {
 public:
  FilePin(std::filesystem::path dir,const wchar_t* leaf,std::uint64_t bytes,std::string_view sha):
    file_(CreateFileW((dir/leaf).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)){
    if(!file_||!IsExpectedFile(file_.get(),info_))return;
    const auto canonical=Canonical(file_.get());
    if(canonical.empty()||canonical.parent_path()!=dir||canonical.filename()!=leaf||
        !MatchesSha256(file_.get(),bytes,sha))return;
    path_=canonical;
  }
  explicit operator bool()const noexcept{return !path_.empty();}
  const std::filesystem::path& path()const noexcept{return path_;}
  bool Owns(HMODULE module) const {
    if(!module||!*this)return false;
    std::array<wchar_t,32768> name{};
    const auto len=GetModuleFileNameW(module,name.data(),static_cast<DWORD>(name.size()));
    if(!len||len>=name.size())return false;
    Handle actual(CreateFileW(name.data(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if(!actual||!IsExpectedFile(actual.get(),info)||Canonical(actual.get())!=path_)return false;
    return info_.dwVolumeSerialNumber==info.dwVolumeSerialNumber &&
        info_.nFileIndexHigh==info.nFileIndexHigh && info_.nFileIndexLow==info.nFileIndexLow;
  }
 private:
  Handle file_;
  BY_HANDLE_FILE_INFORMATION info_{};
  std::filesystem::path path_;
};
}
