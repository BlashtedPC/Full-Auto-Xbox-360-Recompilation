#include "full_auto_home_glyph_origin.h"
#include "full_auto_home_pretyped.h"
#include <rex/app/title_app.h>
#include <rex/gpu/graphics_system.h>
#include <rex/logging/log_category.h>
#include <rex/settings_registry.h>
#include <rex/ui/ui_system.h>

#include "generated/default/full_auto_init.h"
#include "guide.h"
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

#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
#include <rex/xam/achievement_manager.h>
#include <rl_achievements.h>
#endif

class FullAutoApp : public rex::app::TitleApp {
 public:
  FullAutoApp() : TitleApp("full_auto", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    REX_TRY_VOID(TitleApp::OnConfigure(settings));
    // Queue the title default before renderer settings are bound/frozen; user
    // cfg/env/CLI layers still take precedence when the driver registers it.
    return settings.SetText(rex::SettingLayer::kTitle, "gpu.xenos.swap_post_effect", "fxaa");
  }

  rex::Result<void> OnInit() override {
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
    if (const auto fxaa = REX_SETTINGS().Find("gpu.xenos.swap_post_effect"))
      REXSYS_INFO("Full Auto FXAA setting: {}", (*fxaa)->GetText());
    for (const auto& [key, value] : full_auto::kRacerDefaults)
      REX_TRY_VOID(use_title_default(key, value));
    // Beta presentation policy only. Do not alter guest clocks, vblank or physics.
    auto& frame_limit = GetGraphics().GetSettings().frame_limit;
    REX_TRY_VOID(frame_limit.Lock(30.0));
    REXSYS_INFO("Full Auto host presentation cap: {} FPS", frame_limit.Get());
    full_auto::version_gate::CheckAtBoot();
    return full_auto::RegisterGuide(GetUI(), GetInput(), GetGraphics());
  }

  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& runtime) override {
    REX_TRY_VOID(TitleApp::OnTitleLaunch(runtime));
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
    // The base unloads the title and invokes OnTitleUnload before release.
    TitleApp::OnStop();
    full_auto::RemoveNativeMouse();
  }
 private:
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

REX_TITLE_APP(FullAutoApp)

