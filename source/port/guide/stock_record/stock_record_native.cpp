#include "manual_wheel_title.h"
#include "owned_finish_mailbox.h"
#include "generated/default/full_auto_pch.h"
#include "guest_bridge.h"
#include "stock_record_native.h"
#include "stock_record_app_link.h"
#include "seasonal_stock_worker.h"
#include "sdk_stock_read_evidence.h"
#include "stock_save_read_parent.h"
#include "stock_native_selected_slot.h"
#include <rex/kernel/types/content.h>
#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <mutex>

namespace {
using namespace full_auto::progression_qa;
using Session=StockRecordAppLink::Session;
using Viewer=ProfileAssociationFence::Ticket;
constexpr std::uint32_t kNativeParser=0x8212BD00;
using rex::kernel::GetProcessRuntime;
std::uint64_t Moment(){return GetTickCount64();}
std::uint64_t Lane(){return GetCurrentThreadId();}
auto SessionNow(){
  const auto* live=GetProcessRuntime();
  return live&&live->IsRunning()?AppStockRecordLink().Current(live):Session{};
}
std::optional<std::uint32_t> ReadWord(std::uint64_t ptr) {
  if(!ptr||ptr>UINT32_MAX-3)return {};
  const auto* p=full_auto::GuestAddress(static_cast<std::uint32_t>(ptr),4);
  if(!p)return {};
  return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|
     (std::uint32_t(p[2])<<8)|std::uint32_t(p[3]);
}
std::optional<IoStatusBlock> ReadWords(std::uint32_t ptr) {
  const auto* raw=ptr?full_auto::GuestAddress(ptr,8):nullptr;
  if(!raw)return {};
  std::array<std::uint8_t,8> cloned{};std::memcpy(cloned.data(),raw,8);
  return BigEndianStatus(cloned);
}
bool OpenCompleted(std::uint32_t address) {
  const auto* bytes=address?full_auto::GuestAddress(address,sizeof(rex::kernel::XOVERLAPPED)):nullptr;
  if(!bytes)return false;
  rex::kernel::XOVERLAPPED result{};std::memcpy(&result,bytes,sizeof(result));
  return std::uint32_t(result.result)==0&&std::uint32_t(result.length)==2&&
         std::uint32_t(result.extended_error)==0;
}
std::uint64_t Issue(std::atomic<std::uint64_t>& serial){
  auto n=serial.load(std::memory_order_relaxed);
  while(n<UINT64_MAX){
    if(serial.compare_exchange_weak(n,n+1,std::memory_order_relaxed))return n+1;
  }
  return 0;
}
struct OpenEdge {
  OwnedOpenScope scope;
  std::uint32_t site{},reply{};
  bool was_complete{};
};
struct PendingRead {
  Session session;
  Viewer viewer;
  NativeFileCandidate file;
  std::optional<SdkStockReadEvidence> checked;
  IoReadProbe read;
  std::uint64_t open_generation{};
};
struct ParserRead {
  Session session;
  Viewer viewer;
  std::uint32_t buffer{},count{},target{};
  std::uint64_t io{},read_at{};
  std::string original_normalized;
  std::size_t prefix{};
  std::optional<StockStatisticsRows> rows;
  std::uint64_t physical_device{},physical_object{};
};
struct Collection {
  Viewer viewer;
  StockStatisticsRows rows;
  std::uint32_t table{},revision{};
  std::uint64_t observed_at{};
  std::uint64_t physical_device{},physical_object{};
};
thread_local ReadParentFence read_parent;
thread_local NativeSaveOpenFence open_fence;
thread_local std::optional<OpenEdge> open_edge,accepted_open;
thread_local std::optional<PendingRead> native_read;
thread_local std::optional<ParserRead> parser;
std::atomic<std::uint64_t> io_serial{},scene_serial{};
std::atomic<std::uint32_t> parser_serial{};
std::mutex table_mutex;
std::optional<Collection> parsed_table;
std::uint64_t retired_table_epoch{}; // table_mutex
}
namespace full_auto::stock_record {
void WithdrawLocalStockNativeEvidence(std::uint64_t epoch) noexcept {
  if(!epoch)return;
  const std::lock_guard lock(table_mutex);
  if(epoch>retired_table_epoch)retired_table_epoch=epoch;
  if(parsed_table&&parsed_table->viewer.local.runtime_epoch<=retired_table_epoch)
    parsed_table.reset();
}
// All wrappers catch only observer failures. Original title functions still
// execute exactly once and keep their unmodified return registers.
void OriginalPrimary(std::uint32_t slot,std::uint32_t mask,std::uint32_t out,
                     std::uint32_t status) noexcept try {
  if(slot||!(mask&1u))return;
  const auto session=SessionNow();
  if(!session)return;
  const auto pair=!status?ReadWords(out):std::nullopt;
  const auto identity=pair?(std::uint64_t(pair->status)<<32)|pair->bytes:0;
  (void)AppStockRecordLink().ObserveOriginalLocalIdentity(session,identity);
}catch(...){}
void BeforeOpen(std::uint32_t site,std::uint32_t data,std::uint32_t flags,
                std::uint32_t async) noexcept try {
  if(site!=kNativeOpenAsyncSite&&site!=kNativeOpenSyncSite)return;
  const auto session=SessionNow();
  const auto scope=AppStockRecordLink().OpenScope(session);
  if(!scope)return;
  if(open_edge&&open_edge->scope!=*scope){
    open_fence.Retire(open_edge->scope);
    open_edge.reset();
  }
  if(accepted_open&&accepted_open->scope!=*scope) {
    open_fence.Retire(accepted_open->scope);accepted_open.reset();
  }
  const auto* raw=full_auto::GuestAddress(data,sizeof(rex::kernel::XCONTENT_DATA));
  if(!raw)return;
  rex::kernel::XCONTENT_DATA c{};std::memcpy(&c,raw,sizeof(c));
  auto leaf=c.GetFileName();
  for(auto& ch:leaf)if(ch>='A'&&ch<='Z')ch=char(ch+('a'-'A'));
  if(open_fence.Begin({*scope,kFullAutoTitle,site,flags,
            std::uint32_t(rex::kernel::XContentType(c.content_type)),
            async,Lane(),Moment(),leaf,true}))
    open_edge=OpenEdge{*scope,site,async,OpenCompleted(async)};
}catch(...){}
void AfterOpen(std::uint32_t site,std::uint32_t status,std::uint32_t assoc) noexcept try {
  if(!open_edge||open_edge->site!=site||open_edge->reply!=assoc)return;
  auto edge=std::exchange(open_edge,{});
  const auto scope=AppStockRecordLink().OpenScope(SessionNow());
  if(!scope||*scope!=edge->scope){open_fence.Retire(edge->scope);return;}
  if(open_fence.OriginalReturned({*scope,Lane(),Moment(),status,assoc}))accepted_open=*edge;
}catch(...){}
void BeforeRead(std::uint32_t site,std::uint32_t handle,std::uint32_t bytes,
                std::uint32_t buffer,std::uint32_t iosb,std::uint32_t offset) noexcept try {
  if(site!=kStockReadCaller||!read_parent.Claim({site,handle,buffer,bytes,iosb},Lane()))return;
  native_read.reset();parser.reset();
  const auto session=SessionNow();
  const auto view=AppStockRecordLink().View(session);
  const auto scope=AppStockRecordLink().OpenScope(session);
  if(!view||!scope||!accepted_open||accepted_open->scope!=*scope)return;
  auto edge=std::exchange(accepted_open,{});
  if(edge->reply&&!edge->was_complete&&OpenCompleted(edge->reply))
    (void)open_fence.OriginalAsyncCompleted({*scope,Lane(),Moment(),0,edge->reply},true);
  const auto native=open_fence.TakeForRead(*scope,Moment());
  const auto start=ReadWords(offset);
  if(!native||!start||start->status||start->bytes)return;
  NativeFileCandidate file{GetProcessRuntime(),scope->owner,scope->runtime,
      handle,bytes,true,true,session->root};
  auto proven=SdkStockReadEvidence::ObserveBefore(file);
  if(proven)native_read.emplace(PendingRead{session,*view,std::move(file),std::move(proven),
      {kTu1Title,site,bytes,iosb,buffer,std::uint64_t(0),ReadWords(iosb)},native->mount_generation});
}catch(...){native_read.reset();}
void AfterRead(std::uint32_t site,std::uint32_t status) noexcept try {
  if(site!=kStockReadCaller||!native_read)return;
  auto in=std::exchange(native_read,{});
  if(SessionNow()!=in->session||AppStockRecordLink().View(in->session)!=in->viewer)return;
  in->read.guest_return=status;in->read.after=ReadWords(in->read.iosb_address);
  const auto complete=CandidateStockRead(in->read);
  if(!complete||!complete->explicit_start_of_file)return;
  const auto stamp=in->checked->ConfirmAfter(in->file);
  if(!stamp)return;
  const auto io=Issue(io_serial),now=Moment(),device=std::uint64_t(stamp->volume)+1;
  if(!io)return;
  const NativeSaveRoute::File object{device,in->open_generation,stamp->number,io,true,true};
  const StockRecordIngress::ReadStage proof{in->viewer,
    {in->viewer.local.stock_owner,device,in->open_generation,kTu1Title,true,true},
    {object,io,in->read.buffer_address,in->read.requested,complete->bytes,true,true},now,io};
  if(AppStockRecordLink().Port().Read(in->session->scope,proof))
    parser.emplace(ParserRead{std::move(in->session),in->viewer,in->read.buffer_address,
                             complete->bytes,0,io,now,{},0,{},device,stamp->number});
}catch(...){parser.reset();}
}
bool FullAutoBeginLocalStockRead(std::uint32_t site,std::uint32_t handle,std::uint32_t buffer,
                                std::uint32_t bytes,std::uint32_t overlapped) noexcept try {
  return SessionNow()&&read_parent.Begin({site,handle,buffer,bytes,overlapped},Lane());
}catch(...){return false;}
void FullAutoEndLocalStockRead() noexcept{read_parent.End(Lane());}
void FullAutoBeginLocalStockParser(std::uint32_t site,std::uint32_t buffer,std::uint32_t target) noexcept try {
  if(!parser||site!=kNativeParser||target!=kNativeProfileRecords-4||parser->buffer!=buffer||
      parser->target||SessionNow()!=parser->session||AppStockRecordLink().View(parser->session)!=parser->viewer)return;
  const auto now=Moment();
  if(now<parser->read_at||now-parser->read_at>750){parser.reset();return;}
  const auto* data=full_auto::GuestAddress(buffer,parser->count);
  if(!data){parser.reset();return;}
  const auto bytes=std::string_view(reinterpret_cast<const char*>(data),parser->count);
  const auto meaningful=bytes.find('\0');
  if(!meaningful||meaningful==bytes.npos){parser.reset();return;}
  auto rows=ProbeStockStatistics(bytes.substr(0,meaningful));
  if(!rows){parser.reset();return;}
  parser->target=target;parser->prefix=meaningful;
  parser->original_normalized.assign(bytes.data(),bytes.size());parser->rows=std::move(rows);
}catch(...){parser.reset();}
void FullAutoEndLocalStockParser(std::uint32_t accepted) noexcept try {
  if(!parser||!parser->target)return;
  auto in=std::exchange(parser,{});
  if(accepted!=1||!in->rows||SessionNow()!=in->session||
     AppStockRecordLink().View(in->session)!=in->viewer)return;
  const auto table=ReadWord(kNativeProfileRecords).value_or(0);
  const auto size=table?ReadWord(std::uint64_t(table)+4).value_or(0):0;
  if(!table||!size||size!=in->rows->count*kNativeRecordStride)return;
  auto revision=parser_serial.load(std::memory_order_relaxed);
  for(;;){
    if(revision==UINT32_MAX)return;
    if(parser_serial.compare_exchange_weak(revision,revision+1,std::memory_order_relaxed)){++revision;break;}
  }
  const auto now=Moment();
  const BoundStockCollection::Parsed proof{kNativeParser,in->target,table,size,revision,in->prefix,true};
  if(AppStockRecordLink().Port().Parser(in->session->scope,in->viewer,proof,now,in->io,in->buffer,in->original_normalized)){
    const std::lock_guard lock(table_mutex);
    if(in->viewer.local.runtime_epoch>retired_table_epoch&&
        (!parsed_table||parsed_table->revision<revision))
      parsed_table=Collection{in->viewer,*in->rows,table,revision,now,in->physical_device,in->physical_object};
  }
}catch(...){}


namespace {
struct StartEvidence {
  Session session;
  Viewer viewer;
  std::uint32_t object{},stack{},mode{},car{},table{},selected{};
  std::uint64_t finish_round{};
};
thread_local std::optional<StartEvidence> start_edge;
struct DisplayFinishScope {
  StartEvidence start;
  NativeSaveRoute::Record record;
  std::uint64_t attempt{};
  std::optional<seasonal_stock::Binding> season_binding;
  std::uint64_t continued_from{};
};
struct DisplayFinishPending {
  DisplayFinishScope scope;
  std::uint32_t stack{};
  StockRecordView before;
};
full_auto::progression_qa::OwnedFinishMailbox<DisplayFinishScope> finish_route;
thread_local std::optional<DisplayFinishPending> finish_pending;
// Single-use proof from the immediately preceding accepted native finish.
// The still-current title/owner/table/record and new live counters must be
// independently checked again. This is NOT a lifetime-delta counter.
struct SeasonContinuation {
  StartEvidence start;
  NativeSaveRoute::Record record;
  StockRecordView after;
  seasonal_stock::Binding season;
  std::uint64_t prior_finish{},observed_at{};
};
std::mutex continuation_mutex;
std::optional<SeasonContinuation> accepted_continuation;
bool CurrentCollection(const DisplayFinishScope& exact) {
  const std::lock_guard lock(table_mutex);
  return parsed_table&&parsed_table->viewer==exact.start.viewer&&
      parsed_table->table==exact.start.table&&
      parsed_table->revision==exact.record.collection_epoch&&
      (!exact.season_binding||
        (parsed_table->physical_device==exact.season_binding->device&&
         parsed_table->physical_object==exact.season_binding->object));
}
constexpr std::uint32_t kRoundObject=0x8274E3DC,kRaceMode=0x8271A6A4,kOfflineMode=0x827186DC;
constexpr std::uint32_t kPrimaryCar=0x82750320;
std::uint32_t OriginalStack(const PPCContext& ctx) {
  return ctx.r1.u32<=UINT32_MAX-rex::ppc::kRedZone?ctx.r1.u32+rex::ppc::kRedZone:0;
}
bool AtRaceState(const StartEvidence& expected,std::uint32_t state) {
  const auto* session=full_auto::GuestAddress(kOfflineMode,1);
  return session&&*session==0&&ReadWord(kRoundObject)==expected.object&&
    ReadWord(std::uint64_t(expected.object)+64)==state&&ReadWord(kRaceMode)==expected.mode&&
    ReadWord(kPrimaryCar)==expected.car&&ReadWord(kNativeProfileRecords)==expected.table&&
    ReadWord(kActiveNativeProfile)==expected.selected;
}
const std::uint8_t* ReadExactGuest(std::uint32_t address,unsigned length) {
  return full_auto::GuestAddress(address,length);
}
bool CurrentSeasonalSlot(const DisplayFinishScope& scope,StockRecordView expected) {
  if(!scope.season_binding)return true;
  if(!CurrentCollection(scope))return false;
  const auto& line=scope.season_binding->lineage;
  if(!line.Valid(scope.season_binding->owner.profile,scope.record.index))return false;
  StockStatisticsRows rows{line.rows,line.count};
  rows.records[line.selected].races=expected.completed_races;
  rows.records[line.selected].wins=expected.wins;
  return bool(ExactNativeStockOrdinal(ReadExactGuest,rows,line.selected,scope.start.table));
}
}
namespace full_auto::stock_record {
void ObserveNativeStockHome(std::uint32_t scene) noexcept try {
  // The original stock Home tick proves its concrete owner, stable card
  // hierarchy, and front-end state. Use the actual active native ordinal
  // only after the independently accepted stock read/parser and local owner.
  struct Probe {
    Viewer viewer;
    std::uint32_t scene{},revision{},table{},selected{},completed{},wins{};
    std::uint64_t stamp{};
    bool Same(const Probe& o)const{
      return viewer==o.viewer&&scene==o.scene&&revision==o.revision&&table==o.table&&
             selected==o.selected&&completed==o.completed&&wins==o.wins;
    }
  };
  static thread_local std::optional<Probe> settling,published;
  if(!scene){settling.reset();return;}
  const auto session=SessionNow();const auto viewer=AppStockRecordLink().View(session);
  if(!viewer){settling.reset();published.reset();return;}
  const auto current_table=ReadWord(kNativeProfileRecords);
  const auto selected=ReadWord(kActiveNativeProfile);
  if(!current_table||!*current_table||!selected){settling.reset();return;}
  if(published&&(published->viewer!=*viewer||published->selected!=*selected)){
    // Do not continue showing another ordinal while the next proof settles.
    seasonal_stock::NativeOwnerChanged();published.reset();
  }
  if(published&&published->viewer==*viewer&&published->scene==scene&&
     published->table==*current_table&&published->selected==*selected){
    // Only reconsider when a new native parser revision is accepted.
    const std::lock_guard lock(table_mutex);
    if(parsed_table&&parsed_table->revision==published->revision)return;
  }
  std::optional<Collection> table;
  {
    const std::lock_guard lock(table_mutex);
    if(parsed_table&&parsed_table->viewer==*viewer&&parsed_table->table==*current_table)
      table=parsed_table;
  }
  const auto now=Moment();
  if(!table||!table->physical_device||!table->physical_object||
     now<table->observed_at||now-table->observed_at>120000){settling.reset();return;}
  const bool consensus=*selected==UINT32_MAX;
  const auto active=consensus?std::optional<NativeStatsView>{}:
      ExactNativeStockOrdinal(ReadExactGuest,table->rows,*selected,*current_table);
  if(consensus?!ExactUnselectedNativeStockRows(ReadExactGuest,table->rows,*current_table):!active){
    settling.reset();return;
  }
  // Index zero is only a serialization anchor for the shared physical file
  // and complete rows in an unselected consensus, never a chosen profile.
  const auto anchor=consensus?0u:*selected;
  const auto completed=consensus?table->rows.records[0].races:active->completed;
  const auto won=consensus?table->rows.records[0].wins:active->won;
  const auto line=MakeStockSlotLineage(table->rows,anchor);
  if(!line){settling.reset();return;}
  const Probe proof{*viewer,scene,table->revision,*current_table,*selected,
                    completed,won,now};
  if(!settling||!settling->Same(proof)||now<settling->stamp||now-settling->stamp>1000){
    settling=proof;return;
  }
  if(now-settling->stamp<25)return;
  settling.reset();
  {
    const std::lock_guard lock(table_mutex);
    if(!parsed_table||parsed_table->viewer!=*viewer||parsed_table->revision!=table->revision||
       parsed_table->table!=table->table||parsed_table->physical_device!=table->physical_device||
       parsed_table->physical_object!=table->physical_object)return;
  }
  if(SessionNow()!=session||AppStockRecordLink().View(session)!=viewer||
     (consensus?!ExactUnselectedNativeStockRows(ReadExactGuest,table->rows,*current_table):
       !ExactNativeStockOrdinal(ReadExactGuest,table->rows,*selected,*current_table)))return;
  seasonal_stock::Binding binding{{viewer->local.stock_owner,table->rows.records[anchor].id},
      viewer->local.runtime_epoch,viewer->local.local_epoch,table->physical_device,
      table->physical_object,anchor,session->root,*line};
  if(!binding.Valid())return;
  // This is not Port.Selected: preserve its one-use native activation lease
  // for the original race, never create/consume a finish mailbox or attempt.
  if(consensus?seasonal_stock::Get().RestoreConsensus(binding,completed,won,seasonal_stock::CalendarNow()):
     seasonal_stock::Get().Restore(binding,completed,won,seasonal_stock::CalendarNow())){
    published=proof;
#ifdef FA_QA_STOCK_HOME_RESTORE_TRACE
    if(consensus)std::fprintf(stderr,"FA_STOCK_HOME_PROOF unselected_consensus rows=%u\n",unsigned(table->rows.count));
    else std::fprintf(stderr,"FA_STOCK_HOME_PROOF exact_native_ordinal rows=%u slot=%u\n",
                 active->count,active->selected);
#endif
  }
}catch(...) {}
}
void FullAutoScopedWheelAtStartPre(const PPCContext&) noexcept;
void FullAutoScopedWheelAtStartPost(const PPCContext&) noexcept;
void FullAutoLocalStockStartPre(PPCContext& ctx) try {
  FullAutoScopedWheelAtStartPre(ctx);
  start_edge.reset();finish_pending.reset();
  const auto session=SessionNow();
  const auto viewer=AppStockRecordLink().View(session);
  const auto object=ctx.r3.u32,stack=OriginalStack(ctx);
  if(!viewer||!object||!stack||ctx.r4.u32!=2)return;
  const auto mode=ReadWord(kRaceMode),car=ReadWord(kPrimaryCar);
  const auto table=ReadWord(kNativeProfileRecords),sel=ReadWord(kActiveNativeProfile);
  if(!mode||*mode>1||!car||!*car||!table||!*table||!sel)return;
  StartEvidence start{session,*viewer,object,stack,*mode,*car,*table,*sel,0};
  if(AtRaceState(start,1)) {
    const auto round=finish_route.Begin();
    if(!round)return;
    start.finish_round=round->serial;
    start_edge=start;
  }
}catch(...){start_edge.reset();}
void FullAutoLocalStockStartPost(PPCContext& ctx) try {
  FullAutoScopedWheelAtStartPost(ctx);
  std::optional<SeasonContinuation> prior;
  {
    const std::lock_guard lock(continuation_mutex);
    prior=std::exchange(accepted_continuation,{});
  }
  const auto recorded=std::exchange(start_edge,{});
  if(!recorded||recorded->session!=SessionNow()||recorded->object!=ctx.r30.u32||
      recorded->stack!=OriginalStack(ctx)||!AtRaceState(*recorded,2)||
      AppStockRecordLink().View(recorded->session)!=recorded->viewer)return;
  std::optional<Collection> table;
  {
    const std::lock_guard lock(table_mutex);
    if(parsed_table&&parsed_table->viewer==recorded->viewer&&parsed_table->table==recorded->table)
      table=parsed_table;
  }
  if(!table){seasonal_stock::NativeOwnerChanged();return;}
  const auto now=Moment();
  const auto selection=Issue(scene_serial);
  if(!selection){seasonal_stock::NativeOwnerChanged();return;}
  auto publish=[&](NativeSaveRoute::Record record,StockRecordView counters,
                   std::optional<seasonal_stock::Binding> season,std::uint64_t continued_from=0){
    if(!AtRaceState(*recorded,2)||AppStockRecordLink().View(recorded->session)!=recorded->viewer)
      return false;
    DisplayFinishScope exact{*recorded,record,selection,season,continued_from};
    if(continued_from&&!CurrentCollection(exact))return false;
    if(!finish_route.Publish({recorded->finish_round},record.address,std::move(exact)))return false;
    if(season)
      (void)seasonal_stock::Get().Start(*season,selection,counters.completed_races,counters.wins,
                                       seasonal_stock::CalendarNow());
    else seasonal_stock::NativeOwnerChanged();
    return true;
  };
  if(now>=table->observed_at&&now-table->observed_at<=120000){
    const auto active=ExactNativeStockOrdinal(ReadExactGuest,table->rows,
                                               recorded->selected,recorded->table);
    // Native pre/post selection, parsed ordinal and ALL stock counters
    // establish the local slot even if the game's legacy IDs are duplicates.
    if(active){
      const BoundStockCollection::Activated proof{recorded->viewer.local.Native(),
        table->table,active->count*kNativeRecordStride,active->selected,active->completed,
        active->won,table->revision,selection,true,true};
      if(AppStockRecordLink().Port().Selected(recorded->session->scope,recorded->viewer,proof,now)){
        const auto address=table->table+8+active->selected*kNativeRecordStride;
        const auto profile=table->rows.records[active->selected].id;
        const auto lineage=MakeStockSlotLineage(table->rows,active->selected);
        std::optional<seasonal_stock::Binding> season;
        if(profile&&lineage&&table->physical_device&&table->physical_object){
          seasonal_stock::Binding b{{recorded->viewer.local.stock_owner,profile},
             recorded->viewer.local.runtime_epoch,recorded->viewer.local.local_epoch,
             table->physical_device,table->physical_object,active->selected,recorded->session->root,*lineage};
          if(b.Valid())season=std::move(b);
        }
        if(!publish({address,active->selected,table->revision},{active->completed,active->won},season))
          seasonal_stock::NativeOwnerChanged();
        return;
      }
    }
  }
  // A stock collection may remain loaded between consecutive races. The
  // original ingress lease was consumed on Start; reusing it is forbidden.
  // Instead, consume one exact previous accepted Finish receipt and require
  // the same current native record and all current record counters to agree.
  // A new parser revision, changed selection/owner/mount, stale finish,
  // unobserved other-row mutation, or ambiguous totals fails closed.
  if(prior&&prior->start.session==recorded->session&&prior->start.viewer==recorded->viewer&&
      prior->start.table==recorded->table&&prior->start.selected==recorded->selected&&
      prior->record.index==recorded->selected&&prior->record.index<table->rows.count&&
      prior->record.collection_epoch==table->revision&&prior->season.index==prior->record.index&&
      prior->season.device==table->physical_device&&prior->season.object==table->physical_object&&
      prior->season.owner.stock==recorded->viewer.local.stock_owner&&
      prior->season.owner.profile==table->rows.records[prior->record.index].id&&
      now>=prior->observed_at&&now-prior->observed_at<=120000){
    auto rows=table->rows;
    rows.records[prior->record.index].races=prior->after.completed_races;
    rows.records[prior->record.index].wins=prior->after.wins;
    const auto active=ExactNativeStockOrdinal(ReadExactGuest,rows,recorded->selected,recorded->table);
    const auto lineage=MakeStockSlotLineage(rows,recorded->selected);
    if(active&&lineage&&*lineage==prior->season.lineage&&active->selected==prior->record.index&&
       std::uint64_t(table->table)+8+std::uint64_t(active->selected)*kNativeRecordStride==prior->record.address){
      if(
         AppStockRecordLink().Port().ConfirmContinuation(recorded->session->scope,
             recorded->viewer,prior->record,prior->prior_finish,selection,prior->after)&&
         publish(prior->record,prior->after,prior->season,prior->prior_finish))return;
    }
  }
  seasonal_stock::NativeOwnerChanged();
}catch(...){}



void FullAutoStockDisplayFinishPre(PPCContext& ctx) try {
  using namespace full_auto::progression_qa;
  finish_pending.reset();
  const auto scope=finish_route.Take(ctx.r3.u32);
  if(!scope||ctx.r3.u32!=scope->record.address||!OriginalStack(ctx)||
      scope->start.session!=SessionNow()||!AtRaceState(scope->start,3)||
      (scope->continued_from&&!CurrentCollection(*scope))||
      AppStockRecordLink().View(scope->start.session)!=scope->start.viewer)return;
  const auto completed=ReadWord(std::uint64_t(scope->record.address)+132);
  const auto wins=ReadWord(std::uint64_t(scope->record.address)+136);
  if(!completed||!wins||*wins>*completed)return;
  if(!CurrentSeasonalSlot(*scope,{*completed,*wins}))return;
  finish_pending=DisplayFinishPending{*scope,OriginalStack(ctx),{*completed,*wins}};
}catch(...){finish_pending.reset();}
void FullAutoStockDisplayFinishPost(PPCContext& ctx) try {
  using namespace full_auto::progression_qa;
  const auto done=std::exchange(finish_pending,{});
  if(!done||OriginalStack(ctx)!=done->stack||
      done->scope.start.session!=SessionNow()||!AtRaceState(done->scope.start,3)||
      (done->scope.continued_from&&!CurrentCollection(done->scope))||
      AppStockRecordLink().View(done->scope.start.session)!=done->scope.start.viewer)return;
  const auto selected=std::uint64_t(done->scope.start.table)+8+
      std::uint64_t(done->scope.start.selected)*kNativeRecordStride;
  if(selected!=done->scope.record.address)return;
  const auto completed=ReadWord(selected+132),wins=ReadWord(selected+136);
  if(!completed||!wins)return;
  if(!CurrentSeasonalSlot(done->scope,{*completed,*wins}))return;
  const auto accepted=done->scope.continued_from?
    AppStockRecordLink().Port().FinishContinuation(done->scope.start.session->scope,
       done->scope.start.viewer,done->scope.record,done->scope.continued_from,
       done->scope.attempt,done->before,{*completed,*wins}):
    AppStockRecordLink().Port().Finish(done->scope.start.session->scope,
       done->scope.start.viewer,done->scope.record,done->scope.attempt,done->before,{*completed,*wins});
  if(accepted&&done->scope.season_binding){
    (void)seasonal_stock::Get().Finish(*done->scope.season_binding,done->scope.attempt,
        done->before.completed_races,*completed,done->before.wins,*wins,seasonal_stock::CalendarNow());
    {
      const std::lock_guard lock(continuation_mutex);
      accepted_continuation=SeasonContinuation{done->scope.start,done->scope.record,
          {*completed,*wins},*done->scope.season_binding,done->scope.attempt,Moment()};
    }
  }
}catch(...){}
