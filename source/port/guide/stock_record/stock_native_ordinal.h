#pragma once
#include "stock_native_selected_slot.h"
namespace full_auto::progression_qa {
// A local stock SAVE SLOT, not a service or human profile ID.
// Preserve real ordinal and collection order; no generated identity or
// counter-uniqueness proxy for the stock primary-selection proof.
struct StockSlotLineage {
  std::array<ParsedStockStatistics,8> rows{};
  std::size_t count{};
  std::uint32_t selected{};
  friend bool operator==(const StockSlotLineage&,const StockSlotLineage&)=default;
  bool Valid(std::uint64_t legacy,std::uint32_t ordinal)const {
    if(!count||count>rows.size()||selected!=ordinal||selected>=count||
       !legacy||rows[selected].id!=legacy||rows[selected].races||rows[selected].wins)return false;
    for(std::size_t i=0;i<count;++i)
      if(!rows[i].id||rows[i].wins>rows[i].races)return false;
    return true;
  }
};
inline std::optional<StockSlotLineage> MakeStockSlotLineage(const StockStatisticsRows& parsed,
                                                           std::uint32_t selected) {
  if(!parsed.count||parsed.count>parsed.records.size()||selected>=parsed.count)return {};
  StockSlotLineage out{parsed.records,parsed.count,selected};
  out.rows[selected].races=0;out.rows[selected].wins=0;
  return out.Valid(parsed.records[selected].id,selected)?std::optional{out}:std::nullopt;
}
// Require exact selected native ordinal, table address, full row count and
// all corresponding parsed counters. Equal duplicate legacy IDs and equal
// counters are legal only when original pre/post stock selection and native
// read/parser ownership are independently proved by the caller.
// Genuine Home can precede stock race profile selection. Confirm the
// unselected sentinel and every ordered native row; this is not an ordinal.
inline bool ExactUnselectedNativeStockRows(BoundedGuestRead read,
    const StockStatisticsRows& rows,std::uint32_t table) {
  if(!read||!table||!rows.count||rows.count>rows.records.size()||
     std::uint64_t(table)+8+rows.count*kNativeRecordStride>std::uint64_t{UINT32_MAX}+1)return false;
  auto word=[&](std::uint64_t a)->std::optional<std::uint32_t>{
    if(!a||a>UINT32_MAX-3)return {};
    const auto* p=read(static_cast<std::uint32_t>(a),4);if(!p)return {};
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
  };
  auto same=[&]{return word(kNativeProfileRecords)==table&&
    word(kActiveNativeProfile)==UINT32_MAX&&word(std::uint64_t(table)+4)==rows.count*kNativeRecordStride;};
  if(!same())return false;
  for(std::size_t i=0;i<rows.count;++i){
    const auto at=std::uint64_t(table)+8+i*kNativeRecordStride;
    if(!rows.records[i].id||rows.records[i].wins>rows.records[i].races||
      !read(static_cast<std::uint32_t>(at),kNativeRecordStride)||
      word(at+132)!=rows.records[i].races||word(at+136)!=rows.records[i].wins)return false;
  }
  return same();
}
inline std::optional<NativeStatsView> ExactNativeStockOrdinal(
    BoundedGuestRead read,const StockStatisticsRows& rows,
    std::uint32_t selected,std::uint32_t table) {
  if(!read||!table||!rows.count||rows.count>rows.records.size()||selected>=rows.count||
     std::uint64_t(table)+8+rows.count*kNativeRecordStride>std::uint64_t{UINT32_MAX}+1)return {};
  auto word=[&](std::uint64_t a)->std::optional<std::uint32_t>{
    if(!a||a>UINT32_MAX-3)return {};
    const auto* p=read(static_cast<std::uint32_t>(a),4);if(!p)return {};
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
  };
  if(word(kNativeProfileRecords)!=table||word(kActiveNativeProfile)!=selected||
     word(std::uint64_t(table)+4)!=rows.count*kNativeRecordStride)return {};
  const auto active=TryNativeStatsView(NativeSaveRoute::kTitle,read,rows);
  if(!active||active->selected!=selected||!active->matches_observed_record)return {};
  for(std::size_t i=0;i<rows.count;++i){
    const auto at=std::uint64_t(table)+8+i*kNativeRecordStride;
    if(!read(static_cast<std::uint32_t>(at),kNativeRecordStride)||
       word(at+132)!=rows.records[i].races||word(at+136)!=rows.records[i].wins)return {};
  }
  if(word(kNativeProfileRecords)!=table||word(kActiveNativeProfile)!=selected||
     word(std::uint64_t(table)+4)!=rows.count*kNativeRecordStride)return {};
  return active;
}
}