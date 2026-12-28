#pragma once
#include "music_handoff_coordinator.h"
#include <windows.h>
#include <optional>
#include <utility>
namespace full_auto::soundtrack {
// Both records come from the app's explicit pinned-SDK unload transaction.
// A redraw, window close, same-pointer relaunch, and "asked to stop" do not qualify.
struct UnloadReceipt {
  std::uint64_t title_lifetime{},request{},successor_mixer_epoch{};
  bool exact_sdk_unload_returned{},closed_original_streams{};
};
class PinnedMixerWorker {
 public:
  PinnedMixerWorker(PinnedMixerWorker&& other) noexcept:
    thread_(std::exchange(other.thread_,nullptr)),route_(other.route_),lifetime_(other.lifetime_),expected_(std::exchange(other.expected_,0)){}
  ~PinnedMixerWorker(){if(thread_)CloseHandle(thread_);}
  static std::optional<PinnedMixerWorker> Here(
       const music_guide::MixEvidence& exact,std::uint64_t old_title_lifetime) {
    if(!old_title_lifetime||!exact.runtime_epoch||!exact.native_music_bank||!exact.worker||
       exact.worker!=GetCurrentThreadId())return {};
    HANDLE owned{};
    if(!DuplicateHandle(GetCurrentProcess(),GetCurrentThread(),GetCurrentProcess(),&owned,
                        SYNCHRONIZE|THREAD_QUERY_LIMITED_INFORMATION,FALSE,0))return {};
    if(GetProcessIdOfThread(owned)!=GetCurrentProcessId()||GetThreadId(owned)!=exact.worker){
      CloseHandle(owned);return {};
    }
    return PinnedMixerWorker{owned,exact,old_title_lifetime};
  }
  bool ExpectUnload(std::uint64_t lifetime,std::uint64_t request) {
    if(!thread_||lifetime!=lifetime_||!request||expected_)return false;
    expected_=request;return true;
  }
  std::optional<music_guide::RetirementEvidence> Take(UnloadReceipt proof) {
    if(!thread_||!expected_||proof.request!=expected_||proof.title_lifetime!=lifetime_||
       proof.successor_mixer_epoch<=route_.runtime_epoch||
       !proof.exact_sdk_unload_returned||!proof.closed_original_streams||
       WaitForSingleObject(thread_,0)!=WAIT_OBJECT_0)return {};
    expected_=0;
    CloseHandle(std::exchange(thread_,nullptr));
    return music_guide::RetirementEvidence{route_,proof.successor_mixer_epoch,true,true,true};
  }
 private:
  PinnedMixerWorker(HANDLE h,const music_guide::MixEvidence& r,std::uint64_t life):
    thread_(h),route_(r),lifetime_(life){}
  HANDLE thread_{};
  music_guide::MixEvidence route_{};
  std::uint64_t lifetime_{},expected_{};
};
}

