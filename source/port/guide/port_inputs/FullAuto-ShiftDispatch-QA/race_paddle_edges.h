#pragma once
#include "scoped_paddle_to_stock.h"
#include <atomic>
#include <optional>

namespace full_auto::driving {
// Several original drive calls can arrive on different guest workers. Share
// the held/rearm state, but leave each call's final stock-read override local.
// Nothing waits or allocates in this route; contention leaves stock controls.
template<bool IndependentConnection=false>
class BasicRacePaddleEdges {
 public:
  std::optional<StockManualInputs> Read(const StockShiftCall& stock,
      PaddleBinding binding,const PaddleSnapshot& snapshot,std::uint64_t now) noexcept {
    if(!StockManualEdgeAdapter::Eligible(stock.local))return {};
    const Exclusive keep(lock_);
    if(!keep.owned)return {};
    if(scope_!=stock.local.round||runtime_!=stock.local.runtime) {
      // Reject an older in-flight stock callback rather than resetting a
      // newer race's neutral/rearm state. Both serials are monotone.
      if(stock.local.runtime<runtime_ ||
         (stock.local.runtime==runtime_&&stock.local.round<scope_))return {};
      scope_=stock.local.round;runtime_=stock.local.runtime;
      held_.Withdraw();
      if constexpr(IndependentConnection){held_={};generation_={};}
    }
    if constexpr(IndependentConnection) {
      // Driver packet sequences restart at accessory rebind even when the
      // selected wheel lease does not. Reset the entire edge state only for a
      // newer accepted binding, never for an in-flight older callback.
      if (!binding.Valid()) return {};
      if (binding!=generation_) {
        if(generation_.Valid() &&
          (binding.control_epoch<generation_.control_epoch ||
           (binding.control_epoch==generation_.control_epoch&&binding.connection<=generation_.connection)))
          return {};
        held_={};
        generation_=binding;
      }
    }
    if(withdraw_before_use_.exchange(false))held_.Withdraw();
    auto action=held_.Tick(stock,binding,&snapshot,now,true);
    held_.End(stock.local);
    return action;
  }
  // Only use after validating the actual selected vehicle, or a globally
  // invalidated race. An ordinary AI callback cannot withdraw player input.
  void Withdraw() noexcept {
    const Exclusive keep(lock_);
    if(keep.owned)held_.Withdraw();
    else withdraw_before_use_.store(true);
  }
 private:
  struct Exclusive {
    explicit Exclusive(std::atomic_flag& l) noexcept:lock(l),owned(!l.test_and_set()){}
    ~Exclusive(){if(owned)lock.clear();}
    std::atomic_flag& lock;
    const bool owned;
  };
  std::atomic_flag lock_{};
  std::atomic<bool> withdraw_before_use_{};
  std::uint64_t scope_{},runtime_{};
  ScopedPaddleToStock held_;
  PaddleBinding generation_{};
};
using RacePaddleEdges=BasicRacePaddleEdges<>;
}
