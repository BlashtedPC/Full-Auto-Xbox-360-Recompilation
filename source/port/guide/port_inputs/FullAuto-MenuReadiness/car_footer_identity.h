#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace full_auto::menu {
enum class CarFooterIntent {accept,back,skin,settings};
struct CarFooterSlot {
  CarFooterIntent intent{};
  std::uint32_t pc{},offset{};
  std::string_view name;
  bool stock_mode_gated{};
};
inline constexpr std::array kSoloCarFooters{
  CarFooterSlot{CarFooterIntent::accept,0x82101540,8,"btnAccept",false},
  CarFooterSlot{CarFooterIntent::back,0x82101554,12,"btnBack",false},
  CarFooterSlot{CarFooterIntent::skin,0x8210157C,16,"btnEditCar",false},
  CarFooterSlot{CarFooterIntent::settings,0x82101220,844,"btnRB",true},
};
constexpr std::optional<CarFooterIntent> ObserveCarFooter(
    std::uint32_t pc,std::uint32_t receiver,std::uint32_t output,
    std::uint32_t root,std::uint32_t live_root,std::uint32_t child,std::uint32_t live_child,
    std::string_view name,std::optional<std::uint8_t> stock_mode) {
  if(!receiver||receiver>UINT32_MAX-844||!root||!child||root==child||
     root!=live_root||child!=live_child)return {};
  for(const auto& s:kSoloCarFooters) {
    if(pc==s.pc&&output==receiver+s.offset&&s.name==name){
      if(s.stock_mode_gated&&(!stock_mode||*stock_mode==1))return {};
      return s.intent;
    }
  }
  return {};
}
}
