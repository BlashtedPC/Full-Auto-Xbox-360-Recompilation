#pragma once
#include "NativeSaveRoute.h"
#include <array>
#include <charconv>
#include <string_view>
#include <system_error>
namespace full_auto::progression_qa {
struct ParsedStockStatistics {
  std::uint64_t id{};
  std::uint32_t races{},wins{};
  friend bool operator==(const ParsedStockStatistics&,const ParsedStockStatistics&)=default;
};
struct StockStatisticsRows {
  std::array<ParsedStockStatistics,8> records{};
  std::size_t count{};
};
inline std::string_view Trim(std::string_view v) {
  while(!v.empty()&&(v.front()==' '||v.front()=='\t'||v.front()=='\r'))v.remove_prefix(1);
  while(!v.empty()&&(v.back()==' '||v.back()=='\t'||v.back()=='\r'))v.remove_suffix(1);
  return v;
}
template <typename U>
inline std::optional<U> StockNumber(std::string_view v,int base) {
  if(v.empty())return {};
  U n{};
  auto [last,ec]=std::from_chars(v.data(),v.data()+v.size(),n,base);
  return ec==std::errc{}&&last==v.data()+v.size()?std::optional<U>(n):std::nullopt;
}
// This is not a replacement stock parser. It recognizes only the three
// fields with explicit names in the stock save, useful after native selection.
inline std::optional<StockStatisticsRows> ProbeStockStatistics(std::string_view input) {
  if(input.empty()||input.size()>1024*1024)return {};
  const auto zero=input.find('\0');
  if(zero!=std::string_view::npos){
    if(input.substr(zero).find_first_not_of('\0')!=std::string_view::npos)return {};
    input=input.substr(0,zero);
  }
  StockStatisticsRows out;
  ParsedStockStatistics row{};
  unsigned nesting=0, found=0;
  bool awaiting_open=false;
  while(!input.empty()){
    const auto eol=input.find('\n');
    auto line=Trim(input.substr(0,eol));
    input=eol==std::string_view::npos?std::string_view{}:input.substr(eol+1);
    if(line.empty()||line.starts_with("//"))continue;
    if(!nesting){
      if(awaiting_open){
        if(line!="{")return {};
        nesting=1;awaiting_open=false;
        continue;
      }
      if(line!="Player"||out.count>=out.records.size())return {};
      awaiting_open=true;row={};found=0;
      continue;
    }
    if(line=="{"){
      if(++nesting>12)return {};
      continue;
    }
    if(line=="}"){
      if(--nesting==0){
        if(found!=7||!row.id||row.wins>row.races)return {};
        out.records[out.count++]=row;
      }
      continue;
    }
    if(nesting!=1)continue;
    const auto eq=line.find('=');
    if(eq==std::string_view::npos)continue;
    const auto key=Trim(line.substr(0,eq));
    const unsigned bit=key=="Uniqueidentifier"?1:key=="TotalRaces"?2:key=="TotalWins"?4:0;
    if(!bit)continue;
    if(found&bit)return {};
    auto value=Trim(line.substr(eq+1));
    if(value.empty()||value.back()!=';')return {};
    value=Trim(value.substr(0,value.size()-1));
    if(bit==1){
      if(value.size()!=18||value.front()!='"'||value.back()!='"')return {};
      const auto parsed=StockNumber<std::uint64_t>(value.substr(1,16),16);
      if(!parsed)return {};
      row.id=*parsed;
    }else{
      const auto parsed=StockNumber<std::uint32_t>(value,10);
      if(!parsed)return {};
      (bit==2?row.races:row.wins)=*parsed;
    }
    found|=bit;
  }
  if(nesting||awaiting_open||!out.count)return {};
  return out;
}
// Never take the first Player block or assume a name or footer selected it.
// The caller still owes the native ownership/read/selection proof.
// Native ownership + selection outranks the legacy text identifier; two
// default Player blocks can share that placeholder. This path cannot use
// the first row or a software-created timestamp as a substitute for a lease.
inline std::optional<ParsedStockStatistics> TakeBoundStockStatistics(
    std::string_view owned_bytes,NativeSaveRoute::SelectedLease&& exact,
    NativeSaveRoute::Scope scope,NativeSaveRoute::File file,std::uint64_t token,
    std::uint32_t buffer,NativeSaveRoute::Record active,
    std::optional<std::size_t> native_normalized_prefix={}) {
  if(owned_bytes.size()>1u*1024*1024)return {};
  const auto slot=exact.Consume(scope,file,token,buffer,
      static_cast<std::uint32_t>(owned_bytes.size()),active);
  if(!slot)return {};
  // The stock CR-normalization pass may shorten the meaningful text
  // while preserving obsolete bytes after its first NUL. Do not interpret
  // those bytes. Only an independently observed accepted native terminator
  // allows this mode; new raw files still require benign zero padding.
  if(native_normalized_prefix){
    const auto n=*native_normalized_prefix;
    if(!n||n>=owned_bytes.size()||owned_bytes.find('\0')!=n)return {};
    owned_bytes=owned_bytes.substr(0,n);
  }
  const auto decoded=ProbeStockStatistics(owned_bytes);
  if(!decoded||*slot>=decoded->count)return {};
  return decoded->records[*slot];
}
inline std::optional<ParsedStockStatistics> CheckedStockRow(
     const StockStatisticsRows& rows,const NativeSaveRoute::Record& active,
     const NativeSaveRoute::Evidence& evidence,std::uint64_t selected_id) {
  if(!active.address||!active.collection_epoch||active.collection_epoch!=evidence.collection_epoch||
     !evidence.mount_generation||!evidence.object_epoch||!selected_id||
     rows.count>rows.records.size()||active.index>=rows.count||
     rows.records[active.index].id!=selected_id)return {};
  unsigned times=0;
  for(std::size_t i=0;i<rows.count;++i)times+=rows.records[i].id==selected_id;
  return times==1?std::optional(rows.records[active.index]):std::nullopt;
}
}
