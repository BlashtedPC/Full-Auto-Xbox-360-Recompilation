namespace full_auto::wheel { extern "C" __declspec(dllexport) void FullAuto_ReleaseRawAccessoriesV1(const void*) noexcept; }
/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2020 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include "hid/sdl3/sdl3_input_driver.h"
#include "full_auto_left_stick_deadzone.h"
#include "full_auto_trigger_packet.h"
#include "full_auto_sdl_origin.h"
#include "motion_registry.h"
#include "wii_sensor_service.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <mutex>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include <rex/driver.h>
#include <rex/driver_context.h>
#include <rex/driver_registration.h>
#include <rex/logging/log_category.h>
#include <rex/hid/input_driver.h>
#include <rex/hid/pad.h>
#include <rex/platform.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/string/text.h>

namespace rex::hid::sdl3 {

namespace {

constexpr u32 kRumbleDurationMs = 0xFFFF;
constexpr size_t kMaxEventsBeforeFlush = 64;

constexpr u8 kSubtypeGamepad = 0x01;
constexpr u8 kSubtypeWheel = 0x02;
constexpr u8 kSubtypeArcadeStick = 0x03;
constexpr u8 kSubtypeFlightStick = 0x04;
constexpr u8 kSubtypeDancePad = 0x05;
constexpr u8 kSubtypeGuitar = 0x06;
constexpr u8 kSubtypeDrumKit = 0x08;
constexpr u8 kSubtypeArcadePad = 0x13;
constexpr u16 kCapsWireless = 0x0002;
constexpr u16 kCapsNoNavigation = 0x0010;
constexpr u16 kSupportedButtons = 0xF3FF | kPadGuide;

Error NotConnected() {
  return Error(ErrorCategory::kNotFound, "the pad disconnected");
}

bool NameContainsCI(const char* name, std::string_view needle) {
  if (!name || needle.empty()) {
    return false;
  }
  const std::string_view haystack(name);
  return std::search(
             haystack.begin(), haystack.end(), needle.begin(), needle.end(), [](char a, char b) {
               return std::tolower(static_cast<unsigned char>(a)) == static_cast<unsigned char>(b);
             }) != haystack.end();
}

u8 SDLTypeToSubtype(SDL_JoystickType type, const char* name) {
  switch (type) {
    case SDL_JOYSTICK_TYPE_GAMEPAD:
      if (NameContainsCI(name, "guitar")) {
        return kSubtypeGuitar;
      }
      if (NameContainsCI(name, "drum")) {
        return kSubtypeDrumKit;
      }
      if (NameContainsCI(name, "wheel")) {
        return kSubtypeWheel;
      }
      if (NameContainsCI(name, "dancepad") || NameContainsCI(name, "dance pad")) {
        return kSubtypeDancePad;
      }
      if (NameContainsCI(name, "flightstick") || NameContainsCI(name, "flight stick") ||
          NameContainsCI(name, "hotas")) {
        return kSubtypeFlightStick;
      }
      if (NameContainsCI(name, "arcadepad") || NameContainsCI(name, "arcade pad")) {
        return kSubtypeArcadePad;
      }
      if (NameContainsCI(name, "arcade")) {
        return kSubtypeArcadeStick;
      }
      return kSubtypeGamepad;
    case SDL_JOYSTICK_TYPE_WHEEL:
      return kSubtypeWheel;
    case SDL_JOYSTICK_TYPE_ARCADE_STICK:
      return kSubtypeArcadeStick;
    case SDL_JOYSTICK_TYPE_FLIGHT_STICK:
      return kSubtypeFlightStick;
    case SDL_JOYSTICK_TYPE_DANCE_PAD:
      return kSubtypeDancePad;
    case SDL_JOYSTICK_TYPE_GUITAR:
      return kSubtypeGuitar;
    case SDL_JOYSTICK_TYPE_DRUM_KIT:
      return kSubtypeDrumKit;
    case SDL_JOYSTICK_TYPE_ARCADE_PAD:
      return kSubtypeArcadePad;
    default:
      return kSubtypeGamepad;
  }
}

u8 GamepadSubtype(SDL_Gamepad* gamepad) {
  return SDLTypeToSubtype(SDL_GetJoystickType(SDL_GetGamepadJoystick(gamepad)),
                          SDL_GetGamepadName(gamepad));
}

PadType ToPadType(SDL_GamepadType type) {
  switch (type) {
    case SDL_GAMEPAD_TYPE_STANDARD:
      return PadType::kStandard;
    case SDL_GAMEPAD_TYPE_XBOX360:
      return PadType::kX360;
    case SDL_GAMEPAD_TYPE_XBOXONE:
      return PadType::kXOne;
    case SDL_GAMEPAD_TYPE_PS3:
      return PadType::kPS3;
    case SDL_GAMEPAD_TYPE_PS4:
      return PadType::kPS4;
    case SDL_GAMEPAD_TYPE_PS5:
      return PadType::kPS5;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
      return PadType::kSwitchPro;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
      return PadType::kSwitchJoyCon;
    default:
      return PadType::kUnknown;
  }
}

i32 GetXInputSlot([[maybe_unused]] SDL_Gamepad* gamepad) {
#if REX_PLATFORM_WIN32
  constexpr i32 kXInputSlotCount = 4;
  const char* path = SDL_GetGamepadPath(gamepad);
  if (path && std::string_view(path).starts_with("XInput#")) {
    const int index = SDL_GetGamepadPlayerIndex(gamepad);
    if (index >= 0 && index < kXInputSlotCount) {
      return index;
    }
  }
#endif
  return -1;
}

}  // namespace

namespace {
full_auto::sdl_origin::DriverTable sdl_origins;
full_auto::sdl_origin::MotionRegistry wii_motion;
full_auto::sdl_origin::WiiSensorService wii_service;
}
extern "C" __declspec(dllexport) bool FullAuto_DescribeSdlOriginV1(
    const void* actual_source,std::uint64_t pad,full_auto::sdl_origin::OriginV1* output) noexcept {
  if(!output)return false;
  try{return sdl_origins.Describe(actual_source,pad,*output);}
  catch(...){return false;}
}

extern "C" __declspec(dllexport) bool FullAuto_ObserveWiiMotionV1(
    const void* source,full_auto::sdl_origin::MotionAccessV1* access) noexcept {
  if(!access)return false;
  try{return wii_motion.Access(source,*access);}catch(...){return false;}
}

extern "C" __declspec(dllexport) bool FullAuto_ObserveWiiMotionTicketV1(
    full_auto::sdl_origin::MotionAccessV1* access) noexcept try {
  using namespace full_auto::sdl_origin;
  if(!access||access->bytes!=sizeof(*access)||access->version!=kMotionApiVersion||
     access->reserved||!access->grant)return false;
  const auto g=access->grant;
  const auto* source=sdl_origins.FindPhysicalBareWii(g.pad,g.connection,g.instance);
  if(!source)return false;
  if(access->operation==MotionOperation::Arm){
    OriginV1 origin{sizeof(OriginV1),kSchema};
    if(!sdl_origins.Describe(source,g.pad,origin)||origin.connection!=g.connection||
       origin.instance!=g.instance)return false;
    (void)wii_motion.Sync(source,origin); // a menu can arm without a guest input poll
    if(!wii_motion.Access(source,*access))return false;
    if(wii_service.Refresh(source,g))return true;
    MotionAccessV1 revoke{sizeof(MotionAccessV1),kMotionApiVersion,MotionOperation::Withdraw,0,g,{}};
    (void)wii_motion.Access(source,revoke);
    return false;
  }
  if(access->operation==MotionOperation::Withdraw){
    if(!wii_motion.Access(source,*access))return false;
    (void)wii_service.Refresh(source,g);
    return true;
  }
  if(access->operation!=MotionOperation::Read||!wii_service.Refresh(source,g))return false;
  return wii_motion.Access(source,*access);
}catch(...){return false;}

extern "C" __declspec(dllexport) bool FullAuto_DescribeWiiSetupSelectionV1(
    std::uint32_t joystick,full_auto::sdl_origin::OriginV1* out) noexcept try {
  return out&&sdl_origins.DescribePhysicalBareWiiInstance(joystick,*out);
}catch(...){return false;}

extern "C" __declspec(dllexport) bool FullAuto_ReadWiiStableIdentityV1(
    full_auto::sdl_origin::WiiIdentityAccess* io) noexcept try {
  using namespace full_auto::sdl_origin;
  if(!io||io->bytes!=sizeof(*io)||io->version!=kWiiIdentityVersion||io->reserved)return false;
  io->serial_bytes=0;io->vendor=io->product=0;io->serial={};
  const auto* host=sdl_origins.FindPhysicalBareWii(io->pad,io->connection,io->instance);
  return host&&wii_service.ReadIdentity(host,*io);
}catch(...){return false;}

extern "C" __declspec(dllexport) bool FullAuto_DescribeWiiIrSelectionV1(
    std::uint32_t joystick,full_auto::sdl_origin::OriginV1* out) noexcept try {
  return out&&sdl_origins.DescribePhysicalWiiInstance(joystick,*out,false);
}catch(...){return false;}

struct SDL3InputDriver::State {
  struct Controller {
    SDL_Gamepad* sdl = nullptr;
    SDL_Haptic* wheel_haptic = nullptr;
    bool wheel = false;
    bool wheel_rumble = false;
    SDL_HapticEffectID centering = -1;
    Uint64 next_centering_ms = 0;
    void RefreshCentering() {
      if (centering < 0 || !SDL_GetKeyboardFocus()) return;
      const Uint64 now = SDL_GetTicks();
      if (now < next_centering_ms) return;
      next_centering_ms = now + 200;
      if (!SDL_RunHapticEffect(wheel_haptic, centering, 1)) {
        SDL_DestroyHapticEffect(wheel_haptic, centering);
        centering = -1;
      }
    }

    bool xbox_trigger_active = false;
    bool ps_trigger_active = false;
    Uint64 feedback_until = 0;
    void StopFeedback() {
      if (ps_trigger_active && sdl) {
        const auto packet = full_auto::DualSenseTriggers(false);
        if (SDL_SendGamepadEffect(sdl, packet.data(), static_cast<int>(packet.size())))
          ps_trigger_active = false;
      }
      if (xbox_trigger_active && sdl) {
        SDL_RumbleGamepadTriggers(sdl, 0, 0, 0);
        xbox_trigger_active = false;
      }
    }
    bool owns_motion_sensor=false;
    void ManageWiiSensor(bool enable) noexcept {
      if(!sdl||!SDL_GamepadConnected(sdl))return;
      if(!enable){
        if(owns_motion_sensor&&SDL_SetGamepadSensorEnabled(sdl,SDL_SENSOR_ACCEL,false))
          owns_motion_sensor=false;
        return;
      }
      if(!SDL_GamepadSensorEnabled(sdl,SDL_SENSOR_ACCEL)&&
         SDL_SetGamepadSensorEnabled(sdl,SDL_SENSOR_ACCEL,true))
        owns_motion_sensor=true; // Never disable another consumer's sensor.
    }
    void Close() {
      ManageWiiSensor(false);
      StopFeedback();
      if (wheel_haptic) {
        if (centering >= 0) SDL_DestroyHapticEffect(wheel_haptic, centering);
        if (wheel_rumble) SDL_StopHapticRumble(wheel_haptic);
        SDL_CloseHaptic(wheel_haptic);
      }
      SDL_CloseGamepad(sdl);
    }
    PadDeviceID id = kInvalidPadDeviceID;
    PadState state;
    u16 presses = 0;
    i32 xinput_slot = -1;
  };

  IDriverContext* context = nullptr;
  std::atomic<u64> revision{1};
  std::atomic<bool> running{false};
  std::atomic<size_t> unflushed{0};

  std::mutex event_mutex;
  std::vector<SDL_Event> pending;

  std::mutex mutex;
  std::vector<Controller> controllers;
  u64 next_id = 1;
  const void* exact_sdl_source{};
  std::uint64_t source_generation{};

  std::atomic<bool> events_up{false};
  std::atomic<bool> gamepad_up{false};
  bool haptic_up = false;

  static bool EventWatch(void* userdata, SDL_Event* event);
  void HandleEvent(const SDL_Event& event);
  std::unique_lock<std::mutex> DrainAndLock();
  void ProcessEventLocked(const SDL_Event& event);
  void OnJoystickAddedLocked(const SDL_Event& event);
  void OnGamepadAddedLocked(const SDL_Event& event);
  void OnGamepadRemovedLocked(const SDL_Event& event);
  void OnAxisLocked(const SDL_Event& event);
  void OnButtonLocked(const SDL_Event& event);
  Controller* FindByInstance(SDL_JoystickID instance);
  Controller* FindByID(PadDeviceID id);
  void Pump() const;
};

bool SDL3InputDriver::State::EventWatch(void* userdata, SDL_Event* event) {
  if (!userdata || !event) {
    return false;
  }
  const auto type = event->type;
  if (type < SDL_EVENT_JOYSTICK_AXIS_MOTION || type >= SDL_EVENT_FINGER_DOWN) {
    return false;
  }
  static_cast<State*>(userdata)->HandleEvent(*event);
  return false;
}

void SDL3InputDriver::State::HandleEvent(const SDL_Event& event) {
  // SDL's queue is never polled and can reach 3.5 MB, so flush it every 64 events.
  if (++unflushed > kMaxEventsBeforeFlush) {
    SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_FINGER_DOWN - 1);
    unflushed = 0;
  }
  if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) {
    ++revision;
  }
  std::lock_guard<std::mutex> guard(event_mutex);
  pending.push_back(event);
}

std::unique_lock<std::mutex> SDL3InputDriver::State::DrainAndLock() {
  std::vector<SDL_Event> events;
  {
    std::lock_guard<std::mutex> guard(event_mutex);
    events.swap(pending);
  }
  std::unique_lock<std::mutex> guard(mutex);
  for (const SDL_Event& event : events) {
    ProcessEventLocked(event);
  }
  return guard;
}

void SDL3InputDriver::State::ProcessEventLocked(const SDL_Event& event) {
  switch (event.type) {
    case SDL_EVENT_JOYSTICK_ADDED:
      OnJoystickAddedLocked(event);
      break;
    case SDL_EVENT_GAMEPAD_ADDED:
      OnGamepadAddedLocked(event);
      break;
    case SDL_EVENT_GAMEPAD_REMOVED:
      OnGamepadRemovedLocked(event);
      break;
    case SDL_EVENT_GAMEPAD_SENSOR_UPDATE: {
      if(event.gsensor.sensor!=SDL_SENSOR_ACCEL)break;
      const auto* exact=FindByInstance(event.gsensor.which);
      if(!exact)break;
      try{wii_motion.Feed(exact_sdl_source,exact->id.value,event.gsensor.which,
            event.gsensor.timestamp,{event.gsensor.data[0],event.gsensor.data[1],event.gsensor.data[2]});}
      catch(...){}
      break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
      OnAxisLocked(event);
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
      OnButtonLocked(event);
      break;
    default:
      break;
  }
}

void SDL3InputDriver::State::OnJoystickAddedLocked(const SDL_Event& event) {
  const SDL_JoystickID id = event.jdevice.which;
  const char* name = SDL_GetJoystickNameForID(id);
  const bool is_gamepad = SDL_IsGamepad(id);
  REXHID_DEBUG("SDL JoystickAdded: \"{}\", VendorID(0x{:04X}), ProductID(0x{:04X}), mapped({})",
               name ? name : "?", SDL_GetJoystickVendorForID(id), SDL_GetJoystickProductForID(id),
               is_gamepad);
  if (!is_gamepad) {
    REXHID_WARN(
        "SDL JoystickAdded: \"{}\" has no gamepad mapping, so it will not be usable. Add "
        "one to the file named by hid.sdl.mappings_file.",
        name ? name : "?");
  }
}

void SDL3InputDriver::State::OnGamepadAddedLocked(const SDL_Event& event) {
  SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which);
  if (!gamepad) {
    REXHID_WARN("SDL: cannot open gamepad: {}", SDL_GetError());
    return;
  }
  Controller controller;
  controller.sdl = gamepad;
  controller.wheel = GamepadSubtype(gamepad) == kSubtypeWheel;
  if (controller.wheel && haptic_up) {
    SDL_Haptic* haptic = SDL_OpenHapticFromJoystick(SDL_GetGamepadJoystick(gamepad));
    if (haptic) {
      // Optional low-strength host centering. The title only sends rumble amplitudes.
      const char* center_enabled = SDL_getenv("FULL_AUTO_WHEEL_CENTERING");
      if (center_enabled && SDL_strcmp(center_enabled, "1") == 0 &&
          (SDL_GetHapticFeatures(haptic) & SDL_HAPTIC_SPRING)) {
        SDL_HapticEffect effect{};
        effect.type = SDL_HAPTIC_SPRING;
        effect.condition.direction.type = SDL_HAPTIC_STEERING_AXIS;
        effect.condition.length = 350;
        effect.condition.right_sat[0] = effect.condition.left_sat[0] = 8192;
        effect.condition.right_coeff[0] = effect.condition.left_coeff[0] = 8192;
        effect.condition.deadband[0] = 2048;
        controller.centering = SDL_CreateHapticEffect(haptic, &effect);
      }
      controller.wheel_rumble = SDL_InitHapticRumble(haptic);
      if (controller.wheel_rumble || controller.centering >= 0) {
        controller.wheel_haptic = haptic;
      } else {
        SDL_CloseHaptic(haptic);
      }
    }
  }
  controller.id = PadDeviceID{next_id++};
  controller.xinput_slot = GetXInputSlot(gamepad);
  REXHID_DEBUG("SDL GamepadAdded: \"{}\", VendorID(0x{:04X}), ProductID(0x{:04X}), slot {}",
               SDL_GetGamepadName(gamepad), SDL_GetGamepadVendor(gamepad),
               SDL_GetGamepadProduct(gamepad), controller.xinput_slot);
  if (controller.xinput_slot < 0 && SDL_GetGamepadPlayerIndex(gamepad) < 0) {
    i32 free_index = 0;
    while (std::ranges::any_of(controllers, [free_index](const Controller& other) {
      return SDL_GetGamepadPlayerIndex(other.sdl) == free_index;
    })) {
      ++free_index;
    }
    SDL_SetGamepadPlayerIndex(gamepad, free_index);
  }
  controllers.push_back(controller);
  try {
    using namespace full_auto::sdl_origin;
    const auto sdl_id=SDL_GetGamepadID(gamepad);
    if(sdl_id>0) {
      auto* joystick=SDL_GetGamepadJoystick(gamepad);
      const auto guid=joystick?SDL_GetJoystickGUID(joystick):SDL_GUID{};
      const bool synthetic=SDL_IsJoystickVirtual(sdl_id);
      const auto protocols=WiiHidApiScope(SDL_GetGamepadVendor(gamepad),SDL_GetGamepadProduct(gamepad),
                                        guid.data[14],guid.data[15],synthetic);
      const auto flags=(SDL_GamepadHasSensor(gamepad,SDL_SENSOR_ACCEL)?Motion:0u)|
          (synthetic?HasVirtualTransport:0u)|(controller.wheel?Wheel:0u)|protocols;
      (void)sdl_origins.Announce(exact_sdl_source,source_generation,
          {sizeof(OriginV1),kSchema,0,controller.id.value,static_cast<std::uint32_t>(sdl_id),
           static_cast<std::uint32_t>(SDL_GetGamepadType(gamepad)),flags,
           SDL_GetGamepadVendor(gamepad),SDL_GetGamepadProduct(gamepad)});
    }
  } catch(...) {} // Optional diagnostics cannot disturb stock controller discovery.

}

void SDL3InputDriver::State::OnGamepadRemovedLocked(const SDL_Event& event) {
  Controller* controller = FindByInstance(event.gdevice.which);
  if (!controller) {
    REXHID_WARN("SDL GamepadRemoved: ignored, instance {} not in use.", event.gdevice.which);
    return;
  }
  wii_motion.Removed(exact_sdl_source,controller->id.value);
  sdl_origins.Remove(exact_sdl_source,source_generation,controller->id.value);
  controller->Close();
  controllers.erase(controllers.begin() + (controller - controllers.data()));
}

void SDL3InputDriver::State::OnAxisLocked(const SDL_Event& event) {
  Controller* controller = FindByInstance(event.gaxis.which);
  if (!controller) {
    return;
  }
  PadState& pad = controller->state;
  switch (event.gaxis.axis) {
    case SDL_GAMEPAD_AXIS_LEFTX:
      pad.thumb_lx = event.gaxis.value;
      break;
    case SDL_GAMEPAD_AXIS_LEFTY:
      pad.thumb_ly = static_cast<i16>(~event.gaxis.value);
      break;
    case SDL_GAMEPAD_AXIS_RIGHTX:
      pad.thumb_rx = event.gaxis.value;
      break;
    case SDL_GAMEPAD_AXIS_RIGHTY:
      pad.thumb_ry = static_cast<i16>(~event.gaxis.value);
      break;
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
      pad.left_trigger = static_cast<u8>(event.gaxis.value >> 7);
      break;
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
      pad.right_trigger = static_cast<u8>(event.gaxis.value >> 7);
      break;
    default:
      break;
  }
}

void SDL3InputDriver::State::OnButtonLocked(const SDL_Event& event) {
  static constexpr std::array<u16, 21> kButtonLookup = {
      kPadA,
      kPadB,
      kPadX,
      kPadY,
      kPadBack,
      kPadGuide,
      kPadStart,
      kPadLeftThumb,
      kPadRightThumb,
      kPadLeftShoulder,
      kPadRightShoulder,
      kPadDPadUp,
      kPadDPadDown,
      kPadDPadLeft,
      kPadDPadRight,
      kPadGuide,
      kPadY,
      kPadB,
      kPadX,
      kPadA,
      kPadGuide,
  };
  static_assert(SDL_GAMEPAD_BUTTON_SOUTH == 0);
  static_assert(SDL_GAMEPAD_BUTTON_DPAD_RIGHT == 14);

  Controller* controller = FindByInstance(event.gbutton.which);
  if (!controller || event.gbutton.button >= kButtonLookup.size()) {
    return;
  }
  const u16 bit = kButtonLookup[event.gbutton.button];
  if (event.gbutton.down) {
    controller->state.buttons = static_cast<u16>(controller->state.buttons | bit);
    controller->presses = static_cast<u16>(controller->presses | bit);
  } else {
    controller->state.buttons = static_cast<u16>(controller->state.buttons & ~bit);
  }
}

SDL3InputDriver::State::Controller* SDL3InputDriver::State::FindByInstance(
    SDL_JoystickID instance) {
  for (Controller& controller : controllers) {
    if (SDL_GetJoystickID(SDL_GetGamepadJoystick(controller.sdl)) == instance) {
      return &controller;
    }
  }
  return nullptr;
}

SDL3InputDriver::State::Controller* SDL3InputDriver::State::FindByID(PadDeviceID id) {
  for (Controller& controller : controllers) {
    if (controller.id == id) {
      return &controller;
    }
  }
  return nullptr;
}

void SDL3InputDriver::State::Pump() const {
  if (!running || !events_up) {
    return;
  }
  // The title reads input many times a frame; a window message per read cost a large share of its
  // main thread. 2 ms is still far quicker than the title looks at the result.
  static std::atomic<uint64_t> pumped{0};
  const uint64_t now = SDL_GetTicksNS();
  uint64_t last = pumped.load(std::memory_order_relaxed);
  if (now - last < 2000000 || !pumped.compare_exchange_strong(last, now)) return;
  // Nightly 98d64e9e avoids a synchronous UI/input-system mutex deadlock.
  context->PostToUIThread([] { SDL_PumpEvents(); });
  SDL_UpdateJoysticks();
}

SDL3InputDriver::SDL3InputDriver() : SettingOwner("hid.sdl") {}

std::string_view SDL3InputDriver::GetName() const {
  return "sdl3";
}

Result<void> SDL3InputDriver::Initialize(IDriverContext& context) {
  REX_TRY_VOID(context.GetSettingsRegistry().Register(*this));

  state_ = std::make_shared<State>();
  state_->context = &context;
  state_->exact_sdl_source=static_cast<const IInputDriver*>(this);
  try{state_->source_generation=sdl_origins.Start(state_->exact_sdl_source);}catch(...){}
  state_->running = true;

  std::filesystem::path mappings = mappings_file.Get();
  const Result<void> ran =
      context.RunOnUIThread([state = state_, mappings = std::move(mappings)]() {
        if (!state->running) {
          return;
        }
        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        if (!SDL_InitSubSystem(SDL_INIT_EVENTS)) {
          REXHID_ERROR("SDL: failed to init events subsystem: {}", SDL_GetError());
          return;
        }
        state->events_up = true;
        state->pending.reserve(64);
        SDL_AddEventWatch(&State::EventWatch, state.get());

        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
          REXHID_ERROR("SDL: failed to init gamepad subsystem: {}", SDL_GetError());
          return;
        }
        state->haptic_up = SDL_InitSubSystem(SDL_INIT_HAPTIC);
        state->gamepad_up = true;
        ++state->revision;

        if (!mappings.empty()) {
          std::filesystem::path path =
              mappings.is_relative()
                  ? rex::detail::ResolveSettingPath(std::filesystem::path("{app.root}")) / mappings
                  : mappings;
          // A resolved setting path uses '/' and the join adds the native separator. The log
          // line and SDL get the native form.
          path.make_preferred();
          // SDL reads file names as UTF-8.
          const std::string file_name = rex::string::PathToUTF8(path);
          std::error_code exists_ec;
          if (!std::filesystem::exists(path, exists_ec)) {
            REXHID_WARN("SDL GameControllerDB: file '{}' does not exist{}.", file_name,
                        exists_ec ? ", " + exists_ec.message() : std::string());
          } else {
            const int count = SDL_AddGamepadMappingsFromFile(file_name.c_str());
            if (count < 0) {
              REXHID_ERROR("SDL GameControllerDB: error loading file '{}': {}.", file_name,
                           SDL_GetError());
            } else {
              REXHID_INFO("SDL GameControllerDB: loaded {} mappings.", count);
            }
          }
        }
        REXHID_INFO("SDL input driver initialized");
      });
  if (!ran) {
    wii_motion.Stop(state_->exact_sdl_source);
    sdl_origins.Stop(state_->exact_sdl_source,state_->source_generation);
    state_->running = false;
    state_.reset();
    context.GetSettingsRegistry().Unregister(*this);
    return ran;
  }
  try {
    (void)wii_service.Start(state_->exact_sdl_source,state_->source_generation,state_,
        +[](void* opaque,const full_auto::sdl_origin::MotionGrant& grant)noexcept -> bool {
          using namespace full_auto::sdl_origin;
          try {
            auto& owned=*static_cast<State*>(opaque);
            if(!owned.running||!owned.gamepad_up)return false;
            auto guard=owned.DrainAndLock();
            if(!owned.running||!owned.gamepad_up)return false;
            OriginV1 d{sizeof(OriginV1),kSchema};
            const auto source=owned.exact_sdl_source;
            if(!sdl_origins.Describe(source,grant.pad,d)||d.connection!=grant.connection||
               d.instance!=grant.instance)return false;
            auto* c=owned.FindByInstance(grant.instance);
            if(!c||c->id.value!=grant.pad||!c->sdl||!SDL_GamepadConnected(c->sdl))return false;
            auto* joy=SDL_GetGamepadJoystick(c->sdl);
            const auto guid=joy?SDL_GetJoystickGUID(joy):SDL_GUID{};
            const auto mode=WiiHidApiScope(SDL_GetGamepadVendor(c->sdl),SDL_GetGamepadProduct(c->sdl),
                                         guid.data[14],guid.data[15],SDL_IsJoystickVirtual(grant.instance));
            if(sdl_origins.RefreshWii(source,owned.source_generation,grant.pad,mode))++owned.revision;
            OriginV1 current{sizeof(OriginV1),kSchema};
            const bool enabled=sdl_origins.Describe(source,grant.pad,current)&&wii_motion.Sync(source,current);
            c->ManageWiiSensor(enabled);
            if(!enabled)return false;
            return current.connection==grant.connection&&SDL_GamepadSensorEnabled(c->sdl,SDL_SENSOR_ACCEL);
          }catch(...){return false;}
        },
        +[](void* opaque,full_auto::sdl_origin::WiiIdentityAccess& io)noexcept -> bool {
          using namespace full_auto::sdl_origin;
          try {
            auto& owned=*static_cast<State*>(opaque);
            if(!owned.running||!owned.gamepad_up)return false;
            auto guard=owned.DrainAndLock();
            if(!owned.running||!owned.gamepad_up)return false;
            OriginV1 d{sizeof(OriginV1),kSchema};
            if(!sdl_origins.Describe(owned.exact_sdl_source,io.pad,d)||d.connection!=io.connection||
               d.instance!=io.instance||(d.capabilities&(Motion|kWiiScopeMask|HasVirtualTransport))!=(Motion|WiiBare))return false;
            auto* c=owned.FindByInstance(io.instance);
            if(!c||c->id.value!=io.pad||!c->sdl||!SDL_GamepadConnected(c->sdl))return false;
            const auto joy=SDL_GetGamepadJoystick(c->sdl);
            const auto guid=joy?SDL_GetJoystickGUID(joy):SDL_GUID{};
            const auto mode=WiiHidApiScope(d.vendor,d.product,guid.data[14],guid.data[15],SDL_IsJoystickVirtual(io.instance));
            if(mode!=WiiBare)return false;
            const char* serial=SDL_GetGamepadSerial(c->sdl);
            if(!serial)return false;
            std::size_t n=0;
            while(n<=io.serial.size()&&serial[n]){
              const auto ch=static_cast<unsigned char>(serial[n]);
              if(ch<32||ch>=127)return false;
              ++n;
            }
            if(n<4||n>io.serial.size())return false;
            std::copy_n(serial,n,io.serial.data());
            io.serial_bytes=static_cast<std::uint8_t>(n);io.vendor=d.vendor;io.product=d.product;
            return true;
          }catch(...){return false;}
        });
  }catch(...){} // optional Wii support cannot break normal SDL initialization
  return {};
}

void SDL3InputDriver::Shutdown() {
  if (!state_) {
    return;
  }
  state_->running = false;
  try{wii_service.Stop(state_->exact_sdl_source,state_->source_generation);}catch(...){}
  full_auto::wheel::FullAuto_ReleaseRawAccessoriesV1(state_->exact_sdl_source);
  wii_motion.Stop(state_->exact_sdl_source);
  sdl_origins.Stop(state_->exact_sdl_source,state_->source_generation);
  state_->running = false;
  state_->context->GetSettingsRegistry().Unregister(*this);
  std::shared_ptr<State> state = std::move(state_);
  const Result<void> ran = state->context->RunOnUIThread([state]() {
    {
      std::lock_guard<std::mutex> guard(state->mutex);
      for (State::Controller& controller : state->controllers) {
        controller.Close();
      }
      state->controllers.clear();
    }
    if (state->haptic_up) {
      SDL_QuitSubSystem(SDL_INIT_HAPTIC);
      state->haptic_up = false;
    }
    if (state->gamepad_up) {
      SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
      state->gamepad_up = false;
    }
    if (state->events_up) {
      SDL_RemoveEventWatch(&State::EventWatch, state.get());
      SDL_QuitSubSystem(SDL_INIT_EVENTS);
      state->events_up = false;
    }
  });
  if (!ran) {
    if (state->events_up) {
      SDL_RemoveEventWatch(&State::EventWatch, state.get());
      state->events_up = false;
    }
    REXHID_WARN("SDL input was not stopped, {}", ran.error().message);
  }
}

u64 SDL3InputDriver::GetDeviceRevision() const {
  if (!state_) {
    return 0;
  }
  state_->Pump();
  return state_->revision.load();
}

void SDL3InputDriver::EnumerateDevices(std::vector<PadDevice>& out) {
  out.clear();
  if (!state_ || !state_->gamepad_up) {
    return;
  }
  state_->Pump();
  auto guard = state_->DrainAndLock();
  for (const State::Controller& controller : state_->controllers) {
    SDL_Gamepad* sdl = controller.sdl;
    PadDevice device;
    device.id = controller.id;
    const char* name = SDL_GetGamepadName(sdl);
    device.name = name ? name : "";
    device.info.type = ToPadType(SDL_GetGamepadType(sdl));
    device.info.vendor = SDL_GetGamepadVendor(sdl);
    device.info.product = SDL_GetGamepadProduct(sdl);
    device.identity.xinput_slot = controller.xinput_slot;
    device.identity.vendor = device.info.vendor;
    device.identity.product = device.info.product;
    const char* serial = SDL_GetGamepadSerial(sdl);
    device.identity.serial = serial ? serial : "";
    out.push_back(std::move(device));
  }
}

Result<PadState> SDL3InputDriver::GetDeviceState(PadDeviceID id) {
  if (!state_ || !state_->gamepad_up) {
    return std::unexpected(NotConnected());
  }
  state_->Pump();
  auto guard = state_->DrainAndLock();
  State::Controller* controller = state_->FindByID(id);
  if (!controller) {
    return std::unexpected(NotConnected());
  }
  // Only the known physical Wii family needs this bounded device-mode check.
  // Retire the previous connection grant before exposing its new button map.
  if(const auto sdl=controller->sdl;sdl&&SDL_GetGamepadVendor(sdl)==0x057e) {
    const auto prod=SDL_GetGamepadProduct(sdl);
    if(prod==0x0306||prod==0x0330) {
      auto* joystick=SDL_GetGamepadJoystick(sdl);
      const auto guid=joystick?SDL_GetJoystickGUID(joystick):SDL_GUID{};
      const bool synthetic=SDL_IsJoystickVirtual(SDL_GetGamepadID(sdl));
      const auto mode=full_auto::sdl_origin::WiiHidApiScope(0x057e,prod,guid.data[14],guid.data[15],synthetic);
      try {
        if(sdl_origins.RefreshWii(state_->exact_sdl_source,state_->source_generation,id.value,mode))
           ++state_->revision;
        const auto scope=state_->exact_sdl_source;
        using namespace full_auto::sdl_origin;
        OriginV1 descriptor{sizeof(OriginV1),kSchema};
        const bool active=sdl_origins.Describe(scope,id.value,descriptor)&&wii_motion.Sync(scope,descriptor);
        controller->ManageWiiSensor(active);
      } catch(...) {}
    }
  }
  controller->RefreshCentering();
  if (controller->wheel) return controller->state;
  if (!SDL_GetKeyboardFocus() || SDL_GetTicks() >= controller->feedback_until) {
    controller->StopFeedback();
  }
  auto pad = controller->state;
  full_auto::ApplyLeftStickDeadzone(pad.thumb_lx, pad.thumb_ly,
                                  full_auto_left_stick_deadzone.Get());
  return pad;
}

u16 SDL3InputDriver::TakeDevicePresses(PadDeviceID id) {
  if (!state_ || !state_->gamepad_up) {
    return 0;
  }
  auto guard = state_->DrainAndLock();
  State::Controller* controller = state_->FindByID(id);
  if (!controller) {
    return 0;
  }
  return std::exchange(controller->presses, u16{0});
}

Result<PadCapabilities> SDL3InputDriver::GetDeviceCapabilities(PadDeviceID id) {
  if (!state_ || !state_->gamepad_up) {
    return std::unexpected(NotConnected());
  }
  state_->Pump();
  auto guard = state_->DrainAndLock();
  const State::Controller* controller = state_->FindByID(id);
  if (!controller) {
    return std::unexpected(NotConnected());
  }

  SDL_Gamepad* sdl = controller->sdl;
  SDL_Joystick* joystick = SDL_GetGamepadJoystick(sdl);
  u16 flags = 0;
  if (SDL_GetJoystickConnectionState(joystick) == SDL_JOYSTICK_CONNECTION_WIRELESS) {
    flags |= kCapsWireless;
  } else {
    const SDL_PowerState power = SDL_GetJoystickPowerInfo(joystick, nullptr);
    if (power == SDL_POWERSTATE_ON_BATTERY || power == SDL_POWERSTATE_CHARGING ||
        power == SDL_POWERSTATE_CHARGED) {
      flags |= kCapsWireless;
    }
  }
  static constexpr std::array<SDL_GamepadButton, 6> kNavButtons = {
      SDL_GAMEPAD_BUTTON_START,     SDL_GAMEPAD_BUTTON_BACK,      SDL_GAMEPAD_BUTTON_DPAD_UP,
      SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
  };
  for (SDL_GamepadButton button : kNavButtons) {
    if (!SDL_GamepadHasButton(sdl, button)) {
      flags |= kCapsNoNavigation;
      break;
    }
  }

  PadCapabilities caps;
  caps.subtype = GamepadSubtype(sdl);
  caps.flags = flags;
  caps.supported.buttons = kSupportedButtons;
  caps.supported.left_trigger = 0xFF;
  caps.supported.right_trigger = 0xFF;
  caps.supported.thumb_lx = static_cast<i16>(0xFFFFu);
  caps.supported.thumb_ly = static_cast<i16>(0xFFFFu);
  caps.supported.thumb_rx = static_cast<i16>(0xFFFFu);
  caps.supported.thumb_ry = static_cast<i16>(0xFFFFu);
  caps.motors.left_motor = 0xFFFF;
  caps.motors.right_motor = 0xFFFF;
  return caps;
}

Result<void> SDL3InputDriver::SetDeviceVibration(PadDeviceID id, const PadVibration& vibration) {
  if (!state_ || !state_->gamepad_up) {
    return std::unexpected(NotConnected());
  }
  state_->Pump();
  auto guard = state_->DrainAndLock();
  State::Controller* controller = state_->FindByID(id);
  if (!controller) {
    return std::unexpected(NotConnected());
  }
  if (!controller->wheel) {
    if (!full_auto_enhanced_feedback.Get() || !SDL_GetKeyboardFocus() ||
        (vibration.left_motor == 0 && vibration.right_motor == 0)) {
      controller->StopFeedback();
    } else {
      const auto vid = SDL_GetGamepadVendor(controller->sdl);
      const auto pid = SDL_GetGamepadProduct(controller->sdl);
      const auto props = SDL_GetGamepadProperties(controller->sdl);
      if (vid == 0x045E && (pid == 0x0B12 || pid == 0x0B13) &&
          SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false)) {
        controller->feedback_until = SDL_GetTicks() + 100;
        if (SDL_RumbleGamepadTriggers(controller->sdl, vibration.left_motor / 4,
                                      vibration.right_motor / 4, 100))
          controller->xbox_trigger_active = true;
      } else if (vid == 0x054C && pid == 0x0CE6 &&
                 SDL_GetGamepadType(controller->sdl) == SDL_GAMEPAD_TYPE_PS5) {
        controller->feedback_until = SDL_GetTicks() + 100;
        if (!controller->ps_trigger_active) {
          const auto packet = full_auto::DualSenseTriggers(true);
          controller->ps_trigger_active = SDL_SendGamepadEffect(
              controller->sdl, packet.data(), static_cast<int>(packet.size()));
        }
      }
    }
    if (!SDL_RumbleGamepad(controller->sdl, vibration.left_motor, vibration.right_motor,
                           kRumbleDurationMs)) {
      return Err(ErrorCategory::kPlatform, "the pad refused the vibration");
    }
    return {};
  }
  // The title submits two unsigned rumble amplitudes, not directional torque.
  // Prefer SDL's mapped rumble and use the wheel's haptic actuator as a fallback.
  constexpr u32 kWheelRumbleMs = 500;
  const auto amplitude = std::max(vibration.left_motor, vibration.right_motor);
  if (amplitude == 0) {
    SDL_RumbleGamepad(controller->sdl, 0, 0, 0);
    if (controller->wheel_rumble) {
      SDL_StopHapticRumble(controller->wheel_haptic);
    }
    return {};
  }
  if (SDL_RumbleGamepad(controller->sdl, vibration.left_motor, vibration.right_motor,
                        kWheelRumbleMs) ||
      (controller->wheel_rumble &&
       SDL_PlayHapticRumble(controller->wheel_haptic, float(amplitude) / 65535.0f,
                            kWheelRumbleMs))) {
    return {};
  }
  return Err(ErrorCategory::kPlatform, "the wheel refused the vibration");
}

Result<void> SDL3InputProvider::Connect(IInterfaceFactory&) {
  rex::memory::SetTagName(rex::hid::kHID, "HID");
  return {};
}

namespace {

std::unique_ptr<IDriver> CreateSDL3() {
  return std::make_unique<SDL3InputDriver>();
}

constexpr std::array<DriverRegistration, 1> kDrivers = {
    DriverRegistration{DriverType::kInput, "sdl3", {}, &CreateSDL3}};

}  // namespace

std::span<const DriverRegistration> SDL3InputProvider::GetDrivers() const {
  return kDrivers;
}

}  // namespace rex::hid::sdl3

REX_DECLARE_MODULE(rex::hid::sdl3::SDL3InputProvider)

#include "raw_accessory_exports.inc"
