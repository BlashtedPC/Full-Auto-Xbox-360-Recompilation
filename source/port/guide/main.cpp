#include <string>
#include <windows.h>
#include <chrono>
#include <thread>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "full_auto_home_glyph_origin.h"
#include "full_auto_home_pretyped.h"
#include <rex/app/title_app.h>
#include <rex/gpu/graphics_system.h>
#include <rex/logging/log_category.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>

#include "generated/default/full_auto_init.h"
#include "guide.h"
#include "recent_players.h"
#include "full_auto_crash.h"
#include "native_mouse.h"
#include "guest_bridge.h"
#include "full_auto_version_gate.h"
#include "full_auto_soundtrack.h"
#include "racer_keyboard.h"
#include "stock_record_app_link.h"
#include "stock_record_native.h"
#include "sdk_profile_root.h"
#include "manual_wheel_title.h"
#include "vr_screen.h"
#include "lang/guide_lang.h"
#include <rex/platform/locale.h>

#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
#include <rex/xam/achievement_manager.h>
#include <rl_achievements.h>
#endif

namespace {

// Full Auto draws at 1280x720 and the renderer scales that in whole steps, so
// each choice is the first step that covers it.
rex::i32 RenderScale(std::string_view choice) {
  if (choice == "720p") return 1;
  if (choice == "1080p" || choice == "1440p") return 2;
  if (choice == "4k") return 3;
  if (choice == "5k") return 4;
  if (choice == "8k") return 6;
  DEVMODEW mode{};
  mode.dmSize = sizeof(mode);
  if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) return 1;
  // The picture keeps 16:9, so the tighter side of the desktop decides.
  const double steps = std::min(mode.dmPelsWidth / 1280.0, mode.dmPelsHeight / 720.0);
  return std::clamp(static_cast<rex::i32>(std::ceil(steps - 0.1)), 1, 6);
}

// Registered before the renderer starts. The Guide's own settings come later.
class FullAutoDisplaySettings final : public rex::SettingOwner {
 public:
  FullAutoDisplaySettings() : SettingOwner("full_auto") {}
  REX_SETTING(std::string, render_resolution, "auto",
              "Render resolution: auto (desktop), 720p, 1080p, 1440p, 4k, 5k or 8k", rex::kRequiresRestart);
  REX_SETTING(std::string, frame_rate, "60", "Frame rate lock: 30 or 60 FPS");
  REX_SETTING(std::string, language, "system", "Language: system, en, ja, de, fr, es, it, ko or pt",
              rex::kRequiresRestart);
  REX_SETTING(bool, vr_enabled, false, "Show the game on a virtual screen in an OpenXR headset",
              rex::kRequiresRestart);
  REX_SETTING(std::string, vr_input_mode, "controller", "VR pointer: controller, hands or gaze",
              rex::kRequiresRestart);
  REX_SETTING(rex::i32, vr_gaze_dwell_ms, 1250, "How long a gaze is held to select, in ms",
              rex::kRequiresRestart);
};
FullAutoDisplaySettings display_settings;

}  // namespace

class FullAutoApp : public rex::app::TitleApp {
 public:
  FullAutoApp() : TitleApp("full_auto", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    REX_TRY_VOID(TitleApp::OnConfigure(settings));
    REX_TRY_VOID(settings.Register(display_settings));
    // The config file and command line load after this, so follow the choice until the
    // renderer starts. It replaces the plain scale that older config files hold. Not Lock():
    // the first lock is final, and it would hold the default against the choice.
    const auto apply = [this](const std::string& choice) {
      const rex::i32 scale = RenderScale(choice);
      auto& graphics = GetGraphics().GetSettings();
      for (auto* axis : {&graphics.resolution_scale_x, &graphics.resolution_scale_y})
        if (auto set = axis->SetText(rex::SettingLayer::kRuntime, std::to_string(scale)); !set)
          REXSYS_WARN("{}", set.error().GetDescription());
    };
    apply(display_settings.render_resolution.Get());
    follow_resolution_ = display_settings.render_resolution.OnChange(apply);
    // Queue the title default before renderer settings are bound/frozen; user
    // cfg/env/CLI layers still take precedence when the driver registers it.
    // Choices Full Auto no longer offers. Older config files may still hold them, so these
    // sit above the config file: the window follows Windowed/Fullscreen alone, variable
    // refresh is used wherever the display has it, and the mouse never drives the right stick.
    for (const auto& [key, value] : {std::pair{"ui.resolution", ""}, std::pair{"ui.window_width", "0"},
                                     std::pair{"ui.window_height", "0"}, std::pair{"hid.mnk_mouse", "false"},
                                     std::pair{"gpu.d3d12.allow_tearing", "true"},
                                     std::pair{"gpu.d3d12.hdr", "false"}})
      if (auto set = settings.SetText(rex::SettingLayer::kRuntime, key, value); !set)
        REXSYS_WARN("{}", set.error().GetDescription());
    return settings.SetText(rex::SettingLayer::kTitle, "gpu.xenos.swap_post_effect", "none");
  }

  rex::Result<void> OnInit() override {
    // The saved Language decides the Guide's language and the one the game is told to use.
    // "system" is the first language the system prefers; anything unsupported is English.
    {
      std::string code = display_settings.language.Get();
      if (code == "system") {
        const auto locales = rex::platform::GetPreferredLocales();
        code = locales.empty() ? std::string("en")
                               : guide_lang::SystemCode(locales.front().language, locales.front().country);
      }
      guide_lang::SetLanguage(code);
      // Languages no Xbox 360 game has are given to the game as English.
      const int xlanguage = guide_lang::XboxLanguage();
      REX_TRY_VOID(REX_SETTINGS().SetText(rex::SettingLayer::kLock, "kernel.user_language",
                                          std::to_string(xlanguage)));
    }
    REX_TRY_VOID(TitleApp::OnInit());
    const auto use_title_default = [](std::string_view key, std::string_view value)
        -> rex::Result<void> {
      auto setting = REX_SETTINGS().Find(key);
      if (!setting) return std::unexpected(setting.error());
      if ((*setting)->GetLayer() > rex::SettingLayer::kTitle) return rex::Ok();
      return (*setting)->SetText(rex::SettingLayer::kTitle, value);
    };
    REX_TRY_VOID(use_title_default("hid.mnk_mode", "true"));
    REX_TRY_VOID(use_title_default("gpu.anisotropic_override", "0"));
    follow_resolution_ = {};
    REXSYS_INFO("Full Auto render resolution: {} ({}x{})",
                display_settings.render_resolution.Get(),
                1280 * GetGraphics().GetSettings().resolution_scale_x.Get(),
                720 * GetGraphics().GetSettings().resolution_scale_y.Get());
    if (const auto fxaa = REX_SETTINGS().Find("gpu.xenos.swap_post_effect"))
      REXSYS_INFO("Full Auto FXAA setting: {}", (*fxaa)->GetText());
    for (const auto& [key, value] : full_auto::kRacerDefaults)
      REX_TRY_VOID(use_title_default(key, value));
    // Presentation policy only. Do not alter guest clocks, vblank or physics.
    // Not Lock(): the player can switch between 30 and 60 while the game runs.
    const auto pace = [this](const std::string& choice) {
      auto& limit = GetGraphics().GetSettings().frame_limit;
      if (auto set = limit.SetText(rex::SettingLayer::kRuntime, choice == "30" ? "30" : "60"); !set)
        REXSYS_WARN("{}", set.error().GetDescription());
      REXSYS_INFO("Full Auto host presentation cap: {} FPS", limit.Get());
    };
    pace(display_settings.frame_rate.Get());
    follow_frame_rate_ = display_settings.frame_rate.OnChange(pace);
    full_auto::version_gate::CheckAtBoot();
    if (display_settings.vr_enabled.Get())
      full_auto::vr::Launch(display_settings.vr_input_mode.Get(), display_settings.vr_gaze_dwell_ms.Get());
    return full_auto::RegisterGuide(GetUI(), GetInput(), GetGraphics());
  }

  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& runtime) override {
    REX_TRY_VOID(TitleApp::OnTitleLaunch(runtime));
    full_auto::recent_players::Store().ResetSessions();
    full_auto::home_glyph::Activate(runtime.GetTitleID(),full_auto::GuestHomeGlyphTitleEpoch());
    title_adapters_active_=true;
    WithdrawLocalStockRecord();
    if(const auto root=full_auto::progression_qa::ResolveSdkProfileRoot())
      local_stock_record_=full_auto::progression_qa::AppStockRecordLink().Start(runtime.GetTitleID(),&runtime,*root);
    if(local_stock_record_) {
      const bool route=full_auto::driving::AttachStockWheelShift(GetInput(),&runtime,
                                                              local_stock_record_->scope.epoch);
      REXSYS_INFO("Full Auto wheel input route: {}",route?"scoped observer attached":"stock SDK fallback");
    }
    full_auto::soundtrack::Attach(*this,runtime);
    full_auto::ResetFullAutoFrontEnd();
    full_auto::ResumeGuideAchievementWatch();
#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
    full_auto::StartLauncherAchievementReporting(runtime);
#endif
    return rex::Ok();
  }

  void OnTitleExit(rex::kernel::TitleExitReason reason) override {
    const bool menu_relaunch = full_auto::TakeFullAutoMenuRelaunch();
    if (menu_relaunch && reason == rex::kernel::TitleExitReason::kNormalExit &&
        !rex::app::IsShutdownRequested() && GetUI().HasWindow()) {
      GetUI().PostTask([this] {
        full_auto::CloseGuideForTitleRestart(GetUI());
        // The soundtrack bridge must retire its pre-restart reader before
        // arming the original bounded restart proof.
        full_auto::soundtrack::Detach();
        const auto request=full_auto::soundtrack::BeginOwnedSdkRestart(*this,GetTitleRuntime());
        RestartTitle(); // The pinned SDK unloads the old title before OnTitleLaunch.
        full_auto::soundtrack::EndOwnedSdkRestart(request);
      });
      return;
    }
    TitleApp::OnTitleExit(reason);
  }

  void OnTitleUnload(rex::kernel::TitleRuntime& runtime) override {
    full_auto::recent_players::Store().ResetSessions();
    full_auto::home_pretyped::WithdrawInput();
    full_auto::home_glyph::Withdraw();
    // 0.15 calls this after guest threads stop, while title memory and XAM
    // are still valid. It also covers failed launch, app stop and reload.
    if(std::exchange(title_adapters_active_,false)) {
      WithdrawLocalStockRecord();
      full_auto::soundtrack::Detach();
      full_auto::StopCrashLightbar();
      full_auto::ResetNativeMouse();
      full_auto::SuspendGuideAchievementWatch();
#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
      full_auto::StopLauncherAchievementReporting();
#endif
    }
    TitleApp::OnTitleUnload(runtime);
  }

  void OnStop() override {
    // A game thread can fail to end when the game is closed mid-race, leaving a frozen window
    // until Windows kills it. Saves are written by then, so end the process if closing stalls.
    std::thread([] {
      std::this_thread::sleep_for(std::chrono::seconds(8));
      REXSYS_WARN("Closing stalled; ending the process");
      TerminateProcess(GetCurrentProcess(), 0);
    }).detach();
    // The base unloads the title and invokes OnTitleUnload before release.
    TitleApp::OnStop();
    full_auto::RemoveNativeMouse();
  }
 private:
  rex::ScopeGuard follow_resolution_;
  rex::ScopeGuard follow_frame_rate_;
  bool title_adapters_active_{};
  void WithdrawLocalStockRecord() {
    auto old=std::exchange(local_stock_record_,{});
    if(old) {
      full_auto::driving::DetachStockWheelShift(old->scope.instance,old->scope.epoch);
      (void)full_auto::progression_qa::AppStockRecordLink().Stop(old);
      full_auto::stock_record::WithdrawLocalStockNativeEvidence(old->scope.epoch);
    }
  }
  full_auto::progression_qa::StockRecordAppLink::Session local_stock_record_{};
};

namespace {
int full_auto_exit_code = 0;

// Runs after the app has shut down and saved everything. The Discord library's
// own unload waits for a thread Windows has already ended, which left the game
// running with no window, so end the process before libraries are unloaded.
void EndBeforeDiscordUnload() {
  if (GetModuleHandleW(L"full_auto_discord_activity_bridge_v2.dll") ||
      GetModuleHandleW(L"discord_partner_sdk.dll")) {
    std::fflush(nullptr);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(full_auto_exit_code));
  }
}

int FullAutoEntry(const rex::CLIArgList& args) {
  FullAutoApp app;
  if (app.Init(args) && app.LaunchTitle()) app.Run();
  return app.Shutdown();
}

template <class Args>
int RunFullAuto(Args&& args) {
  std::atexit(EndBeforeDiscordUnload);
  full_auto_exit_code = rex::app::detail::RunGuarded(
      [&] { return rex::app::detail::RunEntry(FullAutoEntry, args()); });
  return full_auto_exit_code;
}
}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  return RunFullAuto([] { return rex::app::detail::GetWindowsCommandLine(); });
}
int main(int argc, char** argv) {
  return RunFullAuto([&] { return rex::CLIArgList::Parse(argc, argv); });
}

