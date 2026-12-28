#pragma once
#include <cstdint>
#include <mutex>
#include <optional>

namespace full_auto::menu {
enum class PromptDeviceFamily : std::uint32_t { stock, keyboard, xbox, playstation, nintendo, steam, wii, gamecube, adaptive };
struct NativePromptScope {
  std::uint64_t title{}, scene{}, window{}, viewport{}, bindings{}, focus{};
  bool Valid() const { return title&&scene&&window&&viewport&&bindings&&focus; }
  bool operator==(const NativePromptScope&) const = default;
};
struct NativePromptInput {
  std::uint64_t sequence{}, selected_device{};
  NativePromptScope origin;
  PromptDeviceFamily family{PromptDeviceFamily::stock};
  bool genuine_edge{};
};
// Private host-side adapter. Owning selection and verified scene are supplied
// separately at publication and draw; do not infer provenance from arrival.
class NativePromptIntent {
 public:
  bool Arm(NativePromptScope scope,std::uint64_t device) {
    std::lock_guard lock(mu_);
    if(!scope.Valid()) { Reset();return false; }
    if(!camera_||*camera_!=scope||device_!=device) {
      selected_.reset();camera_=scope;device_=device;
    }
    return true;
  }
  bool Publish(NativePromptInput e) {
    std::lock_guard lock(mu_);
    if(!camera_||e.origin!=*camera_||!e.genuine_edge||e.sequence<=watermark_||
       !ValidFamily(e.family))return false;
    const bool key=e.family==PromptDeviceFamily::keyboard;
    if(key?e.selected_device!=0:(!device_||e.selected_device!=device_))return false;
    watermark_=e.sequence;selected_=e;
    return true;
  }
  PromptDeviceFamily AtDraw(NativePromptScope live,std::uint64_t current_device) const {
    std::lock_guard lock(mu_);
    if(!live.Valid()||!camera_||live!=*camera_||current_device!=device_||!selected_)
      return PromptDeviceFamily::stock;
    return selected_->family;
  }
  void Suspend() { std::lock_guard lock(mu_); Reset(); }
 private:
  static bool ValidFamily(PromptDeviceFamily family) {
    const auto n=static_cast<std::uint32_t>(family);
    return n>=static_cast<std::uint32_t>(PromptDeviceFamily::keyboard)&&
           n<=static_cast<std::uint32_t>(PromptDeviceFamily::adaptive);
  }
  void Reset() { camera_.reset();selected_.reset();device_=0; }
  mutable std::mutex mu_;
  std::optional<NativePromptScope> camera_;
  std::optional<NativePromptInput> selected_;
  std::uint64_t device_{}, watermark_{};
};
}

