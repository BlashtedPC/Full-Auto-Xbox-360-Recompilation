#pragma once
#include "sdl_wii_ir_mailbox.h"
#include "wii_ir_endpoint.h"
#include <SDL3/SDL_gamepad.h>

namespace full_auto::wii {
struct SdlWiiIrSelection {
  SensorRoute route;
  SDL_JoystickID instance{};
  std::uint16_t vendor{},product{};
  bool attested_bare_or_nunchuk{};
};
// Keep one SDL reference for the property lifetime; never take over HID
// transport. Selection is from the current private SDK ticket and is
// revalidated each app frame. Close is synchronized with the callback lock.
class SdlWiiIrLease {
 public:
  SdlWiiIrLease()=default;
  SdlWiiIrLease(const SdlWiiIrLease&)=delete;
  SdlWiiIrLease& operator=(const SdlWiiIrLease&)=delete;
  ~SdlWiiIrLease(){Close();}
  bool Open(const SdlWiiIrSelection& exact,bool user_opt_in,bool menu,std::uint64_t now) {
    if(SDL_IsJoystickVirtual(exact.instance))return false;
    return OpenConfirmed(exact,user_opt_in,menu,now);
  }
#if defined(FA_PRIVATE_WII_IR_TEST_FIXTURE)
  bool OpenVirtualForFixture(const SdlWiiIrSelection& exact,bool user_opt_in,bool menu,std::uint64_t now){
    return SDL_IsJoystickVirtual(exact.instance)&&OpenConfirmed(exact,user_opt_in,menu,now);
  }
#endif
  void Tick(const SdlWiiIrSelection* live,bool focus,bool menu,std::uint64_t now){
    if(!gamepad_)return;
    if(!SDL_GamepadConnected(gamepad_)||!live||live->route!=active_.route||
       live->instance!=active_.instance||!live->attested_bare_or_nunchuk||live->vendor!=active_.vendor||
       live->product!=active_.product){Close();return;}
    if(!focus||!menu||!now){if(!retiring_){retiring_=true;deadline_=now;endpoint_.Retire(active_.route);}}
    if(endpoint_.NeedsDetach()||(retiring_&&(!now||now<deadline_||now-deadline_>750)))Close();
  }
  std::optional<MotionIrReport> Take(SensorRoute exact) {
    if(!gamepad_||retiring_||exact!=active_.route||!endpoint_.Active(exact))return {};
    return mail_.Take();
  }
  void Close() noexcept {
    if(!gamepad_)return;
    const auto p=properties_;
    properties_=0;
    if(p&&SDL_LockProperties(p)){
      if(SDL_GetPointerProperty(p,FULL_AUTO_WII_IR_TRANSPORT_PROPERTY,nullptr)==endpoint_.Transport())
        SDL_ClearProperty(p,FULL_AUTO_WII_IR_TRANSPORT_PROPERTY);
      if(SDL_GetPointerProperty(p,FULL_AUTO_WII_IR_REPORT_PROPERTY,nullptr)==endpoint_.ReportOwner())
        SDL_ClearProperty(p,FULL_AUTO_WII_IR_REPORT_PROPERTY);
      SDL_UnlockProperties(p);
    }
    mail_.Detach();
    endpoint_.Detached(active_.route);
    SDL_CloseGamepad(gamepad_);
    gamepad_=nullptr;active_={};retiring_=false;deadline_=0;
  }
  bool Opened() const noexcept{return gamepad_!=nullptr;}
 private:
  bool OpenConfirmed(const SdlWiiIrSelection& exact,bool user_opt_in,bool menu,std::uint64_t now) {
    if(gamepad_||!user_opt_in||!menu||!now||!exact.instance||
       exact.route.device!=exact.instance||!exact.route.generation||exact.vendor!=0x057e||
       (exact.product!=0x0306&&exact.product!=0x0330)||!exact.attested_bare_or_nunchuk)return false;
    auto* host=SDL_OpenGamepad(exact.instance);
    if(!host)return false;
    gamepad_=host;active_=exact;
    auto* joy=SDL_GetGamepadJoystick(host);
    if(!joy||SDL_GetGamepadVendor(host)!=exact.vendor||SDL_GetGamepadProduct(host)!=exact.product||
       !endpoint_.Select(exact.route,user_opt_in,menu)){Close();return false;}
    if(!mail_.Attach(joy,exact.route,exact.instance)){Close();return false;}
    const auto p=SDL_GetJoystickProperties(joy);
    if(!p||!SDL_LockProperties(p)){Close();return false;}
    const bool free=!SDL_HasProperty(p,FULL_AUTO_WII_IR_TRANSPORT_PROPERTY)&&
                    !SDL_HasProperty(p,FULL_AUTO_WII_IR_REPORT_PROPERTY);
    properties_=p;
    const bool ok=free&&SDL_SetPointerProperty(p,FULL_AUTO_WII_IR_TRANSPORT_PROPERTY,
        const_cast<FullAutoWiiIrTransportV1*>(endpoint_.Transport()))&&
        SDL_SetPointerProperty(p,FULL_AUTO_WII_IR_REPORT_PROPERTY,
        const_cast<FullAutoWiiIrReportOwnerV1*>(endpoint_.ReportOwner()));
    SDL_UnlockProperties(p);
    if(!ok){Close();return false;}
    return true;
  }
  SDL_Gamepad* gamepad_{};
  SDL_PropertiesID properties_{};
  SdlWiiIrSelection active_{};
  WiiIrEndpoint endpoint_;
  SdlIrMailbox mail_;
  std::uint64_t deadline_{};
  bool retiring_{};
};
}
