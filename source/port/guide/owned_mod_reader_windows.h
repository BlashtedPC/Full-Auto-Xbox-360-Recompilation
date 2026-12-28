#pragma once
#include "mod_manifest_preview.h"
#include "local_png_preflight.h"
#include "wav_handle_windows.h"
namespace full_auto::mods {
namespace fs=std::filesystem;
using custom_music::UniqueFile;
class OwnedModDirectory {
 public:
  bool Open(const fs::path& owned_profile,std::string_view package_id){
    if(!descriptors_.empty()||!custom_music::WindowsLocalRoot(owned_profile)||!SafeId(package_id))return false;
    fs::path current=owned_profile.root_path();
    std::vector<UniqueFile> held;
    auto enter=[&](const fs::path& where){
      UniqueFile h(CreateFileW(where.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
           nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
      if(!h.valid()||!custom_music::PlainDirectoryHandle(h.value))return false;
      held.push_back(std::move(h));return true;
    };
    if(!enter(current))return false;
    for(const auto& q:owned_profile.relative_path()){
      if(!custom_music::SafeComponent(q.native())||held.size()>64)return false;
      current/=q;
      if(!enter(current))return false;
    }
    for(const auto& q:{fs::path(L"DLC"),fs::path(L"Mods"),fs::path(package_id)}){
      current/=q;if(!enter(current))return false;
    }
    package_id_=package_id;dir_=std::move(current);descriptors_=std::move(held);return true;
  }
  unsigned LastReason()const{return reason_;}
  unsigned LastIoCode()const{return io_code_;}
  std::optional<ManifestPreview> Manifest()const {
    const auto bytes=ReadExact(L"mod.json",kMaximumManifest);
    if(!bytes)return {};
    auto m=ReadManifest(std::string_view(reinterpret_cast<const char*>(bytes->data()),bytes->size()));
    if(!m){reason_=7;return {};}
    if(m->id!=package_id_){reason_=8;return {};}
    return m;
  }
  std::optional<std::vector<std::uint8_t>> ExactPngPreview(const ManifestPreview* expected=nullptr)const {
    const auto m=Manifest();if(!m||(expected&&*m!=*expected))return {};
    auto bytes=ReadExact(fs::path(m->file_name),4*1024*1024);
    if(!bytes||!ValidateLocalPng(*bytes))return {};
    return bytes; // If a future image decoder is used, pass these exact bytes.
  }
 private:
  std::optional<std::vector<std::uint8_t>> ReadExact(const fs::path& name,std::size_t cap)const{
    reason_=0;io_code_=0;
    if(descriptors_.empty()||name.has_parent_path()||!custom_music::SafeComponent(name.native())){reason_=1;return {};}
    const auto path=dir_/name;
    UniqueFile f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    if(!f.valid()){reason_=2;io_code_=GetLastError();return {};}
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(f.value,&info)||info.nNumberOfLinks!=1||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE))){reason_=3;io_code_=info.nNumberOfLinks;return {};}
    LARGE_INTEGER length{};
    if(!GetFileSizeEx(f.value,&length)||length.QuadPart<=0||std::uint64_t(length.QuadPart)>cap){reason_=4;return {};}
    std::array<wchar_t,32768> final_path{};
    const auto n=GetFinalPathNameByHandleW(f.value,final_path.data(),static_cast<DWORD>(final_path.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    // REX can preserve forward separators from CLI/config paths, while
    // GetFinalPathNameByHandleW returns native separators. Keep the exact
    // descriptor comparison after normalizing only separator spelling.
    auto native_expected=path;
    native_expected.make_preferred();
    const std::wstring expected=L"\\\\?\\"+native_expected.native();
    if(!n||n>=final_path.size()||!custom_music::EqualWin({final_path.data(),n},expected)){reason_=5;io_code_=n;return {};}
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length.QuadPart));
    DWORD got{};
    if(!ReadFile(f.value,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr)||got!=bytes.size()){reason_=6;io_code_=GetLastError();return {};}
    return bytes;
  }
  mutable unsigned reason_{},io_code_{};
  fs::path dir_;
  std::string package_id_;
  std::vector<UniqueFile> descriptors_;
};
}
