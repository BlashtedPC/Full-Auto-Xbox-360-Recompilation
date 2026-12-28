#pragma once
#include "wheel_setup_draft.h"
#include "sdl/raw_accessory_wire.h"
namespace full_auto::wheel {
// Own this object on the same SDL lane as the settings inventory. It never
// publishes to gameplay and holds no wheel, gamepad, haptic or virtual handle.
class WheelSetupSampler {
 public:
  ~WheelSetupSampler(){Close();}
  WheelSetupSampler()=default;
  WheelSetupSampler(const WheelSetupSampler&)=delete;
  WheelSetupSampler& operator=(const WheelSetupSampler&)=delete;
  bool Open(std::uint32_t row,const SavedAccessoryIdentity& expected,
      std::uint64_t epoch,bool setup_focused){
    if(!setup_focused){Close();return false;}
    if(!row||!epoch||epoch<=epoch_||!expected.Valid())return false;
    Close();
    struct Lock{Lock(){SDL_LockJoysticks();}~Lock(){SDL_UnlockJoysticks();}} lock;
    const auto scan=ScanRawSetupAccessories();
    const auto id=SetupIdentity(scan,row);
    if(!id||id->vendor!=expected.vendor||id->product!=expected.product||
       id->serial!=expected.serial)return false;
    auto* dev=SDL_OpenJoystick(row);
    if(!dev)return false;
    const char* serial=SDL_GetJoystickSerial(dev);
    const int a=SDL_GetNumJoystickAxes(dev),b=SDL_GetNumJoystickButtons(dev);
    if(!SDL_JoystickConnected(dev)||SDL_GetJoystickID(dev)!=row||
       SDL_GetJoystickVendor(dev)!=expected.vendor||SDL_GetJoystickProduct(dev)!=expected.product||
       !serial||expected.serial!=serial||a<0||a>16||b<0||b>64||(!a&&!b)){
      SDL_CloseJoystick(dev);return false;
    }
    device_=dev;epoch_=epoch;row_=row;axes_=static_cast<unsigned>(a);buttons_=static_cast<unsigned>(b);
    return true;
  }
  std::optional<RawAccessoryReadingV1> Sample(std::uint64_t epoch,std::uint64_t now,bool setup_focused) {
    if(!setup_focused){Close();return {};}
    if(!device_||!epoch||epoch_!=epoch||!now||now<=latest_||seq_==UINT64_MAX)return {};
    struct Lock{Lock(){SDL_LockJoysticks();}~Lock(){SDL_UnlockJoysticks();}} lock;
    if(!SDL_JoystickConnected(device_)||SDL_GetJoystickID(device_)!=row_){Close();return {};}
    RawAccessoryReadingV1 s{sizeof(s),kAccessoryAbi,epoch_,++seq_,now,0,row_,axes_,buttons_,{}};
    for(unsigned i=0;i<axes_;++i)s.axes[i]=SDL_GetJoystickAxis(device_,static_cast<int>(i));
    for(unsigned i=0;i<buttons_;++i)
      if(SDL_GetJoystickButton(device_,static_cast<int>(i)))s.buttons|=1ull<<i;
    latest_=now;return s;
  }
  void Close() noexcept {
    if(device_)SDL_CloseJoystick(device_);
    device_=nullptr;row_=axes_=buttons_=0;latest_=seq_=0;
  }
 private:
  SDL_Joystick* device_{};
  std::uint64_t epoch_{},latest_{},seq_{};
  std::uint32_t row_{},axes_{},buttons_{};
};
}
