#pragma once
#include "race_paddle_edges.h"

namespace full_auto::driving {
struct SequentialShifterSample {
  std::uint64_t instance,connection,sequence,captured,pressed_mask;
  unsigned button_count;
  bool explicit_separate_reservation,driver_attested,physical_transport;
};
struct SequentialShifterSelection {
  PaddleBinding binding;
  std::uint64_t wheel_instance;
  bool enabled;
};
enum class ShifterSourcePolicy { PhysicalOnly, VirtualFixture };

// Keep the normal stock gear/limiter/edge consumer; the sequential device
// replaces wheel paddles only when the host explicitly reserves this device.
template<ShifterSourcePolicy policy=ShifterSourcePolicy::PhysicalOnly>
class SequentialShifterRoute {
 public:
  std::optional<StockManualInputs> Read(const StockShiftCall& call,
      const SequentialShifterSelection& selected,const SequentialShifterSample& sample,
      std::uint64_t now,bool sole_local_driving,bool guide_hidden,bool stock_paddle_idle) {
    if(!StockManualEdgeAdapter::Eligible(call.local))return {}; // NPC cannot disturb local routing.
    const auto binding=selected.binding;
    const bool exact=selected.enabled&&selected.wheel_instance&&
        selected.wheel_instance!=binding.device_instance&&binding.Valid()&&
        binding.control_epoch==call.local.selected_input_epoch&&sole_local_driving&&guide_hidden&&stock_paddle_idle;
    const bool live=sample.explicit_separate_reservation&&sample.driver_attested&&
        (sample.physical_transport||policy==ShifterSourcePolicy::VirtualFixture)&&
        sample.instance==binding.device_instance&&sample.connection==binding.connection&&
        sample.sequence&&sample.captured&&sample.captured<=now&&now-sample.captured<=PaddleButtons::kFreshMs&&
        sample.button_count&&sample.button_count<=64&&binding.up<sample.button_count&&binding.down<sample.button_count;
    if(!exact||!live){edges_.Withdraw();return {};}
    // Reject an incomplete transport report instead of moving a bit outside
    // the driver-owned button range. Do not disturb stock for other inputs.
    if(sample.button_count<64&&(sample.pressed_mask>>sample.button_count)){
      edges_.Withdraw();return {};
    }
    return edges_.Read(call,binding,
        {sample.instance,sample.connection,sample.sequence,sample.captured,sample.pressed_mask,true},now);
  }
  void Unassign() {edges_.Withdraw();}
 private:
  BasicRacePaddleEdges<true> edges_;
};
}
