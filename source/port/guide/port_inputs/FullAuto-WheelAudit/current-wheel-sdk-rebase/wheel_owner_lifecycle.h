#pragma once
#include <atomic>
namespace full_auto::wheel {
// Serializes title attach/teardown with the host-side accessory pump.
// Guest/native shift callbacks never acquire this gate: they retain the
// existing generation checks and bounded atomic sample snapshots.
class WheelOwnerLifecycle {
 public:
  class Lease {
   public:
    Lease(const Lease&)=delete;
    Lease& operator=(const Lease&)=delete;
    ~Lease(){
      if(flag_){flag_->clear(std::memory_order_release);flag_->notify_one();}
    }
    explicit operator bool()const noexcept{return flag_!=nullptr;}
   private:
    friend class WheelOwnerLifecycle;
    explicit Lease(std::atomic_flag* flag)noexcept:flag_(flag){}
    std::atomic_flag* flag_;
  };
  Lease Transition() noexcept {
    while(flag_.test_and_set(std::memory_order_acquire))
      flag_.wait(true,std::memory_order_relaxed);
    return Lease(&flag_);
  }
  Lease TryPump() noexcept {
    return Lease(flag_.test_and_set(std::memory_order_acquire)?nullptr:&flag_);
  }
 private:
  std::atomic_flag flag_{};
};
}
