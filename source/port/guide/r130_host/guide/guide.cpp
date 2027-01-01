#include "full_auto_home_glyph_origin.h"
#include "full_auto_home_pretyped.h"
#include "garage_local_readout.h"
#ifdef _WIN32
#include "native_car_prompt_ui_publisher.h"
#include "native_footer_wire_policy.h"
#include "art/native_car_authored_badges.h"
#endif
#include "achievement-toast-pointer.h"
#include "achievement_art.h"
#include "full_auto_native_achievements.h"
#include "music_guide_registration.h"
#include "full_auto_soundtrack.h"
#include "guide.h"
#include "cross_game_api.h"
#include "uno_cross_game.h"
#include "lang/guide_lang_ui.h"
#include "local_race_card_port.h"
#include "stock_record_app_link.h"
#include "manual_wheel_title.h"
#include "wheel_setup_view.h"
#include "full_auto_wii_ui.h"
#include <SDL3/SDL.h>
#include "wii_guide_calibration_owner.h"
#include "wii_ir_guide_viewport.h"
#include "wii_guide_hit_latch.h"
#include "wii_glove_cursor.h"
#include "steam_trackpad_sdl.h"
#include "steam_pointer_scope.h"
#include "challenge_display_cards.h"
#include "full_auto_version_gate.h"
#include "full_auto_crash.h"

#include <algorithm>
#include <atomic>
#include <array>
#include <charconv>
#include <chrono>
#include <rex/app/app.h>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <cfloat>
#include <cstring>
#include <deque>
#include <fstream>
#include <filesystem>
#include <format>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <limits>
#include <span>
#include <ranges>
#include <set>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include <vector>

#include <imgui.h>

#include "uno_message_privacy.h"
#include "uno_name_filter.h"
#include "uno_public_profile.h"
#include "uno_gamer_zone.h"
#include "uno_sent_requests.h"
#include "voice_chat.h"
#include <nlohmann/json.hpp>
#include <rex/input_keys.h>
#include <rex/hid/input_system.h>
#include <rex/gpu/graphics_system.h>
#include <rex/kernel/title_runtime.h>
#include <rex/kernel/title_paths.h>
#include <rex/logging/log_category.h>
#include <rex/path_settings.h>
#include <rex/platform/process.h>
#include <rex/settings_registry.h>
#include <rex/string/text.h>
#include <rex/ui/ui_system.h>
#include <rex/xam/achievement_manager.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <ctime>
#endif

#include "account_age.h"
#include "settings_profile.h"
#include "playtime_windows.h"
#include "stock_record_app_link.h"
#include "recent_players.h"
#include "backend.h"
#include "guest_bridge.h"
#include "native_mouse.h"
namespace full_auto { bool CopyLockedCarHoverQuad(float (&out)[8]); bool LobbyListShown(); }
#include "full_auto_ticker_model.h"
#include "uno_country_flags.h"
#include "async_owned_mod_catalog.h"
#include "local_media_root.h"
#include "challenge_home_pair_layout.h"
#include "guide_shell.h"
#include "home_challenge_preview_focus.h"
#include "full_auto_retro_prompt_cache.h"
#include "uno_keyboard_icons.h"
#include "guide_texture.h"
#include "theme_art.h"
#include "uno_themes.h"
#include "uno_guide_audio.h"
#include "full_auto_platform_icons.inc"
#include "full_auto_founders.h"
#include "full_auto_career.h"
#include "full_auto_car_paint.h"
#include "launcher_scores.h"
#include "recomp_credits.h"
#include "uno_shared_toasts.h"
#ifdef _WIN32
#include "full_auto_obs_post_countdown.h"
#include "discord_desktop_presence.h"
#include "discord_activity_runtime.h"
#include "discord_privacy_lifecycle.h"
#include <thread>
#endif
#include <imgui_internal.h>
#include <unordered_set>
#include "live.h"
#include "live_sessions.h"
#include "live_stats.h"
#include "online.h"
#include "racer_keyboard.h"

#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
#include <rl_achievements.h>
#endif

namespace full_auto {
namespace {
#include "full_auto_settings.inc"
constexpr char kOverlayName[] = "rexliveless";
std::atomic<std::uint64_t> guide_title_epoch{1};
std::uint64_t GuideTitleEpoch() { return guide_title_epoch.load(std::memory_order_acquire); }
#ifdef _WIN32
menu::NativeCarPromptUiPublisher car_badge_publisher;
struct KeyboardTransitionPaint {
  std::mutex mutex;
  uint64_t window{},title{},bindings{},updated{},expires{};
  void Clear() {
    const std::lock_guard lock(mutex);
    window=title=bindings=updated=expires=0;
  }
  void Publish(uint64_t next_window,uint64_t next_title,uint64_t next_bindings,
               uint64_t now,bool fresh_input) {
    const std::lock_guard lock(mutex);
    if(window!=next_window||title!=next_title||bindings!=next_bindings||now<updated)expires=0;
    window=next_window;title=next_title;bindings=next_bindings;updated=now;
    if(fresh_input&&now<UINT64_MAX-1850)expires=now+1850;
  }
  bool Check(uint64_t want_window,uint64_t want_title,uint64_t want_bindings,uint64_t now) {
    const std::lock_guard lock(mutex);
    return window&&window==want_window&&title&&title==want_title&&bindings&&bindings==want_bindings&&
      updated&&updated<=now&&now-updated<=110&&expires&&now<=expires;
  }
};
KeyboardTransitionPaint transition_paint;
bool pause_main_last_live_scope{};
menu::CarPromptBindingRevision car_badge_bindings;
std::uint64_t car_badge_read_ms{};
constexpr std::uint64_t kCarBadgeCatalog=0xc13de312a8366427ull;
// Every menu without its own prompt scope. The renderer recognizes each stock
// button by its exact pixels, so art is only replaced where that button is drawn.
constexpr std::uint64_t kAnyMenuScene=(std::uint64_t{1}<<61)-2u;
static_assert(!menu::IsExtendedFooterScene(kAnyMenuScene)&&menu::ScopedNativeFooterMask(kAnyMenuScene)==31u);
menu::NativeFaceLabel CarBadgeFace(int n) {
  switch(n) {
  case SDL_GAMEPAD_BUTTON_LABEL_A:return menu::NativeFaceLabel::a;
  case SDL_GAMEPAD_BUTTON_LABEL_B:return menu::NativeFaceLabel::b;
  case SDL_GAMEPAD_BUTTON_LABEL_X:return menu::NativeFaceLabel::x;
  case SDL_GAMEPAD_BUTTON_LABEL_Y:return menu::NativeFaceLabel::y;
  default:return menu::NativeFaceLabel::unknown;
  }
}
void PublishNativeCarBadges(rex::ui::IUISystem& ui,const uno_keyboard::PadStyle& style,
     std::uint64_t pad,std::uint64_t buttons,bool key,bool mouse,bool keyboard_selected,
     bool guide_visible,bool retro_override) {
  // Behind the open Guide the last buttons stay on screen; its input is not theirs. The same
  // while the window is in the background (Alt+Tab): controller art must not flash up.
  if(guide_visible||!ui.IsFocused()){buttons=0;key=mouse=false;}
  if((ui.IsExclusiveInputActive()&&!guide_visible)||retro_override){
    home_pretyped::Intent(false,false,0,0,0);
    pause_main_last_live_scope=false;
    transition_paint.Clear();car_badge_publisher.Reset();return;
  }
  const auto now=static_cast<std::uint64_t>(GetTickCount64());
  if(!car_badge_read_ms||now-car_badge_read_ms>=120){
    car_badge_bindings.Refresh([](std::string_view name)->std::optional<std::string>{
      const auto it=REX_SETTINGS().Find(name);
      if(!it)return std::nullopt;
      return std::string((*it)->GetText());
    });
    car_badge_read_ms=now;
  }
  const auto title_epoch=GuideTitleEpoch(), bind_epoch=car_badge_bindings.Generation();
  const auto win=ui.GetNativeWindow();
  const auto actual_hwnd=win&&win->type==rex::NativeWindow::Type::kWin32&&win->window?reinterpret_cast<std::uint64_t>(win->window):0;
  home_pretyped::Intent(keyboard_selected,key||mouse,title_epoch,actual_hwnd,bind_epoch);
  if(keyboard_selected)home_pretyped::Labels(bind_epoch,car_badge_bindings.Label(menu::CarPromptRole::accept),car_badge_bindings.Label(menu::CarPromptRole::settings));
  if(keyboard_selected&&IsFullAutoFrontEndPaintActive()&&win&&win->type==rex::NativeWindow::Type::kWin32&&win->window){
    transition_paint.Publish(reinterpret_cast<uint64_t>(win->window),title_epoch,bind_epoch,now,key||mouse);
  }else transition_paint.Clear();
  const auto car=SampleCarNativePromptScope(ui,title_epoch,bind_epoch);
  const auto setup=SampleTrackNativePromptScope(ui,title_epoch,bind_epoch);
  const auto track_parent_hint=SampleTrackParentHintNativePromptScope(ui,title_epoch,bind_epoch);
  const auto loadout=SampleLoadoutNativePromptScope(ui,title_epoch,bind_epoch);
  const auto race_settings=SamplePauseSettingsNativePromptScope(ui,title_epoch,bind_epoch);
  const auto arcade_back=SampleArcadeBackNativePromptScope(ui,title_epoch,bind_epoch);
  const auto pause_main=SamplePauseMainSelectNativePromptScope(ui,title_epoch,bind_epoch);
  const auto home=SampleHomeNativePromptScope(ui,title_epoch,bind_epoch);
  const auto owners=unsigned(bool(home))+unsigned(bool(car))+unsigned(bool(setup))+unsigned(bool(track_parent_hint))+unsigned(bool(loadout))+
     unsigned(bool(race_settings))+unsigned(bool(arcade_back))+unsigned(bool(pause_main));
  if(owners==0&&!guide_visible&&pause_main_last_live_scope&&
     car_badge_publisher.MaskForMissingDraw(now,title_epoch,bind_epoch))return;
  std::optional<menu::NativePromptScope> any_menu;
  if(owners==0&&actual_hwnd)any_menu=menu::NativePromptScope{title_epoch,kAnyMenuScene,actual_hwnd,1,bind_epoch,1};
  if(owners>1||(owners==0&&!any_menu)){
    pause_main_last_live_scope=false;car_badge_publisher.Reset();return;
  }
  pause_main_last_live_scope=pause_main.has_value();
  const auto scope=car?car:setup?setup:track_parent_hint?track_parent_hint:loadout?loadout:race_settings?race_settings:arcade_back?arcade_back:pause_main?pause_main:home?home:any_menu;
  using Family=uno_keyboard::PadFamily;
  const auto family=style.family==Family::kPlayStation?menu::PromptDeviceFamily::playstation:
                    style.family==Family::kSwitch?menu::PromptDeviceFamily::nintendo:
                    style.family==Family::kSteamController?menu::PromptDeviceFamily::steam:
                    menu::PromptDeviceFamily::xbox;
  std::array<menu::NativeFaceLabel,4> labels{};
  for(unsigned i=0;i<labels.size();++i)labels[i]=CarBadgeFace(style.face_labels[i]);
  car_badge_publisher.Publish({{*scope,pad,buttons,family,key,mouse,true,false},
      labels,car_badge_bindings,scope->scene,kCarBadgeCatalog,keyboard_selected},now);
  if(home&&keyboard_selected&&car_badge_publisher.KeyboardPublishedFor(*home,now))
    home_pretyped::TypedUiPublished(title_epoch,actual_hwnd,bind_epoch,home->focus);
}
#endif

// Up on the first row goes to the last one and down on the last to the first. Call inside a list's window.
void LoopMenu() { ImGui::NavMoveRequestTryWrapping(ImGui::GetCurrentWindow(), ImGuiNavMoveFlags_LoopY); }

// One highlight: when the mouse moves onto a row, keyboard and pad focus move there with it.
void FollowMouse(const ImGuiIO& io) {
  ImGuiContext& g = *ImGui::GetCurrentContext();
  const ImGuiID id = g.HoveredIdPreviousFrame;
  if ((io.MouseDelta.x == 0.f && io.MouseDelta.y == 0.f) || !g.HoveredWindow || !id || id == g.NavId || g.ActiveId) return;
  g.NavWindow = g.HoveredWindow;
  ImGui::SetNavID(id, ImGuiNavLayer_Main, g.HoveredWindow->NavRootFocusScopeId, ImRect());
}

constexpr char kClockName[] = "full_auto_clock";
bool guide_owns_clock = false;  // UI thread; avoid the second HUD clock over the Guide.
class FullAutoHudSettings final : public rex::SettingOwner {
 public:
  FullAutoHudSettings() : SettingOwner("full_auto") {}
  REX_SETTING(bool, show_cosmetics, true, "Show optional cosmetic previews");
  REX_SETTING(std::string, native_prompt_family, "auto", "Native menu prompt artwork preset, applies on next launch");
  REX_SETTING(std::string, steam_trackpad, "right", "Steam Controller pointer: right, left, steam-input, or off");
  REX_SETTING(bool, streamer_mode, false, "Hide message, invite and friend pop-ups");  // Hide Notifications
  REX_SETTING(bool, discord_presence, true, "Show public menu, lobby or race activity in Discord when verified");
  REX_SETTING(bool, show_fps, true, "Show a small FPS counter next to the clock");
  REX_SETTING(bool, show_clock, true, "Show the clock in the top-right corner");
  REX_SETTING(bool, show_active_matches, true, "Show the active match count at the main menu");
  REX_SETTING(bool, show_news, true, "Show the message of the day at the main menu");
  REX_SETTING(bool, show_credits, true, "Show the creator and thanks lines at the main menu");
  REX_SETTING(bool, show_ticker, true, "Show the scrolling ticker beside the clock");
  REX_SETTING(bool, show_challenges, true, "Show the challenge cards at the main menu");
  REX_SETTING(bool, show_unlock_notifications, true, "Show achievement and unlock pop-ups");
  REX_SETTING(bool, wii_ir_pointing, true, "Use a calibrated Wii Remote as a Guide pointer");
  REX_SETTING(bool, wii_tilt_steering, true, "Use a calibrated Wii Remote as a steering wheel in local solo races");
  REX_SETTING(bool, manual_wheel_transmission, true,
              "Use supported racing wheel paddles for the original manual transmission");
  REX_SETTING(std::string, guide_key, "Backtick", "Keyboard shortcut for the RexLiveless Guide");
};
FullAutoHudSettings hud_settings;
#ifdef _WIN32
#endif
rex::gpu::IGraphicsSystem* hud_graphics = nullptr;
rex::hid::IInputSystem* hud_input = nullptr;
constexpr char kServiceName[] = "rexliveless_service";
GuideShell guide_shell;

std::string NormalizeGuideKey(std::string_view token) {
  std::string name;
  for (char ch : token) {
    if (ch == ' ' || ch == '\t' || ch == '_' || ch == '-') continue;
    name += (ch >= 'A' && ch <= 'Z') ? char(ch - 'A' + 'a') : ch;
  }
  if (name == "backquote" || name == "backtick" || name == "grave" || name == "tilde" || name == "`" ||
      name == "~" || name == "oem3") return "graveaccent";
  if (name == "return") return "enter";
  if (name == "esc") return "escape";
  return name;
}

bool GuideKeyboardPressed(std::string_view value) {
  const auto& io = ImGui::GetIO();
  if (io.KeyCtrl || io.KeyAlt || io.KeySuper || io.WantTextInput) return false;
  for (size_t i = 0; i < 2 && !value.empty(); ++i) {
    const auto comma = value.find(',');
    const auto binding = NormalizeGuideKey(value.substr(0, comma));
    if (!binding.empty()) {
      for (int n = ImGuiKey_Tab; n < ImGuiKey_GamepadStart; ++n) {
        const auto key = static_cast<ImGuiKey>(n);
        if (ImGui::IsKeyPressed(key, false) && NormalizeGuideKey(ImGui::GetKeyName(key)) == binding)
          return true;
      }
    }
    if (comma == value.npos) break;
    value.remove_prefix(comma + 1);
  }
  return false;
}

#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
std::mutex launcher_reporting_mutex;
native_achievements::LauncherCatalog launcher_catalog;
rex::kernel::TitleRuntime* launcher_owner = nullptr;
double next_unlock_check = 0;
struct LauncherBoardMapping {
  uint32_t view;
  uint32_t column;
  uint32_t board;
};
std::vector<LauncherBoardMapping> launcher_boards;

bool EnsureLauncherCatalogStarted(rex::kernel::TitleRuntime& runtime) {
  auto& manager=runtime.GetAchievementManager();
  return launcher_catalog.Start(manager.ListAchievements(),
    [&](uint32_t id){return manager.IsUnlocked(id);},
    [](uint32_t id,const char* label,const char* description,uint32_t score){
      rl_ach_native_define(id,label,description,score);
    },
    [] {
      // Register native definitions before init: send one complete initial catalogue.
      // The launcher supplies the approved catalog ID through its session.
      rl_ach_set_info(nullptr,"1.0.1");
      rl_ach_init("x360",nullptr,nullptr);
    },
    [](uint32_t id){rl_ach_native_earlier(id);});
}

void PumpLauncherAchievements() {
  const std::lock_guard lock(launcher_reporting_mutex);
  auto* runtime=rex::kernel::GetProcessRuntime();
  if(!runtime || runtime!=launcher_owner)return;
  const auto now=ImGui::GetTime();
  if(launcher_catalog.Started())rl_ach_frame();
  if(now<next_unlock_check)return;
  next_unlock_check=now+1.0;
  // Some boots can expose the metadata after the first title-launch callback.
  // Do not mark a partial catalogue as authoritative, and do not emit awards.
  if(!EnsureLauncherCatalogStarted(*runtime))return;
  auto& manager=runtime->GetAchievementManager();
  launcher_catalog.Poll(manager.ListAchievements(),
    [&](uint32_t id){return manager.IsUnlocked(id);},
    [](uint32_t id){rl_ach_native(id);});
}
#endif

bool MockEnabled() {
  return rex::platform::GetEnvironmentValue("REXLIVELESS_MOCK") == "1";
}

bool IsHolidaySeason(const std::tm& local) {
  using namespace std::chrono;
  if (local.tm_mon == 11) return local.tm_mday <= 25;
  if (local.tm_mon != 10) return false;
  const year_month_weekday thanksgiving{
      year{local.tm_year + 1900}, November, Thursday[4]};
  const year_month_day thanksgiving_date{sys_days{thanksgiving}};
  return local.tm_mday >= static_cast<int>(unsigned{thanksgiving_date.day()});
}

std::string BuildMotdFooter(std::time_t now) {
  std::tm local{};
#if defined(_WIN32)
  const bool valid = localtime_s(&local, &now) == 0;
#else
  const bool valid = localtime_r(&now, &local) != nullptr;
#endif
  std::string footer = kIssueReportLine;
  if (valid && IsHolidaySeason(local)) footer += " Happy Holidays!";
  return footer;
}

std::string ReadMessageOfTheDay() {
  std::array<char, 2048> buffer{};
  std::ifstream file(REX_PATHS().config_file.Get().parent_path() / "motd.txt",
                     std::ios::binary);
  file.read(buffer.data(), buffer.size());
  std::string message = file.gcount() > 0
      ? std::string(buffer.data(), static_cast<size_t>(file.gcount()))
      : "Welcome to Full Auto! Enjoy your time reliving the destructive mayhem "
        "and be sure to leave feedback!";
  return message;
}

// The part of the window the 16:9 game picture covers. Home panels, pop-ups and the clock stay
// inside it, out of the black bars of a wider or 4:3 window.
const ImGuiViewport* GamePicture() {
  static ImGuiViewport picture;
  const auto* window = ImGui::GetMainViewport();
  picture = *window;
  const float unit = std::min(window->Size.x / 16.f, window->Size.y / 9.f);
  picture.Size = {16.f * unit, 9.f * unit};
  picture.Pos = {window->Pos.x + (window->Size.x - picture.Size.x) * .5f,
                 window->Pos.y + (window->Size.y - picture.Size.y) * .5f};
  picture.WorkPos = picture.Pos;
  picture.WorkSize = picture.Size;
  return &picture;
}

#include "full_auto_sidebar_plus20.inc"
namespace uno_themes = rexglue_guide::themes;
#include "uno_shared_frame.inc"

class ClockDialog final : public rex::ui::DialogBase {
 public:
  explicit ClockDialog(rex::ui::IUISystem& ui) : ui_(ui) {}
  bool Draw(ImGuiIO& io) override {
    if (guide_owns_clock) {
      ResetFullAutoTickerTiming();
      return true;
    }
    const bool show_fps = hud_settings.show_fps.Get();
    if (show_fps && hud_graphics) {
      const auto now = ImGui::GetTime();
      if (now >= next_sample_) {
        next_sample_ = now + 0.25;
        const auto stats = hud_graphics->GetFrameStats();
        if (stats.frame_count < 2 || !std::isfinite(stats.fps) || stats.fps <= 0.0) {
          std::snprintf(label_, sizeof(label_), "-- FPS");
        } else {
          std::snprintf(label_, sizeof(label_), "%d FPS",
                        static_cast<int>(std::lround(std::min(stats.fps, 9999.0))));
        }
      }
    }
    const auto& viewport=*GamePicture();
    const bool ticker_clear=ui_.IsFocused()&&!ui_.IsExclusiveInputActive()&&
        IsNativeHomeHudReady()&&ticker::VerifiedViewport(viewport.Size.x, viewport.Size.y,
                                                        viewport.WorkSize.x, viewport.WorkSize.y);
    DrawClock(viewport, show_fps ? label_ : nullptr,ticker_clear);
    return true;
  }
 private:
  rex::ui::IUISystem& ui_;
  double next_sample_ = 0.0;
  char label_[16] = "-- FPS";
};

// Holds the player at the start of a first launch while the graphics plugin builds the effects it
// knows about, so that none of that work happens during a race.
class PreparingDialog final : public rex::ui::DialogBase {
 public:
  explicit PreparingDialog(rex::ui::IUISystem&) {}
  bool WantsExclusiveInput() const override { return active_; }
  bool Draw(ImGuiIO&) override {
    if (finished_) return true;
    using Progress = void (*)(unsigned*, unsigned*);
    static Progress progress = nullptr;
    if (!progress) {
      if (const HMODULE plugin = GetModuleHandleW(L"rexgpu-xenos-d3d12.dll"))
        progress = reinterpret_cast<Progress>(GetProcAddress(plugin, "FullAutoPrewarmProgress"));
      if (!progress) return true;
    }
    unsigned done = 0, total = 0;
    progress(&done, &total);
    if (!total) return true;
    const auto now = ImGui::GetTime();
    if (!started_) { started_ = now; changed_ = now; }
    if (done > best_) { best_ = done; changed_ = now; }
    // A few effects never appear before a level does; do not wait for those.
    const bool stalled = now - changed_ > 2.0 && done >= total * 9 / 10;
    if (done >= total || stalled || now - started_ > 180.0 || now - changed_ > 30.0) {
      finished_ = true;
      active_ = false;
      return true;
    }
    // A warm launch finishes at once: no screen for that.
    if (now - started_ < 1.5) return true;
    active_ = true;
    const auto& vp = *ImGui::GetMainViewport();
    auto* draw = ImGui::GetForegroundDrawList();
    const ImVec2 end(vp.Pos.x + vp.Size.x, vp.Pos.y + vp.Size.y);
    draw->AddRectFilled(vp.Pos, end, IM_COL32(8, 8, 10, 255));
    const float size = vp.Size.y / 30.0f;
    const auto line = [&](const char* english, float y, float scale, ImU32 color) {
      const std::string shown = guide_lang::Trs(english);
      const char* text = shown.c_str();
      ImFont* font = ImGui::GetFont();
      const auto extent = font->CalcTextSizeA(size * scale, FLT_MAX, 0.0f, text);
      guide_lang::AddText(*draw, font, size * scale, ImVec2(vp.Pos.x + (vp.Size.x - extent.x) * 0.5f, y), color, text);
    };
    const float middle = vp.Pos.y + vp.Size.y * 0.5f;
    line("Preparing shaders", middle - size * 3.0f, 1.6f, IM_COL32(255, 255, 255, 255));
    line("This happens once and may take a couple minutes. It stops stutter during races.", middle - size, 0.9f,
         IM_COL32(185, 185, 190, 255));
    const float half = vp.Size.x * 0.2f, center = vp.Pos.x + vp.Size.x * 0.5f, bar = size * 0.45f;
    const float amount = std::clamp(static_cast<float>(done) / total, 0.0f, 1.0f);
    draw->AddRectFilled(ImVec2(center - half, middle + size), ImVec2(center + half, middle + size + bar),
                        IM_COL32(60, 60, 66, 255), bar * 0.5f);
    draw->AddRectFilled(ImVec2(center - half, middle + size),
                        ImVec2(center - half + 2.0f * half * amount, middle + size + bar),
                        IM_COL32(255, 176, 0, 255), bar * 0.5f);
    char percent[16];
    std::snprintf(percent, sizeof percent, "%d%%", static_cast<int>(amount * 100.0f));
    line(percent, middle + size * 2.2f, 1.0f, IM_COL32(255, 255, 255, 255));
    return true;
  }
 private:
  double started_ = 0.0, changed_ = 0.0;
  unsigned best_ = 0;
  bool active_ = false, finished_ = false;
};

// "Dec 1, 2026 - Feb 28, 2027": the first and last day of the season (its end is exclusive).
std::string SeasonRunsText(const recomp::season::Period& period) {
  using namespace std::chrono;
  constexpr std::array<std::string_view, 12> months{
      "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const auto day = [&](const year_month_day& date) {
    return std::string(months[unsigned(date.month()) - 1]) + " " + std::to_string(unsigned(date.day())) +
           ", " + std::to_string(int(date.year()));
  };
  const year_month_day last{sys_days{year_month_day{period.end}} - days{1}};
  // Month names are English; other languages get the numbers, which need no translating.
  if (guide_lang::Current() != 0) {
    const auto iso = [](const year_month_day& date) {
      char text[16];
      std::snprintf(text, sizeof text, "%04d-%02u-%02u", int(date.year()), unsigned(date.month()), unsigned(date.day()));
      return std::string(text);
    };
    return iso(year_month_day{period.start}) + " \u2013 " + iso(last);
  }
  return day(year_month_day{period.start}) + " \u2013 " + day(last);
}

class HomeChallengeHud {
 public:
  void Reset() { challenge_focus_.Update(0,0,false); }
  bool Draw(const ImGuiViewport& vp, const ImGuiIO& io, const UnoHudSidebar& sidebar) {
    // This binds only the visible season and identified preview, not a score,
    // ownership or reward claim. Calendar and hemisphere share one snapshot.
    const auto time=std::time(nullptr);
    if (time==std::time_t(-1)) return false;
    const auto minute=time/60;
    if (minute!=season_minute_) {
      const auto hemisphere=recomp::season::OSHemisphere();
      season_minute_=minute;
      const auto date=recomp::season::LocalDate(time);
      season_card_=challenge_preview::CanonicalSeason(date,hemisphere);
      std::tm local{};
      if (localtime_s(&local,&time)==0 && local.tm_hour>=0 && local.tm_hour<24 &&
          local.tm_min>=0 && local.tm_min<60)
        weekend_card_=challenge_preview::CanonicalWeekend(date,unsigned(local.tm_hour),unsigned(local.tm_min));
      else weekend_card_.reset();
    }
    if (!season_card_ || !weekend_card_) return false;
    const auto season=recomp::season::Name(season_card_->period.season);
    const auto name=season_card_->preview.name;
    char label[72]{}, reward[96]{};
    const int count=std::snprintf(label,sizeof label,"%.*s Challenge %d",
                                  int(season.size()),season.data(),int(season_card_->period.start.year()));
    const int preview=std::snprintf(reward,sizeof reward,"Reward preview: %.*s",
                                    int(name.size()),name.data());
    if (count<=0 || count>=int(sizeof label) || preview<=0 || preview>=int(sizeof reward)) return false;
    const auto& event=weekend_card_->event;
    const auto text=event.challenge->text;
    const auto nameplate=weekend_card_->art.name;
    char weekend_text[96]{}, weekend_reward[96]{};
    const int weekend_size=std::snprintf(weekend_text,sizeof weekend_text,"%s: %.*s",
        event.live ? "Weekend Live" : "Upcoming Weekend",int(text.size()),text.data());
    if (weekend_size<=0 || weekend_size>=int(sizeof weekend_text)) return false;
    const int weekend_preview_size=std::snprintf(weekend_reward,sizeof weekend_reward,
        "Reward preview: %.*s",int(nameplate.size()),nameplate.data());
    if (weekend_preview_size<=0 || weekend_preview_size>=int(sizeof weekend_reward)) return false;
    // UNO v1.6.3 960x540 reference: 136px cards, 67px seasonal,
    // 94px weekend, 5px gap; scale the original design as a unit.
    const float scale=std::clamp(std::min(vp.Size.y/540.f,vp.Size.x/960.f),0.35f,4.f);
    const float font_size=10.f*scale, body_size=9.f*scale, pad=7.f*scale;
    auto* font=GuideShell::SemiboldFont();
    auto* body=GuideShell::RegularFont();
    auto* draw=ImGui::GetBackgroundDrawList();
    const auto text_width=[&](const char* line){return font->CalcTextSizeA(font_size,FLT_MAX,0,guide_lang::Trs(line).c_str()).x+2*pad;};
    constexpr char goal[]="Win 100 races";
    const float card_width=136.f*scale, season_height=67.f*scale, weekend_height=94.f*scale;
    const float preview_height=21.f*scale;
    const challenge_home::Rect viewport{{vp.Pos.x,vp.Pos.y},
                                         {vp.Pos.x+vp.Size.x,vp.Pos.y+vp.Size.y}};
    const challenge_home::Point status_anchor{sidebar.right,sidebar.top_left.y};
    const auto scope=SteamNativeHomeScope();
    auto pad_id=scope && SDL_WasInit(SDL_INIT_GAMEPAD) ? guide_shell.SelectedPad() : 0;
    bool pressed=false;
    if (pad_id) {
      SDL_LockJoysticks();
      auto* pad=SDL_GetGamepadFromID(pad_id);
      if (!pad || !SDL_GamepadHasButton(pad,SDL_GAMEPAD_BUTTON_RIGHT_STICK))
        pad_id=0;
      else
        pressed=SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_RIGHT_STICK);
      SDL_UnlockJoysticks();
    }
    auto layout=challenge_home::PlaceMixedAboveStatus(viewport,status_anchor,card_width,card_width,
        std::max(text_width(reward),text_width(weekend_reward)),
        season_height,weekend_height,preview_height,5.f*scale,true);
    if (!layout) return false;
    // The weekend card is shown only while its challenge is running, never as
    // "upcoming". Without it the seasonal card drops into the space it leaves.
    if (!event.live) {
      const float drop=layout->weekend.hi.y-layout->season.hi.y;
      layout->season.lo.y+=drop; layout->season.hi.y+=drop;
      layout->reward.lo.y+=drop; layout->reward.hi.y+=drop;
    }
    auto panel=[&](const challenge_home::Rect& rect,const char* line) {
      DrawUnoPanel(*draw,{rect.lo.x,rect.lo.y},{rect.hi.x,rect.hi.y},5.f*scale);
      guide_lang::AddText(*draw, font,font_size,{rect.lo.x+pad,rect.lo.y+4.f*scale},kPanelGold,guide_lang::Trs(line).c_str());
    };
    const auto card_panel=[&](const challenge_home::Rect& card) {
      DrawUnoPanel(*draw,{card.lo.x,card.lo.y},{card.hi.x,card.hi.y},5.f*scale);
    };
    const auto card_text=[&](const challenge_home::Rect& card,ImFont* f,float size,
                         const char* line,float offset,ImU32 ink,float wrap=0.f) {
      draw->PushClipRect({card.lo.x+pad,card.lo.y+2.f*scale},
                         {card.hi.x-pad,card.hi.y-2.f*scale},true);
      const std::string shown=guide_lang::Trs(line);
      // A translation longer than the card is drawn smaller rather than cut off.
      if(wrap<=0.f){
        const float wide=f->CalcTextSizeA(size,FLT_MAX,0,shown.c_str()).x, room=card.hi.x-card.lo.x-2.f*pad;
        if(wide>room && wide>0.f) size*=room/wide;
      }
      guide_lang::AddText(*draw, f,size,{card.lo.x+pad,card.lo.y+offset*scale},ink,shown.c_str(),nullptr,wrap);
      draw->PopClipRect();
    };
    const auto progress=[&](const challenge_home::Rect& card,const std::string& count,
                         float fraction,float bar_offset,float value_offset) {
      const auto value=font->CalcTextSizeA(body_size,FLT_MAX,0,count.c_str());
      const ImVec2 bar_a{card.lo.x+pad,card.lo.y+bar_offset*scale};
      const ImVec2 bar_b{card.hi.x-pad-value.x-5.f*scale,bar_a.y+4.f*scale};
      if(bar_b.x>bar_a.x){
        draw->AddRectFilled(bar_a,bar_b,IM_COL32(91,58,57,255),2.f*scale);
        if(fraction>0.f)
          draw->AddRectFilled(bar_a,{bar_a.x+std::clamp(fraction,0.f,1.f)*(bar_b.x-bar_a.x),bar_b.y},
                             kPanelGold,2.f*scale);
      }
      guide_lang::AddText(*draw, font,body_size,{card.hi.x-pad-value.x,card.lo.y+value_offset*scale},kPanelGold,count.c_str());
    };
    const auto& card=layout->season;
    card_panel(card);
    card_text(card,font,font_size,label,8.f,kPanelGold);
    card_text(card,body,body_size,goal,21.f,kPanelCream);
    card_text(card,body,body_size,"Unlock: Seasonal reward",34.f,kPanelMuted);
    // Keep the visual match independent of whether a real result is trusted.
    const auto today=full_auto::career::Now(recomp::season::OSHemisphere(),time);
    const auto wins=(std::min<std::int64_t>)(full_auto::career::Store().SeasonWins(today),full_auto::career::kSeasonWins);
    progress(card,std::to_string(wins)+"/100",float(wins)/100.f,53.f,50.f);
    const auto& weekend=layout->weekend;
    if (event.live) {
    card_panel(weekend);
    card_text(weekend,font,font_size,"Tonight's Challenge",8.f,kPanelGold);
    card_text(weekend,body,body_size,"Fri-Sun, 6 p.m. to midnight",21.f,kPanelCream);
    const std::string weekend_goal(text);
    card_text(weekend,body,body_size,weekend_goal.c_str(),34.f,kPanelCream,card_width-2*pad);
    card_text(weekend,body,body_size,"Unlock: Weekend reward",61.f,kPanelMuted);
    const auto done=(std::min<std::int64_t>)(full_auto::career::Store().WeekendCount(today),event.challenge->target);
    progress(weekend,std::to_string(done)+"/"+std::to_string(event.challenge->target),
             float(done)/float(event.challenge->target),80.f,77.f);
    }
    // No ImGui window or input capture: pointer hover cannot steal a menu click.
    const challenge_home::Point pointer{io.MousePos.x,io.MousePos.y};
    using Focus=challenge_home::PreviewFocus::Value;
    const auto focus=challenge_focus_.Update(scope,pad_id,pressed);
    const auto hovered=layout->season.Contains(pointer)?Focus::season:
        event.live&&layout->weekend.Contains(pointer)?Focus::weekend:Focus::none;
    auto active=hovered!=Focus::none?hovered:focus;
    if (!event.live && active==Focus::weekend) active=Focus::none;
    // Hovering the seasonal card also says how long the season runs, as UNO does.
    if (active==Focus::season) {
      const std::string dates=SeasonRunsText(season_card_->period);
      const float line=font_size+3.f*scale;
      challenge_home::Rect box=layout->reward;
      box.lo.y-=line;
      box.lo.x=std::min(box.lo.x,box.hi.x-font->CalcTextSizeA(font_size,FLT_MAX,0,dates.c_str()).x-2.f*pad);
      DrawUnoPanel(*draw,{box.lo.x,box.lo.y},{box.hi.x,box.hi.y},5.f*scale);
      guide_lang::AddText(*draw, font,font_size,{box.lo.x+pad,box.lo.y+4.f*scale},kPanelCream,dates.c_str());
      guide_lang::AddText(*draw, font,font_size,{box.lo.x+pad,box.lo.y+4.f*scale+line},kPanelGold,guide_lang::Trs(reward).c_str());
    }
    else if (active==Focus::weekend) panel(layout->reward,weekend_reward);
    if (hovered==Focus::none && active!=Focus::none) {
      const auto& focused=active==Focus::season?layout->season:layout->weekend;
      draw->AddRect({focused.lo.x,focused.lo.y},{focused.hi.x,focused.hi.y},
          kPanelGold,5.f*scale,0,std::max(1.f,scale));
    }
    return true;
  }
  challenge_home::PreviewFocus challenge_focus_;
  std::time_t season_minute_{-1};
  std::optional<challenge_preview::Card> season_card_;
  std::optional<challenge_preview::WeekendCard> weekend_card_;
};
HomeChallengeHud home_challenge_hud;

struct AccountState {
  bool pending = false;
  std::string message;
};

struct ThemeColor {
  const char* key;
  const char* label;
  ImGuiCol slot;
};

constexpr ThemeColor kThemeColors[] = {
    {"accent", "Accent", ImGuiCol_Header},
    {"blade", "Window", ImGuiCol_WindowBg},
    {"blade_strip", "Controls", ImGuiCol_FrameBg},
    {"text", "Text", ImGuiCol_Text},
    {"text_dim", "Muted text", ImGuiCol_TextDisabled},
    {"key", "Buttons", ImGuiCol_Button},
    {"popup", "Pop-ups", ImGuiCol_PopupBg},
};

using GuidePalette = std::array<ImVec4, std::size(kThemeColors)>;
constexpr uno_themes::Element kThemeMapping[] = {
  uno_themes::kAccent, uno_themes::kBlade, uno_themes::kBladeStrip, uno_themes::kText,
  uno_themes::kTextDim, uno_themes::kKey, uno_themes::kPopup,
};
static_assert(std::size(kThemeMapping) == std::size(kThemeColors));

std::string ReadThemeImageFile(const char* filename) {
  const std::string_view path_input(filename);
  const std::filesystem::path path(std::u8string(path_input.begin(), path_input.end()));
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const auto size = file.tellg();
  if (size <= 0 || size > 8 * 1024 * 1024) {
    return {};
  }
  std::string result(static_cast<size_t>(size), '\0');
  file.seekg(0);
  return file.read(result.data(), static_cast<std::streamsize>(size)) ? std::move(result)
                                                                      : std::string{};
}

class GuideDialog;
GuideDialog* current_guide = nullptr;

enum class GuidePage { kAccount, kFriends, kFriendRequests, kRecentPlayers, kRecentCard, kAddFriend, kMessages, kMessageRecipient, kConversation, kConversationMessage,
                       kNotifications, kNotificationDetail, kLobbies, kAchievements, kAchievementDetail, kProgression, kGamesPlayed, kGamercard,
                       kAppearance, kThemeGallery, kThemeDesigner, kSystem, kConfig, kGameSettings, kConfigGroup, kConfigBindings, kCustomMusic, kAccountManagement, kGamerpics, kGamerpicArchive, kCredits, kQuit, kDownloadContent, kCosmeticDecals, kCosmeticPaint, kCosmeticFlags, kMyAvatars, kXboxConnectionStatus, kParty, kClubs, kCompareGames, kCompare };

struct GuideSection {
  std::string_view name;
  std::span<const std::pair<GuidePage, const char*>> pages;
};

// Keep the same signed-in and signed-out Home row order as UNO.
constexpr std::pair<GuidePage, const char*> kHomePages[] = {
    {GuidePage::kFriends, "Friends"}, {GuidePage::kParty, "Party"},
    {GuidePage::kNotifications, "Notifications"},
    {GuidePage::kMessages, "Messages"}, {GuidePage::kAchievements, "Achievements"},
    {GuidePage::kAccount, "My Profile"},
};
constexpr std::pair<GuidePage, const char*> kSignedOutHomePages[] = {
    {GuidePage::kAccount, "Sign In"}, {GuidePage::kFriends, "Friends"},
    {GuidePage::kParty, "Party"},
    {GuidePage::kNotifications, "Notifications"}, {GuidePage::kMessages, "Messages"},
    {GuidePage::kAchievements, "Achievements"},
};
constexpr std::pair<GuidePage, const char*> kSocialPages[] = {
    {GuidePage::kFriends, "Friends"}, {GuidePage::kClubs, "Clubs"},
    {GuidePage::kRecentPlayers, "Recent Players"},
    {GuidePage::kFriendRequests, "Friend Requests"}, {GuidePage::kMessages, "Messages"},
    {GuidePage::kAddFriend, "Add Friend"},
};
constexpr std::pair<GuidePage, const char*> kGamesPages[] = {
    {GuidePage::kAchievements, "Achievements"}, {GuidePage::kProgression, "Progression"},
    {GuidePage::kLobbies, "Active Lobbies"},
    {GuidePage::kGamesPlayed, "Games Played"},
    {GuidePage::kDownloadContent, "Download Content"},
    {GuidePage::kMyAvatars, "My Avatars"},
};
constexpr std::pair<GuidePage, const char*> kSettingsPages[] = {
    {GuidePage::kAppearance, "Preferences"},
    {GuidePage::kGameSettings, "Game Settings"}, {GuidePage::kCustomMusic, "Custom Music"},
    {GuidePage::kAccountManagement, "Sign Out"}, {GuidePage::kQuit, "Quit Game"},
};
constexpr std::pair<GuidePage, const char*> kCosmeticsPages[] = {
    {GuidePage::kCosmeticDecals, "Decals"},
    {GuidePage::kCosmeticPaint, "Paint Jobs"},
    {GuidePage::kCosmeticFlags, "Flags"},
};
constexpr GuideSection kGuideSections[] = {
    {"Social", kSocialPages}, {"Games & Apps", kGamesPages}, {"RexLiveless Guide", kHomePages},
    {"Settings", kSettingsPages}, {"Cosmetics", kCosmeticsPages},
};


static recomp::guide::AchievementToastPointer achievement_toast_pointer;
static uint64_t achievement_next_instance=0; // Sole Guide frame thread.
static uint64_t FullAutoAchievementToastMs() {
  return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count());
}
struct AchievementInboxRow {
  rex::Achievement value;
  uint64_t owner{}, epoch{};
};
struct AchievementInbox {
  std::mutex mutex;
  std::vector<AchievementInboxRow> pending;
};

// Where the menu wants the HDR calibration squares this frame; side 0 = none.
struct HdrTest { int x{}, y{}, size{}; };
inline HdrTest& HdrTestWanted() { static HdrTest wanted; return wanted; }
inline void ApplyHdrTestSquares() {
  static HdrTest shown;
  const HdrTest wanted = std::exchange(HdrTestWanted(), HdrTest{});
  if (wanted.x == shown.x && wanted.y == shown.y && wanted.size == shown.size) return;
  shown = wanted;
  for (const auto& [key, value] : {std::pair{"gpu.d3d12.hdr_test_x", wanted.x},
                                   std::pair{"gpu.d3d12.hdr_test_y", wanted.y},
                                   std::pair{"gpu.d3d12.hdr_test_size", wanted.size}})
    if (REX_SETTINGS().Find(key)) (void)REX_SETTINGS().SetText(key, std::to_string(value));
}

std::atomic<bool> focus_lost_{false};
bool SDLCALL WatchFocusLoss(void*, SDL_Event* event) {
  if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) focus_lost_.store(true);
  return true;
}

class GuideDialog final : public rex::ui::DialogBase {
 public:
  explicit GuideDialog(rex::ui::IUISystem& ui) : ui_(ui), account_(std::make_shared<AccountState>()) {
    mock_ = MockEnabled();
    // Keep the provider token beside, rather than inside, the cloud save root.
    directory_ = REX_PATHS().user_root.Get().parent_path() /
                 (mock_ ? "rexliveless-mock" : "rexliveless");
    garage_.Load(directory_);
    career_.Load(directory_ / "career.txt");
    if (!mock_) recent_players::Store().Configure(directory_ / "recent-players.json");
    backend_ = mock_ ? rexglue_guide::CreateMockBackend(directory_)
                     : rexglue_guide::CreateServerBackend(directory_);
    backend_->on_notification = [this](const rexglue_guide::Notification& notice) {
      using Kind = rexglue_guide::NotificationKind;
      const auto kind = notice.kind == Kind::kInvite ? UnoToastKind::kInvite
          : notice.kind == Kind::kMessage ? UnoToastKind::kMessage
          : notice.kind == Kind::kFriendRequest || notice.kind == Kind::kFriendOnline
              ? UnoToastKind::kFriend : UnoToastKind::kInfo;
      // Inbox notifications are mirrored by the backend. Only its authoritative
      // message rows may become selectable message toasts.
      if(kind==UnoToastKind::kMessage){next_social_poll_=0;return;}
      if(kind==UnoToastKind::kFriend||kind==UnoToastKind::kInvite){
        const auto owner=backend_->signed_in()&&backend_->connected()?backend_->me().xuid:0;
        if(owner&&owner==social_owner_)QueueToast({kind,notice.from.empty()?"RexLiveless":notice.from,
            notice.text,notice.from.empty()?-1:notice.from_gamerpic,{},0,owner,social_generation_});
        return;
      }
      QueueToast({kind, notice.from.empty() ? "RexLiveless" : notice.from,
                  notice.text, notice.from.empty() ? -1 : notice.from_gamerpic});
    };
    backend_->SetTitle(kFullAutoTitleId, "Full Auto");
    if (!mock_) {
      rexglue_guide::live::Attach(0, backend_.get());
      PublishGuestAccount(backend_->Snapshot());
    }
    LoadTheme();
    const auto remembered = backend_->remembered_gamertag();
    std::copy_n(remembered.begin(), std::min(remembered.size(), gamertag_.size() - 1),
                gamertag_.begin());
    active_ = !remembered.empty() || mock_;
    if (mock_) {
      backend_->SignIn("Offline Tester", "offline-test", AccountResult());
    }
    current_guide = this;
    if (!mock_ && !remembered.empty()) backend_->SignInRemembered(AccountResult());
  }

  ~GuideDialog() override {
    guide_owns_clock = false;
    FlushGuideSettings(true);
    StopAchievementWatch();
    if (!mock_) recent_players::Store().Flush();
    backend_->on_notification = {};
    account_age::Reset(backend_.get());
    if (invite_result_.valid()) {
      invite_result_.wait();
    }
    if (!mock_) {
      rexglue_guide::live::Attach(0, nullptr);
      PublishGuestAccount({});
    }
    guide_audio::Shutdown();
    voice_chat::Stop();
    current_guide = nullptr;
  }

  uno_keyboard::Keyboard keyboard_;
  std::map<std::string, GuideTexture, std::less<>> keyboard_icons_;
  std::map<std::string, GuideTexture, std::less<>> platform_marks_;
  std::map<std::string, GuideTexture, std::less<>> game_tiles_;
  std::set<std::string> hidden_messages_;
  full_auto::founders::Garage garage_;
  full_auto::career::Career& career_ = full_auto::career::Store();
  double next_career_poll_ = 0;
  std::chrono::steady_clock::time_point last_online_{};
  std::filesystem::file_time_type save_seen_{};
  std::chrono::sys_days visited_{};

  bool Unlocked(std::string_view id) const { return garage_.Earned(id) || career_.Owns(id); }

  // The game writes its running totals to the profile save; newly counted races become XP and rewards.
  // Puts the equipped paint job and decal on the car whenever either changes.
  void SyncCarPaint() {
    const bool show = hud_settings.show_cosmetics.Get();
    const std::string paint = show ? garage_.Equipped("paint") : std::string{};
    const std::string decal = show ? garage_.Equipped("decals") : std::string{};
    const std::string wanted = paint + "|" + decal;
    if (wanted == car_paint_) return;
    car_paint_ = wanted;
    full_auto::car_paint::Apply(paint, decal);
  }
  std::string car_paint_ = "|";

  // Tells the other players of a match this player's level.
  void SendLevelCard() {
    if (mock_ || !backend_->signed_in()) return;
    const std::string gamertag(backend_->me().gamertag);
    const std::string level = std::to_string(career_.record().level);
    const unsigned flag = EquippedFlag();
    const std::string wanted = gamertag + "|" + level + "|" + std::to_string(flag);
    if (wanted == level_card_) return;
    level_card_ = wanted;
    voice_chat::SetOwnCard(gamertag, level, flag);
  }
  std::string level_card_;

  // One-based, as in uno_country_flags.h; 0 is no flag.
  unsigned EquippedFlag() const {
    const auto id = std::strtoul(garage_.Equipped("flags").c_str(), nullptr, 10);
    return id <= uno::kCountryFlagNames.size() ? unsigned(id) : 0;
  }
  auto FlagTexture() {
    static constexpr unsigned char bytes[] = {
#include "uno_country_flag_atlas.inc"
    };
    if (!flag_preview_attempted_) {
      flag_preview_attempted_ = true;
      flag_preview_texture_ = DecodeGuideTexture(std::string_view(reinterpret_cast<const char*>(bytes), sizeof(bytes)));
    }
    return flag_preview_texture_.get();
  }

  // Each player's level in front of their gamertag in the online lobby's list.
  void DrawLobbyLevels(bool guide_visible) {
    if (mock_ || guide_visible || !backend_->signed_in() || !InOnlineSession() || !full_auto::LobbyListShown()) return;
    // The title keeps the lobby's gamertags in the order it lists them.
    constexpr uint32_t kFirstName = 0x82751718u, kStride = 0x580u;
    const auto cards = voice_chat::PeerCards();
    const std::string own(backend_->me().gamertag);
    const auto* picture = GamePicture();
    const float s = picture->Size.y / 720.0f;
    auto* draw = ImGui::GetForegroundDrawList();
    for (int row = 0; row < 8; ++row) {
      const auto* text = reinterpret_cast<const char*>(GuestOutput(kFirstName + kStride * row, 16));
      if (!text) return;
      const std::string name(text, strnlen(text, 16));
      if (name.empty()) continue;
      std::string level;
      unsigned flag = 0;
      if (name == own) {
        level = std::to_string(career_.record().level);
        flag = EquippedFlag();
      } else {
        for (const auto& card : cards)
          if (card.gamertag == name) level = card.level, flag = card.flag;
      }
      if (flag && flag <= uno::kCountryFlagNames.size() && hud_settings.show_cosmetics.Get()) {
        if (auto* flags = FlagTexture()) {
          const float fx = picture->Pos.x + 466.0f * s, fy = picture->Pos.y + (214.0f + 20.0f * float(row)) * s;
          const unsigned cx = (flag - 1) % 16, cy = (flag - 1) / 16;
          draw->AddImage(flags->GetTexRef(), {fx, fy - 8 * s}, {fx + 21 * s, fy + 8 * s},
                         {(cx + .03f) / 16, (cy + .03f) / 16}, {(cx + .97f) / 16, (cy + .97f) / 16});
        }
      }
      // A player on an older version sends no level, so none is shown.
      if (level.empty() || level.size() > 3 || level.find_first_not_of("0123456789") != std::string::npos) continue;
      const float size = 14.0f * s;
      const float wide = uno_frame::Semibold()->CalcTextSizeA(size, FLT_MAX, 0, level.c_str()).x;
      const float x = picture->Pos.x + 198.0f * s, y = picture->Pos.y + (214.0f + 20.0f * float(row)) * s;
      draw->AddRectFilled({x - 15 * s, y - 8 * s}, {x + 15 * s, y + 8 * s}, IM_COL32(14, 18, 26, 225), 4 * s);
      draw->AddText(uno_frame::Semibold(), size, {x - wide * .5f, y - size * .5f}, IM_COL32(255, 214, 92, 255),
                    level.c_str());
    }
  }

  // Whoever is talking, by gamertag on the left edge, during an online match. The lobby has the
  // game's own speaker pictures instead.
  void DrawTalkingMarks(bool guide_visible) {
    if (mock_ || guide_visible || !backend_->signed_in() || !InOnlineSession() ||
        !voice_chat::settings.voice_chat.Get()) return;
    std::vector<std::pair<std::string, std::uint64_t>> players{{std::string(backend_->me().gamertag), 0}};
    for (const auto& card : voice_chat::PeerCards()) players.emplace_back(card.gamertag, card.xuid);
    const auto* picture = GamePicture();
    const float s = picture->Size.y / 720.0f;
    auto* draw = ImGui::GetForegroundDrawList();
    const auto mark = [&](float x, float y) {  // centre
      const ImU32 white = IM_COL32(255, 255, 255, 255), green = IM_COL32(110, 232, 120, 255);
      const auto at = [&](float dx, float dy) { return ImVec2{x + dx * s, y + dy * s}; };
      draw->AddRectFilled(at(-9, -9), at(9, 9), IM_COL32(14, 12, 24, 235), 4 * s);
      draw->AddRect(at(-9, -9), at(9, 9), green, 4 * s, 0, 1.4f * s);
      draw->AddRectFilled(at(-6, -2.5f), at(-3.5f, 2.5f), white);
      const ImVec2 cone[] = {at(-3.5f, -2.5f), at(0, -5.5f), at(0, 5.5f), at(-3.5f, 2.5f)};
      draw->AddConvexPolyFilled(cone, 4, white);
      for (const float radius : {2.5f, 5.0f}) {
        draw->PathArcTo(at(0.5f, 0), radius * s, -0.85f, 0.85f, 8);
        draw->PathStroke(green, 0, 1.3f * s);
      }
    };
    if (full_auto::LobbyListShown()) return;  // the game's own speaker pictures show it there (guest_bridge.cpp)
    float y = picture->Pos.y + 300.0f * s;
    for (const auto& [gamertag, xuid] : players) {
      if (!voice_chat::Talking(xuid)) continue;
      const float size = 14.0f * s;
      const float wide = uno_frame::Semibold()->CalcTextSizeA(size, FLT_MAX, 0, gamertag.c_str()).x;
      const float x = picture->Pos.x + 24.0f * s;
      draw->AddRectFilled({x - 12 * s, y - 12 * s}, {x + 20 * s + wide, y + 12 * s}, IM_COL32(14, 18, 26, 200), 5 * s);
      mark(x, y);
      draw->AddText(uno_frame::Semibold(), size, {x + 14 * s, y - size * .5f}, IM_COL32(255, 255, 255, 255),
                    gamertag.c_str());
      y += 28.0f * s;
    }
  }

  void PollCareer() {
    const auto clock = std::chrono::steady_clock::now();
    if (InOnlineSession()) last_online_ = clock;
    const double now = ImGui::GetTime();
    if (mock_ || now < next_career_poll_) return;
    next_career_poll_ = now + 2.0;
    const auto today = full_auto::career::Now(recomp::season::OSHemisphere());
    if (today.day != visited_) {
      visited_ = today.day;
      career_.Visit(today);
    }
    namespace fs = std::filesystem;
    std::error_code error;
    fs::path newest;
    fs::file_time_type written{};
    for (fs::directory_iterator user(REX_PATHS().user_root.Get(), error), end; !error && user != end; user.increment(error)) {
      std::error_code inner;
      for (fs::directory_iterator save(user->path() / "534507D5" / "00000001", inner); !inner && save != end; save.increment(inner)) {
        if (!save->path().filename().string().starts_with("pprofile")) continue;
        const auto file = save->path() / save->path().filename();
        std::error_code missing;
        const auto time = fs::last_write_time(file, missing);
        if (!missing && time > written) { written = time; newest = file; }
      }
    }
    if (!newest.empty() && written != save_seen_) {
      std::ifstream in(newest, std::ios::binary);
      const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
      if (const auto totals = full_auto::career::ParseSave(text)) {
        save_seen_ = written;
        const bool online = last_online_ != std::chrono::steady_clock::time_point{} &&
                            clock - last_online_ < std::chrono::minutes(3);
        career_.Observe(today, *totals, online);
      }
    }
    AnnounceCareer();
  }

  void AnnounceCareer() {
    using Kind = full_auto::career::News::Kind;
    for (const auto& news : career_.TakeNews()) {
      std::string title, detail;
      if (news.kind == Kind::level) {
        title = std::format("Level up! Level {}", news.value);
      } else if (news.kind == Kind::prestige) {
        title = std::format("Prestige {}", news.value);
      } else if (news.kind == Kind::master) {
        title = "Master Prestige";
      } else {
        for (const auto& art : full_auto::reward_preview::kAssets) {
          if (art.id != news.id) continue;
          title = art.group == "decals" ? "New decal unlocked!"
              : "New paint job unlocked!";
          detail = std::string(art.name);
        }
        if (title.empty()) continue;
      }
      QueueToast(UnoToast{UnoToastKind::kInfo, title, detail});
    }
  }

  // What earns a cosmetic, shown under its name.
  static std::string HowToUnlock(std::string_view id) {
    if (id.starts_with("prestige-"))
      return guide_lang::Trs(std::format("Reach Prestige {}", std::atoi(std::string(id.substr(9, 2)).c_str())));
    if (id.starts_with("master-")) return guide_lang::Trs("Reach level 100 at Prestige 10.");
    if (id.starts_with("level-"))
      return guide_lang::Trs(std::format("Reach level {}", std::atoi(std::string(id.substr(6, 2)).c_str())));
    if (id.starts_with("founders-")) return guide_lang::Trs("Play before March 1, 2027");
    if (id == "streak-week-decal") return guide_lang::Trs("Consecutive play: 7 days");
    if (id == "streak-month-livery") return guide_lang::Trs("Consecutive play: 30 days");
    if (id.ends_with("-livery")) return guide_lang::Trs("Unlock: Seasonal reward");
    if (id.starts_with("holiday-") || id == "spring-flower-decal" || id == "summer-bee-decal")
      return guide_lang::Trs("Unlock: Seasonal reward");
    return guide_lang::Trs("Unlock: Weekend reward");
  }
  std::string delete_asked_;
  bool hidden_loaded_ = false;
  std::future<std::string> invite_result_;
  uint64_t accepted_notice_ = 0;
  std::optional<rexglue_guide::Notification> opened_notice_;
  std::string invite_status_;
  std::string cross_title_;  // the other game an invite is for
  bool thread_to_end_ = false;  // open a message thread at its newest
  std::future<void> cross_resume_;
  bool cross_game_done_ = false;
  bool WantsExclusiveInput() const override { return true; }
  bool AllowGuestOverlay(GuestGuidePage page) const {
    if (page == GuestGuidePage::kHomeConnection || page == GuestGuidePage::kHomeSignIn) {
      // Never let the offline demo profile stand in for an online identity.
      if (mock_) return page == GuestGuidePage::kHomeSignIn && !backend_->signed_in();
      // Home intents may have been dequeued before a connection completed.
      // Do not let a stale overlay capture input after native online selection.
      const auto account = backend_->Snapshot();
      if (account.signed_in && account.me.xuid && account.connected) return false;
    }
    return true;
  }
  void OpenPage(GuestGuidePage page) {
    back_pages_.clear();
    switch (page) {
      case GuestGuidePage::kFriends:
        section_ = 0;
        page_ = GuidePage::kFriends;
        break;
      case GuestGuidePage::kHomeConnection:
        if (mock_) return;
        section_ = 2;
        page_ = GuidePage::kXboxConnectionStatus;
        break;
      case GuestGuidePage::kHomeSignIn:
        if (backend_->signed_in()) {
          if (mock_) return;
          // A connection may complete after the original Home click. Show the
          // result and require a fresh native click rather than replaying input.
          section_ = 2;
          page_ = GuidePage::kXboxConnectionStatus;
          break;
        }
        account_form_ = AccountForm::kChooser;
        [[fallthrough]];
      case GuestGuidePage::kAccount:
        section_ = 2;
        page_ = GuidePage::kAccount;
        break;
      case GuestGuidePage::kNotifications:
        section_ = 0;
        page_ = GuidePage::kNotifications;
        break;
      case GuestGuidePage::kPlayerReview:
        NotSupported("Send Feedback", "RexLiveless does not currently support sending player feedback.");
        break;
      case GuestGuidePage::kGamercard: {
        const uint64_t xuid = GuestGamercardXuid();
        section_ = 0;
        card_subject_.clear();
        card_xuid_ = xuid;
        page_ = GuidePage::kGamercard;
        // Someone who isn't a friend: their Recent Players card, if they have one.
        const auto& friends = backend_->friends();
        if (xuid != backend_->me().xuid && !mock_ &&
            std::ranges::none_of(friends, [&](const auto& f) { return f.profile.xuid == xuid; })) {
          const auto scope = recent_players::ScopeOf(backend_->Snapshot());
          if (scope) {
            for (const auto& peer : recent_players::Store().List(scope)) {
              if (peer.xuid != xuid) continue;
              recent_card_ = peer;
              recent_card_scope_ = scope;
              page_ = GuidePage::kRecentCard;
              break;
            }
          }
        }
        break;
      }
      case GuestGuidePage::kDownloadContent:
        section_ = 1;
        page_ = GuidePage::kDownloadContent;
        break;
      case GuestGuidePage::kNone:
        return;
    }
    subpage_open_ = true;
    focus_nav_ = true;
  }
  // Local runtime settings require no RexLiveless account or launcher process.
  // Use the existing Settings blade and its real configuration writer.
  void OpenGameSettings() {
    keyboard_.Cancel();
    account_form_ = AccountForm::kChooser;
    password_.fill(0);
    password_confirmation_.fill(0);
    back_pages_.clear();
    section_ = 3;
    page_ = GuidePage::kGameSettings;
    subpage_open_ = true;
    focus_nav_ = true;
  }
  void OnShow() override {
    guide_owns_clock = true;
    active_ = true;
    keyboard_.Cancel();
    account_form_ = AccountForm::kChooser;
    password_.fill(0);
    password_confirmation_.fill(0);
    if (page_ != GuidePage::kThemeDesigner || !subpage_open_) {
      back_pages_.clear();
      section_ = 2;
      subpage_open_ = !backend_->signed_in();
      page_ = subpage_open_ ? GuidePage::kAccount : SectionPages().front().first;
    }
    if(!OpenCapturedAchievementToast())OpenCapturedMessageToast();
    open_progress_ = 0.0f;
    if (ImGui::GetCurrentContext()) last_draw_frame_ = ImGui::GetFrameCount();
    focus_window_ = true;
    focus_nav_ = true;
    guide_shell.OnOpen();
    // In a race the game's own pause menu goes up behind the Guide and stays when it closes. Online,
    // the same menu comes up while the race carries on.
    if (IsFullAutoRaceScene() && !HasNativeInRaceMenuShownRecently()) PressTitleStart();
    guide_audio::Play(guide_audio::Sound::kOpen);
    motd_ = ReadMessageOfTheDay();
    REXSYS_INFO("Opened Full Auto's RexLiveless Guide{}", mock_ ? " (offline mock)" : "");
  }
  void OnClose() override {
    wheel_setup_.reset();
    (void)wii_ir_owner_.Pump(0,0,SDL_GetTicks(),false,false,false);
    wii_ir_owner_.Stop();
    wii_ir_devices_.clear();
    wii_ir_choice_=0;
    (void)driving::StockWiiSetup(driving::WiiSetupAction::Cancel,0,false);
    wii_setup_device_=0;
    wii_options_.clear();
    ClearLocalModCatalog();
    guide_owns_clock = false;
    FlushGuideSettings(true);
    keyboard_.Cancel();
    last_draw_frame_ = -100;
    account_form_ = AccountForm::kChooser;
    password_.fill(0);
    password_confirmation_.fill(0);
  }

  void Tick() {
    FlushGuideSettings();
    WatchAchievements();
    PollCareer();
    SyncCarPaint();
    SendLevelCard();
    DrawLobbyLevels(IsVisible());
    DrawTalkingMarks(IsVisible());
    if (!active_) {
      return;
    }
    const double now = ImGui::GetTime();
    backend_->Update(now);
    PollSocialInbox(now);
    if (!mock_) {
      const auto snapshot = backend_->Snapshot();
      PublishGuestAccount(snapshot);
      rexglue_guide::live::Pump();
      online_.Update(snapshot, now);
      if (now >= next_recent_flush_) {
        next_recent_flush_ = now + 1.0;
        const auto scope = recent_players::ScopeOf(snapshot);
        for (const auto& peer : backend_->friends())
          recent_players::Store().RememberName(scope, peer.profile.xuid, peer.profile.gamertag);
        recent_players::Store().Flush();
      }
      if (invite_result_.valid() &&
          invite_result_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const auto message = invite_result_.get();
        invite_status_ = message.empty() ? "Invite accepted. Full Auto will attempt to join." : message;
        if (message.empty()) {
          backend_->Dismiss(accepted_notice_);
        }
      }
    }
    if (sync_achievements_ && now >= next_sync_) {
      SyncAchievements();
      next_sync_ = now + 10.0;
    }
  }

  void TickLocalPlaytime(bool focused) {
    if(!focused)wheel_setup_.reset();
    if(!focused||(wii_ir_owner_.Collecting()&&wii_ir_draw_frame_<ImGui::GetFrameCount()-1))
      (void)wii_ir_owner_.Pump(0,0,SDL_GetTicks(),false,false,false);
    if(mock_) return;
    const bool count=focused&&(IsFullAutoFrontEnd()||IsFullAutoRaceScene());
    const auto now=std::chrono::steady_clock::now();
    if(count==playtime_active_&&now<next_playtime_sample_)return;
    playtime_active_=count;
    next_playtime_sample_=now+std::chrono::milliseconds(250);
    auto& link=full_auto::progression_qa::AppStockRecordLink();
    const auto session=link.Current(rex::kernel::GetProcessRuntime());
    const auto ticket=link.View(session);
    recomp::playtime::Lease lease{};
    if(ticket) {
      lease={ticket->local.stock_owner,ticket->local.local_epoch,ticket->local.runtime_epoch};
      const auto root=session->root/"progression-playtime";
      if(!local_playtime_||root!=playtime_root_) {
        local_playtime_=std::make_unique<recomp::playtime::LocalTotals>(root);
        playtime_root_=root;
      }
    }
    if(local_playtime_)local_playtime_->Update(lease,count&&lease.Valid());
  }

  // Once, signed in and at the main menu: note where this game is installed for other games'
  // invites, and join the one another game handed over.
  void CrossGameInvite() {
    if (cross_game_done_ || mock_ || !backend_->signed_in() || !backend_->connected()) return;
    cross_game_done_ = true;
    cross_resume_ = std::async(std::launch::async, [] {
      rexglue_guide::cross_game::RecordThisGame("534507D5", "Full Auto");
      rexglue_guide::sessions::ResumeCrossGameInvite();
    });
  }

  void DrawFrontEndStatus() {
    CrossGameInvite();
    // Main menu only: the lobby is a front-end scene too, and an accepted invite goes straight to it.
    if (!IsNativeHomeHudReady()) { home_challenge_hud.Reset(); return; }
    const auto* view = GamePicture();
    const double now = ImGui::GetTime();
    if (motd_.empty() || now >= next_motd_read_) {
      motd_ = ReadMessageOfTheDay();
      next_motd_read_ = now + 15.0;
    }
    std::string count = "Active Matches: ";
    const auto matches = online_.MatchCount();
    count += matches ? std::to_string(*matches)
                     : !backend_->signed_in() || (!mock_ && !backend_->connected()) ? "Not Signed In" : backend_->connected() ? "Unavailable" : "Not Online";
    static std::string last_motd, last_footer, paragraph;
    const char* footer = MotdFooter();
    if (last_motd!=motd_ || last_footer!=footer) {
      last_motd=motd_; last_footer=footer; paragraph.clear();
      bool gap=false;
      for (const auto& part : {std::string_view(last_motd),std::string_view(last_footer)}) {
        for (char c : part) {
          if (c=='\n'||c=='\r'||c=='\t'||c==' ') {gap=true;continue;}
          if (gap&&!paragraph.empty()) paragraph+=' ';
          paragraph+=c; gap=false;
        }
        gap=true;
      }
    }
    const bool show_credits=hud_settings.show_credits.Get();
    const auto status=DrawUnoHud(ImGui::GetIO(), view, hud_settings.show_active_matches.Get() ? count.c_str() : "",
                                 hud_settings.show_news.Get() ? paragraph.c_str() : "",
                                 show_credits ? kRecompCreator : "",
                                 show_credits ? kRecompThanks : "");
    const bool verified=IsNativeHomeHudReady()&&ui_.IsFocused()&&
        ticker::VerifiedViewport(view->Size.x,view->Size.y,view->WorkSize.x,view->WorkSize.y);
    if (!status||!verified||!hud_settings.show_challenges.Get()||!home_challenge_hud.Draw(*view,ImGui::GetIO(),*status))
      home_challenge_hud.Reset();
  }

  std::optional<ImTextureRef> PromptTexture(std::string_view key) {
    auto found = keyboard_icons_.find(key);
    if (found == keyboard_icons_.end()) {
      const auto png = uno_keyboard::IconPng(key);
      if (png.empty()) return std::nullopt;
      found = keyboard_icons_.emplace(std::string(key), DecodeGuideTexture(png)).first;
    }
    return found->second ? std::optional(found->second->GetTexRef()) : std::nullopt;
  }

  void RememberPromptFamily(std::string_view family) {
    if (mock_ || remembered_prompt_family_ == family || ImGui::GetTime() < next_prompt_save_) return;
    next_prompt_save_ = ImGui::GetTime() + 1.0;
    std::error_code error;
    const auto& cache = REX_PATHS().cache_root.Get();
    std::filesystem::create_directories(cache, error);
    if (error) return;
    const auto target = cache / "last-input-family.txt";
    const auto temp = cache / "last-input-family.pending";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << family;
    out.close();
    if (!out) return;
    std::filesystem::rename(temp, target, error);
    if (!error) remembered_prompt_family_ = family;
  }

  // Behind the open Guide the game keeps drawing; leave its last buttons there.
  void KeepPromptFamily() {
#ifdef _WIN32
    if(prompt_style_)PublishNativeCarBadges(ui_,*prompt_style_,prompt_pad_instance_,0,false,false,!prompt_pad_,true,
      !prompt_retro_preset_.empty()||hud_settings.native_prompt_family.Get()!="auto");
#endif
  }

  // The player's keys over the button pictures the game has no keyboard version of.
  // Behind the open Guide the keys go under its shading, so the game keeps showing the player's keys.
  ImDrawList* KeysDrawList() { return IsVisible() ? ImGui::GetBackgroundDrawList() : ImGui::GetForegroundDrawList(); }

  // Says how to move along a row of tiles: the A and D keys, or the scroll wheel.
  void DrawTileHint() {
    if (!TileRowShowing()) return;
    const auto* view = GamePicture();
    auto* draw = KeysDrawList();
    auto* font = ImGui::GetFont();
    const float unit = view->Size.y / 720.f, side = 30.f * unit;
    // The word after the glyph ends short of the Settings prompt; longer translations grow to the left.
    const std::string word = guide_lang::Trs("Navigate");
    auto* lettering = uno_frame::Semibold();
    const float word_size = 19.f * unit;
    const float word_wide = uno_frame::Measure(lettering, word_size, word).x;
    float x = view->Pos.x + view->Size.x * (945.f / 1280.f) - (2.f * (side + 6.f * unit) + 46.f * unit + word_wide);
    const float y = view->Pos.y + view->Size.y * (631.f / 720.f) - side * .5f;
    const ImU32 ink = IM_COL32(240, 240, 240, 255), back = IM_COL32(12, 12, 12, 255);
    for (const char* setting : {"hid.keybind_lstick_left", "hid.keybind_lstick_right"}) {
      const auto found = REX_SETTINGS().Find(setting);
      std::string label = found ? RacerKeyLabel(std::string((*found)->GetText()), "-") : std::string("-");
      if (const auto at = label.find(" / "); at != std::string::npos) label.resize(at);
      draw->AddRectFilled(ImVec2(x, y), ImVec2(x + side, y + side), back, 4.f * unit);
      draw->AddRect(ImVec2(x, y), ImVec2(x + side, y + side), ink, 4.f * unit, 0, 2.f * unit);
      float size = side * .7f;
      ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.f, label.c_str());
      if (extent.x > side * .9f) { size *= side * .9f / extent.x; extent = font->CalcTextSizeA(size, FLT_MAX, 0.f, label.c_str()); }
      draw->AddText(font, size, ImVec2(x + (side - extent.x) * .5f, y + (side - extent.y) * .5f), ink, label.c_str());
      x += side + 6.f * unit;
    }
    // A mouse with its wheel, and arrows above and below it.
    const float cx = x + 16.f * unit, cy = y + side * .5f;
    draw->AddRectFilled(ImVec2(cx - 10.f * unit, cy - 15.f * unit), ImVec2(cx + 10.f * unit, cy + 15.f * unit), back, 10.f * unit);
    draw->AddRect(ImVec2(cx - 10.f * unit, cy - 15.f * unit), ImVec2(cx + 10.f * unit, cy + 15.f * unit), ink, 10.f * unit, 0, 2.f * unit);
    draw->AddRectFilled(ImVec2(cx - 2.f * unit, cy - 10.f * unit), ImVec2(cx + 2.f * unit, cy - 1.f * unit), ink, 2.f * unit);
    draw->AddTriangleFilled(ImVec2(cx + 14.f * unit, cy - 3.f * unit), ImVec2(cx + 22.f * unit, cy - 3.f * unit), ImVec2(cx + 18.f * unit, cy - 10.f * unit), ink);
    draw->AddTriangleFilled(ImVec2(cx + 14.f * unit, cy + 3.f * unit), ImVec2(cx + 22.f * unit, cy + 3.f * unit), ImVec2(cx + 18.f * unit, cy + 10.f * unit), ink);
    uno_frame::Text(draw, lettering, word_size, {cx + 30.f * unit, cy - word_size * .5f}, ink, word);
  }

  void DrawLegendKeys() {
    if (prompt_pad_) return;
    DrawTileHint();
    LegendGlyph shown[16];
    const auto count = RecentLegendGlyphs(shown, 16);
    if (!count) return;
    const auto* view = GamePicture();
    auto* draw = KeysDrawList();
    for (std::size_t i = 0; i < count; ++i) {
      const auto& g = shown[i];
      if (g.code == 0x5800 || (g.code >= 0x5810 && g.code <= 0x5813)) continue;  // tiles and arrows: click only
      const char* setting = g.code == 0x5806 ? "hid.keybind_left_trigger" : g.code == 0x5807 ? "hid.keybind_right_trigger" :
                            g.code == 0x5803 ? "hid.keybind_y" : g.code == 0x5808 ? "hid.keybind_a" : "hid.keybind_b";
      const auto found = REX_SETTINGS().Find(setting);
      std::string label = found ? RacerKeyLabel(std::string((*found)->GetText()), "-") : std::string("-");
      for (std::size_t at; (at = label.find(" / ")) != std::string::npos;) label.replace(at, 3, "\n");
      const float height = (g.y1 - g.y0) * view->Size.y;
      const ImVec2 min(view->Pos.x + g.x0 * view->Size.x, view->Pos.y + g.y0 * view->Size.y);
      // A little larger than the picture underneath, so none of it shows round the edge.
      const float grow = height * (g.code == 0x5808 ? -.09f : .06f);  // the footer A sits inside its button
      const ImVec2 a(min.x - grow, min.y - grow), b(min.x + height + grow, min.y + height + grow);
      draw->AddRectFilled(a, b, IM_COL32(12, 12, 12, 255), height * .12f);
      draw->AddRect(a, b, IM_COL32(240, 240, 240, 255), height * .12f, 0, height * .07f);
      auto* font = ImGui::GetFont();
      float size = height * (label.find('\n') != std::string::npos ? .40f : .70f);
      ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.f, label.c_str());
      const float room = (b.x - a.x) * .8f;
      if (extent.x > room) { size *= room / extent.x; extent = font->CalcTextSizeA(size, FLT_MAX, 0.f, label.c_str()); }
      draw->AddText(font, size, ImVec2((a.x + b.x - extent.x) * .5f, (a.y + b.y - extent.y) * .5f),
                    IM_COL32(255, 255, 255, 255), label.c_str());
    }
  }

  void UpdatePromptFamily() {
    const auto nav = guide_shell.KeyboardInput();
    const auto& pad = nav.pad;
    const std::array axes{pad.lx < -.5f, pad.lx > .5f, pad.ly < -.5f, pad.ly > .5f,
                          pad.lt > .5f, pad.rt > .5f};
    uint64_t buttons = 0;
    for (size_t i = 0; i < pad.buttons.size(); ++i) if (pad.buttons[i]) buttons |= uint64_t{1} << i;
    for (size_t i = 0; i < axes.size(); ++i) if (axes[i]) buttons |= uint64_t{1} << (32 + i);
    const auto& io = ImGui::GetIO();
    bool keyboard_pressed = false;
    for (int key = ImGuiKey_Tab; key <= ImGuiKey_F24; ++key) {
      keyboard_pressed |= ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), false);
    }
    const bool native_mouse_pressed = TakeNativeMouseActivity();
    bool mouse_pressed = native_mouse_pressed || ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) || io.MouseWheel != 0.0f;
    // Alt+Tab and the Windows key, and what arrives as the window comes back, are not the player
    // picking a device: the prompts hold.
    static Uint64 settled_at = 0;
    const Uint64 ticks = SDL_GetTicks();
    if (!ui_.IsFocused()) settled_at = ticks + 500;
    if (ticks < settled_at || io.KeyAlt || io.KeySuper) keyboard_pressed = mouse_pressed = false;
    const auto retro_preset=guide_shell.RetroStartupPreset();
    const auto pad_instance=guide_shell.SelectedPad();
    const bool pad_pressed=prompt_cache::PadIntent(guide_shell.HasPad(),buttons,prompt_buttons_,
        nav.pad_style.type!=prompt_pad_type_||pad_instance!=prompt_pad_instance_||
        retro_preset!=prompt_retro_preset_);
    if (pad_pressed || (mouse_pressed && !keyboard_pressed && guide_shell.SteamPointerNow())) {
      prompt_pad_ = true;
    } else if (!guide_shell.HasPad() || keyboard_pressed || mouse_pressed) {
      prompt_pad_ = false;
    }
    prompt_buttons_ = buttons;
    prompt_pad_type_ = nav.pad_style.type;
    prompt_style_ = nav.pad_style;
    prompt_pad_instance_=pad_instance;
    prompt_retro_preset_=retro_preset;

    using Family = uno_keyboard::PadFamily;
    const auto family = nav.pad_style.family;
    const bool ps = family == Family::kPlayStation;
    const bool sw = family == Family::kSwitch;
    const bool steam = family == Family::kSteamController;
    if (pad_pressed || keyboard_pressed || mouse_pressed) {
      pending_prompt_family_ = !prompt_pad_ ? "keyboard" : !retro_preset.empty() ? retro_preset :
          ps ? "playstation" : sw ? "switch" : steam ?
          (nav.pad_style.steam_legacy ? "steamlegacy" : "steamcontroller") : "xbox";
    }
    if (!pending_prompt_family_.empty()) RememberPromptFamily(pending_prompt_family_);
#ifdef _WIN32
    // Carry the selected input family, not a previous menu's draw/receiver.
    // A freshly verified menu reached with a keyboard action should not
    // momentarily revert to Xbox pending a second key on that menu.
    const bool physical_mouse_edge=mouse_pressed&&!guide_shell.SteamPointerNow();
    PublishNativeCarBadges(ui_,nav.pad_style,pad_instance,buttons,keyboard_pressed,physical_mouse_edge,
      !prompt_pad_,IsVisible(),!retro_preset.empty()||hud_settings.native_prompt_family.Get()!="auto");
#endif
  }

  void ClearSocialInbox(std::uint64_t owner) {
    social_owner_=owner;
    if(social_generation_<UINT64_MAX)++social_generation_;
    announced_social_login_=false;seen_social_mail_.clear();next_social_poll_=0;
    captured_mail_.reset();visible_mail_.reset();toast_queue_.WithdrawSocial();
    opened_message_.reset();message_friend_.clear();
    if(page_==GuidePage::kConversation||page_==GuidePage::kConversationMessage){
      back_pages_.clear();section_=0;page_=GuidePage::kMessages;focus_nav_=true;
    }
  }
  void PollSocialInbox(double now) {
    const auto owner=backend_->signed_in()?backend_->me().xuid:0;
    if(owner!=social_owner_)ClearSocialInbox(owner);
    if(!owner||!backend_->connected()||social_generation_==UINT64_MAX||now<next_social_poll_)return;
    next_social_poll_=now+.5;
    const bool first=!announced_social_login_;
    if(first){
      announced_social_login_=true;
      // Greet an account once per sign-in: the signed-in state can drop for a moment as a
      // race loads, which must not announce the same player again.
      if(greeted_owner_!=owner){
      greeted_owner_=owner;
      QueueToast({UnoToastKind::kInfo,backend_->me().gamertag,"Signed in to RexLiveless",
                  backend_->me().gamerpic,{},0,owner,social_generation_});
      const auto friends=std::ranges::count_if(backend_->friends(),[](const auto& f){return f.online;});
      if(friends>0)QueueToast({UnoToastKind::kFriend,"RexLiveless",
         std::to_string(friends)+(friends==1?" friend online":" friends online"),-1,{},0,owner,social_generation_});
      }
    }
    if(!popups_)return;
    QueueUnreadToastBatch(backend_->messages(),seen_social_mail_,[&](const auto& m) {
      const auto name=m.with.empty()?"a player":m.with;
      return QueueToast({UnoToastKind::kMessage,"RexLiveless","Message from "+name,-1,{},
                         m.id,owner,social_generation_});
    });
  }
  bool MailToastMatches(const UnoToast& t)const {
    const auto owner=backend_->signed_in()?backend_->me().xuid:0;
    return owner==social_owner_&&social_generation_<UINT64_MAX&&
      MailToastOwnerMatches(t,owner,social_generation_,popups_,backend_->connected());
  }
  bool OpenCapturedMessageToast() {
    auto captured=std::exchange(captured_mail_,std::nullopt);
    if(!captured||!MailToastMatches(*captured))return false;
    const auto& messages=backend_->messages();
    const auto query=[&](const auto& m){return m.id==captured->resource_id&&!m.sent&&!m.with.empty();};
    const auto it=std::ranges::find_if(messages,query);
    if(it==messages.end()||std::ranges::count_if(messages,query)!=1)return false;
    opened_message_=*it;
    message_friend_=it->with;
    backend_->MarkConversationRead(message_friend_);
    back_pages_={GuidePage::kMessages};
    thread_to_end_=true;
    section_=0;page_=GuidePage::kConversation;subpage_open_=true;focus_nav_=true;
    toast_queue_.Consume(*captured);visible_mail_.reset();return true;
  }

  bool QueueToast(UnoToast toast) {
    if (toast.kind == UnoToastKind::kAchievement && !hud_settings.show_unlock_notifications.Get()) return false;
    // "Hide Notifications": no message, invite or friend pop-ups. The setting keeps its old name.
    if (hud_settings.streamer_mode.Get() && (toast.kind == UnoToastKind::kMessage ||
        toast.kind == UnoToastKind::kInvite || toast.kind == UnoToastKind::kFriend)) return false;
    if (!popups_ || !toast_queue_.Push(std::move(toast))) return false;
    guide_audio::Play(guide_audio::Sound::kNotify);
    return true;
  }

  void StopAchievementWatch() {
    std::lock_guard watch_lock(achievement_watch_mutex_);
    achievement_watch_stopped_ = true;
    achievement_listener_ = {};
    achievement_runtime_ = nullptr;
    std::lock_guard inbox_lock(achievement_inbox_->mutex);
    achievement_inbox_->pending.clear();
  }

  void StartAchievementWatch() {
    std::lock_guard lock(achievement_watch_mutex_);
    achievement_watch_stopped_ = false;
  }

  void WatchAchievements() {
    std::lock_guard watch_lock(achievement_watch_mutex_);
    if (achievement_watch_stopped_) return;
    auto* runtime = rex::kernel::GetProcessRuntime();
    const auto owner=AchievementRouteOwner();
    const auto epoch=GuideTitleEpoch();
    if (runtime != achievement_runtime_ || owner!=achievement_watch_owner_ ||
        epoch!=achievement_watch_epoch_) {
      achievement_watch_owner_=owner;
      achievement_watch_epoch_=epoch;
      achievement_listener_ = {};
      {
        std::lock_guard lock(achievement_inbox_->mutex);
        achievement_inbox_->pending.clear();
      }
      achievement_runtime_ = runtime;
      if (runtime) {
        std::weak_ptr<AchievementInbox> weak = achievement_inbox_;
        achievement_listener_ = runtime->GetAchievementManager().RegisterNotificationCallback(
            [weak,owner,epoch](const rex::xam::AchievementEvent& e) {
              if (auto inbox = weak.lock()) {
                std::lock_guard lock(inbox->mutex);
                if (inbox->pending.size() < UnoToastQueue::kCapacity)
                  inbox->pending.push_back({e.achievement,owner,epoch});
              }
            });
      }
    }
    std::vector<AchievementInboxRow> pending;
    {
      std::lock_guard lock(achievement_inbox_->mutex);
      pending.swap(achievement_inbox_->pending);
    }
    for (const auto& row : pending) {
      const auto& achievement=row.value;
      if(row.owner!=owner||row.epoch!=epoch||!native_achievements::Known(achievement))continue;
      UnoToast toast{UnoToastKind::kAchievement, "Achievement unlocked",
                  std::to_string(achievement.gamerscore) + "G - " + achievement.label,
                  -1, achievement.icon_path, achievement.id, 0, epoch};
      toast.achievement_owner=owner;
      if(achievement_next_instance!=UINT64_MAX)toast.achievement_instance=++achievement_next_instance;
      QueueToast(std::move(toast));
    }
  }

  ImTextureData* ToastIcon(const UnoToast& toast) {
    if (toast.gamerpic >= rexglue_guide::kFirstServerGamerpic) {
      if (!profile_images_.contains(toast.gamerpic)) {
        if (const auto bytes = backend_->ServerGamerpic(toast.gamerpic); !bytes.empty())
          profile_images_.emplace(toast.gamerpic, DecodeGuideTexture(bytes));
      }
      const auto picture = profile_images_.find(toast.gamerpic);
      if (picture != profile_images_.end()) return picture->second.get();
    }
    if (toast.kind!=UnoToastKind::kAchievement || !achievement_art::ExactIconName(toast.icon_path)) return nullptr;
    auto* runtime=rex::kernel::GetProcessRuntime();
    if(!runtime)return nullptr;
    const auto& title=runtime->GetTitlePaths();
    const auto explicit_root=title.metadata_root.Get();
    const auto game=title.game_root.Get();
    namespace fs=std::filesystem;
    const std::array roots{explicit_root, game/"metadata", game.parent_path()/"metadata",game};
    for(std::size_t i=0;i<roots.size();++i){
      if(explicit_root.empty() ? (i==0||game.empty()) : i!=0)continue;
      const auto path=roots[i]/fs::path(toast.icon_path);
      const auto raw=path.u8string();
      const std::string key(raw.begin(),raw.end());
      if(const auto cached=achievement_icons_.find(key);cached!=achievement_icons_.end()){
        if(cached->second)return cached->second.get();
        continue;
      }
      if(achievement_icons_.size()>=64)return nullptr;
      GuideTexture art;
      if(const auto bytes=achievement_art::ReadOwnedIcon(path))art=DecodeGuideTexture(*bytes);
      const auto it=achievement_icons_.emplace(key,std::move(art)).first;
      if(it->second)return it->second.get();
    }
    return nullptr;
  }

  std::uint64_t startup_toast_epoch_{};
  void DrawToasts(ImGuiIO& io) {
    // Keep auto sign-in and notification queuing live during boot, but
    // do not show or age the toasts before the game has reached Home.
    const auto epoch=GuideTitleEpoch();
    const bool native_home=IsNativeHomeHudReady();
    if (epoch && (native_home || IsFullAutoRaceScene())) startup_toast_epoch_=epoch;
    if (!epoch || startup_toast_epoch_!=epoch) {
      visible_mail_.reset();
      visible_achievement_.reset();
      achievement_toast_pointer.Withdraw();
      return;
    }
    if (const char* latest=full_auto::version_gate::TakeNotice(native_home))
      QueueToast({UnoToastKind::kInfo, "Full Auto online", latest});
    const auto* toast = toast_queue_.Tick(io.DeltaTime);
    visible_mail_.reset();
    visible_achievement_.reset();
    if(!toast){achievement_toast_pointer.Withdraw();return;}
    if(AchievementToastMatches(*toast)&&toast_queue_.Alpha()>.25f)
      visible_achievement_=*toast;
    if(toast->account&&(!backend_->signed_in()||!backend_->connected()||
        backend_->me().xuid!=toast->account||toast->generation!=social_generation_)){
      achievement_toast_pointer.Withdraw();return;
    }
    if(MailToastMatches(*toast)&&toast_queue_.Alpha()>.25f)visible_mail_=*toast;
    const auto* view = GamePicture();
    const float scale = std::clamp(std::min(view->Size.x / 1920.0f, view->Size.y / 1080.0f), 0.2f, 4.0f);
    const auto px = [scale](float n) { return n * scale; };
    const auto a = toast_queue_.Alpha();
    const auto rise = toast_queue_.Slide();
    using namespace uno_frame;
    constexpr auto title_ink = color::kText;
    constexpr auto body_ink = IM_COL32(176, 186, 199, 255);
    constexpr auto popup = IM_COL32(26, 31, 38, 240);
    auto* dl = ImGui::GetForegroundDrawList();
    const auto h = px(76);
    const auto tw = std::max(Measure(Semibold(), px(24), toast->title).x,
                             Measure(Regular(), px(20), toast->body).x);
    const auto w = std::min(view->Size.x - px(32), std::max(px(420), tw + h + px(48)));
    if (w < px(180)) {achievement_toast_pointer.Withdraw();return;}
    const ImVec2 p0(view->Pos.x + std::floor((view->Size.x - w) * 0.5f),
                   view->Pos.y + std::floor(view->Size.y - px(150) + (1 - rise) * px(30)));

    const ImVec2 p1(p0.x + w, p0.y + h);
    if(visible_achievement_&&toast->achievement_instance&&view->Size.x>0&&view->Size.y>0&&
       ui_.IsFocused()&&!ui_.IsExclusiveInputActive()&&!keyboard_.active()) {
      if(pointer_published_instance_!=toast->achievement_instance) {
        pointer_published_instance_=toast->achievement_instance;
        pointer_until_ms_=FullAutoAchievementToastMs()+4400;
      }
      achievement_toast_pointer.Publish({{0x534507D5u,uint32_t(toast->resource_id),
            toast->achievement_owner,toast->generation},toast->achievement_instance,pointer_until_ms_},
            {(p0.x-view->Pos.x)/view->Size.x,(p0.y-view->Pos.y)/view->Size.y,
             (p1.x-view->Pos.x)/view->Size.x,(p1.y-view->Pos.y)/view->Size.y});
    } else achievement_toast_pointer.Withdraw();
    // Message, invite, friend request and sign-in pop-ups open by mouse click or touch, as with
    // the Guide button. Not mid-race, where the pointer is hidden and the button fires.
    if (toast->kind != UnoToastKind::kAchievement && a > .25f && ui_.IsFocused() && !keyboard_.active() &&
        (!IsFullAutoRaceScene() || HasNativeInRaceMenuShownRecently()) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left, false) && ImGui::IsMouseHoveringRect(p0, p1, false))
      RequestGuestGuidePage(toast->kind == UnoToastKind::kInfo ? GuestGuidePage::kAccount
                                                               : GuestGuidePage::kNotifications);
    Shadow(dl, p0, p1, h * 0.5f, px(20), a);
    dl->AddRectFilled(p0, p1, WithAlpha(popup, a), h * 0.5f);
    dl->AddRect(p0, p1, WithAlpha(IM_COL32(255,255,255,30), a), h * 0.5f, 0, px(1.5f));
    const ImVec2 center(p0.x + h * 0.5f, p0.y + h * 0.5f);
    const float r = h * 0.5f - px(9);
    dl->AddCircleFilled(center, r + px(3), WithAlpha(color::kGreen, a), 40);
    if (auto* icon = ToastIcon(*toast)) {
      dl->AddImageRounded(icon->GetTexRef(), {center.x-r,center.y-r}, {center.x+r,center.y+r},
                          {0,0}, {1,1}, WithAlpha(IM_COL32_WHITE,a), r);
    } else {
      dl->AddCircleFilled(center, r, WithAlpha(IM_COL32(40,48,58,255),a), 40);
      const auto ink = WithAlpha(title_ink,a);
      if (toast->kind == UnoToastKind::kAchievement) {
        const auto x=center.x, y=center.y;
        dl->AddRect({x-px(9),y-px(12)}, {x+px(9),y+px(3)}, ink, px(4), 0, px(2));
        dl->AddLine({x,y+px(3)}, {x,y+px(12)},ink,px(2));
        dl->AddLine({x-px(7),y+px(12)}, {x+px(7),y+px(12)},ink,px(2));
        dl->AddLine({x-px(9),y-px(8)}, {x-px(14),y-px(2)},ink,px(2));
        dl->AddLine({x+px(9),y-px(8)}, {x+px(14),y-px(2)},ink,px(2));
      } else if (toast->kind == UnoToastKind::kFriend) {
        dl->AddCircleFilled({center.x,center.y-px(7)},px(6),ink,22);
        dl->AddRectFilled({center.x-px(10),center.y+px(1)},{center.x+px(10),center.y+px(11)},ink,px(5));
      } else if (toast->kind == UnoToastKind::kMessage || toast->kind == UnoToastKind::kInvite) {
        dl->AddRect({center.x-px(12),center.y-px(8)},{center.x+px(12),center.y+px(8)},ink,px(2),0,px(2));
        dl->AddLine({center.x-px(12),center.y-px(8)}, {center.x,center.y+px(1)},ink,px(2));
        dl->AddLine({center.x+px(12),center.y-px(8)}, {center.x,center.y+px(1)},ink,px(2));
      } else {
        const auto size=Measure(Semibold(),px(24),"i");
        Text(dl,Semibold(),px(24),{center.x-size.x/2, center.y-size.y/2},ink,"i");
      }
    }
    dl->PushClipRect({p0.x+h+px(8), p0.y}, {p1.x-px(14), p1.y}, true);
    Text(dl, Semibold(), px(24), {p0.x+h+px(8),p0.y+px(10)}, WithAlpha(title_ink,a), toast->title);
    Text(dl, Regular(), px(20), {p0.x+h+px(8),p0.y+px(40)}, WithAlpha(body_ink,a), toast->body);
    dl->PopClipRect();
  }

  void DrawOriginalCreditsHeader() {
    const auto* view = GamePicture();
    const auto scale = std::clamp(view->Size.y / 1080.0f, 0.25f, 4.0f);
    const auto width = std::min(view->Size.x - 50.0f * scale, 870.0f * scale);
    const auto p0 = ImVec2(view->Pos.x + (view->Size.x - width) / 2, view->Pos.y + 35.0f * scale);
    auto* draw = ImGui::GetForegroundDrawList();
    auto* heading = uno_frame::Semibold();
    auto* body = uno_frame::Regular();
    const auto wrap = width - 44.0f * scale;
    const auto body_size = body->CalcTextSizeA(24.0f * scale, FLT_MAX, wrap, kRecompThanks);
    draw->AddRectFilled(p0, {p0.x+width,p0.y+body_size.y+76.0f*scale}, IM_COL32(26,31,38,235), 10.0f*scale);
    guide_lang::AddText(*draw, heading, 31.0f*scale, {p0.x+22.0f*scale,p0.y+12.0f*scale},
                  uno_frame::color::kText, kRecompCreator);
    guide_lang::AddText(*draw, body, 24.0f*scale, {p0.x+22.0f*scale,p0.y+54.0f*scale},
                  IM_COL32(176,186,199,255), kRecompThanks, nullptr, wrap);
  }

  bool IsVisible() const { return last_draw_frame_ >= ImGui::GetFrameCount() - 1; }
  std::uint64_t SteamPageTag() const {
    return (static_cast<std::uint64_t>(page_)+1) | (static_cast<std::uint64_t>(section_)<<16) |
           (static_cast<std::uint64_t>(subpage_open_)<<24) |
           (static_cast<std::uint64_t>(account_form_)<<26);
  }
  bool SteamKeyboardOpen() const { return keyboard_.active(); }
  void CleanUpAfterExternalClose() {
    if (last_draw_frame_ >= 0 && !IsVisible()) OnClose();
  }
  uint64_t AchievementRouteOwner() const {
    // A signed-out local display is distinct from any signed-in profile.
    return backend_->signed_in()?backend_->me().xuid:UINT64_MAX;
  }
  bool AchievementToastMatches(const UnoToast& t) const {
    const auto* runtime=rex::kernel::GetProcessRuntime();
    return runtime&&runtime->IsRunning()&&runtime->GetTitleID()==0x534507D5u&&
      popups_&&t.kind==UnoToastKind::kAchievement&&t.resource_id&&t.resource_id<=UINT32_MAX&&
      t.achievement_owner&&t.achievement_owner==AchievementRouteOwner()&&
      t.generation&&t.generation==GuideTitleEpoch();
  }
  bool CaptureAchievementPointer(){
    const auto want=achievement_toast_pointer.Take(FullAutoAchievementToastMs(),
         {0x534507D5u,0,AchievementRouteOwner(),GuideTitleEpoch()},
         !ui_.IsFocused()||ui_.IsExclusiveInputActive()||keyboard_.active());
    if(!want||!visible_achievement_||want->achievement!=visible_achievement_->resource_id||
       !AchievementToastMatches(*visible_achievement_))return false;
    captured_achievement_=visible_achievement_;
    return true;
  }
  bool CaptureAchievementToast(){
    if(!visible_achievement_||keyboard_.active()||
       !AchievementToastMatches(*visible_achievement_))return false;
    captured_achievement_=visible_achievement_;
    return true;
  }
  bool OpenCapturedAchievementToast(){
    const auto captured=std::exchange(captured_achievement_,std::nullopt);
    if(!captured||!visible_achievement_||!AchievementToastMatches(*captured)||
       captured->resource_id!=visible_achievement_->resource_id||
       captured->generation!=visible_achievement_->generation||
       captured->achievement_owner!=visible_achievement_->achievement_owner)return false;
    auto* runtime=rex::kernel::GetProcessRuntime();
    if(!runtime)return false;
    auto& manager=runtime->GetAchievementManager();
    const auto id=static_cast<uint32_t>(captured->resource_id);
    const auto list=manager.ListAchievements();
    if(std::ranges::count(list,id,&rex::Achievement::id)!=1||!manager.IsUnlocked(id))return false;
    selected_achievement_id_=id;
    restore_achievement_focus_=false;
    back_pages_={GuidePage::kAchievements};
    section_=1;page_=GuidePage::kAchievementDetail;subpage_open_=true;focus_nav_=true;
    toast_queue_.Consume(*captured);
    visible_achievement_.reset();
    return true;
  }
  bool CaptureMessageToast(){
    if(!visible_mail_||keyboard_.active()||!MailToastMatches(*visible_mail_))return false;
    captured_mail_=visible_mail_;return true;
  }
  void CloseFromGuideButton() {
    if(CaptureAchievementToast()&&OpenCapturedAchievementToast())return;
    if(CaptureMessageToast()&&OpenCapturedMessageToast())return;
    RequestGuideClose();
  }
  void CloseForTitleRestart() {
    // Between frames the ImGui context may not be current. Use our own state.
    if (last_draw_frame_ >= 0) OnClose();
  }
  bool GuideKeyboardAvailable() const { return !keyboard_.active(); }

  bool Draw(ImGuiIO& io) override {
    last_draw_frame_ = ImGui::GetFrameCount();
    PumpWiiGuidePointer(io);
    guide_shell.PollNavigation(io, true);
    FollowMouse(io);
    wii_ir_control_.StartFrame(wii_ir_frame_scene_ ^ (wii_ir_layout_epoch_<<32),wii_ir_profile_,
        wii_ir_generation_,wii_ir_frame_.claim_a&&(wii_ir_frame_.cursor||wii_ir_frame_.click),
        guide_shell.WiiIrOwnedPress(),guide_shell.WiiIrOwnedRelease()&&wii_ir_frame_.click.has_value());
    struct FinishIrFrame {
      wii::GuideIrHitLatch& state;
      ~FinishIrFrame(){state.EndFrame();}
    } end_wii_frame{wii_ir_control_};
    if (keyboard_.active()) {
      const auto nav = guide_shell.KeyboardInput();
      const ImGuiViewport* picture = GamePicture();
      keyboard_.SetOrigin(picture->Pos);
      keyboard_.Update(nav, picture->Size, io.DeltaTime);
      uno_keyboard::ui::Textures keyboard_textures{[this](std::string_view key) { return PromptTexture(key); }};
      auto keyboard_palette = uno_theme_.palette(dark_theme_);
      const auto& guide_colors = dark_theme_ ? dark_palette_ : light_palette_;
      for (size_t i = 0; i < guide_colors.size(); ++i)
        keyboard_palette.colors[kThemeMapping[i]] = ImGui::ColorConvertFloat4ToU32(guide_colors[i]);
      keyboard_.Draw(ImGui::GetForegroundDrawList(), keyboard_textures, picture->Size, true,
                     keyboard_palette);
      return true;
    }
    const bool dismiss = guide_shell.BackPressed() ||
                         ((ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                           ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) &&
                          !io.WantTextInput && !ImGui::IsAnyItemActive());
    if (dismiss && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
      if (!subpage_open_) {
        RequestGuideClose();
        return true;
      }
      BackPage();
    }
    // Horizontal arrows and A/D (including D-pad/left-stick events merged
    // by GuideShell) turn blades on the blade list. Detail screens keep
    // their arrow/slider navigation and all text/modal ownership.
    const bool blade_nav_allowed = !dismiss && !io.WantTextInput &&
        !ImGui::IsAnyItemActive() &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    const bool horizontal_blades = blade_nav_allowed && !subpage_open_ && section_!=4;
    const int shoulder_step = guide_shell.PageStep();
    const bool previous_blade = shoulder_step < 0 ||
        ImGui::IsKeyPressed(ImGuiKey_PageUp, false) ||
        ImGui::IsKeyPressed(ImGuiKey_Q, false) ||
        (horizontal_blades && (ImGui::IsKeyPressed(ImGuiKey_A, false) ||
          ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) ||
          ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false)));
    const bool next_blade = shoulder_step > 0 ||
        ImGui::IsKeyPressed(ImGuiKey_PageDown, false) ||
        ImGui::IsKeyPressed(ImGuiKey_E, false) ||
        (horizontal_blades && (ImGui::IsKeyPressed(ImGuiKey_D, false) ||
          ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) ||
          ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false)));
    const int step = blade_nav_allowed ? int(next_blade) - int(previous_blade) : 0;
    if (step) {
      const int count = static_cast<int>(std::size(kGuideSections));
      SelectSection(std::clamp(section_ + step, 0, count - 1));
    }

    // UNO's blade-list transition: shift the content by 60 logical pixels and
    // ease it into place without moving or recoloring the enclosing glass.
    blade_slide_ += -blade_slide_ * std::min(1.0f, io.DeltaTime * 14.0f);
    if (std::abs(blade_slide_) < 0.002f) blade_slide_ = 0.0f;
    const auto* view = GamePicture();  // the Guide stays inside the game's picture
    const auto dim = ImVec2(view->WorkPos.x + view->WorkSize.x, view->WorkPos.y + view->WorkSize.y);
    auto* background = ImGui::GetBackgroundDrawList();
    open_progress_ = std::min(1.0f, open_progress_ + io.DeltaTime / 0.18f);
    const float opacity = 1.0f - std::pow(1.0f - open_progress_, 3.0f);
    uno_frame::GuideDialog frame;
    frame.display_ = view->WorkSize;
    frame.origin = view->WorkPos;
    // Centering the active blade requires room for every other blade on
    // one side at the extreme selections. Use one stable size across pages.
    // The independent sign-in surface keeps its existing scale bounds.
    const bool guide_signin_surface =
        !backend_->signed_in() && subpage_open_ && page_ == GuidePage::kAccount;
    const float width_budget = guide_signin_surface ? 1060.0f :
        uno_frame::GuideDialog::GuideLogicalViewportWidth(std::size(kGuideSections));
    frame.scale = std::min(
        std::clamp(std::min(view->Size.x / 1920.0f, view->Size.y / 1080.0f), 0.2f, 4.0f),
        std::min(view->WorkSize.x / width_budget, view->WorkSize.y / 620.0f));
    frame.signed_in = backend_->signed_in();
    frame.pad = guide_shell.UsesPad();
    frame.is_wii_remote = guide_shell.IsWiiRemote();
    frame.pad_style = guide_shell.KeyboardInput().pad_style;
    frame.subpage = subpage_open_;
    frame.home_sign_out = frame.signed_in && section_ == 2 && !subpage_open_;
    frame.blade_ = section_;
    frame.blades_ = {"Social", "Games & Apps",
                     frame.signed_in ? backend_->me().gamertag : "Not signed in", "Settings", "Cosmetics"};
    frame.signin_surface = !frame.signed_in && subpage_open_ && page_ == GuidePage::kAccount;
    frame.signin_root = account_form_ == AccountForm::kChooser;
    frame.theme_sort = subpage_open_ && page_ == GuidePage::kThemeGallery;
    if (frame.theme_sort && backend_->signed_in() && backend_->connected() && !social_->pending) {
      const auto& themes = backend_->themes();
      frame.theme_like = std::ranges::any_of(themes, [&](const auto& theme) {
        return theme.id == theme_id_ && (!theme.nsfw || show_nsfw_themes_);
      });
    }
    auto chrome = uno_theme_.palette(dark_theme_);
    const auto& colors = dark_theme_ ? dark_palette_ : light_palette_;
    for (size_t i = 0; i < colors.size(); ++i)
      chrome.colors[kThemeMapping[i]] = ImGui::ColorConvertFloat4ToU32(colors[i]);
    frame.chrome = chrome;
    background->AddRectFilled(view->WorkPos, dim, uno_frame::WithAlpha(
        chrome.colors[uno_themes::kBackdrop], opacity));
    guide_row_scale_ = frame.scale;
    frame.reference_apps_icon = ReferenceIcon(3);
    frame.reference_system_icon = ReferenceIcon(1);
    frame.theme_background_texture = ActiveThemeArtwork();
    frame.theme_background_alpha = background_alpha_;
    if (frame.signin_surface) frame.DrawSignIn(background, opacity);
    else frame.DrawGuide(background, opacity);
    if (open_progress_ < 1.0f) return true;
    const auto mouse = ImGui::GetMousePos();
    auto footer_click = [&](const char* k,const auto& hit) {
      if(WiiGuidePointerHit(0x300000000ull+static_cast<unsigned>(k[14]),hit.first,hit.second))return true;
      return ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
             mouse.x >= hit.first.x && mouse.x < hit.second.x && mouse.y >= hit.first.y && mouse.y < hit.second.y;
    };
    footer_sort_ = frame.theme_sort && footer_click("wii-ir-footer-sort",frame.legend_sort_hit);
    footer_like_ = frame.theme_like && footer_click("wii-ir-footer-like",frame.legend_like_hit);
    const auto [back_lo, back_hi] = frame.legend_back_hit;
    if (WiiGuidePointerHit(0x100000000ull,back_lo,back_hi)||(ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
        mouse.x >= back_lo.x && mouse.x < back_hi.x && mouse.y >= back_lo.y && mouse.y < back_hi.y)) {
      if (!subpage_open_) RequestGuideClose();
      else BackPage();
      return true;  // Render the replacement blade with fresh geometry next frame.
    }
    for (const auto& [blade, hit] : frame.blade_hits_) {
      const auto mouse = ImGui::GetMousePos();
      if (WiiGuidePointerHit(0x200000000ull+static_cast<unsigned>(blade),hit.first,hit.second)||(mouse.x >= hit.first.x && mouse.x < hit.second.x &&
          mouse.y >= hit.first.y && mouse.y < hit.second.y &&
          ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
          !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))) {
        SelectSection(blade);
        return true;
      }
    }
    const auto start = frame.p0;
    const auto end = frame.p1;
    const auto scale = frame.scale;
    const auto round = 12.0f * scale;
    const auto width = end.x - start.x;
    const auto height = end.y - start.y;
    const ImVec2 center((start.x + end.x) * 0.5f, (start.y + end.y) * 0.5f);
    if (!frame.signin_surface) {
    GuideShell::BeginBodyFont();
    auto* blade_font = ImGui::GetFont();
    const ImVec2 badge(center.x, start.y - 48.0f * scale);
    background->AddCircleFilled(badge, 33.0f * scale, uno_frame::WithAlpha(IM_COL32(255,255,255,230), opacity), 48);
    const float radius = 30.0f * scale;
    if (!backend_->signed_in()) {
      // Identical signed-out people glyph from UNO ui.cpp / Glyph::kPeople.
      background->AddCircleFilled(badge, radius, uno_frame::WithAlpha(IM_COL32(90,100,115,255), opacity), 48);
      const auto c = badge;
      const auto s = 40.0f * scale;
      const auto col = uno_frame::WithAlpha(frame.ThemeColor(uno_themes::kText), opacity);
      for (float dx : {-0.18f, 0.2f}) {
        const ImVec2 head(c.x + dx * s, c.y - s * 0.16f);
        background->AddCircleFilled(head, s * 0.15f, col, 20);
        background->PathArcTo(ImVec2(head.x, c.y + s * 0.38f), s * 0.24f, uno_frame::kPi, 2 * uno_frame::kPi, 16);
        background->PathFillConvex(col);
      }
    } else {
      const int gamerpic = backend_->me().gamerpic;
      if (gamerpic >= rexglue_guide::kFirstServerGamerpic && !profile_images_.contains(gamerpic)) {
        if (const auto bytes = backend_->ServerGamerpic(gamerpic); !bytes.empty()) {
          profile_images_.emplace(gamerpic, DecodeGuideTexture(bytes));
        }
      }
      const auto picture = profile_images_.find(gamerpic);
      if (picture != profile_images_.end() && picture->second) {
        background->AddImageRounded(picture->second->GetTexRef(),
            ImVec2(badge.x - radius, badge.y - radius), ImVec2(badge.x + radius, badge.y + radius),
            ImVec2(0, 0), ImVec2(1, 1), uno_frame::WithAlpha(IM_COL32_WHITE, opacity), radius);
      } else {
        background->AddCircleFilled(badge, radius, uno_frame::WithAlpha(IM_COL32(90,100,115,255), opacity), 48);
        constexpr const char* missing = "?";
        const auto badge_size = blade_font->CalcTextSizeA(28.0f * scale, 1.0e9f, 0.0f, missing);
        guide_lang::AddText(*background, blade_font, 28.0f * scale,
            ImVec2(badge.x - badge_size.x / 2, badge.y - badge_size.y / 2),
            uno_frame::WithAlpha(frame.ThemeColor(uno_themes::kText), opacity), missing);
      }
    }
    // Controller battery, top left as on the 360; a plug for one with no battery to read.
    const auto ink = uno_frame::WithAlpha(IM_COL32(240,243,247,255), opacity);
    const auto at = [&](float x, float y) { return ImVec2(start.x + x * scale, start.y + y * scale); };
    if (const int battery = guide_shell.PadBattery(); battery == full_auto::GuideShell::kPadNoLevel) {
      background->AddRectFilled(at(12, -27), at(26, -16), ink, 3.0f * scale);
      background->AddRectFilled(at(15, -35), at(18, -27), ink);
      background->AddRectFilled(at(21, -35), at(24, -27), ink);
      background->AddRectFilled(at(17, -16), at(21, -10), ink);
    } else if (battery >= 0) {
      background->AddRect(at(4, -31), at(38, -14), ink, 3.0f * scale, 0, 2.0f * scale);
      background->AddRectFilled(at(39, -26), at(42, -19), ink);
      background->AddRectFilled(at(8, -27), at(8 + 26.0f * std::min(battery, 100) / 100.0f, -18),
          battery <= 20 ? uno_frame::WithAlpha(IM_COL32(235,80,70,255), opacity) : ink);
    }
#ifdef _WIN32
    if (const auto now = ImGui::GetTime(); now >= header_clock_refresh_) {
      wchar_t time[64]{};
      if (GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, nullptr,
                          time, static_cast<int>(std::size(time)))) {
        header_clock_ = rex::string::ToUTF8(time);
      }
      header_clock_refresh_ = now + 1.0;
    }
    const auto clock_size = blade_font->CalcTextSizeA(26.0f * scale, 1.0e9f, 0.0f,
                                                       header_clock_.c_str());
    guide_lang::AddText(*background, blade_font, 26.0f * scale,
        ImVec2(end.x - clock_size.x - 4.0f * scale, start.y - 23.0f * scale - clock_size.y / 2),
        IM_COL32(240,243,247,255), header_clock_.c_str());
#endif
    GuideShell::EndFont();
    }
    if (mock_) {
      constexpr char banner[] = "OFFLINE TEST - sample profile and friends";
      auto* font = uno_frame::Semibold();
      const auto size = uno_frame::Measure(font, 16.0f * scale, banner);
      const auto x = view->WorkPos.x + (view->WorkSize.x - size.x) * .5f;
      const auto y = view->WorkPos.y + 12.0f * scale;
      background->AddRectFilled({x - 12.0f * scale, y - 5.0f * scale},
                                {x + size.x + 12.0f * scale, y + size.y + 5.0f * scale},
                                IM_COL32(117, 71, 0, 240), 5.0f * scale);
      uno_frame::Text(background, font, 16.0f * scale, {x, y}, IM_COL32_WHITE, banner);
    }
    ImGui::SetNextWindowPos(start, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    if (focus_window_) {
      ImGui::SetNextWindowFocus();
      focus_window_ = false;
    }

    const auto& palette = dark_theme_ ? dark_palette_ : light_palette_;
    for (size_t i = 0; i < palette.size(); ++i) {
      ImGui::PushStyleColor(kThemeColors[i].slot, palette[i]);
    }
    const auto accent = palette[0];
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(accent.x, accent.y, accent.z, 0.21f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(accent.x, accent.y, accent.z, 0.32f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark, palette[0]);
    // Match UNO's resting muted thumb and accent only while hovered or held.
    const auto muted_thumb = uno_frame::WithAlpha(frame.ThemeColor(uno_themes::kTextDim), 0.7f);
    const auto hot_thumb = frame.ThemeColor(uno_themes::kAccentLight);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 40));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, muted_thumb);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, hot_thumb);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, hot_thumb);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 8.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 4.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * scale, 14.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, round);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 9.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 7));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12, 10));
    GuideShell::BeginBodyFont();
    bool open = true;
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                      ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoBackground;
    if (ImGui::Begin("RexLiveless Guide##full_auto", nullptr, flags)) {
      if (frame.home_sign_out && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
          (guide_shell.WestPressed() || ImGui::IsKeyPressed(ImGuiKey_X, false))) {
        gl::OpenPopup("Sign out?##home");
      }
      DrawSignOutConfirmation("Sign out?##home");
      ImGui::SetCursorScreenPos(frame.list_start);
      const ImVec2 content_size(frame.list_end.x - frame.list_start.x,
                                frame.list_end.y - frame.list_start.y);
      const auto pages = SectionPages();
      const bool pinned_progression = subpage_open_ && page_ == GuidePage::kProgression &&
                                      !frame.signin_surface;
      if (pinned_progression && focus_nav_) ImGui::SetNextWindowScroll(ImVec2(0, 0));
      const ImGuiWindowFlags content_flags = pinned_progression ?
          (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse) : ImGuiWindowFlags_None;
      if (ImGui::BeginChild("guide content", content_size, ImGuiChildFlags_None, content_flags)) {
        if (!frame.signin_surface && blade_slide_ != 0.0f)
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + blade_slide_ * frame.Px(60));
        if (subpage_open_) {
          const auto title = std::ranges::find(pages, page_, &std::pair<GuidePage, const char*>::first);
          const char* heading = title == pages.end() ? nullptr : title->second;
          if (page_ == GuidePage::kGamercard || page_ == GuidePage::kRecentCard ||
              (page_ == GuidePage::kAccount && backend_->signed_in())) heading = "Profile";
          if (page_ == GuidePage::kAchievementDetail) heading = "Achievement";
          if (page_ == GuidePage::kMessageRecipient) heading = "New Message";
          if (page_ == GuidePage::kConversation) heading = message_friend_.c_str();
          if (page_ == GuidePage::kConversationMessage) heading = "Message";
          if (page_ == GuidePage::kNotificationDetail) heading = "Notification";
          if (page_ == GuidePage::kFriendRequests) heading = "Friend Requests";
          if (page_ == GuidePage::kCompareGames) heading = "Compare Achievements";
          if (page_ == GuidePage::kCompare && compare_) heading = compare_->title_name.c_str();
          if (page_ == GuidePage::kConfig) heading = "Config";
          if (page_ == GuidePage::kLobbies) heading = "Active Lobbies";
          if (page_ == GuidePage::kXboxConnectionStatus) heading = "Xbox Live";
          if (page_ == GuidePage::kCredits) heading = "Credits";
          if (page_ == GuidePage::kQuit) heading = "Quit Game";
          if (page_ == GuidePage::kConfigGroup) heading =
              std::string_view(config_group_label_) == "Keyboard bindings" ? "Controls" : config_group_label_;
          if (page_ == GuidePage::kConfigBindings) heading = "Keyboard bindings";
          if (page_ == GuidePage::kThemeGallery) heading = "Theme";
          if (page_ == GuidePage::kThemeDesigner) heading = "Theme Designer";
          if (page_ == GuidePage::kGamerpics) heading = "Change Gamerpic";
          if (page_ == GuidePage::kGamerpicArchive) heading = "Gamerpic Database";
          if (page_ == GuidePage::kGamesPlayed && !games_subject_.empty()) heading = "Games Played";
          if (frame.signin_surface) {
            if (focus_nav_) {
              ImGui::SetKeyboardFocusHere();
              focus_nav_ = false;
            }
            DrawPage();
          } else if (heading) {
            // Match UNO's light 30px heading, 14px inset, and 46px title slot.
            // Back belongs in the legend; first navigation focus stays in the page.
            const ImVec2 title_pos = ImGui::GetCursorScreenPos();
            uno_frame::Text(ImGui::GetWindowDrawList(), uno_frame::Light(), 30.0f * scale,
                            {title_pos.x + 14.0f * scale, title_pos.y},
                            frame.ThemeColor(uno_themes::kText), heading);
            ImGui::Dummy(ImVec2(0, std::max(0.0f, 46.0f * scale - ImGui::GetStyle().ItemSpacing.y)));
            if (pinned_progression) {
              // Controller navigation may scroll the selected challenge row.
              // Keep the heading and total time outside that scrolling region.
              DrawProgressionPlaytimeSummary();
              DrawProgressionRaceRecordSummary();
              if (focus_nav_) ImGui::SetNextWindowScroll(ImVec2(0, 0));
              if (ImGui::BeginChild("Progression details", ImVec2(0, 0),
                                    ImGuiChildFlags_NavFlattened)) {
                if (focus_nav_) {
                  ImGui::SetKeyboardFocusHere();
                  focus_nav_ = false;
                }
                DrawProgressionRaceAndChallenges();
              }
              LoopMenu();
              ImGui::EndChild();
            } else {
              if (focus_nav_) {
                if (!(page_ == GuidePage::kAppearance && restore_theme_focus_) &&
                    !(page_ == GuidePage::kAchievements && restore_achievement_focus_))
                  ImGui::SetKeyboardFocusHere();
                focus_nav_ = false;
              }
              DrawPage();
            }
          }
        } else if (section_==4) {
          DrawReferenceCosmeticsTabs(frame);
        } else {
          ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0,0,0,0));
          ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0,0,0,0));
          ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0,0,0,0));
          const float row_height = 54.0f * scale;
          ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12.0f * scale, 2.0f * scale));
          bool open_avatar_notice=false;
          for (const auto& [page, label] : pages) {
            ImGui::PushID(static_cast<int>(page));
            if (page == page_ && focus_nav_) {
              ImGui::SetKeyboardFocusHere();
              focus_nav_ = false;
            }
            const auto lo = ImGui::GetCursorScreenPos();
            const ImVec2 hi(lo.x + ImGui::GetContentRegionAvail().x, lo.y + row_height);
            const bool needs_account = page == GuidePage::kFriends ||
                page == GuidePage::kNotifications || page == GuidePage::kMessages ||
                page == GuidePage::kAddFriend || page == GuidePage::kFriendRequests ||
                page == GuidePage::kParty || page == GuidePage::kClubs ||
                page == GuidePage::kRecentPlayers ||
                page == GuidePage::kLobbies || page == GuidePage::kGamesPlayed ||
                page == GuidePage::kAccountManagement || (section_ == 3 && page == GuidePage::kAccount);
            const bool locked = needs_account && !backend_->signed_in();
            ImGui::BeginDisabled(locked);
            const bool selected = gl::Selectable("##menu", false, ImGuiSelectableFlags_None,
                                                    ImVec2(hi.x - lo.x, row_height));
            ImGui::EndDisabled();
            const bool highlighted = selected || ImGui::IsItemHovered() || ImGui::IsItemFocused();
            DrawUnoReferenceRow(frame,page,label,highlighted,locked,lo,hi);
            if (selected && page==GuidePage::kMyAvatars) {
              guide_audio::Play(guide_audio::Sound::kSelect);
              open_avatar_notice=true;
            } else if (selected && page==GuidePage::kParty) {
              guide_audio::Play(guide_audio::Sound::kSelect);
              NotSupported("Party", "RexLiveless does not currently support party chat.");
            } else if (selected) {
              guide_audio::Play(guide_audio::Sound::kSelect);
              back_pages_.clear();
              if (page == GuidePage::kGamesPlayed) games_subject_.clear();
              page_ = page;
              subpage_open_ = true;
              focus_nav_ = true;
            }
            ImGui::PopID();
          }
          ImGui::PopStyleVar();
          ImGui::PopStyleColor(3);
          if(open_avatar_notice)gl::OpenPopup("Xbox 360 avatars");
          if(gl::BeginPopupModal("Xbox 360 avatars",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
            gl::TextUnformatted("This game doesn't support avatars.");
            if(ImGui::IsWindowAppearing())ImGui::SetKeyboardFocusHere();
            if(gl::Button("OK")||guide_shell.BackPressed()||ImGui::IsKeyPressed(ImGuiKey_Escape,false))
              ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
          }
        }
      }
      DrawNotSupported();
      LoopMenu();
      ImGui::EndChild();
    }
    ImGui::End();
    GuideShell::EndFont();
    ImGui::PopStyleVar(8);
    ImGui::PopStyleColor(static_cast<int>(palette.size() + 7));
    if (!open || std::exchange(close_guide_requested_, false)) RequestGuideClose();
    return true;
  }

 private:

  const char* notice_title_ = nullptr;
  const char* notice_text_ = nullptr;
  bool open_notice_ = false;

  void RequestGuideClose() {
    guide_audio::Play(guide_audio::Sound::kClose);
    // Remove the overlay on the UI loop. Returning false from Draw would
    // remove it from inside the render callback while capture is being changed.
    ui_.PostTask([ui = &ui_, epoch = GuideTitleEpoch()] {
      if (epoch != GuideTitleEpoch()) return;
      ui->ShowOverlay(kOverlayName, false);
      if (current_guide) current_guide->OnClose();
    });
  }

  void PushPage(GuidePage next) {
    // Until RexLiveless has clubs the row just says so; the club page is kept for later.
    if (next == GuidePage::kClubs) {
      NotSupported("Clubs", "RexLiveless does not currently support clubs.");
      return;
    }
    guide_audio::Play(guide_audio::Sound::kSelect);
    if (subpage_open_) back_pages_.push_back(page_);
    page_ = next;
    subpage_open_ = true;
    focus_nav_ = true;
  }

  void BackPage() {
    guide_audio::Play(guide_audio::Sound::kBack);
    if (page_ == GuidePage::kAccount && account_form_ != AccountForm::kChooser) {
      account_form_ = AccountForm::kChooser;
      password_.fill(0);
      password_confirmation_.fill(0);
    } else if (page_ == GuidePage::kGamesPlayed && !played_games_->title.empty()) {
      played_games_->title.clear();
    } else if (!back_pages_.empty()) {
      restore_achievement_focus_ = page_ == GuidePage::kAchievementDetail &&
                                   back_pages_.back() == GuidePage::kAchievements;
      restore_theme_focus_ = page_ == GuidePage::kThemeGallery &&
                             back_pages_.back() == GuidePage::kAppearance;
      page_ = back_pages_.back();
      back_pages_.pop_back();
    } else {
      subpage_open_ = false;
    }
    focus_nav_ = true;
  }

  std::span<const std::pair<GuidePage, const char*>> SectionPages() const {
    if (section_ == 2 && !backend_->signed_in()) return kSignedOutHomePages;
    return kGuideSections[section_].pages;
  }

  ImTextureData* ReferenceIcon(unsigned index) {
#include "uno_reference_icons.inc"
    if(index>=reference_icons_.size())return nullptr;
    if(!reference_icon_attempted_[index]){
      reference_icon_attempted_[index]=true;
      const std::array<const unsigned char*,4> bytes{kReferenceIcon0,kReferenceIcon1,kReferenceIcon2,kReferenceIcon3};
      const std::array<size_t,4> size{sizeof(kReferenceIcon0),sizeof(kReferenceIcon1),sizeof(kReferenceIcon2),sizeof(kReferenceIcon3)};
      reference_icons_[index]=DecodeGuideTexture(std::string_view(reinterpret_cast<const char*>(bytes[index]),size[index]));
    }
    return reference_icons_[index].get();
  }
  ImTextureData* ReferenceTitleIcon() {
    auto* runtime=rex::kernel::GetProcessRuntime();
    if(!runtime)return nullptr;
    const auto root=runtime->GetTitlePaths().metadata_root.Get();
    if(root.empty())return nullptr;
    if(root!=reference_title_root_){
      reference_title_root_=root;reference_title_icon_.reset();
      if(const auto bytes=achievement_art::ReadOwnedIcon(root/"icons"/"title.png",2*1024*1024,true))
        reference_title_icon_=DecodeGuideTexture(*bytes);
    }
    return reference_title_icon_.get();
  }
  void DrawUnoReferenceRow(uno_frame::GuideDialog& frame,GuidePage page,const char* label,
      bool selected,bool locked,ImVec2 lo,ImVec2 hi) {
    using namespace uno_frame;
    using G=ReferenceGlyphKind;
    auto* dl=ImGui::GetWindowDrawList();const auto s=frame.scale;
    const auto cy=(lo.y+hi.y)*.5f;
    frame.DrawMenuRow(dl,lo,hi,selected&&!locked,"");
    auto ink=frame.ThemeColor(locked?uno_themes::kTextDim:uno_themes::kText);
    float x=lo.x+18*s,right=hi.x-18*s;
    ImTextureData* left=nullptr;
    if(section_==1&&page==GuidePage::kAchievements)left=ReferenceTitleIcon();
    else if(section_==3&&page==GuidePage::kAppearance)left=ReferenceIcon(0);
    else if(section_==3&&page==GuidePage::kSystem)left=ReferenceIcon(1);
    else if(section_==3&&(page==GuidePage::kAccountManagement||page==GuidePage::kQuit))left=ReferenceIcon(2);
    if(left){
      dl->AddImage(left->GetTexRef(),{x,cy-21*s},{x+42*s,cy+21*s},
                   {0,0},{1,1},locked?IM_COL32(255,255,255,120):IM_COL32_WHITE);
      x+=58*s;
    }
    std::optional<G> glyph;
    if(page==GuidePage::kFriends&&section_==0)glyph=G::kPeople;
    if(page==GuidePage::kRecentPlayers||page==GuidePage::kLobbies||page==GuidePage::kParty||page==GuidePage::kClubs)glyph=G::kPeople;
    if(page==GuidePage::kMessages||page==GuidePage::kFriendRequests)glyph=G::kInvite;
    if(page==GuidePage::kNotifications)glyph=G::kBell;
    if(page==GuidePage::kAddFriend)glyph=G::kAddPerson;
    if(page==GuidePage::kDownloadContent)glyph=G::kCrate;
    if(page==GuidePage::kAchievements||page==GuidePage::kProgression||page==GuidePage::kGamesPlayed)glyph=G::kTrophy;
    if(page==GuidePage::kAccount&&section_==2){
      if(backend_->signed_in()){
        const auto pic=profile_images_.find(backend_->me().gamerpic);
        if(pic!=profile_images_.end()&&pic->second)
          dl->AddImageRounded(pic->second->GetTexRef(),{right-34*s,cy-17*s},{right,cy+17*s},{0,0},{1,1},IM_COL32_WHITE,17*s);
        else ReferenceGlyph(dl,G::kPeople,{right-16*s,cy},32*s,ink);
        right-=44*s;
      }else glyph=G::kAddPerson;
    }
    if(glyph){ReferenceGlyph(dl,*glyph,{right-16*s,cy},32*s,ink);right-=44*s;}
    auto detail=UnoRowDetail(page,locked);
    if(!detail.empty()){
      auto* font=Semibold();
      const auto dw=CapsWidth(font,14*s,detail,1.2f*s);
      Caps(dl,font,14*s,{right-dw,cy-7*s},frame.ThemeColor(selected&&!locked?uno_themes::kSelectedSub:uno_themes::kTextDim),detail,1.2f*s);
      right-=dw+18*s;
    }
    dl->PushClipRect({x,lo.y},{std::max(x,right),hi.y},true);
    Text(dl,Regular(),26*s,{x,cy-13*s},ink,label);
    dl->PopClipRect();
  }
  std::string UnoRowDetail(GuidePage page, bool locked) {
    if (locked) return "SIGN IN";
    if (page == GuidePage::kFriends) {
      const auto& entries = backend_->friends();
      return std::to_string(std::ranges::count_if(entries, [](const auto& f) { return f.online; })) + " online";
    }
    if (page == GuidePage::kNotifications) {
      const auto& notices = backend_->notifications();
      const auto count = std::ranges::count_if(notices, [](const auto& n) { return n.unread; });
      if (count) return std::to_string(count) + " new";
    }
    if (page == GuidePage::kFriendRequests) {
      const auto count = backend_->friend_requests().size();
      if (count) return std::to_string(count) + " pending";
    }
    if (page == GuidePage::kAchievements) {
      const auto now=FullAutoAchievementToastMs(), epoch=GuideTitleEpoch();
      if(reference_achievement_epoch_!=epoch || now-reference_achievement_stamp_>=500 || reference_achievement_stamp_==0){
        reference_achievement_epoch_=epoch;reference_achievement_stamp_=now;
        reference_achievement_detail_.clear();
        if(auto* runtime=rex::kernel::GetProcessRuntime()) {
          auto& manager=runtime->GetAchievementManager(); const auto list=manager.ListAchievements();
          const auto unlocked=std::ranges::count_if(list,[&](const auto& a){return manager.IsUnlocked(a.id);});
          if(native_achievements::Complete(list))reference_achievement_detail_=std::to_string(unlocked)+" of "+std::to_string(list.size());
        }
      }
      return reference_achievement_detail_;
    }
    if (page == GuidePage::kAccount && section_ == 2 && backend_->signed_in())
      return std::to_string(backend_->me().gamerscore) + " G";
    return {};
  }

  void SelectSection(int section) {
    if (section_ != section) {
      guide_audio::Play(section_ > section ? guide_audio::Sound::kPageLeft
                                          : guide_audio::Sound::kPageRight);
      blade_slide_ = section > section_ ? 1.0f : -1.0f;
      section_ = section;
      back_pages_.clear();
      page_ = (section_ == 3 && !backend_->signed_in()) ? GuidePage::kAppearance : SectionPages().front().first;
      subpage_open_ = false;
      focus_nav_ = true;
    }
  }

  const char* MotdFooter() {
    const auto now = std::time(nullptr);
    if (motd_footer_.empty() || motd_footer_checked_at_ != now) {
      motd_footer_checked_at_ = now;
      motd_footer_ = BuildMotdFooter(now);
    }
    return motd_footer_.c_str();
  }

  struct PlayedGamesState {
    std::string account;
    std::vector<rexglue_guide::PlayedGame> games;
    std::string error;
    bool requested = false;
    bool pending = false;
    std::string title;
    std::string title_name;
    std::string title_error;
    bool title_pending = false;
    rexglue_guide::PlayedGameDetail detail;
    int64_t icon = 0;
  };

  // A game's tile from the server, or null while it downloads or when it has none.
  ImTextureData* GameTileIcon(const std::string& title_id, int64_t version) {
    if (!version) return nullptr;
    const std::string key = title_id + "_" + std::to_string(version);
    auto found = game_tiles_.find(key);
    if (found == game_tiles_.end()) {
      const std::string file = backend_->TitleIcon(title_id, version);
      if (file.empty()) return nullptr;
      found = game_tiles_.emplace(key, DecodeGuideTexture(file)).first;
    }
    return found->second.get();
  }

  // One row in the Achievements screen's layout: picture, name, a second line.
  bool DrawGameRow(const char* id, const std::string& name, const std::string& sub_text,
                   ImTextureData* icon, bool star, bool earned = false) {
    const auto& c = uno_theme_.palette(dark_theme_).colors;
    const float s = guide_row_scale_;
    using namespace uno_frame;
    const auto lo = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 hi(lo.x + w, lo.y + 63.0f * s);
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
    ImGui::PushID(id);
    const bool pressed = gl::Selectable("##row", false, ImGuiSelectableFlags_None, {w, hi.y - lo.y});
    const bool focus = ImGui::IsItemFocused() || ImGui::IsItemHovered();
    ImGui::PopID();
    ImGui::PopStyleColor(3);
    if (!ImGui::IsItemVisible()) return pressed;
    auto* draw = ImGui::GetWindowDrawList();
    const auto sub = c[focus ? uno_themes::kSelectedSub : uno_themes::kTextDim];
    if (focus) draw->AddRectFilled(lo, hi, c[uno_themes::kAccent], 6.0f * s);
    const ImVec2 icon_lo(lo.x + 8 * s, lo.y + 8 * s), icon_hi(lo.x + 55 * s, lo.y + 55 * s);
    if (icon) {
      draw->AddImageRounded(icon->GetTexRef(), icon_lo, icon_hi, {0, 0}, {1, 1}, IM_COL32_WHITE, 6.0f * s);
    } else {
      draw->AddRectFilled(icon_lo, icon_hi, IM_COL32(96, 105, 117, 140), 6.0f * s);
      const char* mark = earned ? "G" : "?";
      const float mw = Measure(Semibold(), 22 * s, mark).x;
      Text(draw, Semibold(), 22 * s, {(icon_lo.x + icon_hi.x - mw) * 0.5f, icon_lo.y + 11 * s}, sub, mark);
    }
    draw->PushClipRect(lo, {hi.x - 34 * s, hi.y}, true);
    Text(draw, Semibold(), 20 * s, {lo.x + 65 * s, lo.y + (sub_text.empty() ? 20 : 7) * s}, c[uno_themes::kText], name);
    if (!sub_text.empty()) Text(draw, Regular(), 16 * s, {lo.x + 65 * s, lo.y + 34 * s}, sub, sub_text);
    draw->PopClipRect();
    if (star) {
      const ImVec2 center(hi.x - 20 * s, lo.y + 31 * s);
      const auto point = [&](int j) {
        const float angle = -1.57079633f + 0.62831853f * float(j);
        const float r = 10.0f * s * ((j % 2) ? 0.45f : 1.0f);
        return ImVec2(center.x + std::cos(angle) * r, center.y + std::sin(angle) * r);
      };
      for (int i = 0; i < 10; ++i)
        draw->AddTriangleFilled(center, point(i), point(i + 1), IM_COL32(255, 213, 102, 255));
    }
    return pressed;
  }

  void DrawGamesPlayed() {    if (!backend_->signed_in()) {
      played_games_ = std::make_shared<PlayedGamesState>();
      gl::TextUnformatted("Sign in to view games played.");
      return;
    }
    const auto tag = games_subject_.empty() ? backend_->me().gamertag : games_subject_;
    if (played_games_->account != tag) {
      played_games_ = std::make_shared<PlayedGamesState>();
      played_games_->account = tag;
    }
    if (!played_games_->title.empty()) {
      const auto state = played_games_;
      if (gl::Button("Back to Games Played")) {
        state->title.clear();
        return;
      }
      DrawGameRow("game-title", state->title_name, {}, GameTileIcon(state->title, state->icon), false);
      if (state->title_pending) gl::TextUnformatted("Loading...");
      if (!state->title_error.empty()) gl::TextWrapped("%s", state->title_error.c_str());
      for (const auto& achievement : state->detail.achievements) {
        std::string line = std::to_string(achievement.gamerscore) + " G";
        using namespace std::chrono;
        if (achievement.unlocked > 0 &&
            achievement.unlocked <= static_cast<int64_t>(std::time(nullptr))) {
          const year_month_day earned{floor<days>(sys_seconds(seconds(achievement.unlocked)))};
          char date[32];
          std::snprintf(date, sizeof(date), "  |  Earned %04d-%02u-%02u", int(earned.year()),
                        unsigned(earned.month()), unsigned(earned.day()));
          line += date;
        }
        ImGui::PushID(static_cast<int>(achievement.id));
        DrawGameRow("earned", achievement.label, line, nullptr, false, true);
        ImGui::PopID();
      }
      if (!state->title_pending && state->title_error.empty() && state->detail.achievements.empty())
        gl::TextUnformatted("No achievements unlocked yet.");
      return;
    }
    const bool refresh = gl::Button("Refresh##games_played");
    if ((!played_games_->requested || refresh) && !played_games_->pending) {
      const auto state = played_games_;
      state->requested = true;
      state->pending = true;
      backend_->PlayerGames(tag, [state](const rexglue_guide::Result& result,
                                         std::vector<rexglue_guide::PlayedGame> games) {
        state->games = std::move(games);
        state->error = result.ok ? std::string{} : result.error;
        state->pending = false;
      });
    }
    if (played_games_->pending) gl::TextUnformatted("Loading games...");
    if (!played_games_->error.empty()) gl::TextWrapped("%s", played_games_->error.c_str());
    for (const auto& game : played_games_->games) {
      ImGui::PushID(game.title_id.c_str());
      const std::string counts = std::to_string(game.achievements) + " of " +
          std::to_string(game.achievements_total) + " achievements  |  " +
          std::to_string(game.gamerscore) + " / " + std::to_string(game.gamerscore_total) + " G";
      const bool complete = game.achievements_total > 0 && game.achievements == game.achievements_total;
      if (DrawGameRow("game", game.name, counts, GameTileIcon(game.title_id, game.icon), complete) &&
          game.title_id.size() == 8 &&
          game.title_id.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
        const auto state = played_games_;
        state->title = game.title_id;
        state->title_name = game.name;
        state->icon = game.icon;
        state->title_error.clear();
        state->title_pending = true;
        state->detail = {};
        const auto requested = state->title;
        backend_->PlayerGame(tag, requested,
            [state, requested](const rexglue_guide::Result& result,
                               rexglue_guide::PlayedGameDetail detail) {
              if (state->title != requested) return;
              state->detail = std::move(detail);
              state->title_error = result.ok ? std::string{} : result.error;
              state->title_pending = false;
            });
      }
      ImGui::PopID();
    }
    if (!played_games_->pending && played_games_->error.empty() && played_games_->games.empty())
      gl::TextUnformatted("No games played yet.");
  }

  void DrawSignOutConfirmation(const char* popup) {
    if (!gl::BeginPopupModal(popup, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    gl::TextUnformatted("Sign out of RexLiveless?");
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    if (gl::Button("Cancel") || guide_shell.BackPressed() ||
        ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
    ImGui::SameLine();
    if (gl::Button("Sign Out")) {
      sync_achievements_ = true;
      theme_previews_.clear();
      message_friend_.clear();
      opened_message_.reset();
      opened_notice_.reset();
      card_xuid_ = 0;
      card_subject_.clear();
      recent_card_ = {};
      recent_card_scope_ = {};
      if (!mock_) recent_players::Store().ResetSessions();
      ClearSocialInbox(0);greeted_owner_=0;
      backend_->SignOut();
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }

  void DrawPage() {
    switch (page_) {
      case GuidePage::kAccount: DrawAccount(); break;
      case GuidePage::kFriends: DrawFriends(); break;
      case GuidePage::kRecentPlayers: DrawRecentPlayers(); break;
      case GuidePage::kRecentCard: DrawRecentCard(); break;
      case GuidePage::kFriendRequests: DrawFriendRequests(); break;
      case GuidePage::kAddFriend: DrawAddFriend(); break;
      case GuidePage::kGamesPlayed: DrawGamesPlayed(); break;
      case GuidePage::kGamercard: DrawGamercard(); break;
      case GuidePage::kClubs: DrawClubs(); break;
      case GuidePage::kCompareGames: DrawCompareGames(); break;
      case GuidePage::kCompare: DrawCompare(); break;
      case GuidePage::kGamerpics: DrawGamerpics(); break;
      case GuidePage::kGamerpicArchive: DrawGamerpicArchive(); break;
      case GuidePage::kSystem:
        gl::Text("Network Status: %s", backend_->connected() ? "Connected" : "Offline");
        gl::TextWrapped("%s", backend_->server_name().c_str());
        if (gl::Button("Config")) PushPage(GuidePage::kConfig);
        if (backend_->signed_in())
          gl::Checkbox("Sync local achievement unlocks", &sync_achievements_);
        gl::TextUnformatted("Guide Version: 1.0");
        if (DrawSignInRow("system-credits", "Credits")) PushPage(GuidePage::kCredits);
        if (DrawSignInRow("system-quit", "Quit Game")) PushPage(GuidePage::kQuit);
        break;
      case GuidePage::kConfig:
      case GuidePage::kGameSettings: DrawConfig(); break;
      case GuidePage::kCustomMusic: DrawCustomMusic(); break;
      case GuidePage::kConfigBindings:
        config_group_label_ = "Keyboard bindings";
        DrawConfigGroup();
        break;
      case GuidePage::kConfigGroup:
        if (std::string_view(config_group_label_) == "Keyboard bindings") config_group_label_ = "Controls";
        DrawConfigGroup();
        break;
      case GuidePage::kAccountManagement:
        if (!backend_->signed_in()) {
          gl::TextUnformatted("Sign in to manage your account.");
        } else {
          if (gl::Button("Sign Out")) gl::OpenPopup("Sign out?");
          DrawSignOutConfirmation("Sign out?");
        }
        break;
      case GuidePage::kQuit:
        if (DrawSignInRow("quit", "Quit Game")) gl::OpenPopup("Quit Full Auto?");
        if (gl::BeginPopupModal("Quit Full Auto?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
          gl::TextWrapped("Any progress since your last save will be lost.");
          if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
          if (gl::Button("Cancel") || guide_shell.BackPressed() ||
              ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
          ImGui::SameLine();
          if (gl::Button("Quit Game")) {
            ImGui::CloseCurrentPopup();
            rex::app::RequestShutdown(0);
          }
          ImGui::EndPopup();
        }
        break;
      case GuidePage::kMessages: DrawMessages(); break;
      case GuidePage::kMessageRecipient: DrawMessageRecipients(); break;
      case GuidePage::kConversation: DrawConversation(); break;
      case GuidePage::kConversationMessage: DrawConversationMessage(); break;
      case GuidePage::kNotifications: DrawNotifications(); break;
      case GuidePage::kNotificationDetail: DrawNotificationDetail(); break;
      case GuidePage::kXboxConnectionStatus: {
        const auto state = backend_->Snapshot();
        if (!state.signed_in || !state.me.xuid) {
          gl::TextWrapped("RexLiveless sign-in is no longer active. Return to Full Auto and select Xbox Live to sign in.");
        } else if (!state.connected) {
          gl::TextWrapped("Your RexLiveless profile is signed in, but the service is not connected. Check your connection and try Xbox Live again.");
        } else {
          gl::TextWrapped("Connected to RexLiveless. Return to Full Auto and select Xbox Live to continue.");
        }
        if (gl::Button("Return to Full Auto")) RequestGuideClose();
        break;
      }
      case GuidePage::kLobbies: DrawLobbyBrowser(); break;
      case GuidePage::kAchievements: DrawAchievements(); break;
      case GuidePage::kAchievementDetail: DrawAchievementDetail(); break;
      case GuidePage::kProgression: DrawOwnedLocalRaceCard(); break;
      case GuidePage::kDownloadContent: DrawDownloadContent(); break;
      case GuidePage::kMyAvatars: gl::TextUnformatted("This game does not support Xbox 360 avatars."); break;
      case GuidePage::kCosmeticFlags: DrawFlagPreviews(); break;
      case GuidePage::kCosmeticDecals: DrawGarageArtwork("decals"); break;
      case GuidePage::kCosmeticPaint: DrawGarageArtwork("paint"); break;
      case GuidePage::kAppearance: DrawAppearance(); break;
      case GuidePage::kThemeGallery: DrawThemeGallery(); break;
      case GuidePage::kThemeDesigner: DrawThemeDesigner(); break;
      case GuidePage::kCredits:
        gl::TextUnformatted(kRecompCreator);
        gl::TextWrapped("%s", kRecompThanks);
        break;
    }
  }

  static rexglue_guide::Callback Track(std::shared_ptr<AccountState> state) {
    state->pending = true;
    state->message.clear();
    return [state = std::move(state)](const rexglue_guide::Result& result) {
      state->pending = false;
      state->message = result.ok ? result.note : result.error;
    };
  }

  rexglue_guide::Callback AccountResult() { return Track(account_); }


  using SettingsJson = nlohmann::ordered_json;

  static const SettingsJson& GuideSettings() {
    static const auto manifest = SettingsJson::parse(kFullAutoSettingsJson);
    return manifest;
  }

  static std::string NativeKey(std::string key) {
    if (const auto i = key.rfind('/'); i != key.npos) key[i] = '.';
    return key;
  }

  static std::string SettingText(const std::string& literal) {
    if (!literal.empty() && literal.front() == '"') {
      auto decoded = SettingsJson::parse(literal, nullptr, false);
      if (decoded.is_string()) return decoded.get<std::string>();
    }
    return literal;
  }

  std::string SettingCurrent(std::string_view key) const {
    if (auto i = config_selected_.find(key); i != config_selected_.end()) return SettingText(i->second);
    const auto setting = REX_SETTINGS().Find(key);
    auto value = setting ? (*setting)->GetText() : "";
    if (key == "gpu.driver" && value == "any") {
#ifdef _WIN32
      return "d3d12";
#else
      return "vulkan";
#endif
    }
    return value;
  }

  static bool SameSetting(std::string_view a, std::string_view b) {
    if (a == b) return true;
    double x{}, y{};
    auto parse = [](std::string_view v, double& out) {
      if (v.empty()) return false;
      const auto result = std::from_chars(v.data(), v.data() + v.size(), out);
      return result.ec == std::errc{} && result.ptr == v.data() + v.size() && std::isfinite(out);
    };
    return parse(a, x) && parse(b, y) && x == y;
  }

  static settings_profile::Changes ChangeMap(const SettingsJson& values) {
    settings_profile::Changes result;
    for (auto i = values.begin(); i != values.end(); ++i)
      result.emplace(NativeKey(i.key()), i.value().get<std::string>());
    return result;
  }

  void ClearLocalModCatalog() {
    if(mod_worker_)mod_worker_->Clear();
    mod_preview_texture_.reset();
    mod_preview_ticket_=seen_mod_preview_=0;
    mod_catalog_root_.clear();
    mod_list_requested_=mod_list_available_=false;
  }
  void DrawDownloadContent() {
    using namespace full_auto::mods;
    gl::TextUnformatted("Official DLC");
    gl::TextDisabled("No official gameplay DLC was released for Full Auto.");
    ImGui::Spacing();
    gl::TextUnformatted("Unofficial local mods");
    gl::TextWrapped("Put a mod folder containing mod.json in DLC/Mods next to full_auto.toml. This folder isn't included in Cloud Saves.");
    const auto content=full_auto::local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
    if(!content||full_auto::GuestTitleId()!=0x534507D5u){
      ClearLocalModCatalog();
      gl::TextDisabled("The local content folder is unavailable.");
      return;
    }
    if(!mod_worker_)mod_worker_=std::make_unique<AsyncModCatalog>();
    const auto& root=*content;
    const bool refresh=gl::Button("Refresh Mods");
    if(!mod_list_requested_||mod_catalog_root_!=root||refresh){
      mod_catalog_root_=root;
      mod_list_requested_=true;
      mod_preview_texture_.reset(); mod_preview_ticket_=seen_mod_preview_=0;
      mod_list_available_=mod_worker_->Request(root);
    }
    if(!mod_list_available_){gl::TextDisabled("This local mods folder is unavailable.");return;}
    const auto found=mod_worker_->View(root);
    if(!found){gl::TextDisabled("Checking local mod folders...");return;}
    if(found->unavailable){gl::TextDisabled("This local mods folder is unavailable.");return;}
    if(found->entries.empty())gl::TextDisabled("No supported mod manifests found.");
    const auto ready=mod_worker_->Preview(root,mod_preview_ticket_);
    if(ready&&seen_mod_preview_!=ready->request){
      seen_mod_preview_=ready->request;
      if(ready->bytes)mod_preview_texture_=DecodeGuideTexture(std::string_view(
        reinterpret_cast<const char*>(ready->bytes->data()),ready->bytes->size()));
    }
    if(mod_preview_texture_){
      const auto frame=ImGui::GetContentRegionAvail();
      const float size=(std::min)({frame.x, frame.y*0.39f, 138.0f*guide_row_scale_});
      if(size>0&&mod_preview_texture_->Width>0&&mod_preview_texture_->Height>0) {
         const auto w=static_cast<float>(mod_preview_texture_->Width);
         const auto h=static_cast<float>(mod_preview_texture_->Height);
         const auto fit=size/(std::max)(w,h);
         ImGui::Image(mod_preview_texture_->GetTexRef(),{fit*w,fit*h});
       }
    }else if(mod_preview_ticket_){
      gl::TextDisabled(ready?"Local preview unavailable.":"Checking preview...");
    }
    if(!found->entries.empty()&&ImGui::BeginChild("Local mods", {0, -58.0f*guide_row_scale_}, ImGuiChildFlags_NavFlattened)){
      for(const auto& mod:found->entries) {
        std::string_view kind="Paint job";
        switch(mod.kind){
          case Kind::decal: kind="Decal"; break;
          case Kind::paint_job: break;
        }
        const auto name=mod.label+" ("+std::string(kind)+")";
        ImGui::PushID(mod.id.c_str());
        if(gl::Selectable(name.c_str(),ready&&ready->id==mod.id))
          if(auto t=mod_worker_->RequestPreview(root,mod.id)){
            mod_preview_texture_.reset();
            mod_preview_ticket_=*t;
          }
        ImGui::PopID();
      }
    }
    if(!found->entries.empty()){LoopMenu();ImGui::EndChild();}
    if(found->limited)gl::TextDisabled("Only the first checked set is shown.");
    gl::TextDisabled("Preview only. These files are not applied to cars or shared online.");
  }
  void DrawReferenceCosmeticsTabs(uno_frame::GuideDialog& frame) {
    const float s=frame.scale;
    static constexpr const char* names[]={"Decals","Paint Jobs","Flags"};
    static constexpr std::string_view groups[]={"decals","paint"};
    const float width=std::max(4.f,(ImGui::GetContentRegionAvail().x-8*s)/3.f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{4*s,2*s});
    ImGui::PushStyleColor(ImGuiCol_Header,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,ImVec4(0,0,0,0));
    // As in UNO: Left/Right changes the category from any row of the list.
    const auto& io=ImGui::GetIO();
    if(!io.WantTextInput&&!ImGui::IsAnyItemActive()&&!ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopup)){
      const auto pressed=[](ImGuiKey a,ImGuiKey b,ImGuiKey c){
        return ImGui::IsKeyPressed(a,false)||ImGui::IsKeyPressed(b,false)||ImGui::IsKeyPressed(c,false);};
      const int turn=int(pressed(ImGuiKey_RightArrow,ImGuiKey_D,ImGuiKey_GamepadDpadRight))-
                     int(pressed(ImGuiKey_LeftArrow,ImGuiKey_A,ImGuiKey_GamepadDpadLeft));
      if(turn){
        cosmetics_tab_=(cosmetics_tab_+turn+3)%3;reward_preview_id_="none";focus_nav_=true;
        guide_audio::Play(guide_audio::Sound::kSelect);
      }
    }
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav,true); // tabs take clicks, never the focus box
    for(int i=0;i<3;++i){
      if(i)ImGui::SameLine();
      ImGui::PushID(i);
      const auto lo=ImGui::GetCursorScreenPos();
      const ImVec2 hi{lo.x+width,lo.y+36*s};
      if(gl::Selectable("##category",false,ImGuiSelectableFlags_None,{width,36*s})){
        cosmetics_tab_=i;reward_preview_id_="none";
      }
      auto* dl=ImGui::GetWindowDrawList();
      const auto col=cosmetics_tab_==i?frame.ThemeColor(uno_themes::kAccent):IM_COL32(27,35,47,255);
      dl->AddRectFilled(lo,hi,col,5*s);
      dl->PushClipRect(lo,hi,true);
      uno_frame::Text(dl,uno_frame::Semibold(),18*s,{lo.x+8*s,lo.y+7*s},frame.ThemeColor(uno_themes::kText),names[i]);
      dl->PopClipRect();
      ImGui::PopID();
    }
    ImGui::PopItemFlag();
    ImGui::PopStyleColor(3);ImGui::PopStyleVar();
    ImGui::Dummy({0,8*s});
    const auto* view=ImGui::GetMainViewport();
    const float available=view->WorkPos.x+view->WorkSize.x-frame.p1.x-34*s;
    const ImVec2 preview_pos{frame.p1.x+20*s,frame.p0.y+14*s};
    const float preview_width=available>=210*s?std::min(320*s,available):0.f;
    if(cosmetics_tab_==2){DrawFlagPreviews(preview_pos,preview_width);return;}
    DrawGarageArtwork(groups[cosmetics_tab_],preview_pos,preview_width);
  }
  void LoadRewardAtlas() {
    static constexpr unsigned char bytes[] = {
#include "full_auto_reward_preview.inc"
    };
    if (reward_preview_attempted_) return;
    reward_preview_attempted_ = true;
    reward_preview_texture_ = DecodeGuideTexture(
        std::string_view(reinterpret_cast<const char*>(bytes), sizeof(bytes)));
  }

  void DrawGarageArtwork(std::string_view group, ImVec2 external_pos={},float external_width=0.f) {
    using namespace full_auto::reward_preview;
    if(!hud_settings.show_cosmetics.Get()){
      gl::TextDisabled("Cosmetic previews are off. Turn on Show Cosmetics under Game Settings.");
      return;
    }
    LoadRewardAtlas();
    const std::string equipped = garage_.Equipped(group);
    const Asset* preview = nullptr;
    for (const auto& art : kAssets) {
      if (art.group != group) continue;
      if (!preview) preview = &art;
      if (art.id == reward_preview_id_) preview = &art;
    }
    if (!preview) return;
    const bool no_preview=reward_preview_id_.empty()||reward_preview_id_=="none";
    const auto draw_art=[&](float height_portion) {
      ImGui::PushFont(nullptr,20.f*guide_row_scale_);  // the list's large text would push the artwork out
      if(no_preview){gl::TextWrapped("%s","No cosmetic selected");ImGui::PopFont();return;}
      if (reward_preview_texture_) {
        constexpr unsigned columns = static_cast<unsigned>(kColumns);
        const auto x = preview->slot % columns;
        const auto y = preview->slot / columns;
        const auto region=ImGui::GetContentRegionAvail();
        const float width = (std::min)({region.x, 300.0f * guide_row_scale_,
                                       region.y * height_portion * (192.0f / 120.0f)});
        if (width > 0.0f) {
          ImGui::Image(reward_preview_texture_->GetTexRef(), {width, width * (120.0f / 192.0f)},
                       {(x + 0.5f / 192) / kColumns, (y + 0.5f / 120) / kRows},
                       {(x + 1 - 0.5f / 192) / kColumns, (y + 1 - 0.5f / 120) / kRows});
        }
      } else {
        gl::TextDisabled("Artwork preview is unavailable.");
      }
      gl::TextWrapped("%s",preview->name.data());
      using RewardStatus = full_auto::rewards::garage::Status;
      const auto shown = Unlocked(preview->id) ? RewardStatus::earned_local : RewardStatus::locked_local;
      if (equipped == preview->id) gl::TextDisabled("Equipped");
      else switch (shown) {
        case RewardStatus::locked_local: gl::TextDisabled("Locked"); break;
        case RewardStatus::earned_local:
        case RewardStatus::equipped_local: gl::TextDisabled("Unlocked. Select it again to equip."); break;
default: gl::TextDisabled("Locked"); break;
      }
      ImGui::PopFont();
    };
    const auto draw_rows=[&](float list_width) {
      if (ImGui::BeginChild("Reward choices", {list_width, 0}, ImGuiChildFlags_NavFlattened)) {
        const char* empty_label=group=="decals"?"No decal":
            "Original paint";
        const float s=guide_row_scale_;
        auto* dl=ImGui::GetWindowDrawList();
        const auto& palette=uno_theme_.palette(dark_theme_).colors;
        ImGui::PushStyleColor(ImGuiCol_Header,ImVec4(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,ImVec4(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive,ImVec4(0,0,0,0));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{12*s,2*s});
        const auto lit=[&](ImVec2 lo,ImVec2 hi,bool active,bool locked){
          if(active)dl->AddRectFilled(lo,hi,locked?IM_COL32(64,70,77,255):palette[uno_themes::kAccent],6*s);
        };
        const auto empty_lo=ImGui::GetCursorScreenPos();
        if(focus_nav_){ImGui::SetKeyboardFocusHere();focus_nav_=false;}
        if(gl::Selectable("##no-cosmetic",false,ImGuiSelectableFlags_None,{0,54*s})){reward_preview_id_="none";garage_.Equip(group,{});}
        const auto empty_hi=ImGui::GetItemRectMax();
        if(ImGui::IsItemFocused())reward_preview_id_="none";
        lit(empty_lo,empty_hi,no_preview||ImGui::IsItemFocused()||ImGui::IsItemHovered(),false);
        uno_frame::Text(dl,uno_frame::Regular(),26*s,{empty_lo.x+100*s,(empty_lo.y+empty_hi.y-26*s)*.5f},palette[uno_themes::kText],empty_label);
        using RewardStatus=full_auto::rewards::garage::Status;
        // Preserve the catalog order within earned and locked/unknown groups.
        // Browsing is only a local preview; no fake unlock or automatic equipment.
        for(int pass=0;pass<2;++pass)for (const auto& art : kAssets) {
          if (art.group != group) continue;
          const bool earned=Unlocked(art.id);
          if(earned!=(pass==0))continue;
          const bool locked=!earned;  // As UNO: whatever is not earned looks locked.
          ImGui::PushID(art.id.data());
          const auto lo=ImGui::GetCursorScreenPos();
          if(gl::Selectable("##reward",false,ImGuiSelectableFlags_None,{0,54*s})){
            reward_preview_id_=art.id;
            if(earned)garage_.Equip(group,equipped==art.id?std::string_view{}:art.id);
          }
          const auto hi=ImGui::GetItemRectMax();const auto cy=(lo.y+hi.y)*.5f;
          if(ImGui::IsItemFocused())reward_preview_id_=art.id;  // the preview follows the highlight
          const bool selected=(!no_preview&&art.id==preview->id)||ImGui::IsItemHovered()||ImGui::IsItemFocused();
          lit(lo,hi,selected,locked);
          if(reward_preview_texture_){
            const unsigned cx=art.slot%static_cast<unsigned>(kColumns);
            const unsigned ry=art.slot/static_cast<unsigned>(kColumns);
            dl->AddImage(reward_preview_texture_->GetTexRef(),{lo.x+6*s,cy-27*s},{lo.x+92*s,cy+27*s},
              {(cx+.5f/192)/kColumns,(ry+.5f/120)/kRows},{(cx+1-.5f/192)/kColumns,(ry+1-.5f/120)/kRows},
              locked?IM_COL32(255,255,255,120):IM_COL32_WHITE);
          }
          float right=hi.x-18*s;
          const char* status_text=locked?"LOCKED":equipped==art.id?"EQUIPPED":"UNLOCKED";
          if(*status_text){
            const float dw=uno_frame::CapsWidth(uno_frame::Semibold(),14*s,status_text,1.2f*s);
            uno_frame::Caps(dl,uno_frame::Semibold(),14*s,{right-dw,cy-7*s},palette[uno_themes::kTextDim],status_text,1.2f*s);
            right-=dw+16*s;
          }
          const std::string how=HowToUnlock(art.id);
          const std::string_view desc=how;
          const auto ink=palette[locked?uno_themes::kTextDim:uno_themes::kText];
          dl->PushClipRect({lo.x+100*s,lo.y},{std::max(lo.x+100*s,right),hi.y},true);
          uno_frame::Text(dl,uno_frame::Regular(),24*s,{lo.x+100*s,desc.empty()?cy-12*s:lo.y+3*s},ink,art.name.data());
          if(!desc.empty())uno_frame::Text(dl,uno_frame::Regular(),15*s,{lo.x+100*s,lo.y+31*s},palette[uno_themes::kTextDim],desc);
          dl->PopClipRect();
          ImGui::PopID();
        }
        ImGui::PopStyleVar();ImGui::PopStyleColor(3);
      }
      LoopMenu();
      ImGui::EndChild();
    };
    const auto avail=ImGui::GetContentRegionAvail();
    if(external_width>0.f){
      draw_rows(avail.x);
      ImGui::SetNextWindowPos(external_pos,ImGuiCond_Always);
      ImGui::SetNextWindowSize({external_width,292.f*guide_row_scale_},ImGuiCond_Always);
      ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(27,35,47,245));
      ImGui::PushStyleColor(ImGuiCol_Border,IM_COL32(87,100,119,255));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,2.f*guide_row_scale_);
      if(ImGui::Begin("##full-auto-cosmetics-preview",nullptr,ImGuiWindowFlags_NoDecoration|
          ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoScrollbar)){
        gl::TextUnformatted("Preview");draw_art(.90f);
      }
      ImGui::End();ImGui::PopStyleVar();ImGui::PopStyleColor(2);
    }else if(avail.x>=366.0f*guide_row_scale_&&avail.y>=130.0f*guide_row_scale_){
      draw_rows(avail.x*.56f);
      ImGui::SameLine();
      if(ImGui::BeginChild("Pinned reward preview",{0,0},ImGuiChildFlags_None,
                           ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse))
        draw_art(0.90f);
      ImGui::EndChild();
    }else{
      draw_art(0.55f);
      draw_rows(0);
    }

  }

  void DrawFlagPreviews(ImVec2 external_pos={},float external_width=0.f) {
    if(!hud_settings.show_cosmetics.Get()){
      gl::TextDisabled("Cosmetic previews are off. Turn on Show Cosmetics under Game Settings.");
      return;
    }
    FlagTexture();
    flag_preview_selection_=int(EquippedFlag())-1;
    // The search lasts while the list is on screen: come back and it is empty.
    if (ImGui::GetFrameCount() - flag_search_frame_ > 2) flag_search_.fill(0);
    flag_search_frame_ = ImGui::GetFrameCount();
    gl::InputTextWithHint("##country search","Find country",flag_search_.data(),flag_search_.size());
    const auto fold=[](std::string s){
      for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+'a'-'A');
      return s;
    };
    const auto query=fold(flag_search_.data());
    static const auto order=[]{
      std::array<unsigned,uno::kCountryFlagNames.size()> ids{};
      for(unsigned i=0;i<ids.size();++i)ids[i]=i;
      // United States, Canada and United Kingdom first, then everyone else A to Z.
      std::ranges::sort(ids,{},[](unsigned i){
        const std::string_view name=uno::kCountryFlagNames[i];
        const int top=name.ends_with("(US)")?0:name.ends_with("(CA)")?1:name.ends_with("(GB)")?2:3;
        return std::pair{top,name};
      });
      return ids;
    }();
    if(ImGui::BeginChild("Country badge previews",{0,0},ImGuiChildFlags_NavFlattened)){
      if(focus_nav_){ImGui::SetKeyboardFocusHere();focus_nav_=false;}
      if(gl::Selectable("No flag",flag_preview_selection_<0))garage_.Equip("flags",{});
      for(const auto i:order){
        const auto name=uno::kCountryFlagNames[i];
        if(!query.empty()&&fold(std::string(name)).find(query)==std::string::npos)continue;
        if(flag_preview_texture_){
          const auto x=i%16,y=i/16;
          ImGui::Image(flag_preview_texture_->GetTexRef(),{30*guide_row_scale_,24*guide_row_scale_},
                     {(x+.03f)/16,(y+.03f)/16},{(x+.97f)/16,(y+.97f)/16});
          ImGui::SameLine();
        }
        ImGui::PushID(static_cast<int>(i));
        if(gl::Selectable(std::string(name).c_str(),flag_preview_selection_==static_cast<int>(i)))
          garage_.Equip("flags",std::to_string(i+1));
        ImGui::PopID();
      }
    }
    LoopMenu();
    ImGui::EndChild();
    if(external_width>0.f){
      ImGui::SetNextWindowPos(external_pos,ImGuiCond_Always);
      ImGui::SetNextWindowSize({external_width,292.f*guide_row_scale_},ImGuiCond_Always);
      ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(27,35,47,245));
      ImGui::PushStyleColor(ImGuiCol_Border,IM_COL32(87,100,119,255));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,2.f*guide_row_scale_);
      if(ImGui::Begin("##full-auto-flag-preview",nullptr,ImGuiWindowFlags_NoDecoration|
            ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoScrollbar)){
        gl::TextUnformatted("Preview");
        const auto i=flag_preview_selection_;
        if(i<0||static_cast<size_t>(i)>=uno::kCountryFlagNames.size())gl::TextDisabled("No flag");
        else{
          gl::TextWrapped("%s",std::string(uno::kCountryFlagNames[i]).c_str());
          if(flag_preview_texture_){
            const auto x=i%16,y=i/16;const float w=std::min(external_width-24.f*guide_row_scale_,180.f*guide_row_scale_);
            ImGui::Image(flag_preview_texture_->GetTexRef(),{w,w*.75f},
              {(x+.03f)/16,(y+.03f)/16},{(x+.97f)/16,(y+.97f)/16});
          }
        }
      }
      ImGui::End();ImGui::PopStyleVar();ImGui::PopStyleColor(2);
    }
  }
  void DrawCustomMusic() {
    using namespace full_auto::music_guide;
    const auto view=ViewMusicSettings();
    if(!view.library) {
      gl::TextDisabled("Custom Music is unavailable for the active local profile.");
      return;
    }
    gl::TextWrapped("Add WAV tracks to Music next to full_auto.toml, or put playlists in Music/Playlists. This folder isn't included in Cloud Saves.");
    switch(view.phase) {
      case Phase::unavailable: gl::TextDisabled("Audio route unavailable."); break;
      case Phase::off: gl::TextDisabled("Original soundtrack"); break;
      case Phase::preparing: gl::TextDisabled("Preparing track..."); break;
      case Phase::music_quiet_requested: gl::TextDisabled("Waiting for the soundtrack to hand off..."); break;
      case Phase::playing: gl::Text("Playing: %s",view.current_label.c_str()); break;
      case Phase::restoring: gl::TextDisabled("Restoring original soundtrack..."); break;
      case Phase::failed: gl::TextDisabled("Custom Music could not confirm a safe audio route."); break;
    }
    if(DrawSignInRow("custom-music-off","Off (Original Soundtrack)",44.0f))
      full_auto::music_guide::RequestMusicSetting(view,{Kind::off,0});
    const bool choose=view.phase==Phase::off||view.phase==Phase::playing;
    if(!view.library->tracks.empty()&&DrawSignInRow("custom-music-shuffle","Shuffle Tracks",44.0f,choose))
      full_auto::music_guide::RequestMusicSetting(view,{Kind::shuffle,0});
    if(view.library->tracks.empty()&&view.library->playlists.empty()){
      gl::TextDisabled("No WAV tracks found.");
      return;
    }
    const auto section=[&](const auto& names,Kind kind,const char* title,const char* id){
      if(names.empty())return;
      gl::TextDisabled("%s",title);
      for(unsigned i=0;i<names.size();++i){
        ImGui::PushID(static_cast<int>(i));
        if(DrawSignInRow(id,names[i].c_str(),44.0f,choose))
          full_auto::music_guide::RequestMusicSetting(view,{kind,i});
        ImGui::PopID();
      }
    };
    section(view.library->tracks,Kind::track,"Tracks","custom-music-track");
    section(view.library->playlists,Kind::playlist,"Playlists","custom-music-playlist");
  }

  void DrawConfig() {
    // All nine rows must fit the panel without scrolling.
    const struct TightRows {
      TightRows() { ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f)); }
      ~TightRows() { ImGui::PopStyleVar(); }
    } tight_rows;
    const bool hidden=hud_settings.streamer_mode.Get();
    const std::string hide_label=guide_lang::Trs("Hide Notifications")+": "+guide_lang::Trs(hidden?"On":"Off");
    if(DrawSignInRow("full-auto-hide-notifications",hide_label.c_str(),45.0f)){
      ChangeGuideSettings({{"full_auto.streamer_mode",hidden?"false":"true"}});
      return;
    }
#ifdef _WIN32
    if(full_auto::streamer::discord_static::ConfiguredProductAppId()){
      const bool enabled=hud_settings.discord_presence.Get();
      if(DrawSignInRow("full-auto-discord-presence",enabled?"Discord presence: On":"Discord presence: Off",45.0f)){
        ChangeGuideSettings({{"full_auto.discord_presence",enabled?"false":"true"}});
        return;
      }
    } else {
      gl::TextDisabled("Discord Rich Presence: unavailable (optional desktop runtime not installed).");
    }
#endif
    static constexpr std::array groups{"Display", "Graphics", "Audio", "Controls", "Keyboard & Mouse", "On-Screen Display", "Accessibility"};
    for (const auto* label : groups) {
      if (DrawSignInRow(label, label, 45.0f)) {
        config_group_label_ = label;
        PushPage(GuidePage::kConfigGroup);
        return;
      }
    }
    if (!config_status_.empty()) gl::TextWrapped("%s", config_status_.c_str());
  }

  void FlushGuideSettings(bool now = false) {
    const auto time = std::chrono::steady_clock::now();
    if (config_pending_.empty() || (!now && (time < config_save_at_ || ImGui::IsAnyItemActive())))
      return;
    if (settings_profile::Save(REX_PATHS().config_file.Get(), config_pending_)) {
      config_pending_.clear();
      config_status_ = config_needs_restart_ ? "Saved. Restart Full Auto to apply pending changes."
                                             : "Settings saved.";
    } else {
      config_status_ = "Could not save Full Auto settings. The existing file was left unchanged.";
      config_save_at_ = time + std::chrono::seconds(4);
      if (now) REXSYS_WARN("Full Auto Guide could not save pending settings");
    }
  }

  bool ChangeGuideSettings(const settings_profile::Changes& changes, bool restart = false) {
    if (changes.empty()) return false;
    for (const auto& [key, value] : changes) {
      const auto setting = REX_SETTINGS().Find(key);
      if (!setting) { restart = true; continue; }
      auto* opt = *setting;
      const auto layer = opt->GetLayer();
      if (layer == rex::SettingLayer::kLock || layer == rex::SettingLayer::kCommandLine ||
          layer == rex::SettingLayer::kEnvironment) {
        config_status_ = "This setting is locked by the current launch.";
        return false;
      }
      const auto check = opt->Check(SettingText(value));
      if (!check) { config_status_ = check.error().message; return false; }
      restart |= opt->IsFrozen();
    }
    // Keep linked resolution choices and group resets together on the next launch. Voice chat's
    // two switches are one choice that takes effect at once.
    const bool voice = std::all_of(changes.begin(), changes.end(), [](const auto& change) {
      return std::string_view(change.first).starts_with("full_auto.voice_");
    });
    restart |= changes.size() > 1 && !voice;
    if (!restart) {
      for (const auto& [key, value] : changes) {
        auto applied = REX_SETTINGS().SetText(key, SettingText(value));
        if (!applied) { config_status_ = applied.error().message; return false; }
        auto opt = REX_SETTINGS().Find(key);
        restart |= opt && (*opt)->IsRestartPending();
      }
    }
    for (const auto& [key, value] : changes) {
      config_pending_.insert_or_assign(key, value);
      config_selected_.insert_or_assign(key, value);
    }
    config_needs_restart_ |= restart;
    config_status_ = restart ? "Restart Full Auto to apply this setting." : "Saving…";
    config_save_at_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    return true;
  }

  static bool ValidBindings(std::string_view value, size_t max) {
    if (value.empty() || value.size() > 48 || max == 0) return false;
    std::set<std::string, std::less<>> seen;
    for (;;) {
      const auto end = value.find(',');
      const auto key = settings_profile::Trim(value.substr(0, end));
      if (key.empty() || !std::all_of(key.begin(), key.end(), [](char c) {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '_' || c == ' ';
          }) || !seen.emplace(key).second || seen.size() > max) return false;
      if (end == value.npos) return true;
      value.remove_prefix(end + 1);
    }
  }

  void ScanWiiSetupDevices() {
    wii_options_.clear();wii_setup_device_=0;
    using driving::WiiSetupAction;
    (void)driving::StockWiiSetup(WiiSetupAction::Cancel,0,false);
    if(!ui_.IsFocused())return;
    int count{};
    auto* list=SDL_GetGamepads(&count);
    if(list&&count>=0&&count<=64){
      for(int i=0;i<count;++i)if(driving::StockWiiDeviceCanCalibrate(list[i]))
        wii_options_.push_back(list[i]);
    }
    SDL_free(list);
  }

  void PumpWiiGuidePointer(ImGuiIO& io) {
    wii_ir_frame_={};
    wii_ir_profile_=wii_ir_generation_=0;
    const auto* vp=ImGui::GetMainViewport();
    auto& link=full_auto::progression_qa::AppStockRecordLink();
    const auto proof=link.View(link.Current(rex::kernel::GetProcessRuntime()));
    const auto profile=proof?proof->local.stock_owner:0;
    const auto title=GuideTitleEpoch();
    const auto r=wii_ir_owner_.AppliedRoute(profile,title);
    wii_ir_profile_=profile;
    wii_ir_generation_=r.generation;
    wii_ir_frame_scene_=SteamPageTag();
    const bool pointer_competes=io.MouseDelta.x!=0||io.MouseDelta.y!=0||ImGui::IsMouseDown(0)||
                                ImGui::IsMouseClicked(0)||keyboard_.active()||
                                ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopup);
    const wii::GuideViewport screen=vp?wii::GuideViewport{vp->Pos.x,vp->Pos.y,vp->Size.x,vp->Size.y}
                                      :wii::GuideViewport{};
    if(drawing_ir_layout_.x!=screen.w||drawing_ir_layout_.y!=screen.h||
       drawing_ir_origin_.x!=screen.x||drawing_ir_origin_.y!=screen.y) {
      drawing_ir_layout_={screen.w,screen.h};drawing_ir_origin_={screen.x,screen.y};
      ++wii_ir_layout_epoch_;
    }
    const bool allowed=screen.Valid()&&hud_settings.wii_ir_pointing.Get()&&r.device!=0&&
                       guide_shell.SelectedPad()==r.device&&open_progress_>=1.f&&
                       std::abs(blade_slide_)<.01f&&IsFullAutoFrontEnd();
    const auto raw=wii_ir_owner_.PumpMenu(profile,title,wii_ir_frame_scene_ ^ (wii_ir_layout_epoch_<<32),
                   SDL_GetTicks(),ui_.IsFocused(),allowed,pointer_competes);
    wii_ir_frame_=wii::RouteToGuide(raw,screen,allowed&&!pointer_competes&&ui_.IsFocused());
    guide_shell.SetWiiIrClaim(static_cast<std::uint32_t>(r.device),r.generation,
                             wii_ir_frame_.claim_a&&wii_ir_frame_.cursor.has_value());
    if(const auto& aim=wii_ir_frame_.cursor){
      (void)wii::PaintWiiGlove(*ImGui::GetForegroundDrawList(),{aim->x,aim->y,aim->angle},
                             {screen.x,screen.y,screen.w,screen.h},screen.h/720.f);
    }
  }
  bool WiiGuidePointerHit(std::uint64_t exact,ImVec2 lo,ImVec2 hi) {
    if(wii_ir_frame_scene_!=SteamPageTag()||ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopup))return false;
    const auto& cursor=wii_ir_frame_.click?wii_ir_frame_.click:wii_ir_frame_.cursor;
    if(!cursor)return false;
    const auto& p=*cursor;
    return wii_ir_control_.Visit(exact,true,p.x>=lo.x&&p.x<hi.x&&p.y>=lo.y&&p.y<hi.y);
  }
  void DrawWiiIrSetup() {
    using Status=wii::WiiGuideCalibrationOwner::Status;
    constexpr char popup[]="Wii Remote infrared calibration";
    auto& link=full_auto::progression_qa::AppStockRecordLink();
    const auto session=link.Current(rex::kernel::GetProcessRuntime());
    const auto proof=link.View(session);
    const auto owner=proof?proof->local.stock_owner:0;
    const auto title=GuideTitleEpoch();
    if(DrawSignInRow("wii-ir-calibration","Calibrate Wii Remote pointing")){
      wii_ir_devices_.clear();wii_ir_choice_=0;wii_ir_notice_.clear();
      (void)wii_ir_owner_.RefreshDriver();
      gl::OpenPopup(popup);
    }
    ImGui::SetNextWindowSize(ImVec2(485,0),ImGuiCond_Appearing);
    if(!gl::BeginPopupModal(popup,nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    wii_ir_draw_frame_=ImGui::GetFrameCount();
    const auto now=SDL_GetTicks();
    // Do not activate the IR transport while racing, and do not infer a user
    // from the SDL pad order. Explicit selection and a Begin click are required.
    const bool focus=ui_.IsFocused()&&IsFullAutoFrontEnd();
    gl::TextWrapped("Place a powered sensor bar near the screen. Select a Wii Remote, then start calibration. Hold the remote steady at each marker and choose Capture.");
    ImGui::BeginDisabled(!focus||!owner||wii_ir_owner_.Collecting());
    if(gl::Button("Find Wii Remotes")){
      wii_ir_devices_.clear();wii_ir_choice_=0;
      if(wii_ir_owner_.RefreshDriver()){
        int count=0;
        if(auto* devices=SDL_GetGamepads(&count)){
          for(int i=0;i<count;++i)if(wii_ir_owner_.Describe(devices[i]))wii_ir_devices_.push_back(devices[i]);
          SDL_free(devices);
        }
      }
      wii_ir_notice_=wii_ir_devices_.empty()?"No compatible Wii Remote detected.":"Choose a Wii Remote.";
    }
    if(!wii_ir_devices_.empty()){
      const auto selected=std::ranges::find(wii_ir_devices_,wii_ir_choice_);
      const auto label=selected==wii_ir_devices_.end()?std::string("Choose Wii Remote"):
          "Wii Remote "+std::to_string(std::distance(wii_ir_devices_.begin(),selected)+1);
      if(gl::BeginCombo("Remote##wii-ir",label.c_str())){
        for(std::size_t i=0;i<wii_ir_devices_.size();++i){
          const auto name="Wii Remote "+std::to_string(i+1);
          if(gl::Selectable(name.c_str(),wii_ir_choice_==wii_ir_devices_[i]))wii_ir_choice_=wii_ir_devices_[i];
        }
        ImGui::EndCombo();
      }
    }
    if(wii_ir_choice_&&gl::Button("Load Saved Calibration")){
      const auto folder=local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
      if(folder&&wii_ir_owner_.LoadFrom(*folder,wii_ir_choice_,owner,title,focus))
        wii_ir_notice_="Saved calibration loaded for this remote.";
      else wii_ir_notice_="No saved calibration matched this profile and Wii Remote.";
    }
    if(wii_ir_choice_&&gl::Button("Begin Calibration")){
      if(wii_ir_owner_.Begin(wii_ir_choice_,owner,title,focus))
        wii_ir_notice_="Waiting for a fresh signal from the sensor bar.";
      else wii_ir_notice_="Select a connected Wii Remote and try again.";
    }
    ImGui::EndDisabled();
    const auto* vp=ImGui::GetMainViewport();
    const auto marker=vp?wii_ir_owner_.Target({vp->Pos.x,vp->Pos.y,vp->Size.x,vp->Size.y}):std::nullopt;
    const bool awaiting=wii_ir_owner_.Collecting();
    if(marker&&focus){
      auto* top=ImGui::GetForegroundDrawList();
      const ImVec2 p{marker->x,marker->y};
      top->AddCircleFilled(p,9.f,IM_COL32(21,35,60,255),20);
      top->AddCircle(p,9.f,IM_COL32(255,255,255,255),20,1.5f);
      gl::TextUnformatted(marker->instruction);
    }
    const bool capture=awaiting&&focus&&gl::Button("Capture");
    const auto status=wii_ir_owner_.Pump(owner,title,now,focus,true,capture);
    if(status==Status::Ready)wii_ir_notice_="Aim held steady. Choose Capture.";
    else if(status==Status::Calibrated){
      const auto folder=local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
      wii_ir_notice_=folder&&wii_ir_owner_.SaveTo(*folder,owner,title)?
          "Calibration saved. Load it after reconnecting this remote.":
          "Calibration captured for this connection. This remote could not save a reusable calibration.";
    }
    else if(status==Status::Failed)wii_ir_notice_="Calibration failed. Check the sensor bar and try again.";
    else if(awaiting&&status==Status::Unknown)wii_ir_notice_="Calibration cancelled. Reconnect and choose the remote again.";
    else if(status==Status::Aiming)wii_ir_notice_="Hold the remote steady until the marker is ready.";
    if(!wii_ir_notice_.empty())gl::TextWrapped("%s",wii_ir_notice_.c_str());
    if(!owner)gl::TextDisabled("A local player profile is required.");
    if(gl::Button("Done##wii-ir")||guide_shell.BackPressed()||ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
      (void)wii_ir_owner_.Pump(owner,title,now,false,false,false);
      wii_ir_owner_.Stop();
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
  void DrawWiiSetup() {
    using driving::WiiSetupAction;
    constexpr char popup[]="Wii Remote calibration";
    if(DrawSignInRow("wii-setup-open","Calibrate a Wii Remote")){
      wii_setup_status_.clear();
      ScanWiiSetupDevices();
      gl::OpenPopup(popup);
    }
    ImGui::SetNextWindowSize(ImVec2(480,0),ImGuiCond_Appearing);
    if(!gl::BeginPopupModal(popup,nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    const bool focus=ui_.IsFocused();
    auto state=driving::StockWiiSetup(WiiSetupAction::Refresh,wii_setup_device_,focus);
    if(!focus){
      wii_options_.clear();wii_setup_device_=0;
      wii_setup_status_="Focus the game and refresh devices. Calibration was cancelled.";
    }
    gl::TextWrapped("Hold the Wii Remote sideways. Wii tilt steering is for solo offline races. A remote with a stable device ID can remember calibration on this Windows account.");
    ImGui::BeginDisabled(!focus);
    if(gl::Button("Refresh Wii Remotes")){ScanWiiSetupDevices();wii_setup_status_.clear();}
    if(wii_options_.empty())gl::TextDisabled("No compatible bare Wii Remote detected.");
    if(!wii_options_.empty()){
      std::string shown="Choose Wii Remote";
      if(wii_setup_device_){
        const auto it=std::ranges::find(wii_options_,wii_setup_device_);
        if(it!=wii_options_.end())shown="Wii Remote "+std::to_string(1+std::distance(wii_options_.begin(),it));
      }
      if(gl::BeginCombo("Controller",shown.c_str())){
        for(std::size_t i=0;i<wii_options_.size();++i){
          const std::string label="Wii Remote "+std::to_string(i+1);
          if(gl::Selectable(label.c_str(),wii_options_[i]==wii_setup_device_)){
            (void)driving::StockWiiSetup(WiiSetupAction::Cancel,0,false);
            wii_setup_device_=wii_options_[i];
            wii_setup_status_.clear();state={};
          }
        }
        ImGui::EndCombo();
      }
    }
    if(!state.step){
      ImGui::BeginDisabled(!wii_setup_device_);
      if(gl::Button("Start calibration")){
        const auto result=driving::StockWiiSetup(WiiSetupAction::Begin,wii_setup_device_,focus);
        wii_setup_status_=result.ok?"":"Could not start. Confirm the remote is still connected without an extension, then refresh.";
      }
      ImGui::EndDisabled();
    }else if(state.step<4){
      const char* cue=state.step==1?"Hold the remote at center.":state.step==2?"Tilt left and hold.":"Tilt right and hold.";
      gl::TextWrapped("%s",cue);
      if(gl::Button("Capture position")){
        const auto result=driving::StockWiiSetup(WiiSetupAction::Capture,wii_setup_device_,focus);
        wii_setup_status_=result.ok?"":"Position not captured. Hold the requested pose, then try again.";
      }
    }else if(gl::Button("Use this calibration")){
      const auto result=driving::StockWiiSetup(WiiSetupAction::Use,wii_setup_device_,focus);
      wii_setup_status_=!result.ok?"Could not confirm this calibration.":result.persisted?"Calibration saved on this PC. Enable Wii tilt steering in Controls.":"Calibrated for this session. Enable Wii tilt steering in Controls.";
    }
    ImGui::EndDisabled();
    if(!wii_setup_status_.empty())gl::TextWrapped("%s",wii_setup_status_.c_str());
    if(gl::Button("Close Wii setup")||guide_shell.BackPressed()||ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
      (void)driving::StockWiiSetup(WiiSetupAction::Cancel,0,false);
      wii_setup_device_=0;wii_options_.clear();ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }

  // The renderer draws the HDR calibration squares in absolute nits, so they test the
  // display itself; the menu only says where, small and just right of the Guide. Asked for
  // each frame, so they go away as soon as the page does.
  static void ShowHdrTestSquares() {
    const auto* viewport = ImGui::GetMainViewport();
    const float side = viewport->Size.y * 0.11f, right = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x;
    const float x = std::min(right + side * 0.66f, viewport->Pos.x + viewport->Size.x - side * 1.1f);
    const float y = viewport->Pos.y + (viewport->Size.y - side * 3.4f) * 0.5f;
    HdrTestWanted() = {int((x - viewport->Pos.x) / viewport->Size.x * 10000.0f),
                       int((y - viewport->Pos.y) / viewport->Size.y * 10000.0f),
                       int(side / viewport->Size.y * 10000.0f)};
  }

  void DrawConfigGroup() {
    settings_profile::Changes defaults;
    if(std::string_view(config_group_label_)=="Controls"){
      if(driving::StockWheelShiftAvailable()){
        constexpr char key[]="full_auto.manual_wheel_transmission";
        defaults.insert_or_assign(key,"true");
        const bool on=hud_settings.manual_wheel_transmission.Get();
        if(DrawSignInRow("manual-wheel-transmission",on?"Manual wheel and shifter: On":"Manual wheel and shifter: Off"))
          ChangeGuideSettings({{key,on?"false":"true"}});
        gl::TextWrapped("Turn on manual shifting to use a mapped shifter or the wheel paddles. Separate pedals also work in automatic.");
      }
      if(driving::StockWheelShiftAvailable()){
        constexpr char wii_key[]="full_auto.wii_tilt_steering";
        defaults.insert_or_assign(wii_key,"true");
        const bool enabled=hud_settings.wii_tilt_steering.Get();
        if(DrawSignInRow("wii-tilt-steering",enabled?"Wii Remote tilt steering: On":"Wii Remote tilt steering: Off"))
          ChangeGuideSettings({{wii_key,enabled?"false":"true"}});
        DrawWiiSetup();
        constexpr char ir_key[]="full_auto.wii_ir_pointing";
        defaults.insert_or_assign(ir_key,"true");
        const bool ir_on=hud_settings.wii_ir_pointing.Get();
        if(DrawSignInRow("wii-ir-pointing",ir_on?"Wii Remote Guide pointing: On":"Wii Remote Guide pointing: Off"))
          ChangeGuideSettings({{ir_key,ir_on?"false":"true"}});
        DrawWiiIrSetup();
      }
      if(DrawSignInRow("wheel-setup","Separate Wheel Pedals and Shifter"))
        gl::OpenPopup("Separate Wheel Pedals and Shifter");
      ImGui::SetNextWindowSize(ImVec2(510,0),ImGuiCond_Appearing);
      if(gl::BeginPopupModal("Separate Wheel Pedals and Shifter",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        if(!wheel_setup_&&ui_.IsFocused()){
          const auto data=local_media::DataRoot(REX_PATHS().config_file.Get(),REX_PATHS().user_root.Get());
          if(data)wheel_setup_=std::make_unique<wheel::WheelSetupView>(*data);
        }
        if(wheel_setup_)wheel_setup_->Draw(ui_.IsFocused());
        else gl::TextWrapped("Wheel setup needs a focused window and a supported local settings folder.");
        if(gl::Button("Done")||guide_shell.BackPressed()||ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
          wheel_setup_.reset();ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
      }else if(!ImGui::IsPopupOpen(gl::Label("Separate Wheel Pedals and Shifter").c_str()))wheel_setup_.reset();
    }else wheel_setup_.reset();
    for (const auto& entry : GuideSettings()) {
      if (entry["group"] != config_group_label_) continue;
      const auto id = entry["id"].get<std::string>();
      // Live HDR calibration is provided by the active DirectX 12 renderer.
      // On other renderers, don't let the Guide queue an ineffective change.
      if ((id == "hdr_peak" || id == "hdr_brightness" || id == "hdr_black_level" || id == "hdr_saturation") &&
          (SettingCurrent("gpu.driver") != "d3d12" ||
           !REX_SETTINGS().Find("gpu.d3d12.hdr_peak_nits"))) continue;
      const auto label = entry["label"].get<std::string>();
      const auto values = ChangeMap(entry["defaults"]);
      defaults.insert(values.begin(), values.end());
      if (entry.contains("bindings")) {
        const auto& bindings = entry["bindings"];
        const size_t max = bindings.at("max").get<size_t>();
        for (const auto& action : bindings["actions"]) {
          const auto key = NativeKey(action["key"].get<std::string>());
          std::string current = SettingCurrent(key);
          if (current.empty()) current = SettingText(values.at(key));
          const auto name = action["label"].get<std::string>();
          const auto shown = guide_lang::Trs(name) + ": " + guide_lang::Trs(RacerKeyLabel(current, "Unbound"));
          if (DrawSignInRow(key.c_str(), shown.c_str())) {
            keyboard_.Open({name, "Enter up to two key names, separated by a comma.", uno::keys::ToLayout(current), false, 48,
                [this, key, max](std::optional<std::string> value) {
                  if (!value) return;
                  *value = uno::keys::FromLayout(*value);
                  if (!ValidBindings(*value, max)) {
                    config_status_ = "Enter valid key names, separated by commas.";
                    return;
                  }
                  ChangeGuideSettings({{key, SettingsJson(*value).dump()}}, key != "full_auto.guide_key");
                }});
          }
        }
      } else if (entry.contains("choices")) {
        const auto& choices = entry["choices"];
        size_t selected = choices.size();
        for (size_t i = 0; i < choices.size(); ++i) {
          const auto option = ChangeMap(choices[i]["set"]);
          if (std::all_of(option.begin(), option.end(), [&](const auto& pair) {
                auto v = SettingCurrent(pair.first);
                if (v.empty()) v = SettingText(values.at(pair.first));
                return SameSetting(v, SettingText(pair.second));
              })) { selected = i; break; }
        }
        const std::string shown = guide_lang::Trs(label) + ": " +
            guide_lang::Trs(selected == choices.size() ? std::string("Custom") : choices[selected]["label"].get<std::string>());
        if (DrawSignInRow(id.c_str(), shown.c_str()))
          ChangeGuideSettings(ChangeMap(choices[selected == choices.size() ? 0 :
                                               (selected + 1) % choices.size()]["set"]),
                              id == "renderer");
        if (id == "hdr")
          gl::TextWrapped("If you don't know your display's HDR rating (nits), check the manufacturer's website.");
      } else if (entry.contains("slider")) {
        const auto& slider = entry["slider"];
        const auto key = NativeKey(slider["key"].get<std::string>());
        const auto lo = slider["min"].get<int>(), hi = slider["max"].get<int>();
        const auto step = slider["step"].get<int>();
        const auto text = SettingCurrent(key);
        double parsed_value{};
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), parsed_value);
        auto number = parsed.ec == std::errc{} && std::isfinite(parsed_value)
            ? static_cast<int>(std::clamp(parsed_value, double(lo), double(hi)))
            : std::stoi(values.at(key));
        // Use actual step indices so one D-pad increment advances one launcher step.
        const int ticks = std::max(1, (hi - lo + step - 1) / step);
        int tick = std::clamp(int(std::lround(double(number - lo) / step)), 0, ticks);
        const auto shown = std::to_string(std::min(hi, lo + tick * step));
        ImGui::PushID(id.c_str());
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.57f);
        if (ImGui::SliderInt(gl::Label(label.c_str()).c_str(), &tick, 0, ticks, shown.c_str(), ImGuiSliderFlags_AlwaysClamp))
          ChangeGuideSettings({{key, std::to_string(std::min(hi, lo + tick * step))}});
        ImGui::PopID();
        if (id == "hdr_peak") {
          gl::TextWrapped("Raise peak brightness until the logo in the top square disappears, then go back one step.");
        } else if (id == "hdr_brightness") {
          gl::TextWrapped("Paper white sets how bright menus and whites look. The middle square shows it.");
        } else if (id == "hdr_black_level") {
          gl::TextWrapped("Raise black only until the logo in the bottom square is just visible. Keep 0 if you can already see it.");
        } else if (id == "hdr_saturation") {
          gl::TextWrapped("Saturation changes colour strength. 100 is the game's own colour.");
          gl::TextWrapped("The squares show beside the Guide while HDR output is on. Windows HDR and DirectX 12 are needed.");
        }
      }
    }
    if (!defaults.empty() && DrawSignInRow("reset-config", "Reset to Defaults")) gl::OpenPopup("Reset this page?");
    if (gl::BeginPopupModal("Reset this page?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
      gl::TextWrapped("Put every setting on this page back to its default?");
      if (gl::Button("Reset")) {
        ChangeGuideSettings(defaults);
        ImGui::CloseCurrentPopup();
      }
      ImGui::SameLine();
      if (gl::Button("Cancel")) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
    if (std::string_view(config_group_label_) == "Display" && SettingCurrent("gpu.driver") == "d3d12" &&
        REX_SETTINGS().Find("gpu.d3d12.hdr_test_size") && SettingCurrent("gpu.d3d12.hdr") == "true" &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) ShowHdrTestSquares();
    if (!config_status_.empty()) gl::TextWrapped("%s", config_status_.c_str());
  }


  void DrawMatchCount() {
    if (const auto count = online_.MatchCount()) {
      gl::Text("Active Matches: %zu", *count);
    } else {
      gl::TextUnformatted(!backend_->signed_in() || (!mock_ && !backend_->connected()) ? "Active Matches: Not Signed In" :
          mock_ ? "Active Matches: Offline preview" :
          backend_->connected() ? "Active Matches: Unavailable" : "Active Matches: Not online");
    }
  }

  void DrawLobbyBrowser() {
    DrawMatchCount();
    if (gl::Button("Refresh lobbies")) {
      online_.RefreshLobbies();
    }
    if (const auto count = online_.MatchCount(); count && *count == 0) {
      gl::TextUnformatted("No Full Auto sessions are currently listed.");
    }
    for (const auto& lobby : online_.Lobbies()) {
      ImGui::PushID(lobby.id.c_str());
      gl::TextUnformatted(lobby.host.empty() ? "Host unknown" : lobby.host.c_str());
      ImGui::SameLine();
      gl::TextDisabled("%s%s", lobby.ranked ? "Ranked" : "Player match",
                          lobby.in_progress ? " · In progress" : "");
      if (lobby.players) {
        ImGui::SameLine();
        gl::TextDisabled("%u players", *lobby.players);
      }
      if (lobby.host_xuid && lobby.host_xuid == backend_->me().xuid) {
        if (gl::BeginCombo("Invite a friend", "Choose an online friend")) {
          for (const auto& entry : backend_->friends()) {
            if (entry.online && !social_->pending &&
                gl::Selectable(entry.profile.gamertag.c_str())) {
              backend_->SendInvite(entry.profile.gamertag, lobby.id, Track(social_));
            }
          }
          ImGui::EndCombo();
        }
      }
      ImGui::PopID();
    }
    if (!social_->message.empty()) {
      gl::TextWrapped("%s", social_->message.c_str());
    }
  }

  nlohmann::json ThemeData() const {
    auto theme = uno_theme_;
    for (size_t i = 0; i < dark_palette_.size(); ++i) {
      theme.dark.colors[kThemeMapping[i]] = ImGui::ColorConvertFloat4ToU32(dark_palette_[i]);
      theme.light.colors[kThemeMapping[i]] = ImGui::ColorConvertFloat4ToU32(light_palette_[i]);
    }
    theme.image_alpha = background_alpha_;
    return nlohmann::json::parse(uno_themes::DataJson(theme));
  }

  void LoadTheme() {
    ApplyBuiltInTheme(uno_themes::Default());
    if (std::ifstream legacy(directory_ / "accent.txt"); legacy) {
      auto& accent = dark_palette_[0];
      ImVec4 saved = accent;
      if (legacy >> saved.x >> saved.y >> saved.z && std::isfinite(saved.x) &&
          std::isfinite(saved.y) && std::isfinite(saved.z)) {
        accent = ImVec4(std::clamp(saved.x, 0.0f, 1.0f), std::clamp(saved.y, 0.0f, 1.0f),
                        std::clamp(saved.z, 0.0f, 1.0f), 1.0f);
      }
    }
    try {
      if (std::ifstream preferences(directory_ / "theme.json"); preferences) {
        const auto data = nlohmann::json::parse(preferences);
        ApplyThemeData(data);
        uno_theme_.name = data.value("theme_name", uno_theme_.name);
        uno_theme_.key = data.value("theme_key", uno_theme_.key);
        dark_theme_ = data.value("dark_mode", false);
        popups_ = data.value("notification_popups", true);
        rexglue_guide::g_messages_friends_only = data.value("messages_friends_only", false);
        guide_sounds_ = data.value("guide_sounds", true);
        guide_audio::SetEnabled(guide_sounds_);
        show_nsfw_themes_ = data.value("show_nsfw_themes", false);
        gallery_sort_ = std::clamp(data.value("gallery_sort", 0), 0, 3);
        if (data.value("local_image", false)) {
          const auto path = (directory_ / "theme-background.img").u8string();
          background_bytes_ = ReadThemeImageFile(reinterpret_cast<const char*>(path.c_str()));
        }
        theme_id_ = data.value("theme_id", 0);
        theme_updated_ = data.value("theme_updated", int64_t{0});
        theme_has_image_ = data.value("theme_has_image", false);
        backend_->SetThemeInUse(theme_id_);
      }
    } catch (const nlohmann::json::exception&) {
      appearance_status_ = "Could not read the saved Guide theme.";
    }
  }

  void ReadThemeColors() {
    for (size_t i = 0; i < dark_palette_.size(); ++i) {
      dark_palette_[i] = ImGui::ColorConvertU32ToFloat4(uno_theme_.dark.colors[kThemeMapping[i]]);
      light_palette_[i] = ImGui::ColorConvertU32ToFloat4(uno_theme_.light.colors[kThemeMapping[i]]);
    }
    background_alpha_ = uno_theme_.image_alpha;
  }

  void ApplyThemeData(const nlohmann::json& data) {
    uno_themes::ParseData(data.dump(), &uno_theme_);
    ReadThemeColors();
  }

  void ApplyBuiltInTheme(const uno_themes::Theme& theme) {
    uno_theme_ = theme;
    ReadThemeColors();
  }

  void SaveThemeToDisk() {
    std::error_code error;
    std::filesystem::create_directories(directory_, error);
    auto data = ThemeData();
    data["theme_name"] = uno_theme_.name;
    data["theme_key"] = uno_theme_.key;
    data["dark_mode"] = dark_theme_;
    data["notification_popups"] = popups_;
    data["messages_friends_only"] = bool(rexglue_guide::g_messages_friends_only);
    data["guide_sounds"] = guide_sounds_;
    data["show_nsfw_themes"] = show_nsfw_themes_;
    data["gallery_sort"] = gallery_sort_;
    data["theme_id"] = theme_id_;
    data["theme_updated"] = theme_updated_;
    data["theme_has_image"] = theme_has_image_;
    data["local_image"] = !background_bytes_.empty();
    if (!background_bytes_.empty()) {
      std::ofstream file(directory_ / "theme-background.img", std::ios::binary | std::ios::trunc);
      file.write(background_bytes_.data(), static_cast<std::streamsize>(background_bytes_.size()));
      file.close();
      if (!file) {
        appearance_status_ = "Could not save the background image.";
        return;
      }
    }
    std::ofstream theme(directory_ / "theme.json", std::ios::trunc);
    theme << data.dump(2) << '\n';
    theme.close();
    appearance_status_ = theme ? "Guide theme saved on this PC." : "Could not save the theme.";
  }

  ImTextureData* ActiveThemeArtwork() {
    if (background_alpha_ <= 0.0f) return nullptr;
    const bool local = !background_bytes_.empty();
    if (!local && (!theme_has_image_ || theme_id_ <= 0)) return nullptr;
    const unsigned blur_step = unsigned(std::lround(std::clamp(uno_theme_.image_blur, 0.0f, 1.0f) * 32.0f));
    const auto key = local ? std::format("local:{}:{}", theme_local_revision_, blur_step)
                           : std::format("server:{}:{}:{}", theme_id_, theme_updated_, blur_step);
    if (key != active_background_key_) {
      const auto image = local ? std::string_view(background_bytes_)
                               : std::string_view{};
      std::string downloaded;
      if (!local) downloaded = backend_->ThemeImage(theme_id_, theme_updated_);
      if (!local && downloaded.empty()) return nullptr;  // may still be loading
      auto next = DecodeGuideTexture(local ? image : std::string_view(downloaded), blur_step / 32.0f);
      retired_background_ = std::move(active_background_);
      active_background_ = std::move(next);
      active_background_key_ = key;  // also cache invalid bytes until source/blur changes
    }
    return active_background_.get();
  }

  void DrawAppearance() {
    if (DrawSignInRow("mode", dark_theme_ ? "Mode: Dark" : "Mode: Light")) {
      dark_theme_ = !dark_theme_;
      SaveThemeToDisk();
    }
    const auto theme_label = "Theme: " + uno_theme_.name;
    if (restore_theme_focus_) {
      ImGui::SetKeyboardFocusHere();
      restore_theme_focus_ = false;
    }
    if (DrawSignInRow("theme", theme_label.c_str())) PushPage(GuidePage::kThemeGallery);
    if (DrawSignInRow("nsfw", show_nsfw_themes_ ? "Show NSFW Themes: On" : "Show NSFW Themes: Off")) {
      show_nsfw_themes_ = !show_nsfw_themes_;
      SaveThemeToDisk();
    }
    if (DrawSignInRow("designer", "Theme Designer")) PushPage(GuidePage::kThemeDesigner);
    if (DrawSignInRow("sounds", guide_sounds_ ? "Guide Sounds: On" : "Guide Sounds: Off")) {
      guide_sounds_ = !guide_sounds_;
      guide_audio::SetEnabled(guide_sounds_);
      SaveThemeToDisk();
    }
    const bool friends_only = rexglue_guide::g_messages_friends_only;
    if (DrawSignInRow("messages-from", friends_only ? "Messages From: Friends Only" : "Messages From: Everyone")) {
      rexglue_guide::g_messages_friends_only = !friends_only;
      SaveThemeToDisk();
    }
    if (DrawSignInRow("popups", popups_ ? "Notification Pop-ups: On" : "Notification Pop-ups: Off")) {
      popups_ = !popups_;
      if (!popups_) toast_queue_.Clear();
      SaveThemeToDisk();
    }
    if (full_auto::version_gate::CanUpdateAndRestart() &&
        DrawSignInRow("update", "Update and Restart") && full_auto::version_gate::StartUpdateAndRestart())
      rex::app::RequestShutdown(0);
    {
      const bool on = voice_chat::settings.voice_chat.Get();
      const bool friends = on && voice_chat::settings.voice_friends_only.Get();
      const std::string shown = guide_lang::Trs("Voice Chat") + ": " +
          guide_lang::Trs(friends ? "Friends Only" : on ? "On" : "Off");
      // Off, On, Friends Only.
      if (DrawSignInRow("voice", shown.c_str()))
        ChangeGuideSettings({{"full_auto.voice_chat", friends ? "false" : "true"},
                             {"full_auto.voice_friends_only", on && !friends ? "true" : "false"}});
      if (on && !voice_chat::settings.voice_open_mic.Get()) {
        const std::string talk = guide_lang::Trs("Push to talk") + ": " +
            uno::keys::LocalName(voice_chat::settings.push_to_talk_key.Get());
        gl::TextDisabled("%s", talk.c_str());
      }
    }
    if (backend_->signed_in() &&
        DrawSignInRow("sync", sync_achievements_ ? "Sync Achievement Unlocks: On" : "Sync Achievement Unlocks: Off"))
      sync_achievements_ = !sync_achievements_;
    if (!guide_audio::HasClips()) gl::TextDisabled("No optional Guide sound clips are bundled.");
  }

  bool DrawThemeCard(const uno_themes::Theme& theme, bool in_use, float w, float h) {
    using namespace uno_frame;
    const auto px = [this](float x) { return x * guide_row_scale_; };
    const auto lo = ImGui::GetCursorScreenPos();
    const ImVec2 hi(lo.x + w, lo.y + h);
    ImGui::PushID(theme.key.c_str());
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0,0,0,0));
    const bool choose = gl::Selectable("##theme-card", false, ImGuiSelectableFlags_None, {w,h});
    const bool highlight = ImGui::IsItemFocused() || ImGui::IsItemHovered();
    ImGui::PopStyleColor(3);
    ImGui::PopID();
    if (!ImGui::IsItemVisible()) return choose;
    auto* dl = ImGui::GetWindowDrawList();
    const auto& c = theme.palette(dark_theme_).colors;
    if (highlight)
      dl->AddRectFilled({lo.x-px(3),lo.y-px(3)}, {hi.x+px(3),hi.y+px(3)}, color::kGreen, px(10));
    dl->AddRectFilled(lo, hi, IM_COL32(0,0,0,215), px(8));
    const ImVec2 end(hi.x, lo.y + std::floor(w * 0.56f));
    dl->AddRectFilled(lo, end, c[uno_themes::kBlade], px(8), ImDrawFlags_RoundCornersTop);
    if (theme.server_id && theme.has_image) {
      const auto key = std::make_pair(theme.server_id, theme.updated);
      auto picture = gallery_pictures_.find(key);
      if (picture == gallery_pictures_.end() && gallery_pictures_.size() < 24) {
        const auto bytes = backend_->ThemeImage(theme.server_id, theme.updated);
        if (!bytes.empty()) picture = gallery_pictures_.emplace(key, DecodeGuideTexture(bytes)).first;
      }
      if (picture != gallery_pictures_.end() && picture->second) {
        auto& t = *picture->second;
        const float iw = float(t.Width), ih = float(t.Height);
        const float scale = std::max(w/iw,(end.y-lo.y)/ih);
        const float u = w/(scale*iw), v = (end.y-lo.y)/(scale*ih);
        dl->AddImageRounded(t.GetTexRef(), lo, end, {(1-u)/2,(1-v)/2}, {(1+u)/2,(1+v)/2},
                            WithAlpha(color::kWhite, theme.image_alpha), px(8), ImDrawFlags_RoundCornersTop);
      }
    }
    const float s = (end.y-lo.y)/10.0f;
    const auto pt = [&](float x,float y) {return ImVec2(lo.x+s*x,lo.y+s*y);};
    dl->AddRectFilled(pt(0.5f,0.5f),pt(2,9.5f),c[uno_themes::kBladeStrip],s*0.4f);
    dl->AddCircle(pt(1.25f,1.6f),s*0.45f,c[uno_themes::kAccentLight],16,s*0.18f);
    const float edge = w/s-0.6f;
    dl->AddRectFilled(pt(2.6f,1),pt(edge,2.6f),c[uno_themes::kAccent],s*0.3f);
    for (int row=0; row<3; ++row) {
      const float y = row ? 3.6f + (row-1)*1.7f : 1.55f;
      dl->AddRectFilled(pt(3.1f,y), pt(3.1f + (edge-3.1f)*(row==1?0.60f:0.48f),y+0.5f),
                        c[uno_themes::kText],s*0.2f);
      if (row) dl->AddRectFilled(pt(3.1f,y+0.75f),pt(3.1f+(edge-3.1f)*0.35f,y+1.05f),
                                 c[uno_themes::kTextDim],s*0.15f);
    }
    dl->PushClipRect({lo.x+px(8),end.y}, {hi.x-px(in_use?40:5),hi.y}, true);
    Text(dl, Regular(), px(22), {lo.x+px(10),end.y+px(5)}, color::kText, theme.name);
    Text(dl, Regular(), px(16), {lo.x+px(10),end.y+px(30)}, color::kTextDim,
         theme.server_id ? "by " + theme.author : "Built in");
    if (theme.server_id)
      Text(dl, Regular(), px(14), {lo.x+px(10),end.y+px(49)}, color::kTextDim,
           std::to_string(theme.likes)+" likes  "+std::to_string(theme.users)+" using");
    dl->PopClipRect();
    if (in_use) Text(dl, Semibold(), px(14), {hi.x-px(38),end.y+px(9)}, color::kGreenLight, "IN USE");
    if (theme.nsfw) {
      dl->AddRectFilled({hi.x-px(49),lo.y+px(5)}, {hi.x-px(5),lo.y+px(24)},IM_COL32(190,40,40,230),px(4));
      Text(dl, Semibold(), px(12), {hi.x-px(45),lo.y+px(7)}, color::kWhite, "NSFW");
    }
    return choose;
  }

  void DrawThemeGallery() {
    constexpr const char* names[] = {"Most Liked", "Most Used", "Newest", "Name"};
    const std::string sort_label = std::string("Sort: ") + names[gallery_sort_] + "###gallery-sort";
    if (gl::Button(sort_label.c_str()) || (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
        (footer_sort_ || guide_shell.WestPressed() || ImGui::IsKeyPressed(ImGuiKey_X, false)))) {
      gallery_sort_ = (gallery_sort_ + 1) % 4;
      SaveThemeToDisk();
    }
    if (!show_nsfw_themes_) {
      ImGui::SameLine();
      gl::TextDisabled("NSFW hidden");
    }
    const auto& server_themes = backend_->themes();
    std::vector<const rexglue_guide::ServerTheme*> community;
    community.reserve(server_themes.size());
    for (const auto& theme : server_themes) {
      if (!theme.nsfw || show_nsfw_themes_) community.push_back(&theme);
    }
    std::stable_sort(community.begin(), community.end(), [this](const auto* left, const auto* right) {
      const auto& l = *left;
      const auto& r = *right;
      switch (gallery_sort_) {
        case 0: return l.likes != r.likes ? l.likes > r.likes : l.users > r.users;
        case 1: return l.users != r.users ? l.users > r.users : l.likes > r.likes;
        case 2: return l.created > r.created;
        default: return l.name < r.name;
      }
    });
    const auto& built = uno_themes::BuiltIn();
    // Fixed columns preserve native ImGui D-pad/keyboard focus and mouse activation.
    const float spacing = 14.0f * guide_row_scale_;
    const int cols = ImGui::GetContentRegionAvail().x < 400.0f * guide_row_scale_ ? 2 : 3;
    const float w = std::max(1.0f, std::floor((ImGui::GetContentRegionAvail().x - (cols-1)*spacing) / cols));
    const float h = std::floor(w*0.56f) + 70.0f * guide_row_scale_;
    size_t index = 0;
    const auto next = [&] { if (index++ % cols != 0) ImGui::SameLine(0,spacing); };
    for (const auto& theme : built) {
      next();
      if (DrawThemeCard(theme, uno_theme_.key == theme.key && theme_id_ == 0, w, h)) {
        ApplyBuiltInTheme(theme);
        theme_id_ = 0;
        theme_has_image_ = false;
        background_bytes_.clear();
        backend_->SetThemeInUse(0);
        SaveThemeToDisk();
      }
    }
    for (const auto* item : community) {
      const auto& entry = *item;
      next();
      auto theme = uno_themes::Default();
      // Palette JSON is unchanged for almost every open-frame redraw. Cache the
      // parsed preview, but keep names, votes and privacy flags from the current reply.
      if (entry.data.size() <= 64 * 1024) {
        auto cached = theme_previews_.find(entry.id);
        if (cached != theme_previews_.end() && cached->second.first != entry.data) {
          theme_previews_.erase(cached);
          cached = theme_previews_.end();
        }
        if (cached != theme_previews_.end()) {
          theme = cached->second.second;
        } else {
          uno_themes::ParseData(entry.data, &theme);
          if (theme_previews_.size() < 128)
            theme_previews_.emplace(entry.id, std::pair{entry.data, theme});
        }
      }
      theme.key = "server:" + std::to_string(entry.id);
      theme.name = entry.name;
      theme.author = entry.author;
      theme.server_id = entry.id;
      theme.nsfw = entry.nsfw;
      theme.updated = entry.updated;
      theme.has_image = entry.has_image;
      theme.likes = entry.likes;
      theme.users = entry.users;
      if (DrawThemeCard(theme, entry.id == theme_id_, w, h)) ApplyCommunityTheme(entry);
    }
    if (backend_->signed_in() && backend_->connected()) {
      const auto my_xuid = backend_->me().xuid;
      const auto& themes = backend_->themes();
      const auto selected = std::ranges::find(themes, theme_id_, &rexglue_guide::ServerTheme::id);
      if (selected != themes.end() && (!selected->nsfw || show_nsfw_themes_)) {
        gl::Text("%d likes", selected->likes);
        ImGui::BeginDisabled(social_->pending);
        if (gl::Button(selected->liked ? "Unlike Theme" : "Like Theme") ||
            (!social_->pending && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
             (footer_like_ || ImGui::IsKeyPressed(ImGuiKey_Y, false) ||
              ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false))))
          backend_->LikeTheme(selected->id, !selected->liked, Track(social_));
        if (my_xuid && selected->author_xuid == my_xuid) {
          ImGui::SameLine();
          if (gl::Button("Delete Theme")) gl::OpenPopup("Delete community theme?");
        }
        ImGui::EndDisabled();
        if (my_xuid && selected->author_xuid == my_xuid &&
            gl::BeginPopupModal("Delete community theme?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
          gl::TextWrapped("Delete %s from RexLiveless?", selected->name.c_str());
          if (gl::Button("Delete##theme_confirm")) {
            backend_->DeleteTheme(selected->id, Track(social_));
            theme_id_ = 0;
            theme_has_image_ = false;
            backend_->SetThemeInUse(0);
            SaveThemeToDisk();
            ImGui::CloseCurrentPopup();
          }
          ImGui::SameLine();
          if (gl::Button("Cancel")) ImGui::CloseCurrentPopup();
          ImGui::EndPopup();
        }
      }
      gl::InputText("Theme name", theme_name_.data(), theme_name_.size());
      ImGui::BeginDisabled(social_->pending || theme_name_[0] == 0 || backend_->theme_quota() == 0);
      if (gl::Button("Share theme with RexLiveless")) {
        auto done = Track(social_);
        backend_->SaveTheme(0, theme_name_.data(), ThemeData().dump(), false,
            [backend = backend_.get(), done = std::move(done), image = background_bytes_](
                const auto& result, int id) mutable {
              if (result.ok && id > 0 && !image.empty()) {
                backend->SetThemeImage(id, std::move(image), std::move(done));
              } else {
                done(result);
              }
            });
      }
      ImGui::EndDisabled();

    }
    if (!appearance_status_.empty()) {
      gl::TextWrapped("%s", appearance_status_.c_str());
    }
    if (!social_->message.empty()) {
      gl::TextWrapped("%s", social_->message.c_str());
    }
  }

  void DrawThemeDesigner() {
    gl::Text("Editing: %s", dark_theme_ ? "Dark Mode" : "Light Mode");
    auto& palette = dark_theme_ ? uno_theme_.dark : uno_theme_.light;
    if (gl::Button(dark_theme_ ? "Copy Light Mode Colours" : "Copy Dark Mode Colours")) {
      palette = dark_theme_ ? uno_theme_.light : uno_theme_.dark;
      ReadThemeColors();
    }
    for (int index = 0; index < uno_themes::kElementCount; ++index) {
      const auto& element = uno_themes::Info(index);
      auto color = ImGui::ColorConvertU32ToFloat4(palette.colors[index]);
      if (ImGui::ColorEdit4(element.name, &color.x,
                            ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_DisplayHex)) {
        palette.colors[index] = ImGui::ColorConvertFloat4ToU32(color);
        const float opacity = background_alpha_;
        ReadThemeColors();
        background_alpha_ = opacity;
      }
    }
    ImGui::Separator();
    gl::SliderFloat("Background opacity", &background_alpha_, 0, 1, "%.2f");
    gl::SliderFloat("Background image blur", &uno_theme_.image_blur, 0, 1, "%.2f");
    gl::InputText("Background PNG or JPEG path", background_path_.data(), background_path_.size());
    if (gl::Button("Load background")) {
      auto image = ReadThemeImageFile(background_path_.data());
      auto texture = DecodeGuideTexture(image);
      if (texture) {
        ++theme_local_revision_;
        background_bytes_ = std::move(image);
        theme_has_image_ = false;
      } else {
        appearance_status_ = "Choose a PNG or JPEG under 8 MiB and up to 4096 pixels per side.";
      }
    }
    ImGui::SameLine();
    if (gl::Button("Clear background")) {
      background_bytes_.clear();
      theme_has_image_ = false;
    }
    if (gl::Button("Save theme")) {
      SaveThemeToDisk();
    }
    if (!appearance_status_.empty()) gl::TextWrapped("%s", appearance_status_.c_str());
  }

  void ApplyCommunityTheme(const rexglue_guide::ServerTheme& theme) {
    try {
      ApplyThemeData(nlohmann::json::parse(theme.data));
      uno_theme_.name = theme.name;
      uno_theme_.key = std::format("server:{}", theme.id);
      theme_id_ = theme.id;
      theme_updated_ = theme.updated;
      theme_has_image_ = theme.has_image;
      background_bytes_.clear();
      backend_->SetThemeInUse(theme_id_);
      appearance_status_ = "Community theme applied. Save the theme to keep it on this PC.";
    } catch (const nlohmann::json::exception&) {
      appearance_status_ = "Could not read this community theme.";
    }
  }

  void UploadPhoto() {
    const std::string_view path_input(photo_path_.data());
    const std::filesystem::path path(std::u8string(path_input.begin(), path_input.end()));
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (size < 24 || size > 1024 * 1024) {
      appearance_status_ = "Choose a readable PNG under 1 MiB.";
      return;
    }
    std::string png(static_cast<size_t>(size), '\0');
    file.seekg(0);
    const std::string_view header(png.data(), 24);
    constexpr char signature[] = "\x89PNG\r\n\x1a\n";
    constexpr char dimensions[] = "\x00\x00\x01\x00\x00\x00\x01\x00";
    if (!file.read(png.data(), static_cast<std::streamsize>(size)) ||
        header.substr(0, 8) != std::string_view(signature, 8) ||
        header.substr(12, 4) != "IHDR" ||
        header.substr(16, 8) != std::string_view(dimensions, 8)) {
      appearance_status_ = "Choose a 256 × 256 PNG.";
      return;
    }
    appearance_status_.clear();
    backend_->UploadPhoto(std::move(png), Track(social_));
  }

  struct GamerpicCatalog {
    std::string title;
    std::string name;
    std::string error;
    std::vector<std::string> ids;
    bool pending = false;
    size_t page = 0;
  };

  void DrawGamerpics() {
    if (!backend_->signed_in()) {
      gl::TextUnformatted("Sign in to change your gamerpic.");
      return;
    }
    gl::SeparatorText("RexLiveless Gamerpics");
    ImGui::BeginDisabled(!backend_->connected());
    for (const auto picture : backend_->gamerpic_choices()) {
      ImGui::PushID(picture);
      const auto caption = "Gamerpic " + std::to_string(picture);
      if (gl::Selectable(caption.c_str(), picture == backend_->me().gamerpic))
        backend_->SetGamerpic(picture);
      ImGui::PopID();
    }
    if (gl::Button("Gamerpic Database")) {
      picture_catalog_ = std::make_shared<GamerpicCatalog>();
      picture_search_.fill(0);
      PushPage(GuidePage::kGamerpicArchive);
    }
    ImGui::EndDisabled();
    if (!appearance_status_.empty()) gl::TextWrapped("%s", appearance_status_.c_str());
    if (!social_->message.empty()) gl::TextWrapped("%s", social_->message.c_str());
  }

  static bool SafePictureKey(std::string_view key, size_t limit) {
    return !key.empty() && key.size() <= limit &&
           key.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-") ==
               std::string_view::npos;
  }

  void DrawGamerpicArchive() {
    if (!backend_->signed_in() || !backend_->connected()) {
      gl::TextUnformatted("Connect to RexLiveless to browse gamerpics.");
      return;
    }
    const auto state = picture_catalog_;
    if (state->title.empty()) {
      gl::InputText("Search games", picture_search_.data(), picture_search_.size());
      std::string filter(picture_search_.data());
      std::ranges::transform(filter, filter.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
      });
      std::string error;
      const auto* games = backend_->gamerpic_games(&error);
      if (!games) {
        gl::TextWrapped("%s", error.empty() ? "Loading..." : error.c_str());
        return;
      }
      for (const auto& game : *games) {
        if (game.title_id.size() != 8 || !SafePictureKey(game.title_id, 8)) continue;
        std::string lowered = game.name;
        std::ranges::transform(lowered, lowered.begin(), [](unsigned char ch) {
          return static_cast<char>(std::tolower(ch));
        });
        if (!filter.empty() && lowered.find(filter) == std::string::npos) continue;
        ImGui::PushID(game.title_id.c_str());
        const bool selected = gl::Selectable(game.name.c_str());
        ImGui::PopID();
        if (!selected) continue;
        state->name = game.name;
        state->title = game.title_id;
        state->error.clear();
        state->ids.clear();
        state->page = 0;
        state->pending = true;
        const auto title = state->title;
        backend_->GameGamerpics(title,
            [state, title](const rexglue_guide::Result& result, std::vector<std::string> ids) {
              if (state->title != title) return;
              std::erase_if(ids, [](const auto& id) { return !SafePictureKey(id, 64); });
              state->ids = std::move(ids);
              state->error = result.ok ? std::string{} : result.error;
              state->pending = false;
            });
        break;
      }
      return;
    }
    if (gl::Button("Back to Gamerpic Database")) {
      state->title.clear();
      return;
    }
    gl::SeparatorText(state->name.c_str());
    if (state->pending) gl::TextUnformatted("Loading...");
    if (!state->error.empty()) gl::TextWrapped("%s", state->error.c_str());
    constexpr size_t kPicturesPerPage = 16;
    if (state->page && gl::Button("Previous")) --state->page;
    if ((state->page + 1) * kPicturesPerPage < state->ids.size() && gl::Button("Next")) ++state->page;
    const auto start = state->page * kPicturesPerPage;
    for (size_t i = start; i < std::min(start + kPicturesPerPage, state->ids.size()); ++i) {
      const auto& id = state->ids[i];
      const auto key = state->title + "_" + id;
      bool missing = false;
      auto found = archive_pictures_.find(key);
      if (found == archive_pictures_.end() && archive_pictures_.size() < 128) {
        const auto bytes = backend_->GameGamerpicImage(state->title, id, &missing);
        if (!bytes.empty()) found = archive_pictures_.emplace(key, DecodeGuideTexture(bytes)).first;
      }
      ImGui::PushID(id.c_str());
      ImGui::BeginDisabled(missing || social_->pending);
      const bool choose = found != archive_pictures_.end() && found->second
          ? ImGui::ImageButton("##archive_picture", found->second->GetTexRef(), ImVec2(58, 58))
          : gl::Button(id.c_str(), ImVec2(74, 74));
      if (choose) backend_->SetGameGamerpic(state->title, id, Track(social_));
      ImGui::EndDisabled();
      ImGui::PopID();
      if ((i - start + 1) % 4) ImGui::SameLine();
    }
    ImGui::NewLine();
    if (!social_->message.empty()) gl::TextWrapped("%s", social_->message.c_str());
  }

  bool DrawSignInRow(const char* id, const char* label, float height = 56.0f,
                     bool available = true) {
    uno_frame::GuideDialog frame;
    frame.scale = guide_row_scale_;
    frame.chrome = uno_theme_.palette(dark_theme_);
    const auto lo = ImGui::GetCursorScreenPos();
    const ImVec2 hi(lo.x + ImGui::GetContentRegionAvail().x, lo.y + frame.Px(height));
    if (!available) frame.chrome.colors[uno_themes::kText] = frame.ThemeColor(uno_themes::kTextDim);
    ImGui::PushID(id);
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
    const bool pressed = gl::Selectable("##signinrow", false, ImGuiSelectableFlags_None,
                                          ImVec2(hi.x - lo.x, hi.y - lo.y));
    frame.DrawMenuRow(ImGui::GetWindowDrawList(), lo, hi,
                      available && (ImGui::IsItemFocused() || ImGui::IsItemHovered() || pressed), label);
    ImGui::PopStyleColor(3);
    ImGui::PopID();
    const auto clip_lo=ImGui::GetWindowDrawList()->GetClipRectMin();
    const auto clip_hi=ImGui::GetWindowDrawList()->GetClipRectMax();
    const bool ir=available&&ImGui::IsItemVisible()&&WiiGuidePointerHit(ImGui::GetID(id),
        {std::max(lo.x,clip_lo.x),std::max(lo.y,clip_lo.y)},
        {std::min(hi.x,clip_hi.x),std::min(hi.y,clip_hi.y)});
    return pressed||ir;
  }

  template <size_t N>
  void DrawGuideEdit(const char* label, std::array<char, N>& target, bool masked = false, bool latin = false) {
    std::string text = label;
    text += ": ";
    if (target[0] == 0) text += "(empty)";
    else if (masked) text += "********";
    else text += target.data();
    ImGui::PushID(label);
    const bool activate = gl::Button(text.c_str(), ImVec2(-1, 0));
    ImGui::PopID();
    if (!activate) return;
    keyboard_.Open({label, "", masked ? "" : target.data(), masked, N - 1,
                    [this, ptr = &target](std::optional<std::string> result) {
                      if (!result) return;
                      ptr->fill(0);
                      size_t bytes = std::min(result->size(), N - 1);
                      while (bytes < result->size() && bytes &&
                             (static_cast<unsigned char>((*result)[bytes]) & 0xC0) == 0x80)
                        --bytes;
                      std::copy_n(result->begin(), bytes, ptr->begin());
                      std::fill(result->begin(), result->end(), '\0');
                      focus_nav_ = true;
                    }, latin});
  }

  // As in UNO: choosing Sign In or Create Profile opens the keyboard popup at once, for the
  // gamertag and then the password.
  void AskCredentials(bool creating) {
    const std::string title = creating ? "Create Profile" : "Sign In";
    keyboard_.Open({title, "Enter your gamertag (up to 15 letters, numbers or spaces).", "", false, 15,
        [this, creating, title](std::optional<std::string> tag) {
          if (!tag || tag->empty()) return;
          if (creating && rexglue_guide::names::IsProhibitedGamertag(*tag)) {
            account_->message = "Prohibited text. Choose a different gamertag.";
            return;
          }
          const std::string hint = creating ? "Strongly recommended: a complex password of at least 10 characters with at least 1 capital letter, 1 number and 1 special character. RexLiveless does not currently support Two-Factor Authentication, so a strong password is important to secure your account."
                                            : "Enter the password for " + *tag + ".";
          keyboard_.Open({"Password", hint, "", true, 64,
              [this, creating, tag = *tag](std::optional<std::string> password) {
                if (!password || password->empty() || backend_->signed_in()) return;
                if (creating && password->size() < 6) {
                  account_->message = "Passwords need at least 6 characters.";
                  return;
                }
                if (creating) {
                  const auto pictures = backend_->gamerpic_choices();
                  if (std::ranges::find(pictures, new_profile_picture_) == pictures.end() && !pictures.empty())
                    new_profile_picture_ = pictures.front();
                  backend_->CreateAccount(tag.c_str(), password->c_str(), new_profile_picture_, AccountResult());
                } else {
                  backend_->SignIn(tag.c_str(), password->c_str(), AccountResult());
                }
              }});
        }, /*latin=*/true});
  }

  void DrawAccount() {
    if (backend_->signed_in()) {
      const auto& profile = backend_->me();
      DrawFriendGamercardHeader(profile, backend_->connected() ? "Connected" : "Disconnected", true);
      // Keep UNO's self-card row order and immediate motto action.
      if (DrawSignInRow("self-games", "Games")) {
        games_subject_ = profile.gamertag;
        PushPage(GuidePage::kGamesPlayed);
        return;
      }
      if (DrawSignInRow("self-gamerpic", "Change Gamerpic")) {
        PushPage(GuidePage::kGamerpics);
        return;
      }
      if (DrawSignInRow("self-motto", "Edit Motto", 56.0f, backend_->connected())) {
        const uint64_t viewer = profile.xuid;
        keyboard_.Open({"Edit Motto", "", profile.motto, false, 80,
            [this, viewer](std::optional<std::string> value) {
              if (value && backend_->signed_in() && backend_->me().xuid == viewer &&
                  backend_->connected()) {
                if (rexglue_guide::names::IsProhibitedText(*value))
                  NotSupported("Motto", "Prohibited text. Choose a different motto.");
                else
                  backend_->SetMotto(*value);
              }
            }});
      }
      const int zone = rexglue_guide::zones::Load(directory_, profile.xuid);
      const std::string zone_row = guide_lang::Trs("Gamer Zone") + ": " + guide_lang::Trs(rexglue_guide::zones::kNames[zone]);
      if (DrawSignInRow("self-zone", zone_row.c_str())) {
        const int next = (zone + 1) % rexglue_guide::zones::kCount;
        rexglue_guide::zones::Save(directory_, profile.xuid, next);
        if (!mock_ && backend_->connected())
          backend_->SetMotto(std::string("\x01" "zone:") + rexglue_guide::zones::kNames[next]);
      }
    } else {
      ImGui::BeginDisabled(account_->pending);
      if (account_form_ == AccountForm::kChooser) {
        const auto remembered = backend_->remembered_gamertag();
        if (!remembered.empty() && DrawSignInRow("remembered", remembered.c_str()))
          backend_->SignInRemembered(AccountResult());
        if (DrawSignInRow("create", "Create New Profile")) AskCredentials(true);
        if (DrawSignInRow("existing", "Sign In With Existing Profile")) AskCredentials(false);
        if (DrawSignInRow("offline", "Play Offline")) close_guide_requested_ = true;
        if (DrawSignInRow("offline-game-settings", "Game Settings")) {
          OpenGameSettings();
          ImGui::EndDisabled();
          return;
        }
      }
      ImGui::EndDisabled();
    }
    if (const auto server = backend_->unofficial_server(); !backend_->signed_in() && !server.empty()) {
      gl::TextUnformatted("Custom server:");
      ImGui::SameLine();
      gl::TextUnformatted(server.c_str());
    }
    if (account_->pending) {
      gl::TextUnformatted("Signing in...");
    }
    if (!account_->message.empty()) {
      gl::TextWrapped("%s", account_->message.c_str());
    }
  }

  void DrawAddFriend() {
    if (!backend_->signed_in()) {
      gl::TextUnformatted("Sign in to add a friend.");
      return;
    }
    DrawGuideEdit("Add a friend", friend_tag_, false, true);
    ImGui::BeginDisabled(social_->pending || friend_tag_[0] == 0 || !backend_->connected());
    if (gl::Button("Send friend request")) {
      backend_->SendFriendRequest(friend_tag_.data(),
          [done = Track(social_), dir = directory_, me = backend_->me().xuid,
           to = std::string(friend_tag_.data())](const auto& result) {
            if (result.ok) rexglue_guide::sent_requests::Set(dir, me, to, true);
            done(result);
          });
      friend_tag_.fill(0);
    }
    ImGui::EndDisabled();
    if (!social_->message.empty()) {
      gl::TextWrapped("%s", social_->message.c_str());
    }
  }

  void DrawFriendRequests() {
    if (!backend_->signed_in()) {
      gl::TextUnformatted("Sign in to view friend requests.");
      return;
    }
    // The local mock can remove an accepted item immediately.
    const auto requests = backend_->friend_requests();
    const auto me = backend_->me().xuid;
    const auto sent = rexglue_guide::sent_requests::List(directory_, me);
    if (requests.empty() && sent.empty()) gl::TextUnformatted("No pending friend requests.");
    for (const auto& name : sent) {
      const auto& friends = backend_->friends();
      if (std::ranges::any_of(friends, [&](const auto& f) { return f.profile.gamertag == name; })) {
        rexglue_guide::sent_requests::Set(directory_, me, name, false);  // accepted
        continue;
      }
      ImGui::PushID(("sent-" + name).c_str());
      gl::Text("%s  (request you sent)", name.c_str());
      ImGui::SameLine();
      ImGui::BeginDisabled(!backend_->connected());
      if (gl::SmallButton("Cancel Request")) {
        backend_->RemoveFriend(name);
        rexglue_guide::sent_requests::Set(directory_, me, name, false);
      }
      ImGui::EndDisabled();
      ImGui::PopID();
    }
    for (const auto& request : requests) {
      const auto& name = request.from.gamertag;
      ImGui::PushID(name.c_str());
      gl::TextUnformatted(name.c_str());
      ImGui::SameLine();
      if (gl::SmallButton("Accept")) {
        backend_->AnswerFriendRequest(name, true);
      }
      ImGui::SameLine();
      if (gl::SmallButton("Decline")) {
        backend_->AnswerFriendRequest(name, false);
      }
      ImGui::PopID();
    }
  }

  static std::string FriendPresenceLabel(const rexglue_guide::Friend& entry) {
    if (entry.online) return entry.status.empty() ? "Online" : entry.status;
    const auto now = static_cast<int64_t>(std::time(nullptr));
    if (entry.last_seen <= 0 || entry.last_seen > now) return "Offline";
    const auto age = NotificationAge(entry.last_seen);
    return age == "Just now" ? "Last seen just now" : "Last seen " + age;
  }

  void DrawFriendGamercardHeader(const rexglue_guide::Profile& profile, const std::string& presence,
                               bool self = false) {
    const auto age = mock_ ? std::nullopt :
        self ? account_age::CompletedYears(backend_.get(), profile.xuid) : account_age::KnownYears(profile.xuid);
    const auto px = [this](float n) { return n * guide_row_scale_; };
    const auto pos = ImGui::GetCursorScreenPos();
    const ImVec2 lo(pos.x + px(14), pos.y);
    const ImVec2 hi(pos.x + ImGui::GetContentRegionAvail().x - px(4), pos.y + px(180));
    if (hi.x - lo.x < px(175)) {
      gl::TextUnformatted(profile.gamertag.c_str());
      gl::Text("%u G", profile.gamerscore);
      gl::TextUnformatted(presence.c_str());
      if (age) gl::TextColored({1.0f, 0.84f, 0.4f, 1.0f}, "%d", *age);
      if (!profile.motto.empty()) gl::TextWrapped("%s", profile.motto.c_str());
      return;
    }
    auto* dl = ImGui::GetWindowDrawList();
    const auto text = ImGui::GetColorU32(ImGuiCol_Text);
    const auto dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const float band = px(48);
    const ImVec2 icon(lo.x + px(10), lo.y + band + px(10));
    const ImVec2 icon_end(icon.x + px(112), icon.y + px(112));
    dl->AddRectFilled(lo, hi, IM_COL32(255,255,255,16), px(8));
    UnoToast artwork{};
    artwork.gamerpic = profile.gamerpic;
    if (auto* texture = ToastIcon(artwork)) {
      dl->AddImageRounded(texture->GetTexRef(), icon, icon_end, {0,0}, {1,1},
                          IM_COL32_WHITE, px(6));
    } else {
      dl->AddRectFilled(icon, icon_end, IM_COL32(96,105,117,140), px(6));
    }

    const float tx = icon_end.x + px(20);
    const float right = hi.x - px(14);
    const auto line = [&](ImFont* font, float size, float x, float y, ImU32 ink, const std::string& label) {
      if (x >= right) return;
      dl->PushClipRect({x,y},{right,y+size+px(2)},true);
      uno_frame::Text(dl, font, size, {x,y}, ink, label);
      dl->PopClipRect();
    };
    // The gamertag sits on a gold line, as with a 360 Gold membership, ending in
    // the player's whole years on RexLiveless once there's at least one.
    dl->AddRectFilled(lo, {hi.x, lo.y + band}, IM_COL32(176,128,30,255), px(8), ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled({lo.x, lo.y + band - px(3)}, {hi.x, lo.y + band}, IM_COL32(245,205,96,255));
    float name_right = right;
    if (age && *age > 0) {
      const auto value = std::to_string(*age);
      name_right -= uno_frame::Measure(uno_frame::Semibold(), px(30), value).x;
      uno_frame::Text(dl, uno_frame::Semibold(), px(30), {name_right, lo.y + px(6)}, IM_COL32_WHITE, value);
      name_right -= px(12);
    }
    dl->PushClipRect({lo.x, lo.y}, {name_right, lo.y + band}, true);
    uno_frame::Text(dl, uno_frame::Semibold(), px(32), {lo.x + px(12), lo.y + px(5)}, IM_COL32_WHITE, profile.gamertag);
    dl->PopClipRect();
    // Five-star rating from player feedback: empty until RexLiveless collects it.
    for (int star = 0; star < 5; ++star) {
      const ImVec2 c(tx + px(12) + star * px(28), icon.y + px(16));
      ImVec2 points[10];
      for (int k = 0; k < 10; ++k) {
        const float angle = -1.5707963f + k * 0.62831853f, r = k % 2 ? px(5) : px(11.5f);
        points[k] = {c.x + std::cos(angle) * r, c.y + std::sin(angle) * r};
      }
      dl->AddConcavePolyFilled(points, 10, IM_COL32(255,255,255,60));
    }
    line(uno_frame::Regular(),px(20),tx,icon.y+px(44),dim,std::to_string(profile.gamerscore)+" G");
    line(uno_frame::Regular(),px(20),tx,icon.y+px(70),dim,presence);
    // UNO's platform marks: white on a dark see-through tile. Only what the server reports.
    float platform_x = tx;
    const float platform_y = icon.y + px(92), mark = px(22);
    for (const auto& label : profile.platforms) {
      std::string name = label;
      for (auto& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      if (platform_x + mark > right) break;
      if (PlatformMark(dl, name, {platform_x, platform_y}, mark)) platform_x += mark + px(5);
    }
    if (!profile.motto.empty() && right - tx > px(320)) {
      const std::string motto = "\"" + profile.motto + "\"";
      const float width = uno_frame::Measure(uno_frame::Regular(),px(18),motto).x;
      const float x = std::max(tx + px(240),right-width);
      line(uno_frame::Regular(),px(18),x,lo.y+band+px(12),dim,motto);
    }
    const int zone = self ? rexglue_guide::zones::Load(directory_, profile.xuid)
                          : rexglue_guide::zones::Remote(profile.xuid);
    if (zone > 0) {
      const auto shown = guide_lang::Trs(rexglue_guide::zones::kNames[zone]);
      const float width = uno_frame::Measure(uno_frame::Semibold(), px(18), shown).x;
      line(uno_frame::Semibold(), px(18), right - width, hi.y - px(26), IM_COL32(245, 205, 96, 255), shown);
    }
    ImGui::Dummy({0,std::max(0.0f, px(192) - ImGui::GetStyle().ItemSpacing.y)});
    if (backend_->signed_in() && profile.gamertag == backend_->me().gamertag)    if (!profile.motto.empty() && right - tx <= px(320)) gl::TextWrapped("%s", profile.motto.c_str());
  }

  bool PlatformMark(ImDrawList* dl, const std::string& platform, ImVec2 min, float size) {
    const float u = size / 24.0f;
    const auto at = [&](float x, float y) { return ImVec2(min.x + x * u, min.y + y * u); };
    const bool windows = platform.starts_with("windows");
    const unsigned char* png = nullptr;
    size_t length = 0;
    if (platform == "linux") png = kPlatform_linux, length = sizeof(kPlatform_linux);
    else if (platform == "android") png = kPlatform_android, length = sizeof(kPlatform_android);
    else if (platform == "macos") png = kPlatform_apple, length = sizeof(kPlatform_apple);
    else if (!windows) return false;
    dl->AddRectFilled(min, at(24, 24), IM_COL32(0, 0, 0, 110), size * 0.22f);
    if (windows) {
      for (const float x : {5.0f, 12.7f})
        for (const float y : {5.0f, 12.7f})
          dl->AddRectFilled(at(x, y), at(x + 6.3f, y + 6.3f), IM_COL32_WHITE);
      return true;
    }
    auto& texture = platform_marks_[platform];
    if (!texture)
      texture = DecodeGuideTexture(std::string_view(reinterpret_cast<const char*>(png), length));
    if (texture) dl->AddImage(texture->GetTexRef(), at(4.5f, 4.5f), at(19.5f, 19.5f));
    return true;
  }

  void DrawGamercard() {
    if (!backend_->signed_in()) {
      gl::TextUnformatted("Sign in to view profiles.");
      return;
    }
    const auto friends = backend_->friends();
    const auto found = std::ranges::find_if(friends, [&](const auto& entry) {
      return card_xuid_ ? entry.profile.xuid == card_xuid_ : entry.profile.gamertag == card_subject_;
    });
    if (card_xuid_ && card_xuid_ == backend_->me().xuid) {
      DrawFriendGamercardHeader(backend_->me(), "Online");
      return;
    }
    if (found == friends.end()) {
      // Someone off the game's leaderboards: their public profile, found by the name listed there.
      if (const auto name = rexglue_guide::KnownGamertag(card_xuid_); !name.empty()) {
        gl::TextUnformatted(name.c_str());
        if (const auto profile = rexglue_guide::PublicProfile(name)) {
          UnoToast picture{};
          picture.gamerpic = profile->gamerpic;
          if (auto* icon = ToastIcon(picture)) ImGui::Image(icon->GetTexRef(), {96, 96});
          gl::Text("%u G", static_cast<unsigned>(profile->gamerscore));
        } else {
          gl::TextDisabled("Loading this player's profile...");
        }
      } else {
        gl::TextUnformatted("This player's card isn't available. Add them as a friend to see it.");
      }
      const std::string name = rexglue_guide::KnownGamertag(card_xuid_);
      if (!name.empty()) {
        InviteRows(name, false);
        if (CompareRow(name)) return;
      }
      PlayerReviewRows(card_xuid_);
      return;
    }
    const auto& profile = found->profile;
    DrawFriendGamercardHeader(profile, FriendPresenceLabel(*found));
    InviteRows(profile.gamertag, !found->online);
    if (DrawSignInRow("gamercard-games", "Games", 44.0f)) {
      games_subject_ = profile.gamertag;
      PushPage(GuidePage::kGamesPlayed);
      return;
    }
    if (CompareRow(profile.gamertag)) return;
    if (DrawSignInRow("gamercard-message", "Send Message", 44.0f)) {
      ComposeMessage(profile.gamertag);
    }
    ImGui::BeginDisabled(!backend_->connected());
    if (DrawSignInRow("gamercard-remove", "Remove Friend", 44.0f, backend_->connected())) gl::OpenPopup("Remove Friend?");
    ImGui::EndDisabled();
    if (gl::BeginPopupModal("Remove Friend?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
      gl::TextWrapped("Remove %s from your friends?", profile.gamertag.c_str());
      ImGui::BeginDisabled(!backend_->connected());
      if (gl::Button("Remove##confirm")) {
        backend_->RemoveFriend(profile.gamertag);
        ImGui::CloseCurrentPopup();
        BackPage();
      }
      ImGui::EndDisabled();
      ImGui::SameLine();
      if (gl::Button("Cancel")) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
    PlayerReviewRows(profile.xuid);
  }

  // Adapt UNO v1.6's Recent Players rows without importing UNO's match protocol.
  void DrawRecentPlayers() {
    const auto scope = mock_ ? recent_players::Scope{} : recent_players::ScopeOf(backend_->Snapshot());
    if (!scope) {
      gl::TextUnformatted("Sign in to see Recent Players.");
      return;
    }
    auto recent = recent_players::Store().List(scope);
    if (recent.empty()) {
      DrawMessageRow("recent-empty", "No recent players", "Play an online match to see players here.",
                     {}, -1, false, true, false);
      return;
    }
    const auto& friends = backend_->friends();
    for (const auto& peer : recent) {
      const auto item = std::ranges::find_if(friends, [&](const auto& f) {
        return f.profile.xuid == peer.xuid;
      });
      const auto name = item != friends.end() ? item->profile.gamertag :
          peer.gamertag.empty() ? "RexLiveless player" : peer.gamertag;
      const auto detail = "Played " + NotificationAge(peer.seen);
      const auto id = "recent-" + std::to_string(peer.xuid);
      // Someone who isn't a friend: the picture on their public profile, once it has loaded.
      int picture = item == friends.end() ? -1 : item->profile.gamerpic;
      if (item == friends.end() && !peer.gamertag.empty()) {
        if (const auto profile = rexglue_guide::PublicProfile(peer.gamertag)) picture = profile->gamerpic;
      }
      if (DrawMessageRow(id.c_str(), name, detail, {}, picture)) {
        if (item == friends.end()) {
          recent_card_ = peer;
          recent_card_scope_ = scope;
          PushPage(GuidePage::kRecentCard);
        } else {
          card_subject_ = item->profile.gamertag;
          card_xuid_ = peer.xuid;
          PushPage(GuidePage::kGamercard);
        }
        return;
      }
    }
  }

  void DrawRecentCard() {
    const auto scope = recent_players::ScopeOf(backend_->Snapshot());
    if (!scope || scope != recent_card_scope_) return;
    const auto& peer = recent_card_;
    gl::TextUnformatted(peer.gamertag.empty() ? "RexLiveless player" : peer.gamertag.c_str());
    gl::Text("Played %s", NotificationAge(peer.seen).c_str());
    const auto profile = peer.gamertag.empty() ? std::nullopt : rexglue_guide::PublicProfile(peer.gamertag);
    if (profile) {
      UnoToast picture{};
      picture.gamerpic = profile->gamerpic;
      if (auto* icon = ToastIcon(picture)) ImGui::Image(icon->GetTexRef(), {96, 96});
      gl::Text("%u G", static_cast<unsigned>(profile->gamerscore));
    } else {
      gl::TextDisabled("Loading this player's profile...");
    }
    if (backend_->me().xuid != peer.xuid) {
      if (!peer.gamertag.empty()) {
        InviteRows(peer.gamertag, false);
        if (CompareRow(peer.gamertag)) return;
      }
      PlayerReviewRows(peer.xuid);
    }
  }

  // For menus kept in their 360 places before RexLiveless can do what they offer.
  void NotSupported(const char* title, const char* text) {
    notice_title_ = title;
    notice_text_ = text;
    open_notice_ = true;
  }

  void DrawNotSupported() {
    if (std::exchange(open_notice_, false)) gl::OpenPopup(notice_title_);
    if (!notice_title_ || !gl::BeginPopupModal(notice_title_, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    gl::TextUnformatted(notice_text_);
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    if (gl::Button("OK") || guide_shell.BackPressed() || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
      ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }

  // Another player's card: the 360's Send Feedback and Report. RexLiveless can't
  // take either yet, so each says so.
  void PlayerReviewRows(uint64_t xuid) {
    if (xuid && DrawSignInRow("gamercard-mute", voice_chat::Muted(xuid) ? "Unmute Voice" : "Mute Voice", 44.0f))
      voice_chat::SetMuted(xuid, !voice_chat::Muted(xuid));
    if (DrawSignInRow("view-friends", "View Friends", 44.0f))
      NotSupported("View Friends", "RexLiveless does not currently support viewing another player's friends.");
    if (DrawSignInRow("send-feedback", "Send Feedback", 44.0f))
      NotSupported("Send Feedback", "RexLiveless does not currently support sending player feedback.");
    if (DrawSignInRow("report-player", "Report Player", 44.0f))
      NotSupported("Report Player", "RexLiveless does not currently support reporting players.");
  }

  // Invite to Game, then Invite to Party, on top of another player's card.
  void InviteRows(const std::string& gamertag, bool offline_friend) {
    const auto me = backend_->me().xuid;
    const auto& lobbies = online_.Lobbies();
    const auto is_host = [me](const auto& lobby) { return me && lobby.host_xuid == me; };
    const auto hosted = std::ranges::find_if(lobbies, is_host);
    const bool can_invite = !mock_ && !offline_friend && backend_->connected() &&
                            hosted != lobbies.end() && std::ranges::count_if(lobbies, is_host) == 1;
    ImGui::BeginDisabled(!can_invite || social_->pending);
    if (DrawSignInRow("gamercard-invite", "Invite to Game", 44.0f, can_invite && !social_->pending))
      backend_->SendInvite(gamertag, hosted->id, Track(social_));
    ImGui::EndDisabled();
    if (!social_->message.empty()) gl::TextWrapped("%s", social_->message.c_str());
    if (DrawSignInRow("gamercard-party", "Invite to Party", 44.0f))
      NotSupported("Party", "RexLiveless does not currently support party chat.");
  }

  bool CompareRow(const std::string& gamertag) {
    if (!DrawSignInRow("gamercard-compare", "Compare Achievements", 44.0f)) return false;
    compare_ = std::make_shared<CompareState>();
    compare_->them = gamertag;
    PushPage(GuidePage::kCompareGames);
    return true;
  }

  // Compare Achievements: what each request brought back. Kept alive by its callbacks.
  struct CompareState {
    std::string them, title, title_name, error;
    bool games_asked = false, detail_asked = false;
    int games_pending = 0, detail_pending = 0;
    std::vector<rexglue_guide::PlayedGame> mine, theirs;
    rexglue_guide::PlayedGameDetail my_detail, their_detail;
  };
  std::shared_ptr<CompareState> compare_;
  static constexpr const char* kOwnTitle = "534507D5";

  // The running game first, then theirs, then yours.
  void DrawCompareGames() {
    if (!compare_ || !backend_->signed_in()) return;
    const auto state = compare_;
    if (!state->games_asked) {
      state->games_asked = true;
      state->games_pending = 2;
      for (const bool them : {true, false}) {
        backend_->PlayerGames(them ? state->them : backend_->me().gamertag,
            [state, them](const rexglue_guide::Result& result, std::vector<rexglue_guide::PlayedGame> games) {
              (them ? state->theirs : state->mine) = std::move(games);
              if (!result.ok) state->error = result.error;
              --state->games_pending;
            });
      }
    }
    if (state->games_pending) {
      gl::TextUnformatted("Loading games...");
      return;
    }
    if (!state->error.empty()) gl::TextWrapped("%s", state->error.c_str());
    struct Entry { std::string id, name; int64_t icon = 0; };
    std::vector<Entry> entries{{kOwnTitle, "Full Auto", 0}};
    for (const auto* list : {&state->theirs, &state->mine}) {
      for (const auto& game : *list) {
        const auto same = std::ranges::find_if(entries, [&](const auto& e) { return e.id == game.title_id; });
        if (same == entries.end()) entries.push_back({game.title_id, game.name, game.icon});
        else if (!same->icon) same->icon = game.icon;
      }
    }
    for (const auto& entry : entries) {
      ImGui::PushID(entry.id.c_str());
      const bool chosen = DrawGameRow("compare", entry.name, {}, GameTileIcon(entry.id, entry.icon), false);
      ImGui::PopID();
      if (chosen && entry.id.size() == 8 &&
          entry.id.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
        state->title = entry.id;
        state->title_name = entry.name;
        state->detail_asked = false;
        state->my_detail = {};
        state->their_detail = {};
        PushPage(GuidePage::kCompare);
        return;
      }
    }
  }

  // You on the left, them on the right: a star for each one earned, a dash for the rest.
  void DrawCompare() {
    if (!compare_ || !backend_->signed_in() || compare_->title.empty()) return;
    const auto state = compare_;
    const bool running = state->title == kOwnTitle;
    if (!state->detail_asked) {
      state->detail_asked = true;
      state->detail_pending = running ? 1 : 2;
      for (const bool them : {true, false}) {
        if (!them && running) continue;
        const auto requested = state->title;
        backend_->PlayerGame(them ? state->them : backend_->me().gamertag, requested,
            [state, them, requested](const rexglue_guide::Result& result, rexglue_guide::PlayedGameDetail detail) {
              if (state->title != requested) return;
              (them ? state->their_detail : state->my_detail) = std::move(detail);
              if (!result.ok) state->error = result.error;
              --state->detail_pending;
            });
      }
    }
    if (state->detail_pending > 0) {
      gl::TextUnformatted("Loading...");
      return;
    }
    struct Item { std::string label; uint32_t score = 0; bool me = false, them = false; };
    std::map<uint32_t, Item> items;
    // The running game lists all of its achievements, unlocked or not.
    if (auto* runtime = running ? rex::kernel::GetProcessRuntime() : nullptr) {
      auto& manager = runtime->GetAchievementManager();
      for (const auto& x : manager.ListAchievements())
        items[x.id] = {x.label, x.gamerscore, manager.IsUnlocked(x.id), false};
    }
    for (const bool them : {false, true}) {
      for (const auto& x : (them ? state->their_detail : state->my_detail).achievements) {
        auto& item = items[x.id];
        if (item.label.empty()) item.label = x.label, item.score = x.gamerscore;
        (them ? item.them : item.me) = true;
      }
    }
    uint32_t totals[2] = {};
    for (const auto& [id, item] : items) {
      if (item.me) totals[0] += item.score;
      if (item.them) totals[1] += item.score;
    }
    const float s = guide_row_scale_, column = 86.0f * s;
    using namespace uno_frame;
    auto* draw = ImGui::GetWindowDrawList();
    const auto ink = ImGui::GetColorU32(ImGuiCol_Text);
    const auto dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    {
      const auto lo = ImGui::GetCursorScreenPos();
      const float right = lo.x + ImGui::GetContentRegionAvail().x - 34.0f * s;
      for (int i = 0; i < 2; ++i) {
        const float cx = right - column * (1.5f - float(i));
        int picture = i == 0 ? backend_->me().gamerpic : -1;
        if (i == 1) {
          const auto friends = backend_->friends();
          const auto found = std::ranges::find_if(friends, [&](const auto& f) { return f.profile.gamertag == state->them; });
          if (found != friends.end()) picture = found->profile.gamerpic;
          else if (const auto profile = rexglue_guide::PublicProfile(state->them)) picture = profile->gamerpic;
        }
        UnoToast artwork{};
        artwork.gamerpic = picture;
        if (auto* texture = picture >= 0 ? ToastIcon(artwork) : nullptr)
          draw->AddImageRounded(texture->GetTexRef(), {cx - 22 * s, lo.y}, {cx + 22 * s, lo.y + 44 * s},
                                {0, 0}, {1, 1}, IM_COL32_WHITE, 4 * s);
        else {
          const std::string name = i == 0 ? std::string(backend_->me().gamertag) : state->them;
          const std::string initial = name.substr(0, 1);
          draw->AddRectFilled({cx - 22 * s, lo.y}, {cx + 22 * s, lo.y + 44 * s}, IM_COL32(110, 120, 135, 110), 4 * s);
          const auto wide = Measure(Semibold(), 24 * s, initial);
          Text(draw, Semibold(), 24 * s, {cx - wide.x / 2, lo.y + 22 * s - wide.y / 2}, ink, initial);
        }
        const std::string score = std::to_string(totals[i]) + " G";
        Text(draw, Regular(), 18 * s, {cx - Measure(Regular(), 18 * s, score).x / 2, lo.y + 46 * s}, dim, score);
      }
      Text(draw, Semibold(), 20 * s, {lo.x + 12 * s, lo.y + 20 * s}, ink, state->them);
      ImGui::Dummy({0, 70 * s});
    }
    if (!state->error.empty()) gl::TextWrapped("%s", state->error.c_str());
    for (const auto& [id, item] : items) {
      ImGui::PushID(static_cast<int>(id));
      DrawGameRow("compare-item", item.label, std::to_string(item.score) + " G", nullptr, false, true);
      ImGui::PopID();
      if (!ImGui::IsItemVisible()) continue;
      const auto hi = ImGui::GetItemRectMax();
      const float right = hi.x - 34.0f * s, cy = (ImGui::GetItemRectMin().y + hi.y) * 0.5f;
      for (int i = 0; i < 2; ++i) {
        const ImVec2 c(right - column * (1.5f - float(i)), cy);
        if (!(i == 0 ? item.me : item.them)) {
          draw->AddRectFilled({c.x - 9 * s, c.y - 2 * s}, {c.x + 9 * s, c.y + 2 * s}, dim);
          continue;
        }
        const auto point = [&](int j) {
          const float angle = -1.57079633f + 0.62831853f * float(j);
          const float r = 13.0f * s * ((j % 2) ? 0.45f : 1.0f);
          return ImVec2(c.x + std::cos(angle) * r, c.y + std::sin(angle) * r);
        };
        for (int j = 0; j < 10; ++j) draw->AddTriangleFilled(c, point(j), point(j + 1), IM_COL32(255, 209, 90, 255));
      }
    }
    if (items.empty()) gl::TextUnformatted("No achievements unlocked yet.");
  }

  // The club page every member sees; Club Settings sits under it for the owner
  // only. RexLiveless has no clubs yet, so it is empty and nobody owns one.
  void DrawClubs() {
    static constexpr const char* kFields[][2] = {
        {"Club Name", "None"}, {"Club Logo", "None"},        {"Members", "0"},
        {"Created", "Never"},  {"Favorite Game", "Not Set"}, {"Clan Tag", "None"},
    };
    const float column = ImGui::GetContentRegionAvail().x * 0.55f;
    for (const auto& field : kFields) {
      gl::TextUnformatted(field[0]);
      ImGui::SameLine(column);
      gl::TextUnformatted(field[1]);
    }
    const bool owner = false;  // the signed-in player owns this club
    const auto unsupported = [this] { NotSupported("Clubs", "RexLiveless does not currently support clubs."); };
    if (owner && DrawSignInRow("club-settings", "Club Settings", 44.0f)) unsupported();
    if (DrawSignInRow("club-create", "Create Club", 44.0f)) unsupported();
    if (DrawSignInRow("club-join", "Join Club", 44.0f)) unsupported();
  }

  void DrawFriends() {
    if (!backend_->signed_in()) {
      gl::TextUnformatted("Sign in to view friends.");
      return;
    }
    const auto me = backend_->me().xuid;
    const auto& lobbies = online_.Lobbies();
    const auto is_host = [me](const auto& lobby) { return me && lobby.host_xuid == me; };
    const auto hosted = std::ranges::find_if(lobbies, is_host);
    const bool can_invite = !mock_ && backend_->connected() && hosted != lobbies.end() &&
                            std::ranges::count_if(lobbies, is_host) == 1;
    auto ordered_friends = backend_->friends();
    std::stable_sort(ordered_friends.begin(), ordered_friends.end(), [](const auto& a, const auto& b) {
      return a.online > b.online;
    });
    if (ordered_friends.empty()) {
      gl::TextDisabled("No friends yet");
      gl::TextDisabled("Add some from the Social blade.");
      return;
    }
    for (const auto& entry : ordered_friends) {
      ImGui::PushID(entry.profile.gamertag.c_str());
      // UNO's friend row: gamerpic, name and presence; offline friends have a dimmed picture.
      const auto presence = FriendPresenceLabel(entry);
      if (DrawMessageRow("friend", entry.profile.gamertag, presence, {}, entry.profile.gamerpic,
                         false, false, true, !entry.online)) {
        card_subject_ = entry.profile.gamertag;
        card_xuid_ = entry.profile.xuid;
        PushPage(GuidePage::kGamercard);
      }
      if (can_invite && entry.online) {
        ImGui::BeginDisabled(social_->pending);
        if (gl::SmallButton("Invite to race")) {
          backend_->SendInvite(entry.profile.gamertag, hosted->id, Track(social_));
        }
        ImGui::EndDisabled();
      }
      ImGui::PopID();
    }
    LoopMenu();
  }


  void ComposeMessage(std::string who) {
    if (who.empty() || !backend_->signed_in() || !backend_->connected() || social_->pending) return;
    keyboard_.Open({"Message to " + who, "Up to 250 characters.", "", false, 250,
                    [this, who](std::optional<std::string> text) {
                      focus_nav_ = true;
                      if (!text || text->empty() || text->size() > 250 ||
                          !backend_->signed_in() || !backend_->connected() || social_->pending)
                        return;
                      backend_->SendTextMessage(who, *text, Track(social_));
                    }});
  }

  bool DrawMessageRow(const char* id, std::string_view title, std::string_view preview,
                      std::string_view age = {}, int gamerpic = -1,
                      bool unread = false, bool dim = false, bool enabled = true,
                      bool icon_dim = false) {
    using namespace uno_frame;
    const auto lo = ImGui::GetCursorScreenPos();
    const float s = guide_row_scale_;
    const float w = ImGui::GetContentRegionAvail().x;
    const float height=(preview.empty() ? 49.0f : 57.0f)*s;
    const ImVec2 hi(lo.x+w,lo.y+height);
    ImGui::PushID(id);
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0,0,0,0));
    ImGui::BeginDisabled(!enabled);
    const bool pressed=gl::Selectable("##message-row",false,ImGuiSelectableFlags_None,{w,height});
    const bool focus=enabled && (ImGui::IsItemFocused() || ImGui::IsItemHovered());
    const bool visible=ImGui::IsItemVisible();
    ImGui::EndDisabled();
    ImGui::PopStyleColor(3);
    ImGui::PopID();
    if (!visible) return pressed;
    auto* draw=ImGui::GetWindowDrawList();
    const auto& c=uno_theme_.palette(dark_theme_).colors;
    if (focus) draw->AddRectFilled(lo,hi,c[uno_themes::kAccent],6*s);
    if (unread) draw->AddCircleFilled({lo.x+8*s,lo.y+15*s},3*s,c[uno_themes::kAccentLight],12);
    float x=lo.x+17*s;
    if (gamerpic>=0) {
      const ImVec2 icon{x,lo.y+8*s}, limit{x+38*s,lo.y+46*s};
      UnoToast spec{};
      spec.gamerpic=gamerpic;
      if (auto* i=ToastIcon(spec)) {
        draw->AddImageRounded(i->GetTexRef(),icon,limit,{0,0},{1,1},
            dim || icon_dim ? IM_COL32(170,170,170,205) : IM_COL32_WHITE,4*s);
      } else {
        draw->AddRectFilled(icon,limit,IM_COL32(96,105,117,140),4*s);
      }
      x+=49*s;
    }
    const float age_width=age.empty()?0.0f:Measure(Regular(),15*s,age).x;
    const float right=hi.x-(age.empty()?8*s:age_width+22*s);
    const auto sub=c[focus ? uno_themes::kSelectedSub : uno_themes::kTextDim];
    if (right>x) {
      draw->PushClipRect({x,lo.y},{right,hi.y},true);
      Text(draw,Semibold(),20*s,{x,lo.y+(preview.empty()?13*s:6*s)},
           c[dim?uno_themes::kTextDim:uno_themes::kText],title);
      if (!preview.empty()) Text(draw,Regular(),16*s,{x,lo.y+31*s},sub,preview);
      draw->PopClipRect();
    }
    if (!age.empty()) Text(draw,Regular(),15*s,{hi.x-age_width-10*s,lo.y+9*s},sub,age);
    return pressed;
  }

  void OpenConversation(std::string who) {
    message_friend_=std::move(who);
    opened_message_.reset();
    backend_->MarkConversationRead(message_friend_);
    thread_to_end_ = true;
    PushPage(GuidePage::kConversation);
  }

  void DrawMessages() {
    if (!backend_->signed_in()) {
      gl::TextUnformatted("Sign in to view messages.");
      return;
    }
    if (DrawMessageRow("compose-new","New Message","")) {
      PushPage(GuidePage::kMessageRecipient);
      return;
    }
    std::unordered_set<std::string> seen;
    const auto& messages=backend_->messages();
    const auto& hidden=HiddenMessages();
    for (const auto& m : messages) {
      if (hidden.contains(MessageKey(m.id)) || !seen.insert(m.with).second) continue;
      const bool unread=std::ranges::any_of(messages,[&](const auto& row) {
        return row.with==m.with && row.unread && !hidden.contains(MessageKey(row.id));
      });
      if (DrawMessageRow(m.with.c_str(),m.with,(m.sent?"You: ":"")+m.text,
                         NotificationAge(m.time),m.with_gamerpic,unread)) {
        OpenConversation(m.with);
        return;
      }
    }
    if (seen.empty()) DrawMessageRow("no-messages","No messages yet","Send one to a friend.",{},-1,false,true,false);
    if (!social_->message.empty()) gl::TextWrapped("%s",social_->message.c_str());
  }

  void DrawMessageRecipients() {
    if (!backend_->signed_in()) return;
    for (const auto& f:backend_->friends()) {
      const auto& who=f.profile.gamertag;
      if (DrawMessageRow(who.c_str(),who,FriendPresenceLabel(f),{},f.profile.gamerpic,false,!f.online)) {
        // Someone already written to: their thread, where Send Message is.
        if (std::ranges::any_of(backend_->messages(), [&](const auto& m) { return m.with == who; }))
          OpenConversation(who);
        else
          ComposeMessage(who);
        return;
      }
    }
    if (backend_->friends().empty())
      DrawMessageRow("no-recipients","No friends yet","Add some from the Social blade.",{},-1,false,true,false);
    if (!social_->message.empty()) gl::TextWrapped("%s",social_->message.c_str());
  }

  void DrawConversation() {
    if (!backend_->signed_in() || message_friend_.empty()) return;
    const bool ready=backend_->connected() && !social_->pending;
    const auto& hidden=HiddenMessages();
    std::vector<std::string> shown;
    // A chat: oldest first, newest at the bottom, with Send Message as the last row.
    for (const auto& m:std::views::reverse(backend_->messages())) {
      if (m.with!=message_friend_ || hidden.contains(MessageKey(m.id))) continue;
      shown.push_back(MessageKey(m.id));
      const auto id=std::to_string(m.id);
      if (DrawMessageRow(id.c_str(),m.sent?"You":m.with,m.text,NotificationAge(m.time),
                         m.sent?backend_->me().gamerpic:m.with_gamerpic)) {
        opened_message_=m;
        PushPage(GuidePage::kConversationMessage);
        return;
      }
    }
    // Two presses, so one slip doesn't clear a conversation.
    const bool asking=delete_asked_==message_friend_;
    if (!shown.empty() && DrawMessageRow("delete-conversation",
            asking?"Press again to delete":"Delete Conversation","Removes it from this device")) {
      if (asking) {
        HideMessages(shown);
        delete_asked_.clear();
        BackPage();
        return;
      }
      delete_asked_=message_friend_;
    }
    const bool to_end=std::exchange(thread_to_end_,false);
    if (to_end) ImGui::SetKeyboardFocusHere();
    if (DrawMessageRow("send-in-conversation","Send Message","",{},-1,false,!ready,ready)) {
      ComposeMessage(message_friend_);
      return;
    }
    if (to_end) ImGui::SetScrollHereY(1.f);
    if (!social_->message.empty()) gl::TextWrapped("%s",social_->message.c_str());
  }

  // Deleting hides on this device (the server keeps its copy), remembered between runs.
  static std::string MessageKey(uint64_t id) { return std::to_string(id); }

  const std::set<std::string>& HiddenMessages() {
    if (!hidden_loaded_) {
      hidden_loaded_ = true;
      std::ifstream in(directory_ / "hidden-messages.txt");
      for (std::string line; std::getline(in, line);)
        if (!line.empty()) hidden_messages_.insert(line);
    }
    return hidden_messages_;
  }

  void HideMessages(const std::vector<std::string>& keys) {
    HiddenMessages();
    std::error_code ignored;
    std::filesystem::create_directories(directory_, ignored);
    std::ofstream out(directory_ / "hidden-messages.txt", std::ios::app);
    for (const auto& key : keys)
      if (hidden_messages_.insert(key).second) out << key << '\n';
  }

  void DrawConversationMessage() {
    if (!opened_message_ || !backend_->signed_in()) return;
    const auto& m=*opened_message_;
    const auto from=m.sent?backend_->me().gamertag:m.with;
    gl::TextUnformatted(from.c_str());
    gl::TextDisabled("%s",NotificationAge(m.time).c_str());
    gl::TextWrapped("%s",m.text.c_str());
    const bool ready=backend_->connected() && !social_->pending;
    if (DrawMessageRow("delete-selected-message","Delete Message","Removes it from this device")) {
      HideMessages({MessageKey(m.id)});
      BackPage();
      return;
    }
    if (DrawMessageRow("close-selected-message","Close","")) BackPage();
  }

  static std::string NotificationAge(int64_t unix_seconds) {
    if (unix_seconds <= 0) return {};
    const auto age = std::max<int64_t>(0, static_cast<int64_t>(std::time(nullptr)) - unix_seconds);
    if (age < 60) return "Just now";
    if (age < 3600) return std::to_string(age / 60) + "m ago";
    if (age < 86400) return std::to_string(age / 3600) + "h ago";
    return std::to_string(age / 86400) + "d ago";
  }

  void OpenNotification(const rexglue_guide::Notification& notice) {
    opened_notice_ = notice;
    if (!invite_result_.valid()) invite_status_.clear();
    backend_->MarkRead(opened_notice_->id);
    PushPage(GuidePage::kNotificationDetail);
  }

  void DrawNotifications() {
    using namespace uno_frame;
    const auto& notices = backend_->notifications();
    if (notices.empty()) {
      gl::TextDisabled("You're all caught up");
      return;
    }
    if (DrawSignInRow("clear-all-notifications", "Clear All Notifications")) {
      // Dismiss updates the live vector; snapshot IDs before invoking it.
      std::vector<uint64_t> ids;
      ids.reserve(notices.size());
      for (const auto& notice : notices) ids.push_back(notice.id);
      std::ranges::sort(ids);
      ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
      for (const auto id : ids) backend_->Dismiss(id);
      focus_nav_ = true;
      return;
    }
    for (const auto& notice : notices) {
      const auto tag = std::to_string(notice.id);
      ImGui::PushID(tag.c_str());
      const auto lo = ImGui::GetCursorScreenPos();
      const float w = ImGui::GetContentRegionAvail().x;
      const float scale = guide_row_scale_;
      const ImVec2 hi(lo.x + w, lo.y + 57.0f*scale);
      ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0,0,0,0));
      ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0,0,0,0));
      ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0,0,0,0));
      const bool pressed = gl::Selectable("##notice", false, ImGuiSelectableFlags_None, {w,hi.y-lo.y});
      const bool focus = ImGui::IsItemFocused() || ImGui::IsItemHovered();
      ImGui::PopStyleColor(3);
      ImGui::PopID();
      if (ImGui::IsItemVisible()) {
        auto* draw = ImGui::GetWindowDrawList();
        const auto& c = uno_theme_.palette(dark_theme_).colors;
        const auto age = NotificationAge(notice.time);
        if (focus) draw->AddRectFilled(lo, hi, c[uno_themes::kAccent], 6.0f*scale);
        if (notice.unread) draw->AddCircleFilled({lo.x+12.0f*scale, lo.y+18.0f*scale}, 3.5f*scale,
                                                  c[uno_themes::kAccentLight], 12);
        const float age_width = Measure(Regular(), 15.0f*scale, age).x;
        draw->PushClipRect(lo,{hi.x-age_width-20.0f*scale,hi.y},true);
        Text(draw, Semibold(), 20.0f*scale, {lo.x+25.0f*scale,lo.y+5.0f*scale},
             c[uno_themes::kText], notice.from.empty() ? "RexLiveless" : notice.from);
        Text(draw, Regular(), 16.0f*scale, {lo.x+25.0f*scale,lo.y+30.0f*scale},
             c[focus ? uno_themes::kSelectedSub : uno_themes::kTextDim], notice.text);
        draw->PopClipRect();
        Text(draw, Regular(), 15.0f*scale, {hi.x-age_width-10.0f*scale,lo.y+9.0f*scale},
             c[focus ? uno_themes::kSelectedSub : uno_themes::kTextDim], age);
      }
      if (pressed) {
        OpenNotification(notice);
        return;
      }
    }
  }

  void DrawNotificationDetail() {
    if (!opened_notice_) return;
    const auto& notice = *opened_notice_;
    gl::TextUnformatted(notice.from.empty() ? "RexLiveless" : notice.from.c_str());
    gl::TextWrapped("%s", notice.text.c_str());
    if (notice.kind == rexglue_guide::NotificationKind::kFriendRequest) {
      if (DrawSignInRow("requests", "Friend Requests")) PushPage(GuidePage::kFriendRequests);
      return;
    }
    if (notice.kind != rexglue_guide::NotificationKind::kInvite) return;
    const bool valid = notice.session_id.size() == 16 &&
        std::ranges::all_of(notice.session_id, [](char c) {
          return std::string_view("0123456789abcdefABCDEF").find(c) != std::string_view::npos;
        });
    ImGui::BeginDisabled(mock_ || !valid || invite_result_.valid() || !backend_->connected());
    bool join = DrawSignInRow("join", "Join Game");
    if (join) {
      std::string playing;
      for (const auto& f : backend_->friends())
        if (f.profile.xuid == notice.from_xuid) playing = f.title_id;
      if (auto other = rexglue_guide::sessions::OtherGameOfInvite(notice.session_id, playing); !other.empty()) {
        join = false;
        cross_title_ = std::move(other);
        if (rexglue_guide::cross_game::Find(cross_title_)) gl::OpenPopup("Game Invite");
        else invite_status_ = "The game for this invite isn't installed on this device, so you can't accept the invite.";
      }
    }
    if (gl::BeginPopupModal("Game Invite", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
      gl::TextWrapped("This game will close and the other one will start. Any progress since your last save will be lost.");
      if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
      if (gl::Button("Cancel") || guide_shell.BackPressed() || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        ImGui::CloseCurrentPopup();
      ImGui::SameLine();
      if (gl::Button("Join Game")) {
        ImGui::CloseCurrentPopup();
        const auto game = rexglue_guide::cross_game::Find(cross_title_);
        if (game && rexglue_guide::cross_game::Leave(cross_title_, {notice.session_id, notice.from_xuid},
                                                    backend_->me().xuid) &&
            rexglue_guide::cross_game::Start(*game)) {
          backend_->Dismiss(notice.id);
          rex::app::RequestShutdown(0);
        } else {
          invite_status_ = "The other game couldn't be started.";
        }
      }
      ImGui::EndPopup();
    }
    if (join) {
      accepted_notice_ = notice.id;
      invite_status_ = "Finding the invited session.";
      invite_result_ = std::async(std::launch::async, [session = notice.session_id,
                                                        inviter = notice.from_xuid] {
        std::string error;
        if (!rexglue_guide::sessions::AcceptInvite(session, inviter, &error))
          return error.empty() ? std::string("Could not join that Full Auto session.") : error;
        return std::string{};
      });
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(invite_result_.valid());
    if (DrawSignInRow("decline", "Decline")) {
      backend_->Dismiss(notice.id);
      BackPage();
    }
    ImGui::EndDisabled();
    if (!invite_status_.empty()) gl::TextWrapped("%s", invite_status_.c_str());
  }

  static std::string_view AchievementDescription(const rex::Achievement& achievement,
                                                 bool unlocked) {
    return native_achievements::Description(achievement,unlocked);
  }

  ImTextureData* ListAchievementIcon(rex::kernel::TitleRuntime& runtime, const rex::Achievement& achievement) {
    if(rex::kernel::GetProcessRuntime()!=&runtime)return nullptr;
    return ToastIcon({UnoToastKind::kAchievement, {}, {}, -1, achievement.icon_path});
  }

  void DrawAchievementArtwork(ImDrawList* dl, ImVec2 lo, float size, ImU32 ink,
                              ImTextureData* artwork, bool unlocked) {
    const ImVec2 hi(lo.x + size, lo.y + size);
    const float radius = size * 0.14f;
    if (artwork) {
      dl->AddImageRounded(artwork->GetTexRef(), lo, hi, {0,0}, {1,1},
                          uno_frame::WithAlpha(IM_COL32_WHITE, unlocked ? 1.0f : 0.48f), radius);
    } else {
      dl->AddRectFilled(lo, hi, uno_frame::WithAlpha(ink, 0.16f), radius);
      const auto center = ImVec2(lo.x + size*0.5f, lo.y + size*0.5f);
      dl->AddQuad({center.x, center.y-size*0.22f}, {center.x+size*0.22f, center.y},
                  {center.x, center.y+size*0.22f}, {center.x-size*0.22f, center.y},
                  uno_frame::WithAlpha(ink, unlocked ? 0.9f : 0.5f), 1.5f);
    }
  }

  void DrawCurrentChallengePreviews() {
    const auto now=std::time(nullptr);
    const auto cards=full_auto::challenge_preview::SelectCurrent(now,recomp::season::OSHemisphere());
    if(!cards)return;
    std::string_view preview;
    int priority=0;
    auto entry=[&](const char* id,const std::string& label,std::string_view reward) {
      const bool activated=DrawSignInRow(id,label.c_str(),44.0f);
      const int p=activated ? 3 : ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride) ? 2 :
          ImGui::IsItemFocused() ? 1 : 0;
      if(p>priority){priority=p;preview=reward;}
    };
    std::string title(recomp::season::Name(cards->seasonal.period.season));
    title+=" Challenge: Win 100 races";
    const auto& set=cards->weekend.event;
    std::string weekend("Weekend Live: ");
    weekend+=set.challenge->text;
    entry("retail-season-preview",title,cards->seasonal.preview.name);
    if(set.live)entry("retail-weekend-preview",weekend,cards->weekend.art.name);
    if(preview.empty())gl::TextDisabled("Focus a challenge to preview its reward.");
    else gl::TextDisabled("Reward preview: %.*s",int(preview.size()),preview.data());
  }

  void DrawProgressionPlaytimeSummary() {
    const auto elapsed=local_playtime_?local_playtime_->Visible():std::nullopt;
    if(elapsed) {
      const auto value=recomp::playtime::Format(*elapsed);
      const auto label = std::format("Total Time Played: {}", value);
      const bool scope_fits_inline = ImGui::GetContentRegionAvail().x >=
          ImGui::CalcTextSize(label.c_str()).x + ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize("This device").x;
      gl::TextUnformatted(label.c_str());
      if (scope_fits_inline) ImGui::SameLine();
      gl::TextDisabled("This device");
    } else {
      gl::TextDisabled("Total Time Played: Unavailable");
    }
    ImGui::Spacing();
  }

  void DrawProgressionRaceRecordSummary() {
    const auto& record = career_.record();
    const auto level = guide_lang::Trs(std::format("Level {}", record.level)) +
        (record.prestige ? "    " + guide_lang::Trs(std::format("Prestige {}", record.prestige)) : std::string{}) +
        (record.master ? "    " + guide_lang::Trs("Master Prestige") : std::string{});
    gl::TextUnformatted(level.c_str());
    const auto cost = full_auto::career::LevelCost(record.level);
    const float fraction = record.level >= full_auto::career::kMaxLevel ? 1.f : float(record.xp) / float(cost);
    const auto xp = record.level >= full_auto::career::kMaxLevel ? std::string("MAX")
                                                               : std::format("{} / {} XP", record.xp, cost);
    ImGui::ProgressBar(fraction, {(std::min)(ImGui::GetContentRegionAvail().x, 420.0f * guide_row_scale_), 0}, xp.c_str());
    const auto summary = std::format("Races finished: {}    Races won: {}", record.races, record.wins);
    gl::TextWrapped("%s", summary.c_str());
    ImGui::Spacing();
  }

  void DrawProgressionRaceAndChallenges() {
    DrawCurrentChallengePreviews();
    ImGui::Spacing();
    if(DrawSignInRow("progression-achievements","Achievements",44.0f))
      PushPage(GuidePage::kAchievements);
  }

  void DrawOwnedLocalRaceCard() {
    DrawProgressionPlaytimeSummary();
    DrawProgressionRaceRecordSummary();
    DrawProgressionRaceAndChallenges();
  }

  void DrawAchievements() {
    auto* runtime = rex::kernel::GetProcessRuntime();
    if (!runtime) {
      gl::TextDisabled("Achievements load with the game.");
      restore_achievement_focus_ = false;
      return;
    }
    auto& manager = runtime->GetAchievementManager();
    auto achievements = manager.ListAchievements();
    if (!native_achievements::Complete(achievements)) {
      gl::TextDisabled("Full Auto achievement metadata is not ready. Verify or repair the game setup.");
      restore_achievement_focus_ = false;
      return;
    }
    std::unordered_set<uint32_t> unlocked_ids;
    uint32_t total_score = 0, earned_score = 0;
    for (const auto& achievement : achievements) {
      total_score += achievement.gamerscore;
      if (manager.IsUnlocked(achievement.id)) {
        unlocked_ids.insert(achievement.id);
        earned_score += achievement.gamerscore;
      }
    }
    std::stable_partition(achievements.begin(), achievements.end(),
                          [&](const auto& a) { return unlocked_ids.contains(a.id); });
    gl::TextDisabled("%zu / %zu unlocked  |  %u / %u G",
                        unlocked_ids.size(), achievements.size(), earned_score, total_score);
    const auto& c = uno_theme_.palette(dark_theme_).colors;
    const float s = guide_row_scale_;
    using namespace uno_frame;
    for (const auto& achievement : achievements) {
      const auto lo = ImGui::GetCursorScreenPos();
      const float w = ImGui::GetContentRegionAvail().x;
      const ImVec2 hi(lo.x + w, lo.y + 63.0f*s);
      ImGui::PushID(static_cast<int>(achievement.id));
      ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0,0,0,0));
      ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0,0,0,0));
      ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0,0,0,0));
      const bool restore = restore_achievement_focus_ && selected_achievement_id_ == achievement.id;
      if (restore) ImGui::SetKeyboardFocusHere();
      const bool pressed = gl::Selectable("##achievement", false, ImGuiSelectableFlags_None, {w,hi.y-lo.y});
      if (restore) ImGui::SetScrollHereY(0.5f);
      const bool focus = ImGui::IsItemFocused() || ImGui::IsItemHovered();
      ImGui::PopStyleColor(3);
      ImGui::PopID();
      if (ImGui::IsItemVisible()) {
        const bool unlocked = unlocked_ids.contains(achievement.id);
        auto* draw = ImGui::GetWindowDrawList();
        const auto score = std::to_string(achievement.gamerscore) + " G";
        const auto sub = c[focus ? uno_themes::kSelectedSub : uno_themes::kTextDim];
        if (focus) draw->AddRectFilled(lo, hi, c[uno_themes::kAccent], 6.0f*s);
        DrawAchievementArtwork(draw, {lo.x+8*s,lo.y+8*s}, 47*s, sub,
                               ListAchievementIcon(*runtime, achievement), unlocked);
        const float score_w = Measure(Regular(), 16*s, score).x;
        draw->PushClipRect(lo, {hi.x-score_w-17*s, hi.y}, true);
        Text(draw, Semibold(), 20*s, {lo.x+65*s, lo.y+7*s}, c[uno_themes::kText], achievement.label);
        Text(draw, Regular(), 16*s, {lo.x+65*s, lo.y+34*s}, sub,
             AchievementDescription(achievement, unlocked));
        draw->PopClipRect();
        Text(draw, Regular(), 16*s, {hi.x-score_w-10*s, lo.y+11*s}, sub, score);
      }
      if (pressed) {
        selected_achievement_id_ = achievement.id;
        restore_achievement_focus_ = false;
        PushPage(GuidePage::kAchievementDetail);
        return;
      }
    }
    restore_achievement_focus_ = false;
  }

  void DrawAchievementDetail() {
    auto* runtime = rex::kernel::GetProcessRuntime();
    if (!runtime) return;
    auto& manager = runtime->GetAchievementManager();
    const auto achievements = manager.ListAchievements();
    const auto found = std::ranges::find(achievements, selected_achievement_id_, &rex::Achievement::id);
    if (!native_achievements::Complete(achievements) || found == achievements.end()) {
      gl::TextDisabled("Achievement unavailable.");
      return;
    }
    const bool unlocked = manager.IsUnlocked(found->id);
    const auto& c = uno_theme_.palette(dark_theme_).colors;
    const float s = guide_row_scale_;
    const auto lo = ImGui::GetCursorScreenPos();
    auto* dl = ImGui::GetWindowDrawList();
    DrawAchievementArtwork(dl, {lo.x+12*s,lo.y+8*s}, 64*s, c[uno_themes::kTextDim],
                           ListAchievementIcon(*runtime, *found), unlocked);
    ImGui::SetCursorScreenPos({lo.x+90*s,lo.y+8*s});
    gl::TextWrapped("%s", found->label.c_str());
    ImGui::SetCursorScreenPos({lo.x+90*s,ImGui::GetCursorScreenPos().y});
    gl::TextDisabled("%u G  |  %s", found->gamerscore, unlocked ? "Unlocked" : "Locked");
    ImGui::SetCursorScreenPos({lo.x+12*s,std::max(lo.y+87*s,ImGui::GetCursorScreenPos().y)});
    const auto description = AchievementDescription(*found, unlocked);
    if (!description.empty()) gl::TextWrapped("%.*s", static_cast<int>(description.size()), description.data());
    if (DrawSignInRow("achievement-back", "Back", 44.0f)) BackPage();
  }

  void SyncAchievements() {
    auto* runtime = rex::kernel::GetProcessRuntime();
    if (!runtime || !backend_->signed_in() || !backend_->connected()) {
      return;
    }
    // ReXGlue stores Windows FILETIME; RexLiveless takes Unix seconds.
    constexpr uint64_t kUnixEpochFileTime = 116444736000000000ULL;
    auto& manager = runtime->GetAchievementManager();
    const auto achievements = manager.ListAchievements();
    if (!native_achievements::Complete(achievements)) return;  // Never publish a partial catalogue.
    std::map<uint32_t, std::string> boards;
    for (const auto& board : rexglue_guide::stats::Leaderboards()) {
      if (board.id && !board.name.empty()) boards.try_emplace(board.id, board.name);
    }
    std::vector<rexglue_guide::AchievementRecord> unlocked;
    uint32_t gamerscore = 0;
    for (const auto& achievement : achievements) {
      gamerscore += achievement.gamerscore;
      const auto unlock_time = manager.GetUnlockTime(achievement.id);
      if (manager.IsUnlocked(achievement.id) && unlock_time && *unlock_time >= kUnixEpochFileTime) {
        const auto seconds = (*unlock_time - kUnixEpochFileTime) / 10000000;
        unlocked.push_back({achievement.id, achievement.gamerscore, achievement.label,
                            static_cast<int64_t>(seconds)});
      }
    }
    backend_->ReportTitleInfo(kFullAutoTitleId, "Full Auto", static_cast<uint32_t>(achievements.size()),
                              gamerscore, boards);
    backend_->ReportAchievements(kFullAutoTitleId, unlocked);
  }

  std::unique_ptr<rexglue_guide::Backend> backend_;
  OnlineView online_;
  std::filesystem::path directory_;
  std::unique_ptr<full_auto::mods::AsyncModCatalog> mod_worker_;
  decltype(DecodeGuideTexture(std::string_view{})) reward_preview_texture_,flag_preview_texture_;
  std::string_view reward_preview_id_;
  int cosmetics_tab_=0; 
  std::array<char,64> flag_search_{};
  int flag_search_frame_ = 0;
  int flag_preview_selection_=-1;
  bool reward_preview_attempted_{},flag_preview_attempted_{};

  decltype(DecodeGuideTexture(std::string_view{})) mod_preview_texture_;
  std::uint64_t mod_preview_ticket_{},seen_mod_preview_{};
  std::filesystem::path mod_catalog_root_;
  bool mod_list_requested_{}, mod_list_available_{};

  std::shared_ptr<AccountState> account_;
  std::shared_ptr<AccountState> social_ = std::make_shared<AccountState>();
  std::array<char, 16> gamertag_{};
  std::array<char, 16> friend_tag_{};
  rex::ui::IUISystem& ui_;
  std::array<char, 128> password_{};
  std::array<char, 128> password_confirmation_{};
  enum class AccountForm { kChooser, kSignIn, kCreate };
  AccountForm account_form_ = AccountForm::kChooser;
  int new_profile_picture_ = 0;
  bool close_guide_requested_ = false;
  float guide_row_scale_ = 1.0f;
  int gallery_sort_ = 0;
  bool restore_theme_focus_ = false;
  std::map<std::pair<int, int64_t>, GuideTexture> gallery_pictures_;
  std::array<char, 128> motto_{};
  std::array<char, 256> message_{};
  std::array<char, 1024> photo_path_{};
  std::array<char, 1024> background_path_{};
  std::array<char, 64> theme_name_{};
  GuidePalette dark_palette_{};
  GuidePalette light_palette_{};
  bool dark_theme_ = false;
  int theme_id_ = 0;
  int64_t theme_updated_ = 0;
  bool theme_has_image_ = false;
  float background_alpha_ = 0.3f;
  std::string background_bytes_;
  GuideTexture active_background_;
  GuideTexture retired_background_;
  std::string active_background_key_;
  uint64_t theme_local_revision_ = 0;
  std::array<GuideTexture,4> reference_icons_{};
  std::array<bool,4> reference_icon_attempted_{};
  GuideTexture reference_title_icon_;
  std::filesystem::path reference_title_root_;
  std::string reference_achievement_detail_;
  uint64_t reference_achievement_epoch_=0,reference_achievement_stamp_=0;
  std::unordered_map<int, GuideTexture> profile_images_;
  std::unordered_map<std::string, GuideTexture> achievement_icons_;
  uint32_t selected_achievement_id_ = 0;
  bool restore_achievement_focus_ = false;
  std::shared_ptr<AchievementInbox> achievement_inbox_ = std::make_shared<AchievementInbox>();
  std::mutex achievement_watch_mutex_;
  bool achievement_watch_stopped_ = false;
  rex::ScopeGuard achievement_listener_;
  rex::kernel::TitleRuntime* achievement_runtime_ = nullptr;
  UnoToastQueue toast_queue_;
  std::uint64_t social_owner_{},social_generation_{};
  double next_social_poll_{};
  bool announced_social_login_{};
  std::uint64_t greeted_owner_{};
  std::unordered_set<std::uint64_t> seen_social_mail_;
  std::optional<UnoToast> visible_mail_,captured_mail_,visible_achievement_,captured_achievement_;
  uint64_t achievement_watch_owner_{},achievement_watch_epoch_{},pointer_published_instance_{},pointer_until_ms_{};
  bool popups_ = true;
  bool guide_sounds_ = true;
  bool show_nsfw_themes_ = false;
  uno_themes::Theme uno_theme_ = uno_themes::Default();
  std::string header_clock_;
  double header_clock_refresh_ = 0.0;
  std::string appearance_status_;
  std::shared_ptr<PlayedGamesState> played_games_ = std::make_shared<PlayedGamesState>();
  std::unique_ptr<wheel::WheelSetupView> wheel_setup_;
  std::vector<std::uint32_t> wii_options_;
  wii::WiiGuideCalibrationOwner wii_ir_owner_;
  wii::GuidePointerFrame wii_ir_frame_;
  ImVec2 drawing_ir_layout_{},drawing_ir_origin_{};
  std::uint64_t wii_ir_frame_scene_{},wii_ir_layout_epoch_{1};
  std::uint64_t wii_ir_profile_{},wii_ir_generation_{};
  wii::GuideIrHitLatch wii_ir_control_;
  std::vector<std::uint32_t> wii_ir_devices_;
  int wii_ir_draw_frame_=-100;
  std::uint32_t wii_ir_choice_{};
  std::string wii_ir_notice_;
  std::uint32_t wii_setup_device_{};
  std::string wii_setup_status_;
  const char* config_group_label_ = "Config";
  settings_profile::Changes config_selected_, config_pending_;
  std::chrono::steady_clock::time_point config_save_at_{};
  bool config_needs_restart_ = false;
  std::string config_status_;
  std::shared_ptr<GamerpicCatalog> picture_catalog_ = std::make_shared<GamerpicCatalog>();
  std::unordered_map<std::string, GuideTexture> archive_pictures_;
  std::array<char, 80> picture_search_{};
  std::vector<GuidePage> back_pages_;
  std::string card_subject_;
  uint64_t card_xuid_{};
  recent_players::Peer recent_card_;
  recent_players::Scope recent_card_scope_;
  double next_recent_flush_{};
  std::string games_subject_;
  int section_ = 2;
  bool subpage_open_ = false;
  float blade_slide_ = 0.0f;
  bool footer_sort_ = false, footer_like_ = false;
  std::unordered_map<int, std::pair<std::string, uno_themes::Theme>> theme_previews_;
  GuidePage page_ = GuidePage::kAccount;
  int last_draw_frame_ = -100;
  float open_progress_ = 0.0f;
  bool focus_window_ = false;
  bool focus_nav_ = false;
  std::optional<uint32_t> selected_board_;
  bool friends_only_scores_ = false;
  std::string selected_board_name_ = "Choose a board";
  std::string message_friend_;
  std::optional<rexglue_guide::Message> opened_message_;
  uint64_t motto_xuid_ = 0;
  std::string motd_;
  double next_motd_read_ = 0.0;
  uint64_t prompt_buttons_ = 0;
  SDL_GamepadType prompt_pad_type_ = SDL_GAMEPAD_TYPE_UNKNOWN;
  bool prompt_pad_ = false;
  std::string pending_prompt_family_;
  std::optional<uno_keyboard::PadStyle> prompt_style_;
  std::uint32_t prompt_pad_instance_{};
  std::string_view prompt_retro_preset_;
  std::string remembered_prompt_family_;
  double next_prompt_save_ = 0.0;
  std::string motd_footer_;
  std::time_t motd_footer_checked_at_{};
  bool mock_ = false;
  bool active_ = false;
  bool sync_achievements_ = true;
  double next_sync_ = 0.0;
  std::unique_ptr<recomp::playtime::LocalTotals> local_playtime_;
  std::filesystem::path playtime_root_;
  std::chrono::steady_clock::time_point next_playtime_sample_{};
  bool playtime_active_ = false;
};

class GuideService final : public rex::ui::DialogBase {
 public:
  explicit GuideService(rex::ui::IUISystem& ui) : ui_(ui) {}
#ifdef _WIN32
  ~GuideService() override {
    CloseHostedLobby();
    using P=full_auto::streamer::discord_static::Presence;
    const auto start=P::Clock::now();
    discord_presence_.BeginShutdown(start);
    while(!discord_presence_.Closed()&&P::Clock::now()-start<std::chrono::milliseconds(755)){
      discord_presence_.Tick(P::Clock::now());
      if(!discord_presence_.Closed())std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  }
#endif
 private:
  recomp::steam_pad::SdlTrackpad steam_;
  recomp::steam_pad::PointerScope steam_scope_;
  ImVec2 steam_pos_{},steam_size_{},steam_last_mouse_{};
  double steam_pointer_until_{};
  std::uint64_t steam_surface_{};
  bool steam_seeded_{},steam_guide_down_{},steam_observed_mouse_{};
#ifdef _WIN32
  full_auto::streamer::discord_static::Presence discord_presence_{
    full_auto::streamer::discord_static::ConfiguredProductAppId(),
    full_auto::streamer::discord_static::MakeOfficialDesktopTransport()};
  full_auto::discord_presence::DynamicPresence dynamic_presence_;
  std::uint64_t discord_activity_title_epoch_{};
  bool WantsDynamicPresence() const {
    const auto* runtime=rex::kernel::GetProcessRuntime();
    return full_auto::discord_presence::HasDynamicRuntime()&&
      full_auto::discord_presence::Allowed(runtime&&runtime->IsRunning()&&runtime->GetTitleID()==0x534507D5u,
        hud_settings.discord_presence.Get(),ui_.IsExclusiveInputActive(),false);
  }
  void UpdateStaticDiscordPresence() {
    using P=full_auto::streamer::discord_static::Presence;
    const auto* runtime=rex::kernel::GetProcessRuntime();
    const bool authorized_title=runtime&&runtime->IsRunning()&&runtime->GetTitleID()==0x534507D5u;
    const auto now=P::Clock::now();
    if(full_auto::discord_presence::HasDynamicRuntime()) {
      // Never publish through both providers simultaneously.
      full_auto::streamer::discord_static::UpdatePresence(discord_presence_, {false,false,false,false,true},now);
      using namespace full_auto::discord_presence;
      const auto current_epoch=GuideTitleEpoch();
      if(current_epoch!=discord_activity_title_epoch_){dynamic_presence_.Update(false,{FA_DISCORD_GENERIC,0,0});discord_activity_title_epoch_=current_epoch;}
      const bool enabled=current_epoch&&WantsDynamicPresence();
      auto session=NativeSessionState::none;
      if(enabled) {
        const auto account=rexglue_guide::live::Snapshot();
        if(account.connected&&account.signed_in) {
          const auto phase=recent_players::Store().ActivityPhase(recent_players::ScopeOf(account));
          using SessionPhase=recent_players::PublicSessionPhase;
          if(phase==SessionPhase::waiting)session=NativeSessionState::waiting;
          else if(phase==SessionPhase::running)session=NativeSessionState::running;
          else if(phase==SessionPhase::ambiguous)session=NativeSessionState::ambiguous;
        }
      }
      const bool race=enabled&&IsFullAutoRaceScene();
      const bool menu=enabled&&IsFullAutoFrontEnd()&&!race;
      const bool home=menu&&IsNativeHomeHudReady();
      const bool solo=enabled&&race&&session==NativeSessionState::none&&
        full_auto::discord_presence::HasVerifiedSoloRace(runtime);
      dynamic_presence_.Update(enabled,ResolveActivity({authorized_title,menu,home,race,solo,session}));
      return;
    }
    dynamic_presence_.Update(false,{FA_DISCORD_GENERIC,0,0});
    full_auto::streamer::discord_static::UpdatePresence(discord_presence_, {
        authorized_title, hud_settings.discord_presence.Get(), ui_.IsFocused(),
        ui_.IsExclusiveInputActive(), false}, now);
  }
#endif
 public:

  bool Draw(ImGuiIO& io) override {
    full_auto::soundtrack::Pump();
    const auto ui_epoch = GuideTitleEpoch();
    const bool guide_visible = current_guide && current_guide->IsVisible();
#ifdef _WIN32
    full_auto::streamer_obs::RequestStockTickObsProof(WantsDynamicPresence()&&IsFullAutoRaceScene());
    UpdateStaticDiscordPresence();
    if(guide_visible||!ui_.IsFocused()||ui_.IsExclusiveInputActive())
      car_badge_publisher.Reset(); // revoke same frame
#endif
    UpdateNativeMouseFocus(!guide_visible && ui_.IsFocused() && !ui_.IsExclusiveInputActive());
#ifdef _WIN32
    // Keep keyboard/controller selection and pad/click handlers untouched.
    if(!guide_visible&&ui_.IsFocused()&&!ui_.IsExclusiveInputActive()){
      const auto win=ui_.GetNativeWindow();
      const auto* viewport=ImGui::GetMainViewport();
      float q[8]{};
      if(win&&win->type==rex::NativeWindow::Type::kWin32&&win->window&&
         GetForegroundWindow()==reinterpret_cast<HWND>(win->window)&&
         viewport&&viewport->Size.y>2.f&&std::abs(viewport->Size.x/viewport->Size.y-16.f/9.f)<.002f&&
         full_auto::CopyLockedCarHoverQuad(q)){
        ImVec2 points[4];
        for(unsigned i=0;i<4;++i)points[i]={viewport->Pos.x+q[i*2]*viewport->Size.x,
                                           viewport->Pos.y+q[i*2+1]*viewport->Size.y};
        ImGui::GetBackgroundDrawList()->AddPolyline(points,4,IM_COL32(192,199,207,145),
          ImDrawFlags_Closed,std::clamp(viewport->Size.y/540.f,1.f,4.f));
      }
    }
#endif
    const auto* live=rex::kernel::GetProcessRuntime();
    if(const auto scoped=full_auto::progression_qa::AppStockRecordLink().Current(live)){
      full_auto::driving::PumpStockWheelAndWii(live,scoped->scope.epoch,ui_.IsFocused(),
                  guide_visible||ui_.IsExclusiveInputActive(),hud_settings.manual_wheel_transmission.Get(),
                  hud_settings.wii_tilt_steering.Get());
    }
    if (hud_input) PumpCrashLightbar(*hud_input, ui_.IsFocused());
    const auto route=hud_settings.steam_trackpad.Get();
    const auto glyph_preset=hud_settings.native_prompt_family.Get();
    guide_shell.UseSteamInputGlyphs(route=="steam-input",
        glyph_preset=="steamcontroller" || glyph_preset=="steamlegacy",glyph_preset=="steamlegacy");
    if (!guide_visible) {
      if (current_guide) current_guide->CleanUpAfterExternalClose();
      guide_shell.PollNavigation(io, false);
    }
    const auto home=SteamNativeHomeScope();
    auto* view=ImGui::GetMainViewport();
    const bool front=guide_visible || home!=0;
    float physical_x=0,physical_y=0;
    const auto mouse_buttons=SDL_GetMouseState(&physical_x,&physical_y);
    const bool hardware_moved=steam_observed_mouse_ && (physical_x!=steam_last_mouse_.x || physical_y!=steam_last_mouse_.y);
    steam_observed_mouse_=true;steam_last_mouse_={physical_x,physical_y};
    if(hardware_moved)steam_seeded_=false;
    const bool eligible=front && (guide_visible || !ui_.IsExclusiveInputActive()) && !mouse_buttons &&
                        !hardware_moved && view &&
                        view->Size.x>2.f && view->Size.y>2.f;
    static const bool launched_by_steam=SDL_getenv("SteamAppId") || SDL_getenv("SteamGameId");
    const bool used_native=(route=="right" || route=="left") &&
        !launched_by_steam;
    using recomp::steam_pad::Surface;
    const float framebuffer_scale_x=io.DisplayFramebufferScale.x;
    const float framebuffer_scale_y=io.DisplayFramebufferScale.y;
    const auto surface=steam_scope_.View(eligible?
        recomp::steam_pad::PointerSurface{guide_visible?Surface::guide:Surface::native_menu,
          ui_epoch,guide_visible?1:home,
          guide_visible?current_guide->SteamPageTag():0,
          guide_visible && current_guide->SteamKeyboardOpen()?1ull:0ull,
          view->ID,view->Pos.x,view->Pos.y,view->Size.x,view->Size.y,framebuffer_scale_x,framebuffer_scale_y}:
        recomp::steam_pad::PointerSurface{});
    steam_.Pump(guide_shell.SelectedPad(),ui_epoch,surface,
                route=="left"?recomp::steam_pad::Pad::left:recomp::steam_pad::Pad::right,
                ui_.IsFocused(),used_native,eligible,
        [&](const recomp::steam_pad::Pointer& event) {
          using Edge=recomp::steam_pad::Edge;
          if(event.click==Edge::cancel||!eligible) {
            if(steam_guide_down_) {
              io.AddMousePosEvent(-FLT_MAX,-FLT_MAX);
              io.AddMouseButtonEvent(0,false);
              steam_guide_down_=false;
            }
            ApplySteamNativePointer(3,0,0);
            steam_seeded_=false;
            return;
          }
          if(!steam_seeded_ || steam_surface_!=surface || steam_size_.x!=view->Size.x ||
             steam_size_.y!=view->Size.y) {
            steam_seeded_=true;steam_surface_=surface;steam_size_=view->Size;
            steam_pos_=ImGui::IsMousePosValid(&io.MousePos)?io.MousePos:
                ImVec2(view->Pos.x+view->Size.x*.5f,view->Pos.y+view->Size.y*.5f);
          }
          const float scale=std::clamp(view->Size.y/720.f,.3f,4.f);
          steam_pos_.x=std::clamp(steam_pos_.x+event.x*scale,view->Pos.x,view->Pos.x+view->Size.x-1);
          steam_pos_.y=std::clamp(steam_pos_.y+event.y*scale,view->Pos.y,view->Pos.y+view->Size.y-1);
          guide_shell.MarkSteamPointer();
          io.AddMousePosEvent(steam_pos_.x,steam_pos_.y);
          steam_pointer_until_=ImGui::GetTime()+3.;
          if(guide_visible) {
            if(event.click==Edge::down || event.click==Edge::up) {
              steam_guide_down_=event.click==Edge::down;
              io.AddMouseButtonEvent(0,steam_guide_down_);
            }
          } else if(event.click!=Edge::none) {
            // Coordinates follow the currently presented viewport; stock dispatch
            // still checks focus, 16:9, the same enabled card, and the owned scene.
            ApplySteamNativePointer(static_cast<unsigned>(event.click),
                (steam_pos_.x-view->Pos.x)*io.DisplayFramebufferScale.x,
                (steam_pos_.y-view->Pos.y)*io.DisplayFramebufferScale.y);
          }
        });
    if(eligible && steam_seeded_ && steam_surface_==surface && ImGui::GetTime()<steam_pointer_until_) {
      const float h=std::clamp(view->Size.y/72.f,8.f,28.f);
      auto* draw=ImGui::GetForegroundDrawList();
      const ImVec2 p=steam_pos_, x{p.x+h*.6f,p.y+h*.8f}, y{p.x+h*.11f,p.y+h};
      draw->AddTriangleFilled(p,x,y,IM_COL32(249,251,255,255));
      draw->AddTriangle(p,x,y,IM_COL32(22,37,66,255),1.3f);
    }
    // Voice chat's talk key (voice.h); the transport starts only if the player has turned voice chat on.
    voice_chat::Start();
    ApplyHdrTestSquares();
    // Alt+Tab or the Windows key in a solo race: the game's own pause menu goes up. Online carries on.
    // The runtime never passes focus changes to the Guide, so they are watched at SDL.
    static const bool watching = SDL_AddEventWatch(&WatchFocusLoss, nullptr);
    if (watching && focus_lost_.exchange(false) && !guide_visible && IsFullAutoRaceScene() &&
        !HasNativeInRaceMenuShownRecently() && !InOnlineSession()) {
      REXSYS_INFO("Focus lost in a race: pausing");
      PressTitleStart();
    }
    bool talk = false;
    if (voice_chat::settings.voice_chat.Get() && !guide_visible && ui_.IsFocused() && !io.WantTextInput) {
      const auto same = [](std::string_view a, std::string_view b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
          return std::tolower(x) == std::tolower(y);
        });
      };
      const auto wanted = voice_chat::settings.push_to_talk_key.Get();
      for (int k = ImGuiKey_Tab; k < ImGuiKey_GamepadStart && !talk; ++k)
        talk = ImGui::IsKeyDown(static_cast<ImGuiKey>(k)) && same(ImGui::GetKeyName(static_cast<ImGuiKey>(k)), wanted);
    }
    voice_chat::SamplePtt(talk);
    const bool toast_pointer_open=!guide_visible&&current_guide&&current_guide->CaptureAchievementPointer();
    const bool controller_open = guide_shell.PollOpenRequest();
    const bool keyboard_open = ui_.IsFocused() &&
        (!current_guide || current_guide->GuideKeyboardAvailable()) &&
        GuideKeyboardPressed(hud_settings.guide_key.Get());
    // F6 is an explicit local-settings shortcut. Do not capture modified keys,
    // text input, an exclusive guest input owner, or a stale title epoch.
    const bool settings_open = ui_.IsFocused() && !io.KeyShift && !ui_.IsExclusiveInputActive() &&
        current_guide && current_guide->GuideKeyboardAvailable() &&
        !controller_open && !keyboard_open && !toast_pointer_open && GuideKeyboardPressed("F6");
    if (settings_open) {
      ui_.PostTask([ui = &ui_, ui_epoch] {
        if (ui_epoch == GuideTitleEpoch() && current_guide && ui->IsFocused() &&
            !ui->IsExclusiveInputActive()) {
          ui->ShowOverlay(kOverlayName, true);
          current_guide->OpenGameSettings();
        }
      });
    } else if (controller_open || keyboard_open || toast_pointer_open) {
      if (guide_visible) current_guide->CloseFromGuideButton();
      else if (!ui_.IsExclusiveInputActive()) {
        if(!toast_pointer_open&&current_guide&&!current_guide->CaptureAchievementToast())current_guide->CaptureMessageToast();
        ui_.PostTask([ui = &ui_, ui_epoch] {
          if (ui_epoch == GuideTitleEpoch()) ui->ShowOverlay(kOverlayName, true);
        });
      }
    }
    if (current_guide) {
      current_guide->TickLocalPlaytime(ui_.IsFocused());
      current_guide->Tick();
      if (IsFullAutoCreditsIntro()) current_guide->DrawOriginalCreditsHeader();
      current_guide->DrawToasts(io);
      if (!ui_.IsExclusiveInputActive()) {
        const bool menu = IsFrontEndReady();
        if (menu) current_guide->DrawFrontEndStatus();
        else home_challenge_hud.Reset();
        current_guide->DrawLegendKeys();
        if (ui_.IsFocused()) {
          current_guide->UpdatePromptFamily();
        }
      } else if (current_guide->IsVisible() && ui_.IsFocused()) {
        current_guide->KeepPromptFamily();
        current_guide->DrawLegendKeys();
      }
    }
    if (const auto page = TakeGuestGuideRequest(); page != GuestGuidePage::kNone) {
      ui_.PostTask([ui = &ui_, page, ui_epoch] {
        if (ui_epoch == GuideTitleEpoch() && current_guide && current_guide->AllowGuestOverlay(page)) {
          ui->ShowOverlay(kOverlayName, true);
          current_guide->OpenPage(page);
        }
      });
    }
#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
    PumpLauncherAchievements();
#endif
    return true;
  }

 private:

  bool IsFrontEndReady() {
    return hud_graphics && IsFullAutoFrontEnd();
  }

  rex::ui::IUISystem& ui_;
};

std::unique_ptr<rex::ui::IDialog> CreateGuide(rex::ui::IUISystem& ui) {
  return std::make_unique<GuideDialog>(ui);
}

std::unique_ptr<rex::ui::IDialog> CreateClock(rex::ui::IUISystem& ui) {
  return std::make_unique<ClockDialog>(ui);
}

std::unique_ptr<rex::ui::IDialog> CreatePreparing(rex::ui::IUISystem& ui) {
  return std::make_unique<PreparingDialog>(ui);
}

std::unique_ptr<rex::ui::IDialog> CreateService(rex::ui::IUISystem& ui) {
  return std::make_unique<GuideService>(ui);
}

}  // namespace

#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
void StartLauncherAchievementReporting(rex::kernel::TitleRuntime& runtime) {
  const std::lock_guard lock(launcher_reporting_mutex);
  if(launcher_owner==&runtime)return;
  if(launcher_catalog.Started())rl_ach_shutdown();
  launcher_catalog.Reset();
  launcher_owner=&runtime;
  launcher_boards.clear();
  // Only register board IDs explicitly assigned to this title by RecompLauncher.
  if (std::ifstream file(REX_PATHS().config_file.Get().parent_path() / "launcher-leaderboards.json"); file) {
    try {
      const auto config = nlohmann::json::parse(file);
      const auto& boards = config.at("boards");
      if (!boards.is_array() || boards.size() > 256) {
        REXSYS_WARN("Invalid Full Auto RecompLauncher leaderboard mappings");
      }
      if (boards.is_array() && boards.size() <= 256) for (const auto& board : boards) {
        const auto view = LauncherMappingId(board, "rexliveless_view");
        const auto column = LauncherMappingId(board, "rexliveless_column");
        const auto id = LauncherMappingId(board, "launcher_id");
        if (!view || !column || !id || *id == 0) continue;
        if (std::ranges::find(launcher_boards, *id, &LauncherBoardMapping::board) == launcher_boards.end()) {
          launcher_boards.push_back({*view, *column, *id});
        }
      }
    } catch (const nlohmann::json::exception&) {
      launcher_boards.clear();
      REXSYS_WARN("The Full Auto RecompLauncher leaderboard mappings could not be read");
    }
  }
  next_unlock_check = 0;
  (void)EnsureLauncherCatalogStarted(runtime);
}

void StopLauncherAchievementReporting() {
  const std::lock_guard lock(launcher_reporting_mutex);
  if (launcher_catalog.Started()) rl_ach_shutdown();
  launcher_catalog.Reset();
  launcher_owner=nullptr;
  launcher_boards.clear();
}
#endif

void ReportAcceptedLauncherScores(const nlohmann::json& views) {
#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
  const std::lock_guard lock(launcher_reporting_mutex);
  if (!launcher_catalog.Started() || launcher_boards.empty()) {
    return;
  }
  for (const auto& board : launcher_boards) {
    if (const auto score = FindLauncherScore(views, board.view, board.column)) {
      rl_ach_lboard(board.board, *score);
    }
  }
#else
  (void)views;
#endif
}

std::uint64_t GuestHomeGlyphTitleEpoch() noexcept { return GuideTitleEpoch(); }

void CloseGuideForTitleRestart(rex::ui::IUISystem& ui) {
  // The caller owns a between-frame UI task, before SDK title teardown.
  if (!ui.IsUIThread()) return;
  guide_title_epoch.fetch_add(1, std::memory_order_acq_rel);
  (void)TakeGuestGuideRequest();
  // Its unsubscribe callback belongs to the outgoing native XAM manager.
  // Release it before any direct SDK restart, not on the next Draw/OnStop.
  if (current_guide) current_guide->StopAchievementWatch();
  ui.ShowOverlay(kOverlayName, false);
  if (current_guide) current_guide->CloseForTitleRestart();
}

void SuspendGuideAchievementWatch() {
  if (current_guide) current_guide->StopAchievementWatch();
}

void ResumeGuideAchievementWatch() {
  if (current_guide) current_guide->StartAchievementWatch();
}

rex::Result<void> RegisterGuide(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input,
                                rex::gpu::IGraphicsSystem& graphics) {
  REX_TRY_VOID(REX_SETTINGS().Register(hud_settings));
  REX_TRY_VOID(REX_SETTINGS().Register(voice_chat::settings));
  // Grave belongs to the player's Guide shortcut. Keep explicitly configured
  // console shortcuts, but release the SDK's default so it cannot consume Grave.
  const auto console_bind = REX_SETTINGS().Find("ui.bind.console");
  if (console_bind && (*console_bind)->GetLayer() <= rex::SettingLayer::kTitle &&
      NormalizeGuideKey((*console_bind)->GetText()) == "graveaccent") {
    REX_TRY_VOID((*console_bind)->SetText(rex::SettingLayer::kTitle, ""));
  }
  hud_graphics = &graphics;
  hud_input = &input;
  GuideShell::InstallFonts(ui);
  const rex::ui::OverlayConfig overlays[] = {
      {kOverlayName, {}, CreateGuide},
      {kClockName, {}, CreateClock},
      {kServiceName, {}, CreateService},
      {"full-auto-preparing", {}, CreatePreparing},
  };
  REX_TRY_VOID(ui.AddOverlays(overlays));
  InstallNativeMouse(ui);
  ui.ShowOverlay(kServiceName, true);
  ui.ShowOverlay(kClockName, true);
  ui.ShowOverlay("full-auto-preparing", true);
  if (MockEnabled() && rex::platform::GetEnvironmentValue("FULL_AUTO_GUIDE_PREVIEW") == "1") {
    ui.ShowOverlay(kOverlayName, true);
  }
  return rex::Ok();
}
}  // namespace full_auto

void FullAutoAchievementPointerInvalidate() {
  full_auto::achievement_toast_pointer.Withdraw();
}
bool FullAutoAchievementPointerEdge(bool down,float x,float y,bool blocked) {
  if (down)return full_auto::achievement_toast_pointer.Down(full_auto::FullAutoAchievementToastMs(),x,y,blocked);
  return full_auto::achievement_toast_pointer.Up(full_auto::FullAutoAchievementToastMs(),x,y,blocked);
}

#ifdef _WIN32
extern "C" __declspec(dllexport) unsigned FullAutoNativeKeyboardTransitionV1(
 std::uint64_t window,std::uint64_t title,std::uint64_t bindings) {
  if(!window||GetForegroundWindow()!=reinterpret_cast<HWND>(window))return 0;
  if(title!=full_auto::GuideTitleEpoch()||!full_auto::IsFullAutoFrontEndPaintActive())return 0;
  return full_auto::transition_paint.Check(window,title,bindings,GetTickCount64())?1u:0u;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeCarPromptQueryV2(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativePromptCarSelectionV2* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current||full_auto::menu::IsExtendedFooterScene(current->base.scene))return 0;
  *out=*current;
  return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeTrackFooterQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::TrackFooterWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeTrackParentHintQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::TrackParentHintWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeLoadoutFooterQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::LoadoutFooterWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativePauseSettingsFooterQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::PauseSettingsFooterWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeArcadeBackFooterQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::ArcadeBackFooterWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativePauseMainSelectFooterQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::PauseMainSelectFooterWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) std::uint32_t FullAutoHomeGlyphOriginQueryV1(std::uint32_t abi,std::uint64_t title,full_auto::home_glyph::Snapshot* out,std::uint32_t capacity) {
 return full_auto::home_glyph::ReadSnapshot(abi,title,out,capacity);
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeHomeFooterQueryV3(
 std::uint64_t hwnd,std::uint64_t presenter,full_auto::menu::NativeFooterSelectionV3* out,
 std::uint32_t capacity) {
  if(!out||capacity!=sizeof(*out))return 0;
  const auto current=full_auto::car_badge_publisher.Query(hwnd,presenter,GetTickCount64());
  if(!current)return 0;
  const auto wire=full_auto::menu::HomeFooterWireFromObservedSelection(*current);
  if(!wire)return 0;
  *out=*wire;return capacity;
}
extern "C" __declspec(dllexport) unsigned FullAutoNativeCarPromptArtV2(
 std::uint64_t catalog,std::uint32_t id,unsigned char* dst,std::uint32_t capacity) {
  if(catalog!=full_auto::kCarBadgeCatalog||!dst||capacity!=full_auto::menu::kAuthoredBadgeBytes)return 0;
  const auto bytes=full_auto::menu::CarAuthoredBadge(id);
  if(!bytes)return 0;
  std::memcpy(dst,bytes->data(),bytes->size());
  return capacity;
}
#endif


#ifdef _WIN32
#include "car_keyboard_badge_rasterizer.h"
extern "C" __declspec(dllexport) unsigned FullAutoPretypedPublicationActiveV1() {return full_auto::home_pretyped::Active()?1u:0u;}
extern "C" __declspec(dllexport) unsigned FullAutoPretypedPublicationSealV1(const full_auto_pretyped_bind::Publication* p) {return p?full_auto::home_pretyped::SealPublication(*p):0;}
extern "C" __declspec(dllexport) unsigned FullAutoNativePretypedPacketCaptionV1(
 const full_auto_pretyped_bind::Publication* pub,const full_auto_pretyped_bind::Request* req,full_auto_pretyped_bind::Grant* grant,std::uint8_t* out,std::uint32_t capacity) {
 using namespace full_auto::menu;
 if(!pub||!req||!grant||!out||capacity!=kAuthoredBadgeBytes)return 0;
 try {
  full_auto_pretyped_bind::Grant g{};
  if(!full_auto::home_pretyped::Claim(*pub,*req,g)||g.title!=full_auto::GuideTitleEpoch())return 0;
  static std::mutex cache_mutex;static CarKeyboardBadgeRasterizer renderer;
  struct Cache{std::uint64_t binding{};std::array<char,28> caption{};std::optional<CarKeyboardBadgeRasterizer::Art> art;};
  static std::array<Cache,2> cache{};
  std::unique_lock lock(cache_mutex,std::try_to_lock);if(!lock.owns_lock())return 0;
  auto& c=cache[g.role==1?0:1];
  if(c.binding!=g.bindings||c.caption!=g.caption||!c.art){c.art=renderer.Draw(std::string_view(g.caption.data(),g.caption_bytes));if(!c.art)return 0;c.binding=g.bindings;c.caption=g.caption;}
  if(!full_auto::home_pretyped::GrantCurrent(g)||g.title!=full_auto::GuideTitleEpoch())return 0;
  std::memcpy(out,c.art->data(),c.art->size());*grant=g;return capacity;
 }catch(...){return 0;}
}

extern "C" __declspec(dllexport) unsigned FullAutoNativeCarPromptCaptionV2(
    std::uint64_t window,std::uint64_t presenter,std::uint64_t sequence,std::uint32_t role,
    std::uint8_t* out,std::uint32_t capacity) {
  using namespace full_auto::menu;
  if(!out||capacity!=kAuthoredBadgeBytes||role>=kPromptCarRoles||!sequence)return 0;
  try{
    const auto current=full_auto::car_badge_publisher.Query(window,presenter,GetTickCount64());
    if(!current||current->base.sequence!=sequence||
       current->base.family!=static_cast<std::uint32_t>(PromptDeviceFamily::keyboard)||
       !(ScopedNativeFooterMask(current->base.scene)&(1u<<role)))return 0;
    const auto row=current->roles[role];
    if(row.kind!=BadgeWireKind::binding_text||row.role!=role||
       !row.caption_bytes||row.caption_bytes>=row.caption.size())return 0;
    struct CacheRecord {
       std::uint64_t binding_revision{};
       std::array<char,kPromptCaptionBytes> old_caption{};
       std::optional<CarKeyboardBadgeRasterizer::Art> icon;
    };
    static std::mutex cache_mutex;
    static CarKeyboardBadgeRasterizer draw;
    static std::array<CacheRecord,kPromptCarRoles> cache;
    std::lock_guard lock(cache_mutex);
    auto& c=cache[role];
    if(c.binding_revision!=current->base.bindings||c.old_caption!=row.caption||!c.icon){
       c.icon=draw.Draw(std::string_view(row.caption.data(),row.caption_bytes));
       if(!c.icon)return 0;
       c.binding_revision=current->base.bindings;c.old_caption=row.caption;
    }
    // A focus/scene transition may happen while the first caption is painted.
    const auto verified=full_auto::car_badge_publisher.Query(window,presenter,GetTickCount64());
    if(!verified||verified->base.sequence!=sequence||verified->base.bindings!=c.binding_revision)return 0;
    std::memcpy(out,c.icon->data(),c.icon->size());
    return capacity;
  }catch(...){
    return 0;
  }
}
#endif

