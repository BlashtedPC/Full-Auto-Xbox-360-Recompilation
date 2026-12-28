#pragma once
#include "wii_ir_prefs_codec.h"
#include "wav_handle_windows.h"
#include <atomic>
#include <dpapi.h>

namespace full_auto::wii {
class ProtectedWiiIrFile {
 public:
  bool Open(const std::filesystem::path& root) {
    using namespace full_auto::custom_music;
    if(!held_.empty()||!WindowsLocalRoot(root))return false;
    auto full=root.root_path();
    std::vector<UniqueFile> directories;
    auto hold=[&] {
      UniqueFile d(CreateFileW(full.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
          nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
      if(!d.valid()||!PlainDirectoryHandle(d.value))return false;
      directories.push_back(std::move(d));return true;
    };
    if(!hold())return false;
    for(const auto& segment:root.relative_path()){
      if(directories.size()>40||!SafeComponent(segment.native()))return false;
      full/=segment;if(!hold())return false;
    }
    if(directories.size()<2)return false;
    root_=std::move(full);held_=std::move(directories);return true;
  }
  bool Save(const IrCalibration& calibration,SensorRoute selection,std::uint64_t profile,const StableIrIdentity& expected)const {
    if(held_.empty())return false;
    auto text=EncodeProtectedIrCalibration(calibration,selection,profile,expected);
    if(!text)return false;
    NotOnDisk plain_guard{text->data(),text->size()};
    DATA_BLOB input{static_cast<DWORD>(text->size()),reinterpret_cast<BYTE*>(text->data())};
    DATA_BLOB sealed{};
    if(!CryptProtectData(&input,L"Full Auto Wii IR calibration",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed))return false;
    LocalBlob encrypted{sealed};
    const auto dest=Path(profile);
    if(GetFileAttributesW(dest.c_str())!=INVALID_FILE_ATTRIBUTES){
      if(!OpenExact(dest).valid())return false;
    }else if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
    static std::atomic_uint64_t sequence;
    const auto count=++sequence;
    if(!count||!sealed.cbData||sealed.cbData>2048)return false;
    const auto tmp=root_/("wii-ir-stage-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(count)+".tmp");
    bool written=false;
    {
      full_auto::custom_music::UniqueFile f(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
          FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
      if(!f.valid())return false;
      DWORD n{};
      written=WriteFile(f.value,sealed.pbData,sealed.cbData,&n,nullptr)&&n==sealed.cbData&&FlushFileBuffers(f.value);
    }
    if(written&&MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    (void)DeleteFileW(tmp.c_str());
    return false;
  }
  std::optional<IrCalibration> Read(SensorRoute selection,std::uint64_t profile,const StableIrIdentity& expected)const {
    if(held_.empty()||!profile||!expected.Valid())return {};
    auto f=OpenExact(Path(profile));
    LARGE_INTEGER actual{};
    std::array<BYTE,2048> data{};
    DWORD n{};
    if(!f.valid()||!GetFileSizeEx(f.value,&actual)||actual.QuadPart<1||actual.QuadPart>static_cast<LONGLONG>(data.size())||
       !ReadFile(f.value,data.data(),static_cast<DWORD>(actual.QuadPart),&n,nullptr)||static_cast<LONGLONG>(n)!=actual.QuadPart)return {};
    DATA_BLOB input{n,data.data()};
    DATA_BLOB plain{};
    if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,
                           CRYPTPROTECT_UI_FORBIDDEN,&plain))return {};
    LocalBlob decoded{plain};
    if(!plain.pbData||!plain.cbData||plain.cbData>416)return {};
    return DecodeProtectedIrCalibration({reinterpret_cast<const char*>(plain.pbData),plain.cbData},selection,profile,expected);
  }
 private:
  struct NotOnDisk { void* data;std::size_t size;~NotOnDisk(){if(data)SecureZeroMemory(data,size);} };
  struct LocalBlob {
    DATA_BLOB blob;
    ~LocalBlob(){if(blob.pbData){SecureZeroMemory(blob.pbData,blob.cbData);LocalFree(blob.pbData);}}
  };
  std::filesystem::path Path(std::uint64_t profile)const{return root_/("wii-ir-"+std::to_string(profile)+".cal");}
  static full_auto::custom_music::UniqueFile OpenExact(const std::filesystem::path& p) {
    using namespace full_auto::custom_music;
    UniqueFile f(CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if(!f.valid()||!GetFileInformationByHandle(f.value,&info)||info.nNumberOfLinks!=1||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|
                               FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE)))return UniqueFile();
    std::array<wchar_t,32768> actual{};
    const auto n=GetFinalPathNameByHandleW(f.value,actual.data(),static_cast<DWORD>(actual.size()),
       FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    auto wanted=p;const std::wstring name=std::wstring(L"\\\\?\\")+wanted.make_preferred().native();
    if(!n||n>=actual.size()||!EqualWin({actual.data(),n},name))return UniqueFile();
    return f;
  }
  std::filesystem::path root_;
  std::vector<full_auto::custom_music::UniqueFile> held_;
};
}
