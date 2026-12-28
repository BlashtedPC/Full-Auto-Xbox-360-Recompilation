#pragma once
#include <array>
#include <cstdint>
#include <optional>
namespace full_auto::menu {
// Exact native proof is supplied by the owned stock Pause poll. For the first
// supported distant click, no action except Settings can ever be confirmed.
enum class PauseFocusRow : uint8_t { resume, restart, settings, quit };
enum class PauseStockStep : uint8_t { down, accept };
struct PauseFocusOwner {
 uint32_t receiver{},root{},settings{},leaf{},thread{};
 uint64_t generation{},viewport{};
 auto operator==(const PauseFocusOwner&) const -> bool = default;
 bool valid() const {return receiver&&root&&settings&&leaf&&thread&&generation&&viewport;}
};
class PauseSettingsClickRoute {
 public:
  bool Start(PauseFocusOwner o,PauseFocusRow row,uint64_t now) {
    Cancel();
    if(!o.valid()||!now||
       (row!=PauseFocusRow::resume&&row!=PauseFocusRow::restart&&row!=PauseFocusRow::settings))return false;
    owner_=o;from_=row;epoch_=now;return true;
  }
  std::optional<PauseStockStep> Poll(PauseFocusOwner live,PauseFocusRow stock,uint64_t now,
          bool real_input,bool stable_visible,bool blocked) {
    if(!owner_||live!=*owner_||real_input||!stable_visible||blocked||
       now<epoch_||now-epoch_>180){Cancel();return {};}
    if(waiting_) {
      if(stock==from_) return {};
      if(stock!=*waiting_){Cancel();return {};}
      from_=stock;waiting_.reset();
    }
    if(stock!=from_){Cancel();return {};}
    switch(from_){
      case PauseFocusRow::resume:waiting_=PauseFocusRow::restart;return PauseStockStep::down;
      case PauseFocusRow::restart:waiting_=PauseFocusRow::settings;return PauseStockStep::down;
      case PauseFocusRow::settings:Cancel();return PauseStockStep::accept;
      case PauseFocusRow::quit:Cancel();return {};
    }
    Cancel();return {};
  }
  void Cancel(){owner_.reset();waiting_.reset();epoch_=0;}
 private:
  std::optional<PauseFocusOwner> owner_;
  std::optional<PauseFocusRow> waiting_;
  PauseFocusRow from_{};
  uint64_t epoch_{};
};
}

