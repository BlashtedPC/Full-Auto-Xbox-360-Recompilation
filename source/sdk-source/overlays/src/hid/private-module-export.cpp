#include "owned_input_wire_core.h"
namespace full_auto::input_owner::wire {
static std::uint64_t Install(const void* target,const TitleProviderV1* p) noexcept {
  return p?core_registration.Install(target,*p):0;
}
static bool Withdraw(const void* target,std::uint64_t lease) noexcept {
  return core_registration.Withdraw(target,lease);
}
static constexpr ApiV1 kApi{sizeof(ApiV1),kVersion,Install,Withdraw};
static std::uint64_t InstallV2(const void* target,const TitleProviderV2* p) noexcept {
  return p?core_registration.Install(target,*p):0;
}
static constexpr ApiV2 kApi2{sizeof(ApiV2),kVersion2,InstallV2,Withdraw};
}
extern "C" __declspec(dllexport) const full_auto::input_owner::wire::ApiV1*
FullAuto_QueryOwnedNativeInputV1(std::uint32_t version,std::uint32_t bytes) noexcept {
  using namespace full_auto::input_owner::wire;
  return version==kVersion&&bytes==sizeof(ApiV1)?&kApi:nullptr;
}

extern "C" __declspec(dllexport) const full_auto::input_owner::wire::ApiV2*
FullAuto_QueryOwnedNativeInputV2(std::uint32_t version,std::uint32_t bytes) noexcept {
  using namespace full_auto::input_owner::wire;
  return version==kVersion2&&bytes==sizeof(ApiV2)?&kApi2:nullptr;
}
