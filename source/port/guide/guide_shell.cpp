#include "guide_shell.h"
#include "steam_controller_identity.h"
#include "adaptive_controller_identity.h"
#include "wii_guide_pad.h"
#include "full_auto_retro_prompt_cache.h"

#include <algorithm>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <Xinput.h>
#endif

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_stdinc.h>
#include <rex/ui/ui_system.h>

#include "guide_fonts.inc"
#include <filesystem>
#include <span>
#include <string>
#include "lang/guide_fonts.h"

namespace full_auto {
namespace {
ImFont* guide_body = nullptr;
ImFont* guide_heading = nullptr;
ImFont* guide_light = nullptr;

struct PadBinding {
  SDL_GamepadButton button;
  ImGuiKey key;
};

constexpr auto kBindings = std::to_array<PadBinding>({
    {SDL_GAMEPAD_BUTTON_DPAD_UP, ImGuiKey_GamepadDpadUp},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, ImGuiKey_GamepadDpadDown},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, ImGuiKey_GamepadDpadLeft},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ImGuiKey_GamepadDpadRight},
    {SDL_GAMEPAD_BUTTON_SOUTH, ImGuiKey_GamepadFaceDown},
    {SDL_GAMEPAD_BUTTON_EAST, ImGuiKey_GamepadFaceRight},
    {SDL_GAMEPAD_BUTTON_WEST, ImGuiKey_GamepadFaceLeft},
    {SDL_GAMEPAD_BUTTON_NORTH, ImGuiKey_GamepadFaceUp},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, ImGuiKey_GamepadL1},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, ImGuiKey_GamepadR1},
    {SDL_GAMEPAD_BUTTON_BACK, ImGuiKey_GamepadBack},
    {SDL_GAMEPAD_BUTTON_START, ImGuiKey_GamepadStart},
});
constexpr size_t kBack = 5;
constexpr size_t kWest = 6;
static_assert(kBindings[kWest].button == SDL_GAMEPAD_BUTTON_WEST);
constexpr size_t kPreviousPage = 8;
constexpr size_t kNextPage = 9;
}  // namespace

void GuideShell::InstallFonts(rex::ui::IUISystem& ui) {
  auto& atlas = ui.GetFonts();
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  config.OversampleH = 2;
  config.OversampleV = 1;
  config.PixelSnapH = false;
  // UNO uses 28/56px pre-bakes. This SDK's ImGui dynamically bakes the
  // requested size; keep the small baseline and the same font rasterizer.
  constexpr float kGuideBaseSize = 28.0f;
  // The player's language: a system font supplies the letters the Guide's own fonts lack (lang/guide_fonts.h).
  guide_lang::LoadLanguageFont();
  config.GlyphExcludeRanges = guide_lang::kShapedRange;
  const auto add = [&](const unsigned char* data, int bytes) {
    ImFont* font = atlas.AddFontFromMemoryTTF(const_cast<unsigned char*>(data), bytes, kGuideBaseSize, &config,
                                              guide_lang::kBaseRanges);
    guide_lang::MergeLanguageFont(&atlas, kGuideBaseSize);
    return font;
  };
  guide_body = add(kGuideRegular, sizeof(kGuideRegular));
  guide_heading = add(kGuideSemibold, sizeof(kGuideSemibold));
  guide_light = add(kGuideLight, sizeof(kGuideLight));
}

void GuideShell::BeginBodyFont(float size) { ImGui::PushFont(guide_body, size); }
void GuideShell::BeginHeadingFont(float size) { ImGui::PushFont(guide_heading, size); }
void GuideShell::EndFont() { ImGui::PopFont(); }
ImFont* GuideShell::RegularFont() { return guide_body ? guide_body : ImGui::GetFont(); }
ImFont* GuideShell::SemiboldFont() { return guide_heading ? guide_heading : ImGui::GetFont(); }
ImFont* GuideShell::LightFont() { return guide_light ? guide_light : RegularFont(); }

void GuideShell::OnOpen() {
  // Carry the held buttons into the first frame so opening the Guide doesn't select a row.
  ReadPad(true);
}

bool GuideShell::PollOpenRequest() {
  const auto nav_before = buttons_;
  ReadPad(true);
  buttons_ = nav_before;
  const bool pressed = guide_down_ && !open_button_down_;
  open_button_down_ = guide_down_;
  if (pressed) pad_active_ = true;
  return pressed;
}

namespace {
// Xbox pads SDL reads through XInput report no level to it; XInput has four.
int SystemPadBattery(SDL_Gamepad* pad) {
#ifdef _WIN32
  const auto type = SDL_GetGamepadType(pad);
  if (type != SDL_GAMEPAD_TYPE_XBOX360 && type != SDL_GAMEPAD_TYPE_XBOXONE) return -1;
  struct Information {
    unsigned char type, level;
  };
  using Query = unsigned long(__stdcall*)(unsigned long, unsigned char, Information*);
  static const Query query = [] {
    const HMODULE module = LoadLibraryW(L"xinput1_4.dll");
    return module ? reinterpret_cast<Query>(GetProcAddress(module, "XInputGetBatteryInformation")) : nullptr;
  }();
  const int slot = SDL_GetGamepadPlayerIndex(pad);
  Information info{};
  if (!query || slot < 0 || slot > 3 || query(static_cast<unsigned long>(slot), 0, &info) != 0) return -1;
  // 2 and 3 are the battery types; wired and unknown have no level to show.
  static constexpr int kLevels[] = {5, 25, 60, 100};
  return (info.type == 2 || info.type == 3) && info.level < 4 ? kLevels[info.level] : -1;
#else
  return -1;
#endif
}
int BatteryOf(SDL_Gamepad* pad) {
  int percent = -1;
  const SDL_PowerState power = SDL_GetGamepadPowerInfo(pad, &percent);
  if ((power == SDL_POWERSTATE_ON_BATTERY || power == SDL_POWERSTATE_CHARGING || power == SDL_POWERSTATE_CHARGED) &&
      percent >= 0)
    return percent;
  const int level = SystemPadBattery(pad);
  return level >= 0 ? level : GuideShell::kPadNoLevel;
}
}  // namespace

void GuideShell::ReadPad(bool poll_all) {
  buttons_.fill(false);
  guide_down_ = false;
  keyboard_pad_ = {};
  keyboard_style_ = {};
  retro_startup_preset_={};
  bool have_sdl_pad = false;
  has_pad_ = false;
  if (SDL_WasInit(SDL_INIT_GAMEPAD)) {
    SDL_LockJoysticks();
    SDL_Gamepad* selected = pad_id_ ? SDL_GetGamepadFromID(pad_id_) : nullptr;
    if (poll_all || !selected) {
      int count = 0;
      SDL_JoystickID* ids = SDL_GetGamepads(&count);
      std::erase_if(device_activity_, [](const auto& sample) {
        return SDL_GetGamepadFromID(sample.first) == nullptr;
      });
      SDL_JoystickID active = 0;
      SDL_JoystickID guide = 0;
      SDL_JoystickID first = 0;
      for (int i = 0; ids && i < count; ++i) {
        auto* pad = SDL_GetGamepadFromID(ids[i]);
        if (!pad) continue;
        if (!first) first = ids[i];
        uint64_t state = 0;
        constexpr int max_buttons = std::min(static_cast<int>(SDL_GAMEPAD_BUTTON_COUNT), 32);
        for (int button = 0; button < max_buttons; ++button) {
          if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(button)))
            state |= uint64_t{1} << button;
        }
        for (int axis = 0; axis < SDL_GAMEPAD_AXIS_COUNT; ++axis) {
          const auto value = SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(axis));
          if (value >= 18000) state |= uint64_t{1} << (32 + axis * 2);
          if (value <= -18000) state |= uint64_t{1} << (33 + axis * 2);
        }
        auto [prior, new_device] = device_activity_.try_emplace(ids[i], state);
        if (!new_device && (state & ~prior->second) && (!active || ids[i] == pad_id_))
          active = ids[i];
        prior->second = state;
        // A held Guide button takes priority over a new axis or button.
        if (!guide && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_GUIDE)) guide = ids[i];
      }
      if (const auto next = guide ? guide : active ? active : selected ? pad_id_ : first) {
        pad_id_ = next;
        selected = SDL_GetGamepadFromID(next);
      } else {
        pad_id_ = 0;
      }
      SDL_free(ids);
    }
    if (selected) {
      have_sdl_pad = true;
      has_pad_ = true;
      if (const uint64_t now = SDL_GetTicks(); battery_pad_ != pad_id_ || now >= battery_next_) {
        battery_ = BatteryOf(selected);
        battery_pad_ = pad_id_;
        battery_next_ = now + 2000;
      }
      guide_down_ = SDL_GetGamepadButton(selected, SDL_GAMEPAD_BUTTON_GUIDE);
      for (size_t i = 0; i < kBindings.size(); ++i) {
        buttons_[i] = SDL_GetGamepadButton(selected, kBindings[i].button);
      }
      for (int i = 0; i < std::min<int>(SDL_GAMEPAD_BUTTON_COUNT, keyboard_pad_.buttons.size()); ++i)
        keyboard_pad_.buttons[i] = SDL_GetGamepadButton(selected, static_cast<SDL_GamepadButton>(i));
      if(auto* joystick=SDL_GetGamepadJoystick(selected)) {
        const auto gh=SDL_GetJoystickGUID(joystick);
        const auto vendor=SDL_GetGamepadVendor(selected);
        const auto product=SDL_GetGamepadProduct(selected);
        const bool virtual_device=SDL_IsJoystickVirtual(pad_id_);
        retro_startup_preset_=prompt_cache::WiiStartupPreset(
            vendor,product,gh.data[14],gh.data[15],virtual_device);
        if(retro_startup_preset_.empty()&&!virtual_device&&gh.data[14]=='h'){
          const auto name=SDL_GetJoystickName(joystick);
          const auto connection=SDL_GetGamepadConnectionState(selected);
          retro_startup_preset_=prompt_cache::GameCubeStartupPreset(vendor,product,gh.data[14],
              name?std::string_view(name):std::string_view{},virtual_device,
              connection==SDL_JOYSTICK_CONNECTION_WIRED||connection==SDL_JOYSTICK_CONNECTION_WIRELESS);
        }
      }
      if(IsWiiRemote()){
        const auto face=wii::GuideFaceFromSdl(true,buttons_[4],buttons_[kBack],buttons_[kWest]);
        buttons_[4]=face.select;buttons_[kBack]=face.back;
        keyboard_pad_.buttons[SDL_GAMEPAD_BUTTON_SOUTH]=face.select;
        keyboard_pad_.buttons[SDL_GAMEPAD_BUTTON_EAST]=face.back;
        buttons_[kPreviousPage]=buttons_[10];buttons_[kNextPage]=buttons_[11];
        buttons_[10]=buttons_[11]=false;
      }
      keyboard_style_.type = SDL_GetGamepadType(selected);
      const auto type = keyboard_style_.type;
      using Family = uno_keyboard::PadFamily;
      if (type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5)
        keyboard_style_.family = Family::kPlayStation;
      if (type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ||
          type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT ||
          type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT ||
          type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR) {
        keyboard_style_.family = Family::kSwitch;
        keyboard_style_.face_labels = {2,1,4,3};
        constexpr std::array positions{SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
                                       SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH};
        for (size_t i = 0; i < positions.size(); ++i) {
          const auto label = SDL_GetGamepadButtonLabel(selected, positions[i]);
          if (label >= SDL_GAMEPAD_BUTTON_LABEL_A && label <= SDL_GAMEPAD_BUTTON_LABEL_Y)
            keyboard_style_.face_labels[i] = static_cast<int>(label);
        }
      }
      if (!SDL_IsJoystickVirtual(SDL_GetGamepadID(selected))) {
        using AdaptiveFamily=recomp::adaptive::Family;
        const auto access=recomp::adaptive::Identify(SDL_GetGamepadVendor(selected),
                                                       SDL_GetGamepadProduct(selected));
        // Keep ordinary SDL positional input and user mappings for both
        // accessibility devices. Only correct the display family.
        if (access==AdaptiveFamily::playstation_access) keyboard_style_.family=uno_keyboard::PadFamily::kPlayStation;
        if (access==AdaptiveFamily::xbox_adaptive_controller) keyboard_style_.family=uno_keyboard::PadFamily::kXbox;
        const auto steam=recomp::steam_pad::Identify(SDL_GetGamepadVendor(selected),SDL_GetGamepadProduct(selected));
        if (steam!=recomp::steam_pad::Family::none) {
          keyboard_style_.family=Family::kSteamController;
          keyboard_style_.steam_legacy=steam==recomp::steam_pad::Family::original;
        }
      }
      if(steam_input_glyphs_ && keyboard_style_.family==Family::kXbox &&
         (recomp::adaptive::Identify(SDL_GetGamepadVendor(selected),SDL_GetGamepadProduct(selected))==
              recomp::adaptive::Family::none) &&
         (SDL_GetGamepadSteamHandle(selected) ||
          (SDL_GetGamepadVendor(selected)==0x28de && SDL_GetGamepadProduct(selected)==0x11ff) ||
          steam_input_named_)) {
        keyboard_style_.family=Family::kSteamController;
        keyboard_style_.steam_legacy=steam_legacy_named_;
      }
      constexpr Sint16 deadzone = 16000;
      const auto x = SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_LEFTX);
      const auto y = SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_LEFTY);
      keyboard_pad_.lx = std::max(-1.0f, x / 32767.0f);
      keyboard_pad_.ly = std::max(-1.0f, y / 32767.0f);
      keyboard_pad_.lt = std::max(0.0f, SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) / 32767.0f);
      keyboard_pad_.rt = std::max(0.0f, SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) / 32767.0f);
      buttons_[0] = buttons_[0] || y < -deadzone;
      buttons_[1] = buttons_[1] || y > deadzone;
      buttons_[2] = buttons_[2] || x < -deadzone;
      buttons_[3] = buttons_[3] || x > deadzone;
    }
    SDL_UnlockJoysticks();
  }
#ifdef _WIN32
  // Like the SDK's XInput driver, prefer the extended state for the Xbox Guide bit.
  // Keep SDL for non-XInput pads and wheels, and edge-trigger the combined Guide signal once.
  using GetState = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
  static const auto get_state = [] {
    const auto module = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) return static_cast<GetState>(nullptr);
    auto extended = GetProcAddress(module, MAKEINTRESOURCEA(100));
    return reinterpret_cast<GetState>(extended ? extended : GetProcAddress(module, "XInputGetState"));
  }();
  if (get_state) {
    bool used_xinput = false;
    for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
      XINPUT_STATE state{};
      if (get_state(slot, &state) != ERROR_SUCCESS) continue;
      const auto pad = state.Gamepad;
      has_pad_ = true;
      guide_down_ = guide_down_ || (pad.wButtons & 0x0400) != 0;
      if (have_sdl_pad || used_xinput) continue;
      used_xinput = true;
      if(steam_input_named_) {
        keyboard_style_.family=uno_keyboard::PadFamily::kSteamController;
        keyboard_style_.steam_legacy=steam_legacy_named_;
      }
      constexpr WORD masks[] = {XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
          XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_A,
          XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
          XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
          XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START};
      for (size_t i = 0; i < buttons_.size(); ++i) buttons_[i] = (pad.wButtons & masks[i]) != 0;
      for (size_t i = 0; i < kBindings.size(); ++i)
        keyboard_pad_.buttons[kBindings[i].button] = buttons_[i];
      keyboard_pad_.buttons[SDL_GAMEPAD_BUTTON_LEFT_STICK] = (pad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB) != 0;
      keyboard_pad_.lx = std::max(-1.0f, pad.sThumbLX / 32767.0f);
      keyboard_pad_.ly = std::max(-1.0f, -pad.sThumbLY / 32767.0f);
      keyboard_pad_.lt = pad.bLeftTrigger / 255.0f;
      keyboard_pad_.rt = pad.bRightTrigger / 255.0f;
      constexpr SHORT deadzone = 16000;
      buttons_[0] = buttons_[0] || pad.sThumbLY > deadzone;
      buttons_[1] = buttons_[1] || pad.sThumbLY < -deadzone;
      buttons_[2] = buttons_[2] || pad.sThumbLX < -deadzone;
      buttons_[3] = buttons_[3] || pad.sThumbLX > deadzone;
    }
  }
#endif
}

void GuideShell::PollNavigation(ImGuiIO& io, bool visible) {
  back_pressed_ = false;
  west_pressed_ = false;
  page_step_ = 0;
  if (!visible) {
    if (restore_keyboard_config_) {
      io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
      restore_keyboard_config_ = false;
    }
    if (sent_nav_) {
      for (const auto& binding : kBindings) {
        io.AddKeyEvent(binding.key, false);
      }
      if (restore_gamepad_flag_) {
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
      }
      if (restore_gamepad_config_) {
        io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
      }
      sent_nav_ = false;
    }
    return;
  }
  if (!(io.ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard)) {
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    restore_keyboard_config_ = true;
  }
  const auto before = buttons_;
  // Keep selecting the active SDL device on visible frames too. Otherwise
  // an idle controller selected when the Guide opened masks every other pad.
  ReadPad(true);
  ir_a_release_=false;
  if(IsWiiRemote()&&pad_id_==ir_a_instance_&&ir_a_generation_){
    const bool actual=buttons_[4];
    ir_a_release_=!actual&&ir_a_gate_.ClaimedFor(pad_id_,ir_a_generation_);
    const bool pass=ir_a_gate_.Pass(pad_id_,ir_a_generation_,actual,ir_a_request_);
    buttons_[4]=pass;
    keyboard_pad_.buttons[SDL_GAMEPAD_BUTTON_SOUTH]=pass;
  }else if(pad_id_!=ir_a_instance_){
    (void)ir_a_gate_.Pass(0,0,false,false);
  }
  const bool pressed = std::ranges::any_of(buttons_, [](bool down) { return down; });
  bool new_pad_press = false;
  for (size_t i = 0; i < buttons_.size(); ++i)
    new_pad_press |= buttons_[i] && !before[i];
  const bool pointer_activity =
      (ImGui::IsMousePosValid() &&
       io.MouseDelta.x * io.MouseDelta.x + io.MouseDelta.y * io.MouseDelta.y >= 4.0f) ||
      ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
      io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f;
  constexpr std::array keyboard_navigation{ImGuiKey_Tab, ImGuiKey_Enter, ImGuiKey_KeypadEnter,
      ImGuiKey_Escape, ImGuiKey_Space, ImGuiKey_LeftArrow, ImGuiKey_RightArrow,
      ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_PageUp, ImGuiKey_PageDown,
      ImGuiKey_Backspace, ImGuiKey_X, ImGuiKey_Y};
  const bool keyboard_activity = std::ranges::any_of(keyboard_navigation,
      [](ImGuiKey key) { return ImGui::IsKeyPressed(key, false); });
  if (new_pad_press) {
    pad_active_ = true;
  } else if (pointer_activity && SteamPointerNow() && !keyboard_activity) {
    pad_active_ = true;
  } else if (pointer_activity || keyboard_activity) {
    pad_active_ = false;
  }
  if (!pressed && !sent_nav_) {
    return;
  }
  if (!sent_nav_) {
    restore_gamepad_flag_ = (io.BackendFlags & ImGuiBackendFlags_HasGamepad) == 0;
    restore_gamepad_config_ = (io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) == 0;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    sent_nav_ = true;
  }
  back_pressed_ = buttons_[kBack] && !before[kBack];
  west_pressed_ = buttons_[kWest] && !before[kWest];
  page_step_ = int(buttons_[kNextPage] && !before[kNextPage]) -
               int(buttons_[kPreviousPage] && !before[kPreviousPage]);
  for (size_t i = 0; i < kBindings.size(); ++i) {
    if (i != kBack && i != kPreviousPage && i != kNextPage) {
      io.AddKeyEvent(kBindings[i].key, buttons_[i]);
    }
  }
}
}  // namespace full_auto
