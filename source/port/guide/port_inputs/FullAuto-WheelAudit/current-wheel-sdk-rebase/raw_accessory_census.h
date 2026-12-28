#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace full_auto::wheel {
struct RawAccessoryCandidate {
  std::uint32_t instance{};
  std::uint16_t vendor{},product{};
  unsigned axes{},buttons{};
  std::string serial,display_name;
};
struct RawAccessoryCensus {
  std::array<RawAccessoryCandidate,32> devices{};
  unsigned count{};
  bool complete{};
};
// Explicit setup scan on the SDL owner lane only. A failed/truncated scan
// must not be used to infer that any saved identity is unique.
namespace accessory_census_detail {
inline RawAccessoryCensus Scan(SDL_JoystickID wheel,bool setup) {
  RawAccessoryCensus out;
  if((!setup&&!wheel)||!(SDL_WasInit(SDL_INIT_JOYSTICK)&SDL_INIT_JOYSTICK))return out;
  struct Lock {Lock(){SDL_LockJoysticks();} ~Lock(){SDL_UnlockJoysticks();}} lock;
  int count{};
  const std::unique_ptr<SDL_JoystickID,decltype(&SDL_free)> ids(SDL_GetJoysticks(&count),SDL_free);
  if(!ids||count<0||count>128)return out;
  const auto* first=ids.get();
  for(int i=0;i<count;++i) {
    const auto id=first[i];
    if(!id||id==wheel||SDL_IsGamepad(id)||SDL_IsJoystickVirtual(id)||
       (setup&&SDL_GetJoystickTypeForID(id)==SDL_JOYSTICK_TYPE_WHEEL))continue;
    const std::unique_ptr<SDL_Joystick,decltype(&SDL_CloseJoystick)> joy(SDL_OpenJoystick(id),SDL_CloseJoystick);
    if(!joy||!SDL_JoystickConnected(joy.get())||SDL_GetJoystickID(joy.get())!=id)return {};
    const auto vendor=SDL_GetJoystickVendor(joy.get()),product=SDL_GetJoystickProduct(joy.get());
    const char* serial=SDL_GetJoystickSerial(joy.get());
    if(!vendor||!product||!serial)continue;
    std::size_t bytes=0;
    while(bytes<97&&serial[bytes])++bytes;
    if(!bytes||bytes>96)continue;
    const int a=SDL_GetNumJoystickAxes(joy.get()),b=SDL_GetNumJoystickButtons(joy.get());
    if(a<0||b<0)return {};
    if(a>16||b>64||(!a&&!b))continue;
    if(out.count==out.devices.size())return {};
    std::string display_name;
    if(setup)if(const char* name=SDL_GetJoystickName(joy.get())){
      for(unsigned j=0;j<56&&name[j];++j){
        const auto c=static_cast<unsigned char>(name[j]);
        // Control codes and ImGui label markers never reach a menu label.
        display_name.push_back(c>=32&&c<127&&c!=35?static_cast<char>(c):char(32));
      }
      while(!display_name.empty()&&display_name.back()==char(32))display_name.pop_back();
    }
    out.devices[out.count++]={id,vendor,product,static_cast<unsigned>(a),static_cast<unsigned>(b),
        std::string(serial,bytes),std::move(display_name)};
  }
  out.complete=true;
  return out;
}
}
// Driving still requires the actual wheel and its separate ownership ticket.
inline RawAccessoryCensus ScanRawAccessories(SDL_JoystickID wheel) {
  return accessory_census_detail::Scan(wheel,false);
}
// Settings-only inventory. It does not open a persistent input handle or
// grant driving access. A wheel need not be active while settings are open.
inline RawAccessoryCensus ScanRawSetupAccessories() {
  return accessory_census_detail::Scan(0,true);
}
}
