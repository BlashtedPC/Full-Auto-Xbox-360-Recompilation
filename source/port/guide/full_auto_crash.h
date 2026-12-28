#pragma once
#include <cstdint>
namespace rex::hid { class IInputSystem; }
namespace full_auto {
void PumpCrashLightbar(rex::hid::IInputSystem&, bool foreground);
void ResetCrashLightbar();
void StopCrashLightbar();
}

