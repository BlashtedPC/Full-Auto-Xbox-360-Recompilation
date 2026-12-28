#pragma once
#include <cstdint>
namespace full_auto::driving {
enum class WiiSetupAction { Refresh, Begin, Capture, Use, Cancel };
struct WiiSetupStatus { bool available{},selected{},ok{},persisted{}; unsigned step{}; };
bool StockWiiDeviceCanCalibrate(std::uint32_t instance) noexcept;
WiiSetupStatus StockWiiSetup(WiiSetupAction action,std::uint32_t instance,bool focused) noexcept;
void PumpStockWheelAndWii(const void* runtime,std::uint64_t title,bool focus,
                          bool guide_or_modal,bool manual,bool tilt) noexcept;
}
