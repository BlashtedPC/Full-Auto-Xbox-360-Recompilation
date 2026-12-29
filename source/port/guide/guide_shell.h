#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <unordered_map>

#include <imgui.h>
#include "uno_keyboard.h"
#include "wii_physical_a_claim.h"

namespace rex::ui {
class IUISystem;
}

namespace full_auto {
// Host presentation shared by the Guide pages. Account and game state stay in their own services.
class GuideShell {
 public:
  static void InstallFonts(rex::ui::IUISystem& ui);
  void OnOpen();
  bool PollOpenRequest();
  void PollNavigation(ImGuiIO& io, bool visible);

  static void BeginBodyFont(float size = 19.0f);
  static void BeginHeadingFont(float size);
  static void EndFont();
  static ImFont* RegularFont();
  static ImFont* SemiboldFont();
  static ImFont* LightFont();

  uno_keyboard::NavInput KeyboardInput() const { return {keyboard_pad_, keyboard_style_, pad_active_}; }
  bool UsesPad() const { return pad_active_; }
  bool HasPad() const { return has_pad_; }
  bool IsWiiRemote() const {return retro_startup_preset_=="wii"||retro_startup_preset_=="wiinunchuk";}
  std::string_view RetroStartupPreset() const {return retro_startup_preset_;}
  void SetWiiIrClaim(std::uint32_t instance,std::uint64_t generation,bool requested) {
    ir_a_instance_=instance;ir_a_generation_=generation;ir_a_request_=requested;
  }
  bool WiiIrOwnedRelease()const{return ir_a_release_;}
  bool WiiIrOwnedPress()const{return ir_a_gate_.ClaimedFor(ir_a_instance_,ir_a_generation_);}
  uint32_t SelectedPad() const { return pad_id_; }
  void UseSteamInputGlyphs(bool selected,bool explicitly_named,bool legacy) {
    steam_input_glyphs_=selected; steam_input_named_=selected && explicitly_named;
    steam_legacy_named_=steam_input_named_ && legacy;
  }
  void MarkSteamPointer() { steam_pointer_frame_=ImGui::GetFrameCount()+1; }
  bool SteamPointerNow() const {
    return has_pad_ && keyboard_style_.family==uno_keyboard::PadFamily::kSteamController &&
        (steam_input_glyphs_ || ImGui::GetFrameCount()<=steam_pointer_frame_);
  }
  bool BackPressed() const { return back_pressed_; }
  // The battery of the controller in use, in percent, for the Guide's header.
  static constexpr int kNoPad = -1, kPadNoLevel = -2;
  int PadBattery() const { return has_pad_ ? battery_ : kNoPad; }
  bool WestPressed() const { return west_pressed_; }
  int PageStep() const { return page_step_; }

 private:
  void ReadPad(bool poll_all);
  uint32_t pad_id_ = 0;
  std::unordered_map<uint32_t, uint64_t> device_activity_;
  bool has_pad_ = false;
  int battery_ = kNoPad;
  uint32_t battery_pad_ = 0;
  uint64_t battery_next_ = 0;
  std::string_view retro_startup_preset_{};
  wii::WiiPhysicalAClaim ir_a_gate_;
  std::uint32_t ir_a_instance_{};
  std::uint64_t ir_a_generation_{};
  bool ir_a_request_{},ir_a_release_{};
  bool steam_input_glyphs_{},steam_input_named_{},steam_legacy_named_{};
  int steam_pointer_frame_=-1;
  std::array<bool, 12> buttons_{};
  uno_keyboard::PadState keyboard_pad_;
  uno_keyboard::PadStyle keyboard_style_;
  bool guide_down_ = false;
  bool open_button_down_ = false;
  bool pad_active_ = false;
  bool sent_nav_ = false;
  bool restore_gamepad_flag_ = false;
  bool restore_gamepad_config_ = false;
  bool restore_keyboard_config_ = false;
  bool back_pressed_ = false;
  bool west_pressed_ = false;
  int page_step_ = 0;
};
}  // namespace full_auto
