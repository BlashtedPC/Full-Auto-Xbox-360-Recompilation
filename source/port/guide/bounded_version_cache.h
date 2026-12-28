#pragma once
#include "full_auto_version_gate.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
namespace full_auto::version_gate {
class NoticeQueue {
 public:
  void Put(Decision decision) noexcept {
    const auto next=Priority(decision);
    unsigned old=code_.load(std::memory_order_relaxed);
    while(old<next&&!code_.compare_exchange_weak(old,next,std::memory_order_release,
                                                   std::memory_order_relaxed)){}
  }
  Decision Take() noexcept {
    switch(code_.exchange(0,std::memory_order_acq_rel)){
      case 2:return Decision::Update;
      case 1:return Decision::Unavailable;
      default:return Decision::Allow;
    }
  }
 private:
  static unsigned Priority(Decision value) {
    return value==Decision::Update?2:value==Decision::Unavailable?1:0;
  }
  std::atomic_uint code_{};
};
// A startup fetch may complete while studio logos are still onscreen.
// Hold its one automatic banner for the native Home screen. An explicit
// matchmaking failure remains immediate even when the player is in a submenu.
class VersionNotices {
 public:
  void Background(Decision decision) noexcept {
    const std::lock_guard lock(notice_mutex_);
    if(decision==Decision::Update&&!background_sent_){background_sent_=true;background_.Put(decision);}
  }
  void Interactive(Decision decision) noexcept {
    const std::lock_guard lock(notice_mutex_);
    if(decision==Decision::Update) {
      background_sent_=true;
      (void)background_.Take();
    }
    interactive_.Put(decision);
  }
  Decision Take(bool home_ready) noexcept {
    const std::lock_guard lock(notice_mutex_);
    const auto explicit_notice=interactive_.Take();
    if(explicit_notice!=Decision::Allow)return explicit_notice;
    return home_ready?background_.Take():Decision::Allow;
  }
 private:
  NoticeQueue background_,interactive_;
  std::mutex notice_mutex_;
  bool background_sent_{};
};
class DecisionCache {
 public:
  using Clock=std::chrono::steady_clock;
  using Duration=Clock::duration;
  using Receiver=Decision(*)();
  using Observer=void(*)(Decision);
  explicit DecisionCache(Receiver fetch,Observer observe=nullptr):
      fetch_(fetch),observe_(observe),worker_([this](std::stop_token stop){Work(stop);}){}
  ~DecisionCache(){worker_.request_stop();cv_.notify_all();}
  // Both cold and warm callers have a deadline; callers never fetch inline.
  Decision Query(Duration wait) {
    std::unique_lock lock(m_);
    if(Clock::now()<expires_)return current_;
    if(!fetch_)return Decision::Unavailable;
    if(!loading_){
      loading_=queued_=true;
      cv_.notify_all();
    }
    if(wait<=Duration::zero()||!cv_.wait_for(lock,wait,[this]{return !loading_;}))
      return Decision::Unavailable;
    return Clock::now()<expires_?current_:Decision::Unavailable;
  }
 private:
  void Work(std::stop_token stop) {
    for(;;) {
      {
        std::unique_lock lock(m_);
        if(!cv_.wait(lock,stop,[this]{return queued_;})||stop.stop_requested())return;
        queued_=false;
      }
      Decision fetched=Decision::Unavailable;
      try{fetched=fetch_();}catch(...){}
      {
        std::lock_guard lock(m_);
        current_=fetched;
        loading_=false;
        expires_=Clock::now()+(fetched==Decision::Unavailable?
          std::chrono::seconds(15):std::chrono::minutes(3));
      }
      cv_.notify_all();
      if(observe_&&!stop.stop_requested())try{observe_(fetched);}catch(...){}
    }
  }
  const Receiver fetch_{};
  const Observer observe_{};
  std::mutex m_;
  std::condition_variable_any cv_;
  Clock::time_point expires_{};
  Decision current_=Decision::Unavailable;
  bool loading_{},queued_{};
  std::jthread worker_;

};
}

