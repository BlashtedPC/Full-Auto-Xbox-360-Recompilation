#pragma once
#include "owned_mod_reader_windows.h"
#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
namespace full_auto::mods {
struct LocalCatalog {
  std::vector<ManifestPreview> entries;
  bool unavailable{},limited{};
  unsigned opened_packages{},rejected_manifests{},rows_seen{},stage{},first_reason{},io_code{};
};
inline LocalCatalog ScanOwnedMods(const fs::path& owned){
  LocalCatalog result;
  std::vector<UniqueFile> parents;
  if(!custom_music::WindowsLocalRoot(owned)){result.unavailable=true;return result;}
  auto current=owned.root_path();
  auto enter=[&](const fs::path& dir){
    UniqueFile h(CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
          nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
    if(!h.valid()||!custom_music::PlainDirectoryHandle(h.value))return false;
    parents.push_back(std::move(h));return true;
  };
  if(!enter(current)){result.unavailable=true;return result;}
  result.stage=1;
  for(const auto& c:owned.relative_path()){
    if(!custom_music::SafeComponent(c.native())||parents.size()>64){result.unavailable=true;return result;}
    current/=c;
    if(!enter(current)){result.unavailable=true;return result;}
  }
  result.stage=2;
  for(auto p:{L"DLC",L"Mods"}){
    current/=p;
    if(!enter(current)){
      const auto attrs=GetFileAttributesW(current.c_str());
      if(attrs==INVALID_FILE_ATTRIBUTES){const auto error=GetLastError();
        result.unavailable=error!=ERROR_FILE_NOT_FOUND&&error!=ERROR_PATH_NOT_FOUND;
      }else result.unavailable=true; // existing non-directory, reparse, or inaccessible
      return result;
    }
    ++result.stage;
  }
  std::error_code ec;
  fs::directory_iterator it(current,ec),end;
  unsigned effort{};
  for(;!ec&&it!=end;it.increment(ec)){
    if(++effort>256||result.entries.size()>=32){result.limited=true;break;}
    ++result.rows_seen;
    const auto id=it->path().filename().u8string();
    const std::string text(id.begin(),id.end());
    if(!SafeId(text))continue;
    OwnedModDirectory one;
    if(!one.Open(owned,text))continue;
    ++result.opened_packages;
    if(auto mod=one.Manifest())result.entries.push_back(std::move(*mod));
    else {
      ++result.rejected_manifests;
      if(!result.first_reason){result.first_reason=one.LastReason();result.io_code=one.LastIoCode();}
    }
  }
  if(ec){result={};result.unavailable=true;return result;}
  std::ranges::sort(result.entries,{},&ManifestPreview::id);
  return result;
}
struct ThumbnailResult {
  std::uint64_t request{};
  std::string id;
  std::optional<std::vector<std::uint8_t>> bytes;
};
class AsyncModCatalog {
 public:
  AsyncModCatalog():worker_([this](std::stop_token stop){Work(stop);}){}
  AsyncModCatalog(const AsyncModCatalog&)=delete;
  AsyncModCatalog& operator=(const AsyncModCatalog&)=delete;
  ~AsyncModCatalog(){worker_.request_stop();cv_.notify_all();}
  bool Request(const fs::path& anchored_root){
    if(!custom_music::WindowsLocalRoot(anchored_root))return false;
    std::lock_guard lock(m_);
    if(serial_==UINT64_MAX)return false;
    root_=anchored_root;
    pending_=std::pair{++serial_,anchored_root};
    snapshot_.reset();
    preview_job_.reset();thumbnail_.reset();
    cv_.notify_one();
    return true;
  }
  void Clear() {
    const std::lock_guard lock(m_);
    if(serial_<UINT64_MAX)++serial_;
    root_.clear();pending_.reset();snapshot_.reset();preview_job_.reset();thumbnail_.reset();
  }
  std::shared_ptr<const LocalCatalog> View(const fs::path& active)const{
    std::lock_guard lock(m_);
    return active==root_?snapshot_:nullptr;
  }
  std::optional<std::uint64_t> RequestPreview(const fs::path& active,std::string id){
    std::lock_guard lock(m_);
    if(active!=root_||!snapshot_||preview_serial_==UINT64_MAX||!SafeId(id))return {};
    const auto hit=std::ranges::find(snapshot_->entries,id,&ManifestPreview::id);
    if(hit==snapshot_->entries.end())return {};
    thumbnail_.reset();
    preview_job_=PreviewJob{serial_,++preview_serial_,active,*hit};
    cv_.notify_one();
    return preview_serial_;
  }
  std::shared_ptr<const ThumbnailResult> Preview(const fs::path& active,std::uint64_t request)const{
    std::lock_guard lock(m_);
    return request&&active==root_&&thumbnail_&&thumbnail_->request==request?thumbnail_:nullptr;
  }
 private:
  struct PreviewJob {std::uint64_t catalog_generation,request;fs::path root;ManifestPreview declared;};
  void Work(std::stop_token stop){
    while(!stop.stop_requested()){
      std::optional<std::pair<std::uint64_t,fs::path>> request;
      std::optional<PreviewJob> preview;
      {
        std::unique_lock lock(m_);
        if(!cv_.wait(lock,stop,[this]{return pending_||preview_job_;}))return;
        if(pending_)request=std::exchange(pending_,std::nullopt);
        else preview=std::exchange(preview_job_,std::nullopt);
      }
      if(request){
        LocalCatalog result;
        try{result=ScanOwnedMods(request->second);}
        catch(const fs::filesystem_error&){result={};result.unavailable=true;}
        std::lock_guard lock(m_);
        if(!stop.stop_requested()&&request->first==serial_&&request->second==root_)
          snapshot_=std::make_shared<const LocalCatalog>(std::move(result));
      }else if(preview){
        OwnedModDirectory owned;
        std::optional<std::vector<std::uint8_t>> bytes;
        try{if(owned.Open(preview->root,preview->declared.id))bytes=owned.ExactPngPreview(&preview->declared);}
        catch(const fs::filesystem_error&){bytes.reset();}
        std::lock_guard lock(m_);
        if(!stop.stop_requested()&&preview->catalog_generation==serial_&&preview->request==preview_serial_&&preview->root==root_)
          thumbnail_=std::make_shared<const ThumbnailResult>(
            ThumbnailResult{preview->request,std::move(preview->declared.id),std::move(bytes)});
      }
    }
  }
  mutable std::mutex m_;
  std::condition_variable_any cv_;
  std::uint64_t serial_{},preview_serial_{};
  fs::path root_;
  std::optional<std::pair<std::uint64_t,fs::path>> pending_;
  std::shared_ptr<const LocalCatalog> snapshot_;
  std::optional<PreviewJob> preview_job_;
  std::shared_ptr<const ThumbnailResult> thumbnail_;
  std::jthread worker_;
};
}
