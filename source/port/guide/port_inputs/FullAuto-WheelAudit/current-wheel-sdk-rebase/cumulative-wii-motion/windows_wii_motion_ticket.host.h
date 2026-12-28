#pragma once
#include "wii_motion_owner.host.h"
#include "wii_calibration_identity_wire.h"
#include "wii_tilt_prefs_codec.h"


namespace full_auto::sdl_origin {
class WindowsWiiMotionTicket {
 public:
  WindowsWiiMotionTicket()=default;
  WindowsWiiMotionTicket(const WindowsWiiMotionTicket&)=delete;
  WindowsWiiMotionTicket& operator=(const WindowsWiiMotionTicket&)=delete;
  ~WindowsWiiMotionTicket(){Detach();}
  void Detach()noexcept{
    if(module_)FreeLibrary(module_);
    module_=nullptr;ticket_=nullptr;setup_=nullptr;stable_=nullptr;
  }
  bool SupportsSetup()const noexcept{return setup_!=nullptr;}
  bool Attach() noexcept {
    if(module_)return true;
    HMODULE sdk{};
    if(!GetModuleHandleExW(0,L"rexhid-sdl3.dll",&sdk))return false;
    using full_auto::input_owner::wire::ExactLoadedInputModules;
    if(!ExactLoadedInputModules::DiscoverDriver(sdk)){FreeLibrary(sdk);return false;}
    const auto fn=ExactProc<Ticket>(sdk,"FullAuto_ObserveWiiMotionTicketV1");
    if(!fn){FreeLibrary(sdk);return false;}
    module_=sdk;ticket_=fn;
    setup_=ExactProc<Setup>(sdk,"FullAuto_DescribeWiiSetupSelectionV1");
    stable_=ExactProc<Stable>(sdk,"FullAuto_ReadWiiStableIdentityV1");
    return true;
  }
  std::optional<OriginV1> DescribeSetup(std::uint32_t selected)const noexcept {
    OriginV1 desc{sizeof(desc),kSchema};
    if(!setup_||!selected||!setup_(selected,&desc)||desc.bytes!=sizeof(desc)||
       desc.version!=kSchema||desc.instance!=selected||!desc.pad||!desc.connection||
       desc.vendor!=0x057e||(desc.product!=0x0306&&desc.product!=0x0330)||
       (desc.capabilities&(Motion|kWiiScopeMask|HasVirtualTransport))!=(Motion|WiiBare))return {};
    return desc;
  }
  std::optional<StableBareWii> ReadStable(std::uint64_t pad,std::uint64_t connection,std::uint32_t instance)const {
    if(!stable_||!pad||!connection||!instance)return {};
    WiiIdentityAccess io{sizeof(io),kWiiIdentityVersion,pad,connection,instance};
    struct Wipe {WiiIdentityAccess& p;~Wipe(){SecureZeroMemory(p.serial.data(),p.serial.size());}} forget{io};
    if(!stable_(&io)||io.bytes!=sizeof(io)||io.version!=kWiiIdentityVersion||io.reserved||
       io.pad!=pad||io.connection!=connection||io.instance!=instance||!io.serial_bytes||
       io.serial_bytes>io.serial.size())return {};
    StableBareWii result{io.vendor,io.product,std::string(io.serial.data(),io.serial_bytes)};
    return result.Valid()?std::optional{std::move(result)}:std::nullopt;
  }
  bool operator()(MotionAccessV1& request)const noexcept {
    return ticket_&&ticket_(&request);
  }
 private:
  using Ticket=bool(*)(MotionAccessV1*)noexcept;
  using Setup=bool(*)(std::uint32_t,OriginV1*)noexcept;
  using Stable=bool(*)(WiiIdentityAccess*)noexcept;
  template<class Fn> static Fn ExactProc(HMODULE sdk,const char* name)noexcept {
    const auto f=GetProcAddress(sdk,name);
    MEMORY_BASIC_INFORMATION m{};
    if(!f||VirtualQuery(reinterpret_cast<const void*>(f),&m,sizeof(m))!=sizeof(m)||
       m.AllocationBase!=sdk||m.Type!=MEM_IMAGE||m.State!=MEM_COMMIT||
       (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
       !(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))
      return nullptr;
    return reinterpret_cast<Fn>(f);
  }
  HMODULE module_{};
  Ticket ticket_{};
  Setup setup_{};
  Stable stable_{};
};
}
