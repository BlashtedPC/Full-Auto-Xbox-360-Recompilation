#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace full_auto::qa {
enum class SettingsSlotID {select,back,music,sfx,death_cam,jump_cam,kill_cam,controller,vibration,pitch,sensitivity};
struct SettingsSlot {
  SettingsSlotID id; uint32_t return_pc,field; std::string_view name;
};
inline constexpr std::array<SettingsSlot,11> kPauseSettingsSlots{{
  {SettingsSlotID::select,0x8211EB9C,8,"btnA"},
  {SettingsSlotID::back,0x8211EBB0,12,"btnB"},
  {SettingsSlotID::music,0x8211EBC8,292,"btnGameMusic"},
  {SettingsSlotID::sfx,0x8211EBE0,296,"btnGameSFX"},
  {SettingsSlotID::death_cam,0x8211EBF8,300,"btnDeathCam"},
  {SettingsSlotID::jump_cam,0x8211EC10,304,"btnJumpCam"},
  {SettingsSlotID::kill_cam,0x8211EC28,308,"btnKillCam"},
  {SettingsSlotID::controller,0x8211EC40,312,"btnControllerConfig"},
  {SettingsSlotID::vibration,0x8211EC58,316,"btnVibration"},
  {SettingsSlotID::pitch,0x8211EC70,320,"btnPitch"},
  {SettingsSlotID::sensitivity,0x8211EC88,324,"btnSensitivity"},
}};
struct StockSettingsSlotWitness {
  uint32_t return_pc{},receiver{},lookup_root{},receiver_root{},out_slot{},bound_handle{},stock_result{},tid{};
  std::string_view name;
};
// Mechanical stock lookup proof only; no action, visual, or eligibility proof.
inline std::optional<SettingsSlotID> ResolveSettingsSlot(const StockSettingsSlotWitness& x) {
  if(!x.receiver||!x.lookup_root||x.lookup_root!=x.receiver_root||!x.bound_handle||x.stock_result||!x.tid)return {};
  for(const auto& slot:kPauseSettingsSlots) {
    if(x.return_pc!=slot.return_pc||x.name!=slot.name||x.receiver>UINT32_MAX-slot.field||
       x.out_slot!=x.receiver+slot.field)continue;
    return slot.id;
  }
  return {};
}
}
