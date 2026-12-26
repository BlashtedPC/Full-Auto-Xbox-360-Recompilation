#pragma once
#include "stock_native_selected_slot.h"
#include <string>
namespace full_auto::progression_qa {
// The pinned runtime adapters supply the actual owner, mounted generation,
// I/O receipt, original parser result, and separate stock competitive start.
class BoundStockCollection {
 public:
  using Route=NativeSaveRoute;
  struct Parsed {
    std::uint32_t caller{},destination{},table{},table_bytes{};
    std::uint64_t parser_epoch{};
    std::size_t normalized_bytes{};
    bool original_parser_accepted{};
  };
  struct Activated {
    Route::Scope scope;
    std::uint32_t table{},table_bytes{},slot{},completed{},wins{};
    std::uint64_t parser_epoch{},native_attempt{};
    bool actual_stock_primary_start{},current_owner_verified{};
  };
  struct ViewPacket {
    Route::SelectedLease lease;
    Route::Read read;
    Route::Record selected;
    std::string snapshot;
    std::size_t normalized_bytes{};
  };
  bool Capture(Route::Scope scope,Route::Mount mount,Route::Read read,
               Parsed parsed,std::string snapshot) {
    Clear();
    if(parsed.caller!=Route::kParsed||parsed.destination!=kNativeProfileRecords-4||
       !parsed.original_parser_accepted||!parsed.table||!parsed.parser_epoch||!read.complete||
       snapshot.size()!=read.transferred||snapshot.size()>1024*1024||
       !parsed.normalized_bytes||parsed.normalized_bytes>=snapshot.size()||
       snapshot[parsed.normalized_bytes]!='\0'||
       std::string_view(snapshot).substr(0,parsed.normalized_bytes).find('\0')!=std::string_view::npos)
      return false;
    auto rows=ProbeStockStatistics(std::string_view(snapshot).substr(0,parsed.normalized_bytes));
    if(!rows||!rows->count||parsed.table_bytes!=rows->count*kNativeRecordStride||
       std::uint64_t(parsed.table)+8+parsed.table_bytes>std::uint64_t{UINT32_MAX}+1)
      return false;
    if(!route_.Begin(scope,mount)||!route_.Open(scope,read.file)||!route_.ReadDone(scope,read))
      return false;
    pending_=Pending{scope,read,parsed,*rows,std::move(snapshot)};
    return true;
  }
  std::optional<ViewPacket> Take(Activated now) {
    auto p=std::exchange(pending_,std::nullopt);
    if(!p||!now.actual_stock_primary_start||!now.current_owner_verified||!now.native_attempt||
       now.scope!=p->scope||now.table!=p->parser.table||
       now.table_bytes!=p->parser.table_bytes||now.parser_epoch!=p->parser.parser_epoch||
       now.slot>=p->rows.count){
      Clear();
      return {};
    }
    const auto slot=p->rows.records[now.slot];
    if(slot.races!=now.completed||slot.wins!=now.wins){Clear();return {};}
    const auto address=now.table+8+now.slot*kNativeRecordStride;
    const Route::Record selected{address,now.slot,now.parser_epoch};
    if(!route_.Parsed(now.scope,p->parser.caller,p->read.token,p->read.buffer,true,selected)){
      Clear();
      return {};
    }
    auto lease=route_.TakeSelected(now.scope,selected);
    if(!lease){Clear();return {};}
    return ViewPacket{std::move(*lease),p->read,selected,std::move(p->snapshot),p->parser.normalized_bytes};
  }
  void Clear(){pending_.reset();route_.Reset();}
 private:
  struct Pending {
    Route::Scope scope;
    Route::Read read;
    Parsed parser;
    StockStatisticsRows rows;
    std::string snapshot;
  };
  Route route_;
  std::optional<Pending> pending_;
};
}