#pragma once
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
namespace full_auto::progression_qa {
inline constexpr std::uint32_t kFullAutoTitle=0x534507D5;
inline constexpr std::uint32_t kNativeOpenAsyncSite=0x8212C470;
inline constexpr std::uint32_t kNativeOpenSyncSite=0x8212C4A4;
struct OwnedOpenScope {
  std::uint64_t runtime{},owner{},identity_epoch{};
  explicit operator bool()const{return runtime&&owner&&identity_epoch;}
  friend bool operator==(const OwnedOpenScope&,const OwnedOpenScope&)=default;
};
struct NativeOpenStart {
  OwnedOpenScope scope;
  std::uint32_t title{},site{},flags{},type{},result_ptr{};
  std::uint64_t lane{},when{};
  std::string_view exact_name;
  bool original_local_lookup{};
};
struct NativeOpenReturn {
  OwnedOpenScope scope;
  std::uint64_t lane{},now{};
  std::uint32_t status{},overlapped{};
};
class NativeSaveOpenFence {
 public:
  struct Ticket {
    OwnedOpenScope scope;
    std::uint64_t mount_generation{},checked_at{};
  };
  bool Begin(const NativeOpenStart& native) {
    if(!native.scope||!native.lane||!native.when||
       !native.original_local_lookup||native.title!=kFullAutoTitle||
       native.type!=1||native.flags!=3||native.exact_name!="pprofilescript1.txt")return false;
    if(native.site!=kNativeOpenSyncSite&&native.site!=kNativeOpenAsyncSite)return false;
    if(bool(native.result_ptr)!=(native.site==kNativeOpenAsyncSite))return false;
    if(pending_&&pending_->scope==native.scope&&native.when>=pending_->started&&
       native.when-pending_->started>2500)pending_.reset();
    if(runnable_&&runnable_->scope==native.scope&&native.when>=runnable_->checked_at&&
       native.when-runnable_->checked_at>1800)runnable_.reset();
    if(pending_||runnable_)return false;
    pending_=Pending{native.scope,native.lane,native.when,native.result_ptr,false};
    return true;
  }
  bool OriginalReturned(NativeOpenReturn r) {
    if(!pending_||pending_->wait_for_completion||!Match(r,750))return false;
    if(!pending_->overlapped) {
      if(r.status){pending_.reset();return false;}
      return Commit(r);
    }
    if(r.status!=997){pending_.reset();return false;} // IO_PENDING is not success.
    pending_->wait_for_completion=true;
    return true;
  }
  bool OriginalAsyncCompleted(NativeOpenReturn r,bool actual_completion_observed) {
    if(!actual_completion_observed||!pending_||!pending_->overlapped||
       !pending_->wait_for_completion||!Match(r,2500))return false;
    if(r.status){pending_.reset();return false;}
    return Commit(r);
  }
  std::optional<Ticket> TakeForRead(OwnedOpenScope scope,std::uint64_t now) {
    if(!runnable_||runnable_->scope!=scope)return {};
    auto received=std::exchange(runnable_,std::nullopt);
    if(now<received->checked_at||now-received->checked_at>1800)return {};
    return received;
  }
  void Retire(OwnedOpenScope same) {
    if(pending_&&pending_->scope==same)pending_.reset();
    if(runnable_&&runnable_->scope==same)runnable_.reset();
  }
 private:
  struct Pending {OwnedOpenScope scope;std::uint64_t lane,started;std::uint32_t overlapped;bool wait_for_completion;};
  bool Match(NativeOpenReturn r,std::uint64_t budget)const {
    return r.scope==pending_->scope&&r.lane==pending_->lane&&r.overlapped==pending_->overlapped&&
           r.now>=pending_->started&&r.now-pending_->started<=budget;
  }
  bool Commit(NativeOpenReturn r) {
    if(serial_==std::numeric_limits<std::uint64_t>::max()){pending_.reset();return false;}
    runnable_=Ticket{r.scope,++serial_,r.now};pending_.reset();return true;
  }
  std::optional<Pending> pending_;
  std::optional<Ticket> runnable_;
  std::uint64_t serial_{};
};
}
