#pragma once
#include "owned_input_api.h"
#include "../../sdl-exact-origin/full_auto_sdl_origin.h"
#include <rex/hid/input_system.h>
#include <windows.h>
#include <array>
#include <string_view>

namespace full_auto::input_owner::wire {
class ExactLoadedInputModules {
 public:
  ExactLoadedInputModules()=default;
  ~ExactLoadedInputModules(){Reset();}
  ExactLoadedInputModules(const ExactLoadedInputModules&)=delete;
  ExactLoadedInputModules& operator=(const ExactLoadedInputModules&)=delete;
  bool Bind(rex::hid::IInputSystem& target,const TitleProviderV2& provider) noexcept {
    if(core_||!provider.owner||!provider.step||provider.bytes!=sizeof(provider)||
       provider.version!=kVersion2)return false;
    HMODULE core{},sdl{};
    // Resolve references in the installer-owned application directory only.
    // Do not perform search-path loading or register an alternate fake device.
    if(!GetModuleHandleExW(0,L"rexhid.dll",&core))return false;
    if(!GetModuleHandleExW(0,L"rexhid-sdl3.dll",&sdl)){FreeLibrary(core);return false;}
    const auto* api=DiscoverCore(core);
    const auto origin=DiscoverDriver(sdl);
    if(!api||!origin){FreeLibrary(sdl);FreeLibrary(core);return false;}
    const auto token=api->install(&target,&provider);
    if(!token){FreeLibrary(sdl);FreeLibrary(core);return false;}
    api_=api;origin_=origin;core_=core;sdl_=sdl;target_=&target;lease_=token;
    return true;
  }
  void Reset() noexcept {
    if(api_&&lease_)(void)api_->withdraw(target_,lease_);
    api_=nullptr;origin_=nullptr;target_=nullptr;lease_=0;
    if(sdl_)FreeLibrary(sdl_);
    if(core_)FreeLibrary(core_);
    sdl_=nullptr;core_=nullptr;
  }
  auto Describe() const noexcept{return origin_;}
  static const ApiV2* DiscoverCore(HMODULE mod) noexcept {
    if(!ExactLocation(mod,L"rexhid.dll"))return nullptr;
    const auto fn=GetProcAddress(mod,kExport2);
    if(!ExecutableHere(mod,reinterpret_cast<const void*>(fn)))return nullptr;
    const auto* api=reinterpret_cast<DiscoverV2>(fn)(kVersion2,sizeof(ApiV2));
    if(!ReadableHere(mod,api,sizeof(ApiV2))||api->version!=kVersion2||api->bytes!=sizeof(ApiV2)||
      !ExecutableHere(mod,reinterpret_cast<const void*>(api->install))||
      !ExecutableHere(mod,reinterpret_cast<const void*>(api->withdraw)))return nullptr;
    return api;
  }
  static full_auto::sdl_origin::DescribeOriginV1 DiscoverDriver(HMODULE mod) noexcept {
    if(!ExactLocation(mod,L"rexhid-sdl3.dll"))return nullptr;
    const auto fn=GetProcAddress(mod,"FullAuto_DescribeSdlOriginV1");
    return ExecutableHere(mod,reinterpret_cast<const void*>(fn))?
      reinterpret_cast<full_auto::sdl_origin::DescribeOriginV1>(fn):nullptr;
  }
 private:
  static bool ExactLocation(HMODULE m,const wchar_t* leaf) noexcept {
    if(!m)return false;
    std::array<wchar_t,32768> store{},exe{};
    const auto dlln=GetModuleFileNameW(m,store.data(),static_cast<DWORD>(store.size()));
    const auto exen=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));
    if(!dlln||dlln>=store.size()||!exen||exen>=exe.size())return false;
    const std::wstring_view p(store.data(),dlln), q(exe.data(),exen);
    const auto slash=p.find_last_of(L"\\/"), root=q.find_last_of(L"\\/");
    return slash!=p.npos&&root==slash&&
      CompareStringOrdinal(p.data(),static_cast<int>(slash),q.data(),static_cast<int>(root),TRUE)==CSTR_EQUAL&&
      CompareStringOrdinal(p.data()+slash+1,static_cast<int>(p.size()-slash-1),leaf,-1,TRUE)==CSTR_EQUAL;
  }
  static bool RegionHere(HMODULE m,const void* p,MEMORY_BASIC_INFORMATION& info) noexcept {
    return p&&VirtualQuery(p,&info,sizeof(info))==sizeof(info)&&info.AllocationBase==m&&
       info.State==MEM_COMMIT&&info.Type==MEM_IMAGE&&!(info.Protect&(PAGE_NOACCESS|PAGE_GUARD));
  }
  static bool ExecutableHere(HMODULE m,const void* p) noexcept {
    MEMORY_BASIC_INFORMATION info{};
    return RegionHere(m,p,info)&&(info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|
                                                  PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
  }
  static bool ReadableHere(HMODULE m,const void* p,std::size_t n) noexcept {
    MEMORY_BASIC_INFORMATION info{};
    if(!RegionHere(m,p,info)||!(info.Protect&(PAGE_READONLY|PAGE_READWRITE|PAGE_WRITECOPY|
                           PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return false;
    const auto base=reinterpret_cast<std::uintptr_t>(info.BaseAddress);
    const auto address=reinterpret_cast<std::uintptr_t>(p);
    return address>=base&&address-base<=info.RegionSize&&n<=info.RegionSize-(address-base);
  }
  HMODULE core_{},sdl_{};
  const ApiV2* api_{};
  full_auto::sdl_origin::DescribeOriginV1 origin_{};
  const void* target_{};
  std::uint64_t lease_{};
};
}

