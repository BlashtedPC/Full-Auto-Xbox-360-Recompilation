#pragma once
#include "sdl_wii_ir_lease.h"
#include "full_auto_sdl_origin.h"
#include <windows.h>
#include <string_view>
#include <memory>
#include "wii_ir_prefs_codec.h"

namespace full_auto::wii {
inline std::optional<SdlWiiIrSelection> ValidateIrSelection(
    std::uint32_t selected,const sdl_origin::OriginV1& desc) {
  using namespace sdl_origin;
  const auto kind=desc.capabilities&kWiiScopeMask;
  if(!selected||desc.bytes!=sizeof(desc)||desc.version!=kSchema||desc.instance!=selected||
     !desc.pad||!desc.connection||desc.vendor!=0x057e||
     (desc.product!=0x0306&&desc.product!=0x0330)||
     (desc.capabilities&(HasVirtualTransport|Wheel))||(kind!=WiiBare&&kind!=WiiNunchuk))return {};
  return SdlWiiIrSelection{{selected,desc.connection},selected,desc.vendor,desc.product,true};
}

class WindowsIrSelection {
 public:
  WindowsIrSelection()=default;
  WindowsIrSelection(const WindowsIrSelection&)=delete;
  WindowsIrSelection& operator=(const WindowsIrSelection&)=delete;
  ~WindowsIrSelection(){if(module_)FreeLibrary(module_);}
  bool Attach() {
    if(module_)return true;
    HMODULE m{};
    if(!GetModuleHandleExW(0,L"rexhid-sdl3.dll",&m))return false;
    const auto f=GetProcAddress(m,"FullAuto_DescribeWiiIrSelectionV1");
    MEMORY_BASIC_INFORMATION region{};
    if(!Sibling(m)||!f||VirtualQuery(reinterpret_cast<const void*>(f),&region,sizeof(region))!=sizeof(region)||
       region.AllocationBase!=m||region.State!=MEM_COMMIT||region.Type!=MEM_IMAGE||
       (region.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
       !(region.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))) {
      FreeLibrary(m);
      return false;
    }
    module_=m;describe_=reinterpret_cast<Describe>(f);return true;
  }
  std::optional<SdlWiiIrSelection> Get(std::uint32_t selected)const {
    if(!describe_||!selected||SDL_IsJoystickVirtual(selected))return {};
    sdl_origin::OriginV1 desc{sizeof(desc),sdl_origin::kSchema};
    if(!describe_(selected,&desc))return {};
    return ValidateIrSelection(selected,desc);
  }
  std::optional<StableIrIdentity> Stable(SensorRoute expected)const {
    if(!expected.device||expected.device>UINT32_MAX||!expected.generation)return {};
    const auto before=Get(static_cast<std::uint32_t>(expected.device));
    if(!before||before->route!=expected)return {};
    std::array<char,97> serial{};
    std::size_t n=0;
    {
      SDL_LockJoysticks();
      const auto unlock=[](const void*){SDL_UnlockJoysticks();};
      const std::unique_ptr<const void,decltype(unlock)> locked(&serial,unlock);
      if(auto* pad=SDL_GetGamepadFromID(before->instance);pad&&SDL_GamepadConnected(pad)&&
          SDL_GetGamepadVendor(pad)==before->vendor&&SDL_GetGamepadProduct(pad)==before->product) {
        if(const auto* text=SDL_GetGamepadSerial(pad)){
          while(n<serial.size()&&text[n]){serial[n]=text[n];++n;}
        }
      }
    }
    const auto after=Get(before->instance);
    if(!after||after->route!=expected||after->vendor!=before->vendor||
       after->product!=before->product||n==serial.size()){
      SecureZeroMemory(serial.data(),serial.size());
      return {};
    }
    StableIrIdentity id{after->vendor,after->product,std::string(serial.data(),n)};
    SecureZeroMemory(serial.data(),serial.size());
    return id.Valid()?std::optional{std::move(id)}:std::nullopt;
  } private:
  using Describe=bool(*)(std::uint32_t,sdl_origin::OriginV1*) noexcept;
  static bool Sibling(HMODULE module) {
    wchar_t host[32768]{},driver[32768]{};
    const auto x=GetModuleFileNameW(nullptr,host,32768), y=GetModuleFileNameW(module,driver,32768);
    if(!x||!y||x>=32768||y>=32768)return false;
    const std::wstring_view a(host,x),b(driver,y);
    const auto i=a.find_last_of(L"\\/"), j=b.find_last_of(L"\\/");
    return i!=a.npos&&i==j&&
      CompareStringOrdinal(a.data(),static_cast<int>(i),b.data(),static_cast<int>(j),TRUE)==CSTR_EQUAL&&
      CompareStringOrdinal(b.data()+j+1,static_cast<int>(y-j-1),L"rexhid-sdl3.dll",-1,TRUE)==CSTR_EQUAL;
  }
  HMODULE module_{};
  Describe describe_{};
};
}