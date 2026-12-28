#pragma once
#include "sdl/raw_accessory_wire.h"
#include <optional>
#include "../../FullAuto-InputOwnerBridge/wire-runtime/driver-origin-v2/exact_loaded_input_modules.h"

namespace full_auto::wheel {
// App-side resolver for the already-loaded SDK only. All selection/sample
// calls run on the application input owner; the game/driver callback consumes
// copies only. No SDL pointer is stored by the app.
class WindowsAccessoryLaneClient {
 public:
  using Ticket=WheelAccessoryTicketV1;
  using Reading=RawAccessoryReadingV1;
  using Selection=RawAccessorySelectionV1;
  WindowsAccessoryLaneClient()=default;
  WindowsAccessoryLaneClient(const WindowsAccessoryLaneClient&)=delete;
  WindowsAccessoryLaneClient& operator=(const WindowsAccessoryLaneClient&)=delete;
  ~WindowsAccessoryLaneClient(){Detach();}
  bool Attach() noexcept {
    if(module_)return true;
    HMODULE sdk{};
    if(!GetModuleHandleExW(0,L"rexhid-sdl3.dll",&sdk))return false;
    using full_auto::input_owner::wire::ExactLoadedInputModules;
    if(!ExactLoadedInputModules::DiscoverDriver(sdk)){FreeLibrary(sdk);return false;}
    const auto select=ExactProc<Select>(sdk,"FullAuto_SelectRawAccessoryTicketV1");
    const auto sample=ExactProc<Sample>(sdk,"FullAuto_SampleRawAccessoryTicketV1");
    const auto release=ExactProc<Release>(sdk,"FullAuto_ReleaseRawAccessoryLaneV1");
    if(!select||!sample||!release){FreeLibrary(sdk);return false;}
    module_=sdk;select_=select;sample_=sample;release_=release;return true;
  }
  bool Available() const noexcept{return module_!=nullptr;}
  bool BindLane(Ticket wheel,unsigned lane,const Selection& s) noexcept {
    if(!module_||lane>=epochs_.size()||epochs_[lane]||wheel.bytes!=sizeof(wheel)||
       wheel.version!=kAccessoryAbi||!wheel.wheel_pad||!wheel.wheel_connection||!wheel.wheel_instance||
       wheel.reserved||s.bytes!=sizeof(s)||s.version!=kAccessoryAbi||!s.epoch||
       s.channel!=lane||s.wheel_pad!=wheel.wheel_pad||s.wheel_connection!=wheel.wheel_connection||
       s.wheel_instance!=wheel.wheel_instance||!s.accessory_instance||
       s.accessory_instance==instances_[lane^1])return false;
    if(wheel_&&(wheel_->wheel_pad!=wheel.wheel_pad||wheel_->wheel_connection!=wheel.wheel_connection||
       wheel_->wheel_instance!=wheel.wheel_instance))return false;
    if(!select_(&wheel,&s))return false;
    wheel_=wheel;epochs_[lane]=s.epoch;instances_[lane]=s.accessory_instance;
    return true;
  }
  void ReleaseLane(unsigned lane) noexcept {
    if(lane>=epochs_.size()||!epochs_[lane])return;
    if(wheel_&&release_)(void)release_(&*wheel_,lane,epochs_[lane]);
    epochs_[lane]=0;instances_[lane]=0;
    if(!epochs_[0]&&!epochs_[1])wheel_.reset();
  }
  std::optional<Reading> Read(unsigned lane) noexcept {
    if(!sample_||!wheel_||lane>=epochs_.size()||!epochs_[lane])return {};
    Reading reading{sizeof(Reading),kAccessoryAbi};
    if(!sample_(&*wheel_,lane,epochs_[lane],&reading)||reading.bytes!=sizeof(Reading)||
       reading.version!=kAccessoryAbi||reading.epoch!=epochs_[lane]||
       reading.instance!=instances_[lane]||!reading.captured||!reading.sequence||
       reading.axes_count>reading.axes.size()||reading.button_count>64)return {};
    return reading;
  }
  void Disarm() noexcept {
    ReleaseLane(0);ReleaseLane(1);
  }
  void Detach() noexcept {
    Disarm();
    if(module_)FreeLibrary(module_);
    module_=nullptr;select_=nullptr;sample_=nullptr;release_=nullptr;
  }
 private:
  using Select=bool(*)(const Ticket*,const Selection*)noexcept;
  using Sample=bool(*)(const Ticket*,unsigned,std::uint64_t,Reading*)noexcept;
  using Release=bool(*)(const Ticket*,unsigned,std::uint64_t)noexcept;
  template<class Fn> static Fn ExactProc(HMODULE module,const char* name) noexcept {
    const auto f=GetProcAddress(module,name);
    MEMORY_BASIC_INFORMATION m{};
    if(!f||VirtualQuery(reinterpret_cast<const void*>(f),&m,sizeof(m))!=sizeof(m)||
       m.AllocationBase!=module||m.Type!=MEM_IMAGE||m.State!=MEM_COMMIT||
       (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
       !(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return nullptr;
    return reinterpret_cast<Fn>(f);
  }
  HMODULE module_{};Select select_{};Sample sample_{};Release release_{};
  std::optional<Ticket> wheel_;
  std::array<std::uint64_t,2> epochs_{};
  std::array<std::uint32_t,2> instances_{};
};
}
