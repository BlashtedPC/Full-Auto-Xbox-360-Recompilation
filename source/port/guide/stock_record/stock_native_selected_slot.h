#pragma once
#include "stock_profile_statistics.h"
#include <cstdint>
#include <limits>
#include <optional>
namespace full_auto::progression_qa {
// TU1 data locations observed by the stock result continuation. This reader
// correlates native selected-index *shape*. Equal counters alone do not prove
// account or source file ownership.
inline constexpr std::uint32_t kActiveNativeProfile=0x8274F5C0;
inline constexpr std::uint32_t kNativeProfileRecords=0x827053AC;
inline constexpr unsigned kNativeRecordStride=192;
struct NativeStatsView {
  std::uint32_t selected{},count{},completed{},won{};
  bool matches_observed_record{},counters_distinguish_one_record{};
};
using BoundedGuestRead=const std::uint8_t*(*)(std::uint32_t,unsigned);
enum class NativeStatsCheck : unsigned {
  Match=0, WrongContext, MissingIndex, MissingCollection, OutsideObservedRows,
  SizeMismatch, UnmappedRecord, InvalidCounters
};
inline std::optional<NativeStatsView> TryNativeStatsView(
    unsigned title,BoundedGuestRead read,const StockStatisticsRows& parsed,
    NativeStatsCheck* status=nullptr){
  const auto no=[&](NativeStatsCheck why)->std::optional<NativeStatsView>{
    if(status)*status=why;
    return {};
  };
  if(title!=NativeSaveRoute::kTitle||!read||!parsed.count||parsed.count>parsed.records.size())
    return no(NativeStatsCheck::WrongContext);
  auto word=[&](std::uint64_t a)->std::optional<std::uint32_t> {
    if(!a||a>std::numeric_limits<std::uint32_t>::max()-3)return {};
    const auto* p=read(static_cast<std::uint32_t>(a),4);
    if(!p)return {};
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|
           (std::uint32_t(p[2])<<8)|std::uint32_t(p[3]);
  };
  const auto index=word(kActiveNativeProfile), array=word(kNativeProfileRecords);
  if(!index)return no(NativeStatsCheck::MissingIndex);
  if(!array||!*array)return no(NativeStatsCheck::MissingCollection);
  if(*index>=parsed.count)return no(NativeStatsCheck::OutsideObservedRows);
  const auto size=word(std::uint64_t(*array)+4);
  if(!size||*size!=parsed.count*kNativeRecordStride)return no(NativeStatsCheck::SizeMismatch);
  const auto offset=std::uint64_t(*array)+8+std::uint64_t(*index)*kNativeRecordStride;
  if(offset>std::numeric_limits<std::uint32_t>::max()-(kNativeRecordStride-1)||
     !read(static_cast<std::uint32_t>(offset),kNativeRecordStride))return no(NativeStatsCheck::UnmappedRecord);
  const auto completed=word(offset+132),won=word(offset+136);
  if(!completed||!won||*won>*completed)return no(NativeStatsCheck::InvalidCounters);
  const auto selected=parsed.records[*index];
  unsigned matches=0;
  for(unsigned i=0;i<parsed.count;++i)
    matches+=parsed.records[i].races==*completed&&parsed.records[i].wins==*won;
  if(status)*status=NativeStatsCheck::Match;
  return NativeStatsView{*index,static_cast<std::uint32_t>(parsed.count),*completed,*won,
     selected.races==*completed&&selected.wins==*won,matches==1};
}
}
