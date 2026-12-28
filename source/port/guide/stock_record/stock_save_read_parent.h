#pragma once
#include "stock_save_io_probe.h"
namespace full_auto::progression_qa {
inline constexpr std::uint32_t kStockReadOuter=0x8212BF00;
struct StockReadParent {std::uint32_t site{},handle{},buffer{},count{},overlapped{};};
struct NativeReadEntry {std::uint32_t site{},handle{},buffer{},count{},status_block{};};
using ReaderKey=std::uint64_t;
// Per guest execution lane; an ambient NtReadFile/foreign wrapper cannot
// supply ownership. End clears the token even when no inner call occurred.
class ReadParentFence {
 public:
  bool Begin(StockReadParent p,ReaderKey lane) {
    if(parent_||!lane||p.site!=kStockReadOuter||!p.handle||!p.buffer||!p.count||!p.overlapped)
      return false;
    parent_=p;lane_=lane;seen_=false;return true;
  }
  bool Claim(NativeReadEntry in,ReaderKey lane) {
    if(!parent_||lane!=lane_||seen_||in.site!=kStockReadCaller||
       in.handle!=parent_->handle||in.buffer!=parent_->buffer||
       in.count!=parent_->count||in.status_block!=parent_->overlapped)return false;
    seen_=true;return true;
  }
  void End(ReaderKey lane) {if(parent_&&lane_==lane){parent_.reset();seen_=false;lane_=0;}}
 private:
  std::optional<StockReadParent> parent_;
  ReaderKey lane_{};
  bool seen_{};
};
}
