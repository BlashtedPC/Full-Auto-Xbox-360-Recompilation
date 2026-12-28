#pragma once
#include <cstdint>
struct PPCContext;
namespace rex::hid { class IInputSystem; }
namespace full_auto::driving {
bool StockWheelShiftAvailable() noexcept;
bool AttachStockWheelShift(rex::hid::IInputSystem&,const void* runtime,std::uint64_t title)noexcept;
void DetachStockWheelShift(const void* runtime,std::uint64_t title)noexcept;
void PumpStockWheelShift(const void* runtime,std::uint64_t title,bool focus,bool guide_or_modal,bool manual)noexcept;
void ObserveStockWheelRace(std::uint64_t title,std::uint64_t owner,std::uint64_t authority,
                           std::uint64_t attempt,std::uint32_t round,std::uint32_t primary)noexcept;
}
void FullAutoWheelHudObserve(PPCContext& ctx) noexcept;
void FullAutoWheelBeginNativeDrive(PPCContext& ctx) noexcept;
bool FullAutoWheelUseNativeManual(const PPCContext& ctx,bool automatic) noexcept;
bool FullAutoWheelUseNativeEdge(const PPCContext& ctx,bool up) noexcept;
