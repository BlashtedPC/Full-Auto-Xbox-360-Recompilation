#pragma once

#include <rex/result.h>

namespace rex::ui {
class IUISystem;
}

namespace rex::kernel {
class TitleRuntime;
}

namespace rex::hid {
class IInputSystem;
}

namespace rex::gpu {
class IGraphicsSystem;
}

namespace full_auto {
void CloseGuideForTitleRestart(rex::ui::IUISystem& ui);
void SuspendGuideAchievementWatch();
void ResumeGuideAchievementWatch();
rex::Result<void> RegisterGuide(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input,
                                rex::gpu::IGraphicsSystem& graphics);
#ifdef FULL_AUTO_RECOMP_ACHIEVEMENTS
void StartLauncherAchievementReporting(rex::kernel::TitleRuntime& runtime);
void StopLauncherAchievementReporting();
#endif
}
