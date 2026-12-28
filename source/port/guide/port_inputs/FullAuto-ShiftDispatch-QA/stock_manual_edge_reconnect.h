#pragma once
#include <cstdint>
#include <optional>
#include <utility>

namespace full_auto::driving {
enum class NativeShiftEdge : unsigned char { none, down, up };
struct NativeShiftContext {
  std::uint64_t runtime{}, round{}, roster{};
  std::uint32_t car{}, original_stack{};
  unsigned native_owner{};
  bool race_active{}, focused{}, local_only{}, single_local{}, matching_primary{};
  std::uint64_t selected_input_epoch{};
  // Produced by the same selected host input lease, distinct from the game roster.
  friend bool operator==(const NativeShiftContext&,const NativeShiftContext&)=default;
};
struct StockShiftCall {
  NativeShiftContext local;
  bool stock_manual{}, stock_down{}, stock_up{}, stock_down_previous{}, stock_up_previous{};
  unsigned shift_delay{};
  int gear{};
};
struct NativeShiftArm {
  NativeShiftContext local;
  std::uint64_t sequence{}, at{};
  NativeShiftEdge direction{};
  int expected_gear{};
};
struct StockManualInputs {
  bool override_stock{}, manual{}, down{}, up{}, down_previous{}, up_previous{};
};
class StockManualEdgeAdapter {
 public:
  static bool Eligible(const NativeShiftContext& c) {
    return c.runtime&&c.round&&c.roster&&c.car&&c.original_stack&&c.selected_input_epoch&&c.native_owner==0&&
      c.race_active&&c.focused&&c.local_only&&c.single_local&&c.matching_primary;
  }
  // Only the verified native owner and original stock instance may claim an
  // edge. No host action writes the current gear or its shift timing.
  StockManualInputs Begin(const StockShiftCall& s,std::optional<NativeShiftArm> arm,
                          std::uint64_t now,bool enabled) {
    active_.reset();
    const StockManualInputs original{false,s.stock_manual,s.stock_down,s.stock_up,
                                     s.stock_down_previous,s.stock_up_previous};
    if(!enabled||!Eligible(s.local)||!now||s.local.selected_input_epoch<epoch_)return original;
    const bool replacing=epoch_&&s.local.selected_input_epoch>epoch_;
    if(s.local.selected_input_epoch>epoch_) {
      epoch_=s.local.selected_input_epoch;
      used_=0;
    }
    active_=s.local;
    StockManualInputs out{true,true,s.stock_down,s.stock_up,
                          s.stock_down_previous,s.stock_up_previous};
    // Consume an exact new-generation edge arriving on rebind, but never
    // dispatch it. The selected controls must neutral/rearm upstream first.
    if(replacing){
      if(arm&&arm->local==s.local&&arm->at&&arm->at<=now&&now-arm->at<=70)
        used_=arm->sequence;
      return out;
    }
    if(!arm||arm->local!=s.local||!arm->sequence||arm->sequence<=used_||
       !arm->at||arm->at>now||now-arm->at>70||arm->expected_gear!=s.gear)return out;
    used_=arm->sequence;
    if(s.shift_delay||s.stock_down||s.stock_up||s.stock_down_previous||s.stock_up_previous||
       s.gear<0||s.gear>5)return out;
    if(arm->direction==NativeShiftEdge::down&&s.gear>0)out.down=true;
    if(arm->direction==NativeShiftEdge::up&&s.gear<5)out.up=true;
    return out;
  }
  bool UseStockManualBranch(const NativeShiftContext& exact) const {
    return active_&&*active_==exact&&Eligible(exact);
  }
  void End(const NativeShiftContext& exact) {
    if(active_&&*active_==exact)active_.reset();
  }
  void Reset(){active_.reset();}
 private:
  std::optional<NativeShiftContext> active_;
  std::uint64_t used_{},epoch_{};
};
}
