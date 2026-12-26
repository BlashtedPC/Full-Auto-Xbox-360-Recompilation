#pragma once
#include <cstdint>
#include <optional>

namespace recomp::guide {
struct AchievementTarget {
  std::uint32_t title{}, achievement{};
  std::uint64_t account{}, session{};
  friend bool operator==(const AchievementTarget&,const AchievementTarget&)=default;
};
struct UnlockToast {
  AchievementTarget target;
  std::uint64_t instance{}, until_ms{};
  friend bool operator==(const UnlockToast&,const UnlockToast&)=default;
};
class AchievementToastAction {
  std::optional<UnlockToast> shown_,armed_;
  bool pointer_owned_{};
  std::uint64_t used_{};
  bool Usable(std::uint64_t now,const AchievementTarget& owner) const {
    return shown_&&now<shown_->until_ms&&shown_->instance!=used_&&
      owner.title==shown_->target.title&&owner.account==shown_->target.account&&
      owner.session==shown_->target.session;
  }
  std::optional<AchievementTarget> Activate(){
    used_=shown_->instance;
    armed_.reset();
    return shown_->target;
  }
 public:
  void Present(std::optional<UnlockToast> toast) {
    if(toast&&(!toast->target.title||!toast->target.account||!toast->target.session||
               !toast->instance||!toast->until_ms))toast.reset();
    if(shown_!=toast)armed_.reset();
    shown_=toast;
  }
  std::optional<AchievementTarget> Guide(std::uint64_t now,const AchievementTarget& owner,bool blocked) {
    if(blocked||!Usable(now,owner))return {};
    return Activate();
  }
  bool PointerDown(std::uint64_t now,const AchievementTarget& owner,bool hit,bool blocked) {
    if(pointer_owned_)return true;
    if(!hit||blocked||!Usable(now,owner))return false;
    armed_=shown_;
    return pointer_owned_=true;
  }
  void CancelPointer(){armed_.reset();}
  struct UpResult {bool consumed{};std::optional<AchievementTarget> open;};
  UpResult PointerUp(std::uint64_t now,const AchievementTarget& owner,bool hit,bool blocked) {
    if(!pointer_owned_)return {};
    pointer_owned_=false;
    const auto down=armed_;
    armed_.reset();
    if(!hit||blocked||!down||down!=shown_||!Usable(now,owner))return {true,{}};
    return {true,Activate()};
  }
};
}