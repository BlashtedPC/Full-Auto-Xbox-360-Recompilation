#pragma once
#include <cstdint>
namespace rex::app { class App; }
namespace rex::kernel { class TitleRuntime; }
namespace full_auto::soundtrack {
// Host application hooks for the currently mounted Windows installation.
void Attach(const rex::app::App& app,rex::kernel::TitleRuntime& title);
void Detach();
void Pump();
std::uint64_t BeginOwnedSdkRestart(const rex::app::App& app,rex::kernel::TitleRuntime& title);
void EndOwnedSdkRestart(std::uint64_t request);
// Guarded guest call-site adapters. No alternate title, fake bank, test path,
// injected input, or archive discovery is accepted at these boundaries.
void EnginePublishing();
void SettingsBegin(std::uint32_t engine,std::uint32_t argument);
void SettingsEnd(std::int32_t status);
void EngineClosing();
std::uint64_t StockEnter(std::uint32_t caller,std::uint32_t engine,std::uint32_t category);
bool StockLocked(std::uint64_t epoch,std::uint32_t engine,std::uint32_t lock);
double Relative(std::uint64_t epoch,std::uint32_t caller,bool held,std::uint32_t category,
                std::uint32_t table,double original);
void Readback(std::uint64_t epoch,std::uint32_t caller,bool held,std::uint32_t category,
              std::uint32_t table,std::uint32_t actual_bits,double used,double base);
void StockReturn(std::uint64_t epoch,std::uint32_t caller,std::uint32_t category,bool held,
                 std::uint32_t status);
}

