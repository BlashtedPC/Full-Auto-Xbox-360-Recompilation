#pragma once
#include <algorithm>
#include <chrono>
#include <stop_token>
#ifdef _WIN32
#include <windows.h>
#endif
namespace rex::gpu::detail {
using Clock = std::chrono::steady_clock;
using HundredNs = std::chrono::duration<long long,std::ratio<1,10000000>>;
inline long long DueTime(Clock::duration d) {
  const auto capped=std::min(d,std::chrono::duration_cast<Clock::duration>(std::chrono::milliseconds(20)));
  return capped<=Clock::duration::zero()?0:-std::chrono::ceil<HundredNs>(capped).count();
}
class StartTimer {
 public:
  explicit StartTimer(bool enable=true) {
#ifdef _WIN32
    // 0x2 is CREATE_WAITABLE_TIMER_HIGH_RESOLUTION. Old Windows may reject it.
    if (enable) timer_=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_MODIFY_STATE|SYNCHRONIZE);
#else
    (void)enable;
#endif
  }
  StartTimer(const StartTimer&)=delete;
  StartTimer& operator=(const StartTimer&)=delete;
  ~StartTimer() {
#ifdef _WIN32
    if(timer_)CloseHandle(timer_);
#endif
  }
  bool Native() const {
#ifdef _WIN32
    return timer_!=nullptr;
#else
    return false;
#endif
  }
  template<class F>
  void Wait(Clock::time_point deadline,const std::stop_token& stop,F fallback) {
    while(!stop.stop_requested()) {
      const auto now=Clock::now();
      if(now>=deadline)return;
#ifdef _WIN32
      if (timer_) {
        LARGE_INTEGER due;
        due.QuadPart=DueTime(deadline-now);
        // The signal is due within the original 20-ms sleep chunk. Keep a
        // 5-ms watchdog margin before treating a timer failure as fallback.
        if(SetWaitableTimer(timer_,&due,0,nullptr,nullptr,FALSE) &&
           WaitForSingleObject(timer_,25)==WAIT_OBJECT_0)continue;
        CloseHandle(timer_);
        timer_=nullptr;
      }
#endif
      fallback(deadline,stop);
      return;
    }
  }
 private:
#ifdef _WIN32
  HANDLE timer_{nullptr};
#endif
};
}  // namespace rex::gpu::detail
