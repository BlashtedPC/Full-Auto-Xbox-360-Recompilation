#pragma once
#include "owned_stock_record_view.h"
#include <atomic>
namespace full_auto::progression_qa {
// The host's owned stats service supplies this lookup only after checking the
// current app-selected stock identity. The Guide gets local display values,
// never a save handle or an ability to publish account progression.
using StockRecordReader=std::optional<StockRecordView>(*)();
inline std::atomic<StockRecordReader> stock_record_source{nullptr};
inline std::optional<StockRecordView> ReadLocalRaceCard(){
  const auto read=stock_record_source.load(std::memory_order_acquire);
  if(!read)return {};
  try {
    const auto value=read();
    if(value&&value->wins<=value->completed_races)return value;
  } catch(...) {}
  return {};
}
}
