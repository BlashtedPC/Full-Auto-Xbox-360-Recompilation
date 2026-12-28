#pragma once
#include "paddle_button_filter.h"
#include "stock_manual_edge_reconnect.h"
namespace full_auto::driving {
// Drives only the stock edge consumer. Does not write native gear values or
// add another host input owner. The binding epoch belongs to that owner.
class ScopedPaddleToStock {
 public:
  StockManualInputs Tick(const StockShiftCall& stock,PaddleBinding binding,
                          const PaddleSnapshot* input,std::uint64_t now,bool manual_opt_in) {
    const bool valid=manual_opt_in&&StockManualEdgeAdapter::Eligible(stock.local)&&
       binding.Valid()&&binding.control_epoch==stock.local.selected_input_epoch;
    if(!valid) {
      buttons_.Withdraw();neutral_=false;
      return edge_.Begin(stock,{},now,false);
    }
    if(binding!=binding_){
      neutral_=false;
      binding_=binding;
    }
    if(!buttons_.Tick(now,true))neutral_=false;
    if(!input) {
      // The checked simulation poll has no current report. Keep original
      // manual preference for this scoped car, but drop any pending button.
      buttons_.Withdraw();neutral_=false;
      return edge_.Begin(stock,{},now,true);
    }
    auto frame=buttons_.Sample(binding,*input,now,true);
    if(!frame)return edge_.Begin(stock,{},now,true);
    if(!frame->up&&!frame->down){
      neutral_=true;
      return edge_.Begin(stock,{},now,true);
    }
    if(!neutral_||input->captured_ms==0)return edge_.Begin(stock,{},now,true);
    neutral_=false;
    const auto request=NativeShiftArm{stock.local,input->sequence,input->captured_ms,
       frame->up?NativeShiftEdge::up:NativeShiftEdge::down,stock.gear};
    return edge_.Begin(stock,request,now,true);
  }
  bool ReadNativeManual(const NativeShiftContext& same_call)const{return edge_.UseStockManualBranch(same_call);}
  void End(const NativeShiftContext& same_call){edge_.End(same_call);}
  void Withdraw(){buttons_.Withdraw();edge_.Reset();neutral_=false;}
 private:
  PaddleBinding binding_{};
  PaddleButtons buttons_;
  StockManualEdgeAdapter edge_;
  bool neutral_{};
};
}
