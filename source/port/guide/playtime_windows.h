#pragma once
#include "playtime_core.h"
#include <windows.h>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>

namespace recomp::playtime {
namespace fs=std::filesystem;
class WinStore {
  struct File {
    HANDLE h;
    ~File(){if(h!=INVALID_HANDLE_VALUE) CloseHandle(h);}
    bool Plain()const{
      BY_HANDLE_FILE_INFORMATION a{};
      return h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(h,&a)&&a.nNumberOfLinks==1&&
        !(a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE));
    }
  };
  fs::path folder_;
  static std::wstring OwnerKey(std::uint64_t id) {
    constexpr wchar_t hex[]=L"0123456789abcdef";
    std::wstring s(16,L'0');
    for(std::size_t i=16;i>0;i--){s[i-1]=hex[id&15];id>>=4;}
    return s;
  }
  bool Directory(bool create)const{
    if(folder_.empty()||!folder_.is_absolute()||folder_.native().size()>900)return false;
    const auto parent=GetFileAttributesW(folder_.parent_path().c_str());
    if(parent==INVALID_FILE_ATTRIBUTES||!(parent&FILE_ATTRIBUTE_DIRECTORY)||
         (parent&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return false;
    if(create&&!CreateDirectoryW(folder_.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS) return false;
    auto attr=GetFileAttributesW(folder_.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)&&
        !(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE));
  }
 public:
  explicit WinStore(fs::path folder):folder_(std::move(folder)){}
  std::optional<Millis> Read(std::uint64_t id)const {
    if(!id||!Directory(true))return {};
    auto path=folder_/(OwnerKey(id)+L".txt");
    File f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(f.h==INVALID_HANDLE_VALUE){
      return GetLastError()==ERROR_FILE_NOT_FOUND ? std::optional<Millis>{0}:std::nullopt;
    }
    if(!f.Plain())return {};
    LARGE_INTEGER len{};
    if(!GetFileSizeEx(f.h,&len)||len.QuadPart<1||len.QuadPart>64)return {};
    std::array<char,64> b{};
    DWORD read{};
    if(!ReadFile(f.h,b.data(),DWORD(len.QuadPart),&read,nullptr)||read!=len.QuadPart)return {};
    return Decode(std::string_view(b.data(),read));
  }
  std::optional<Millis> Commit(std::uint64_t id,Millis delta) const {
    if(!id||!delta||!Directory(true))return {};
    auto base=OwnerKey(id);
    auto lock=folder_/(base+L".lock"),dest=folder_/(base+L".txt");
    File guard{CreateFileW(lock.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(!guard.Plain())return {};
    const auto prior=Read(id);
    if(!prior)return {};
    const auto sum=Add(*prior,delta);
    static std::atomic_uint64_t serial{0};
    auto tmp=folder_/(base+L"-"+std::to_wstring(GetCurrentProcessId())+L"-"+
                      std::to_wstring(GetTickCount64())+L"-"+std::to_wstring(++serial)+L".tmp");
    bool written=false;
    {
      File out{CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
          FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
      if(out.h==INVALID_HANDLE_VALUE)return {};
      const auto body=Encode(sum);DWORD n=0;
      written=out.Plain()&&WriteFile(out.h,body.data(),DWORD(body.size()),&n,nullptr)
          &&n==body.size()&&FlushFileBuffers(out.h);
    }
    if(written&&MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
      return sum;
    DeleteFileW(tmp.c_str());  // Only our uniquely created scratch file.
    return {};
  }
};

class LocalTotals {
  struct Entry { std::optional<Millis> saved; Millis pending{}; };
  WinStore store_;
  Counter counter_;
  std::map<std::uint64_t,Entry> entries_;
  std::uint64_t shown_{};
  bool active_{};
  Millis next_update_{};
  static Millis Now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count();
  }
  void FlushEntry(std::uint64_t id,Entry& e) {
    if(!e.pending)return;
    if(const auto saved=store_.Commit(id,e.pending)){e.saved=saved;e.pending=0;}
  }
 public:
  explicit LocalTotals(const fs::path& folder):store_(folder){}
  ~LocalTotals(){for(auto& [id,e]:entries_) FlushEntry(id,e);}
  void Update(Lease lease,bool active) {
    const auto now=Now();
    const auto previous=shown_;
    shown_=lease.Valid()?lease.owner:0;
    if(previous&&previous!=shown_) {
      if(auto old=entries_.find(previous);old!=entries_.end())FlushEntry(old->first,old->second);
    }
    if(shown_&&!entries_.contains(shown_)&&entries_.size()<64)
      entries_.try_emplace(shown_,Entry{store_.Read(shown_),0});
    if(const auto span=counter_.Sample(lease,now,active)){
      if(auto i=entries_.find(span->owner);i!=entries_.end())
        i->second.pending=Add(i->second.pending,span->elapsed);
    }
    if(active_!=active||now>=next_update_){
      for(auto& [id,e]:entries_) {
        if(e.pending>=save_period||(active_&&!active))FlushEntry(id,e);
      }
      next_update_=Add(now,1000);
    }
    active_=active;
  }
  std::optional<Millis> Visible()const{
    const auto i=entries_.find(shown_);
    if(i==entries_.end()||!i->second.saved)return {};
    return Add(*i->second.saved,i->second.pending);
  }
};
}
