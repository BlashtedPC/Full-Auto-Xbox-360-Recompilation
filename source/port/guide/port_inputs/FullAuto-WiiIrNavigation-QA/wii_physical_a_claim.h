#pragma once
#include <cstdint>

namespace full_auto::wii {
// Bound to the exact app-selected remote. A held press handed back on a
// modal/focus/layout change must not activate a stock item on the new page.
class WiiPhysicalAClaim {
 public:
  bool ClaimedFor(std::uint32_t selected,std::uint64_t generation)const {
    return latch_&&selected==selected_&&generation==generation_;
  }
  bool Pass(std::uint32_t selected,std::uint64_t generation,bool physical_a,bool ir_claim) {
    if(!selected||!generation||selected!=selected_||generation!=generation_) {
      selected_=selected;generation_=generation;latch_=false;down_=false;
    }
    if(!selected_||!generation_)return physical_a;
    if(!physical_a){latch_=false;down_=false;return false;}
    if(!down_)latch_=ir_claim;
    down_=true;
    return !latch_;
  }
 private:
  std::uint32_t selected_{};
  std::uint64_t generation_{};
  bool latch_{},down_{};
};
}