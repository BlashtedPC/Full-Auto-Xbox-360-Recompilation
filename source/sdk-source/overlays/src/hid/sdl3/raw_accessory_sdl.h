#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace full_auto::wheel {
struct RawSelector {
  SDL_JoystickID id{};
  SDL_JoystickID wheel{};
  std::uint16_t vid{},pid{};
  std::string_view serial;
};
struct RawSnapshot {
  std::uint64_t generation{},sequence{},sample_time{};
  SDL_JoystickID id{};
  std::array<std::int16_t,16> axes{};
  unsigned axis_count{},button_count{};
  std::uint64_t buttons{};
  bool virtual_device{};
};
// The host selects one explicit raw accessory. No automatic VID/PID match,
// no stealing a mapped controller, no joystick ownership on the game thread.
template<bool test_virtual=false>
class RawAccessory {
 public:
  RawAccessory()=default;
  ~RawAccessory(){Close();}
  RawAccessory(const RawAccessory&)=delete;
  RawAccessory& operator=(const RawAccessory&)=delete;
  bool Open(RawSelector selected,std::uint64_t generation) {
    if(!generation||generation<=epoch_||!selected.id||!selected.wheel||
       selected.id==selected.wheel||!selected.vid||!selected.pid||
       selected.serial.size()>96||SDL_IsGamepad(selected.id))return false;
    auto* joy=SDL_OpenJoystick(selected.id);
    if(!joy)return false;
    const bool synthetic=SDL_IsJoystickVirtual(selected.id);
    const char* serial=SDL_GetJoystickSerial(joy);
    const bool identity=SDL_GetJoystickID(joy)==selected.id &&
        SDL_GetJoystickVendor(joy)==selected.vid&&SDL_GetJoystickProduct(joy)==selected.pid&&
        ((test_virtual&&synthetic&&selected.serial.empty())||
         (!synthetic&&!selected.serial.empty()&&serial&&selected.serial==serial));
    const auto a=SDL_GetNumJoystickAxes(joy),b=SDL_GetNumJoystickButtons(joy);
    if(!identity||(synthetic&&!test_virtual)||a<0||a>16||b<0||b>64||(!a&&!b)){
      SDL_CloseJoystick(joy);return false;
    }
    Close(); handle_=joy;instance_=selected.id;epoch_=generation;
    axes_=static_cast<unsigned>(a);buttons_=static_cast<unsigned>(b);virtual_=synthetic;
    return true;
  }
  std::optional<RawSnapshot> Sample(std::uint64_t now,bool allowed) {
    if(!allowed||!handle_||!now||now<=last_at_||sequence_==UINT64_MAX)return {};
    SDL_LockJoysticks();
    const bool connected=SDL_JoystickConnected(handle_)&&SDL_GetJoystickID(handle_)==instance_;
    if(!connected) {
      SDL_UnlockJoysticks();
      Close();
      return {};
    }
    RawSnapshot out{epoch_,++sequence_,now,instance_,{},axes_,buttons_,0,virtual_};
    for(unsigned i=0;i<axes_;++i)out.axes[i]=SDL_GetJoystickAxis(handle_,static_cast<int>(i));
    for(unsigned i=0;i<buttons_;++i)if(SDL_GetJoystickButton(handle_,static_cast<int>(i)))out.buttons|=std::uint64_t(1)<<i;
    SDL_UnlockJoysticks();
    last_at_=now;
    return out;
  }
  void Close() {
    if(auto* old=std::exchange(handle_,nullptr))SDL_CloseJoystick(old);
    instance_=0;axes_=buttons_=0;last_at_=sequence_=0;virtual_=false;
    // Keep epoch_ so an old selector cannot restore a dead connection.
  }
 private:
  SDL_Joystick* handle_{};
  SDL_JoystickID instance_{};
  unsigned axes_{},buttons_{};
  std::uint64_t epoch_{},last_at_{},sequence_{};
  bool virtual_{};
};
}
