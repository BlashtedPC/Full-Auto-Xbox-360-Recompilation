#pragma once
#include "accessory_pair_config.h"
#include <windows.h>
#include <atomic>
#include <filesystem>

namespace full_auto::wheel {
// Call with the game's existing local-only settings directory, never cloud saves.
class LocalAccessoryPairFile {
 public:
  explicit LocalAccessoryPairFile(std::filesystem::path directory)
    : file_(std::move(directory)/L"wheel-accessories-v1.cfg") {}
  std::optional<SavedAccessoryPairs> Load() const {
    HANDLE h=CreateFileW(file_.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE) {
      if(GetLastError()==ERROR_FILE_NOT_FOUND)return SavedAccessoryPairs{};
      return {};
    }
    BY_HANDLE_FILE_INFORMATION info{};
    std::array<char,513> data{};
    DWORD size{};
    const bool ok=GetFileType(h)==FILE_TYPE_DISK && GetFileInformationByHandle(h,&info) &&
      !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
      info.nNumberOfLinks==1 && !info.nFileSizeHigh && info.nFileSizeLow<=512 &&
      ReadFile(h,data.data(),static_cast<DWORD>(data.size()),&size,nullptr) &&
      size==info.nFileSizeLow;
    CloseHandle(h);
    if(!ok)return {};
    return DecodeAccessoryPairs(std::string_view(data.data(),size));
  }
  bool Save(const SavedAccessoryPairs& config) const {
    const auto bytes=EncodeAccessoryPairs(config);
    if(!bytes||bytes->size()>512)return false;
    static std::atomic_uint64_t sequence{};
    std::filesystem::path staging;
    HANDLE h=INVALID_HANDLE_VALUE;
    for(unsigned i=0;i<8;++i) {
      staging=file_;
      staging+=L".tmp."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(++sequence);
      h=CreateFileW(staging.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
      if(h!=INVALID_HANDLE_VALUE)break;
      if(GetLastError()!=ERROR_FILE_EXISTS)return false;
    }
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD written{};
    const auto size=static_cast<DWORD>(bytes->size());
    const bool write_ok=WriteFile(h,bytes->data(),size,&written,nullptr)&&written==size&&FlushFileBuffers(h);
    const bool close_ok=CloseHandle(h)!=0;
    if(write_ok && close_ok && MoveFileExW(staging.c_str(),file_.c_str(),
        MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(staging.c_str());
    return false;
  }
 private:
  std::filesystem::path file_;
};
}
