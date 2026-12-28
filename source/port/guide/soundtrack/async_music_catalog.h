#pragma once
#include "music_catalog_adapter.h"
#include <condition_variable>
#include <mutex>
#include <thread>
namespace full_auto::music_guide {
struct CatalogStamp {
  std::uint64_t owner{},generation{},revision{};
  friend bool operator==(CatalogStamp,CatalogStamp)=default;
  explicit operator bool()const{return owner&&generation&&revision;}
};
struct CatalogResult {CatalogStamp stamp;std::optional<Catalog> data;};
class AsyncCatalog {
 public:
  AsyncCatalog():worker_([this](std::stop_token st){Work(st);}){}
  AsyncCatalog(const AsyncCatalog&)=delete;
  AsyncCatalog& operator=(const AsyncCatalog&)=delete;
  ~AsyncCatalog(){worker_.request_stop();cv_.notify_all();}
  bool Prepare(CatalogStamp next,std::filesystem::path owned_root){
    if(!next||!owned_root.is_absolute()||owned_root.empty()||
       owned_root!=owned_root.lexically_normal())return false;
    std::lock_guard lock(m_);
    if(next.generation<high_gen_||(next.generation==high_gen_&&
        (next.owner!=high_owner_||next.revision<=high_rev_||next.generation<=invalidated_gen_)))return false;
    high_gen_=next.generation;high_owner_=next.owner;high_rev_=next.revision;
    requested_=next;
    job_=Job{next,std::move(owned_root)};
    ready_.reset();
    cv_.notify_one();
    return true;
  }
  void Revoke(CatalogStamp old){
    std::lock_guard lock(m_);
    if(old!=requested_)return;
    invalidated_gen_=old.generation;
    requested_={};job_.reset();ready_.reset();
  }
  std::optional<CatalogResult> Take(CatalogStamp current){
    std::lock_guard lock(m_);
    if(!current||current!=requested_||!ready_||ready_->stamp!=current)return {};
    return std::exchange(ready_,std::nullopt);
  }
 private:
  struct Job {CatalogStamp stamp;std::filesystem::path root;};
  void Work(std::stop_token st){
    while(!st.stop_requested()){
      std::optional<Job> j;
      {
        std::unique_lock lk(m_);
        if(!cv_.wait(lk,st,[this]{return job_.has_value();}))return;
        j=std::exchange(job_,std::nullopt);
      }
      const auto s=j->stamp;
      // The resolver only receives a root from the caller's mounted,
      // authoritative profile. No UI-supplied paths or executable content.
      std::optional<Catalog> output;
      try { output=ScanOwnedCatalog(s.owner,s.generation,s.revision,j->root); }
      catch(const std::filesystem::filesystem_error&) { /* unavailable scope */ }
      {
        std::lock_guard lock(m_);
        if(!st.stop_requested()&&s==requested_) ready_=CatalogResult{s,std::move(output)};
      }
    }
  }
  std::mutex m_;
  std::condition_variable_any cv_;
  std::uint64_t high_gen_{},high_owner_{},high_rev_{},invalidated_gen_{};
  CatalogStamp requested_{};
  std::optional<Job> job_;
  std::optional<CatalogResult> ready_;
  std::jthread worker_;
};
}
