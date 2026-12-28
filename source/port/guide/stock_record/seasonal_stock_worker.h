#pragma once
// Local season tally only. Native result hooks supply an independently bound
// stock owner / selected Player row and physical save lineage; no online grant.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include "../challenges/seasonal_progress_ledger.h"
#include "native_mount_choice.h"
#include "stock_native_ordinal.h"
#include <array>
#include <atomic>
#include <condition_variable>
#ifdef FA_QA_STOCK_HOME_RESTORE_TRACE
#include <cstdio>
#endif
#include <deque>
#include <mutex>
#include <thread>

namespace full_auto::progression_qa {
namespace seasonal_stock {
using namespace full_auto::seasonal_local;
namespace fs = std::filesystem;
struct Binding {
  Owner owner{};
  U64 runtime{}, local_epoch{}, device{}, object{};
  U32 index{};
  fs::path root;
  StockSlotLineage lineage;
  friend bool operator==(const Binding&,const Binding&)=default;
  bool Valid() const {
    return bool(owner)&&runtime&&local_epoch&&device&&object&&index<8&&
        root.is_absolute()&&root.native().size()<880&&lineage.Valid(owner.profile,index);
  }
};
inline std::optional<Calendar> CalendarNow() {
#ifdef _WIN32
  wchar_t region[16]{},latitude[40]{};
  if(GetUserDefaultGeoName(region,16)<=0||GetGeoInfoEx(region,GEO_LATITUDE,latitude,40)<=0)
    return {};
  std::wstring_view text(latitude);
  if(text.empty())return {};
  const auto h=text.front()==L'-'?Hemisphere::south:Hemisphere::north;
  if(text.front()==L'-'||text.front()==L'+')text.remove_prefix(1);
  bool digit=false,dot=false;
  for(wchar_t c:text){
    if(c>=L'0'&&c<=L'9')digit=true;
    else if(c==L'.'&&!dot)dot=true;
    else return {};
  }
  if(!digit)return {};
  Calendar c{recomp::season::LocalDate(),h};
  return full_auto::seasonal_local::Valid(c)?std::optional{c}:std::nullopt;
#else
  return {}; // Windows-only title currently, no guessed hemisphere on other ports.
#endif
}
#ifdef _WIN32
inline std::wstring Hex(U64 id) {
  constexpr wchar_t hex[]=L"0123456789abcdef";
  std::wstring out(16,L'0');
  for(std::size_t i=16;i>0;--i){out[i-1]=hex[id&15];id>>=4;}
  return out;
}
inline bool SafeDirectoryChain(const fs::path& p) {
  if(!p.is_absolute()||p.native().size()>950)return false;
  auto at=p.root_path();
  const auto drive=p.root_name().native();
  if(drive.size()!=2||drive[1]!=L':')return false;
  for(const auto& part:p.relative_path()){
    if(part.empty()||part=="."||part==".."||
        part.native().find(L':')!=std::wstring::npos||
        part.native().back()==L'.'||part.native().back()==L' ')return false;
    at/=part;
    const DWORD a=GetFileAttributesW(at.c_str());
    if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||
        (a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return false;
  }
  return true;
}
inline fs::path StockLeaf(const Binding& b) {
  return b.root/Hex(b.owner.stock)/L"534507D5"/L"00000001"/
      L"pprofilescript1.txt"/L"pprofilescript1.txt";
}
inline bool SameStock(const Binding& b) {
  if(!b.Valid()||!SafeDirectoryChain(b.root))return false;
  const auto f=ReadPhysicalStockIdentity(StockLeaf(b));
  return f&&std::uint64_t(f->volume)+1==b.device&&f->number==b.object;
}
struct Handle {
  HANDLE h{INVALID_HANDLE_VALUE};
  Handle()=default;
  explicit Handle(HANDLE value):h(value){}
  Handle(const Handle&)=delete; Handle& operator=(const Handle&)=delete;
  Handle(Handle&& o)noexcept:h(std::exchange(o.h,INVALID_HANDLE_VALUE)){}
  Handle& operator=(Handle&& o)noexcept{if(this!=&o){Close();h=std::exchange(o.h,INVALID_HANDLE_VALUE);}return *this;}
  ~Handle(){Close();}
  void Close(){if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);h=INVALID_HANDLE_VALUE;}}
  bool Plain(bool directory=false)const {
    BY_HANDLE_FILE_INFORMATION a{};
    return h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(h,&a)&&
      !(a.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))&&
      bool(a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==directory&&
      (directory||a.nNumberOfLinks==1);
  }
};
// Owner-global last successfully completed native stock selection receipt.
// No IDs synthesized, no inferred selection from a slot filename, no award.
class LastNativeFinish {
  Binding anchor_;
  fs::path folder_,dest_;
  Handle root_,folder_guard_,lock_;
  struct Raw {bool ok{};std::optional<std::string> value;};
  static Handle Directory(const fs::path& path){
    return Handle{CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
      nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
  }
  bool Open(bool writing){
    if(!SameStock(anchor_))return false;
    root_=Directory(anchor_.root);if(!root_.Plain(true))return false;
    folder_=anchor_.root/L"fullauto-season-local";
    if(!SafeDirectoryChain(folder_))return false;
    folder_guard_=Directory(folder_);if(!folder_guard_.Plain(true))return false;
    const auto owner=Hex(anchor_.owner.stock);
    dest_=folder_/(owner+L"-last-native-finish-v1.txt");
    const auto path=folder_/(owner+L"-last-native-finish-v1.lock");
    lock_=Handle{CreateFileW(path.c_str(),writing?GENERIC_READ|GENERIC_WRITE:GENERIC_READ,0,
      nullptr,writing?OPEN_ALWAYS:OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    return lock_.Plain();
  }
  Raw Read()const{
    if(!root_.Plain(true)||!folder_guard_.Plain(true)||!lock_.Plain()||
       !SafeDirectoryChain(folder_)||!SameStock(anchor_))return {};
    Handle f{CreateFileW(dest_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(f.h==INVALID_HANDLE_VALUE)return {GetLastError()==ERROR_FILE_NOT_FOUND,{}};
    LARGE_INTEGER size{};if(!f.Plain()||!GetFileSizeEx(f.h,&size)||size.QuadPart<1||size.QuadPart>1024)return {};
    std::array<char,1024> bytes{};DWORD n{};
    if(!ReadFile(f.h,bytes.data(),DWORD(size.QuadPart),&n,nullptr)||n!=size.QuadPart)return {};
    return {true,std::string(bytes.data(),n)};
  }
  std::string Body(const StockStatisticsRows& rows,U32 selected)const{
    if(!rows.count||rows.count>rows.records.size()||selected>=rows.count)return {};
    std::string body="FA-LAST-NATIVE-FINISH-1\n"+std::to_string(anchor_.owner.stock)+"\n"+
      std::to_string(anchor_.device)+"\n"+std::to_string(anchor_.object)+"\n"+
      std::to_string(selected)+"\n"+std::to_string(rows.count)+"\n";
    for(std::size_t i=0;i<rows.count;++i){
      const auto& row=rows.records[i];if(!row.id||row.wins>row.races)return {};
      body+=std::to_string(row.id)+":"+std::to_string(row.races)+":"+std::to_string(row.wins)+"\n";
    }
    return body;
  }
 public:
  explicit LastNativeFinish(Binding anchor):anchor_(std::move(anchor)){}
  std::optional<U32> Peek(const StockStatisticsRows& rows){
    if(!Open(false))return {};
    const auto raw=Read();if(!raw.ok||!raw.value)return {};
    for(std::size_t i=0;i<rows.count&&i<rows.records.size();++i)
      if(*raw.value==Body(rows,static_cast<U32>(i))&&SameStock(anchor_))return static_cast<U32>(i);
    return {};
  }
  bool Commit(const StockStatisticsRows& rows,U32 selected){
    if(selected!=anchor_.index||selected>=rows.count||
       MakeStockSlotLineage(rows,selected)!=anchor_.lineage||
       rows.records[selected].id!=anchor_.owner.profile||
       !Open(true))return false;
    const auto prior=Read();if(!prior.ok)return false;
    const auto body=Body(rows,selected);if(body.empty()||body.size()>1024)return false;
    static std::atomic_uint64_t serial{};
    const auto tmp=folder_/(Hex(anchor_.owner.stock)+L"-last-"+std::to_wstring(GetCurrentProcessId())+
      L"-"+std::to_wstring(GetTickCount64())+L"-"+std::to_wstring(++serial)+L".tmp");
    bool written=false;
    {
      Handle f{CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
      if(f.h==INVALID_HANDLE_VALUE)return false;
      DWORD n{};written=f.Plain()&&WriteFile(f.h,body.data(),DWORD(body.size()),&n,nullptr)&&
        n==body.size()&&FlushFileBuffers(f.h);
    }
    const auto again=Read();
    const auto flags=MOVEFILE_WRITE_THROUGH|(prior.value?MOVEFILE_REPLACE_EXISTING:0);
    if(!written||!again.ok||again.value!=prior.value||!SameStock(anchor_)||
       !MoveFileExW(tmp.c_str(),dest_.c_str(),flags)){
      DeleteFileW(tmp.c_str());return false;
    }
    const auto check=Read();return check.ok&&check.value==std::optional{body};
  }
};
class WinStore {
  Binding binding_;
  fs::path folder_,dest_;
  std::string prefix_;
  Handle root_guard_,folder_guard_,lock_;
  std::optional<std::string> prior_;
  bool opened_{};
  struct Raw { bool ok{}; std::optional<std::string> value; };
  static Handle DirectoryHandle(const fs::path& p) {
    return Handle{CreateFileW(p.c_str(),FILE_READ_ATTRIBUTES,
      FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
  }
  fs::path PreparePaths() {
    const auto leaf=Hex(binding_.owner.stock)+L"-"+Hex(binding_.owner.profile)+
      L"-slot"+std::to_wstring(binding_.index);
    dest_=folder_/(leaf+L".txt");
    // Separate versioned ordinal sidecar; don't reinterpret/migrate v1
    // by a possibly duplicate legacy identifier. Pin other-row counters
    // and complete ordered legacy layout. Unobserved row movement fails closed.
    prefix_="FA-SEASON-STOCK-LINEAGE-2\n"+std::to_string(binding_.device)+"\n"+
        std::to_string(binding_.object)+"\n"+std::to_string(binding_.index)+"\n"+
        std::to_string(binding_.lineage.count)+"\n";
    for(std::size_t i=0;i<binding_.lineage.count;++i){
      const auto& row=binding_.lineage.rows[i];
      prefix_+=std::to_string(row.id)+":"+std::to_string(row.races)+":"+
         std::to_string(row.wins)+"\n";
    }
    return folder_/(leaf+L".lock");
  }
  Raw Read() const {
    if(!root_guard_.Plain(true)||!folder_guard_.Plain(true)||
       !SafeDirectoryChain(folder_))return {};
    Handle f{CreateFileW(dest_.c_str(),GENERIC_READ,FILE_SHARE_READ,
      nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(f.h==INVALID_HANDLE_VALUE)return {GetLastError()==ERROR_FILE_NOT_FOUND,{}};
    LARGE_INTEGER size{};
    if(!f.Plain()||!GetFileSizeEx(f.h,&size)||size.QuadPart<1||size.QuadPart>1024)return {};
    std::array<char,1024> bytes{};DWORD n{};
    if(!ReadFile(f.h,bytes.data(),DWORD(size.QuadPart),&n,nullptr)||n!=size.QuadPart)return {};
    return {true,std::string(bytes.data(),n)};
  }
 public:
  explicit WinStore(Binding b):binding_(std::move(b)){}
  WinStore(const WinStore&)=delete;WinStore& operator=(const WinStore&)=delete;
  // No creation, persistence, high-water update or race lease. Read only
  // the exact ordinal slot proven by the native parser and settled Home.
  bool Peek(std::optional<State>& state) {
    state.reset();
    if(opened_||!SameStock(binding_))return false;
    root_guard_=DirectoryHandle(binding_.root);
    if(!root_guard_.Plain(true))return false;
    folder_=binding_.root/L"fullauto-season-local";
    const DWORD attr=GetFileAttributesW(folder_.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES){
      const DWORD error=GetLastError();
      return (error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND)&&SameStock(binding_);
    }
    if(!SafeDirectoryChain(folder_))return false;
    folder_guard_=DirectoryHandle(folder_);
    if(!folder_guard_.Plain(true))return false;
    const auto lock_path=PreparePaths();
    lock_=Handle{CreateFileW(lock_path.c_str(),GENERIC_READ,0,nullptr,
      OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(lock_.h==INVALID_HANDLE_VALUE){
      const auto error=GetLastError();
      if(error!=ERROR_FILE_NOT_FOUND)return false;
      const auto data=Read();
      return data.ok&&!data.value&&SameStock(binding_);
    }
    if(!lock_.Plain())return false;
    const auto data=Read();
    if(!data.ok||!SameStock(binding_))return false;
    if(!data.value)return true;
    if(!data.value->starts_with(prefix_))return false;
    state=Decode(binding_.owner,std::string_view(*data.value).substr(prefix_.size()));
    return bool(state);
  }
  bool Open(std::optional<State>& state) {
    state.reset();
    if(opened_||!SameStock(binding_))return false;
    root_guard_=DirectoryHandle(binding_.root);
    if(!root_guard_.Plain(true))return false;
    folder_=binding_.root/L"fullauto-season-local";
    if(!CreateDirectoryW(folder_.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)
      return false;
    if(!SafeDirectoryChain(folder_))return false;
    folder_guard_=DirectoryHandle(folder_);
    if(!folder_guard_.Plain(true))return false;
    const auto lock_path=PreparePaths();
    lock_=Handle{CreateFileW(lock_path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,
      OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    if(!lock_.Plain())return false;
    const auto data=Read();
    if(!data.ok)return false;
    if(data.value){
      if(!data.value->starts_with(prefix_))return false;
      state=Decode(binding_.owner,std::string_view(*data.value).substr(prefix_.size()));
      if(!state)return false;
    }
    prior_=data.value;opened_=true;return true;
  }
  bool Commit(const State& next) {
    if(!opened_||!lock_.Plain()||next.owner!=binding_.owner||!SameStock(binding_))return false;
    const auto observed=Read();
    if(!observed.ok||observed.value!=prior_)return false;
    const auto encoded=Encode(next);
    if(encoded.empty())return false;
    const auto body=prefix_+encoded;
    if(body.size()>1024)return false;
    static std::atomic_uint64_t serial{};
    const auto tmp=folder_/(Hex(binding_.owner.stock)+L"-"+
      std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+
      L"-"+std::to_wstring(++serial)+L".tmp");
    bool written=false;
    {
      Handle f{CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
      if(f.h==INVALID_HANDLE_VALUE)return false;
      DWORD n{};
      written=f.Plain()&&WriteFile(f.h,body.data(),DWORD(body.size()),&n,nullptr)&&
              n==body.size()&&FlushFileBuffers(f.h);
    }
    const auto flags=MOVEFILE_WRITE_THROUGH|(prior_?MOVEFILE_REPLACE_EXISTING:0);
    // Recheck the original stock lineage and exact locked sidecar before replacing.
    const auto again=Read();
    if(!written||!again.ok||again.value!=prior_||!SameStock(binding_)||
       !MoveFileExW(tmp.c_str(),dest_.c_str(),flags)) {
      DeleteFileW(tmp.c_str()); // only our CREATE_NEW scratch file
      return false;
    }
    const auto readback=Read();
    if(!readback.ok||readback.value!=std::optional{body}||!SameStock(binding_))return false;
    prior_=body;
    return true;
  }
};
#else
inline bool SameStock(const Binding&){return false;}
class LastNativeFinish { public: explicit LastNativeFinish(Binding){}
  std::optional<U32> Peek(const StockStatisticsRows&){return {};}
  bool Commit(const StockStatisticsRows&,U32){return false;}
};
class WinStore {
 public:
  explicit WinStore(Binding){}
  bool Peek(std::optional<State>&){return false;}
  bool Open(std::optional<State>&){return false;}
  bool Commit(const State&){return false;}
};
#endif

// Native hook submits copied scalar evidence only. All file work, geo/date
// rollover and durable writes happen on one worker, outside title locks.
class Worker {
  struct Event {
    enum class Kind {Start,Finish,Withdraw,Restore,RestoreConsensus};
    Kind kind{};
    U64 generation{},attempt{};
    Binding binding;
    Calendar calendar{};
    U32 completed_before{},completed_after{},wins_before{},wins_after{};
  };
  struct Snapshot { U64 generation{}; Calendar calendar{}; unsigned count{}; };
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<Event> queue_;
  std::optional<Binding> submitted_;
  bool submitted_consensus_{}; // anchor for common owner/file, never a selected slot
  std::optional<Snapshot> snapshot_;
  U64 generation_{},invalid_through_{},last_submission_attempt_{},submitted_attempt_{};
  // Only Run() accesses these:
  std::optional<Binding> binding_,restored_;
  U64 restored_generation_{};
  std::optional<WinStore> store_;
  std::optional<Ledger> ledger_;
  Lease lease_{};
  U64 active_generation_{},last_begin_{},pending_{};
  bool retired_{};
  std::jthread worker_; // Last: worker-owned state is fully constructed before Run().
  void InvalidateLocked(){
    if(generation_!=UINT64_MAX)++generation_;else retired_=true;
    submitted_.reset();submitted_consensus_=false;submitted_attempt_=0;snapshot_.reset();
  }
  void QueueFaultLocked(){
    invalid_through_=generation_;InvalidateLocked();queue_.clear();
  }
  // A finish queued while its native owner was live may finish that original
  // owner's durable transaction before a later Withdraw is processed. No
  // stale snapshot can publish; queue faults invalidate all earlier work.
  bool AllowedGeneration(U64 g){
    const std::lock_guard lock(m_);
    return !retired_&&g>invalid_through_&&g<=generation_;
  }
  bool LiveGeneration(U64 g){
    const std::lock_guard lock(m_);
    return !retired_&&submitted_&&generation_==g&&g>invalid_through_;
  }
  void ResetWorker(){
    ledger_.reset();store_.reset();binding_.reset();restored_.reset();restored_generation_=0;lease_={};pending_=0;active_generation_=0;
  }
  void Publish(std::optional<Calendar> c){
    const auto count=c&&ledger_?ledger_->Visible(lease_,*c):std::nullopt;
    const std::lock_guard lock(m_);
    if(retired_||generation_!=active_generation_||!submitted_)return;
    if(count)snapshot_=Snapshot{active_generation_,*c,*count};else snapshot_.reset();
  }
  static std::optional<unsigned> SavedCount(const Binding& b,U32 wins,const Calendar& c,const std::optional<State>& saved) {
    if(!saved)return 0u;
    if(saved->owner!=b.owner||saved->latest.hemisphere!=c.hemisphere||
       Days(saved->latest.date)>Days(c.date)||saved->high_water>wins)return {};
    const auto old=recomp::season::On(saved->latest.date,saved->latest.hemisphere);
    const auto current=recomp::season::On(c.date,c.hemisphere);
    if(!old||!current||old->start>current->start)return {};
    return old->start==current->start?saved->count:0u;
  }
  static std::optional<unsigned> PeekCount(const Binding& b,U32 wins,const Calendar& c) {
    WinStore read{b};std::optional<State> saved;
    if(!read.Peek(saved))return {};
    return SavedCount(b,wins,c,saved);
  }
  // Event's index-zero anchor represents only the shared owned physical
  // file; undo its zeroed counters and independently Peek EVERY row.
  // A count is safe only when all possible actual ordinals agree.
  static std::optional<unsigned> Consensus(const Event& e) {
    if(e.binding.index!=0||!e.binding.Valid()||e.wins_before>e.completed_before)return {};
    StockStatisticsRows rows{e.binding.lineage.rows,e.binding.lineage.count};
    rows.records[0].races=e.completed_before;rows.records[0].wins=e.wins_before;
    // Real Home has no active ordinal; a past successfully completed
    // selection may restore, ONLY with exact complete current rows, same
    // owned physical file and independently valid selected-slot sidecar.
    if(const auto selected=LastNativeFinish{e.binding}.Peek(rows)){
      if(const auto line=MakeStockSlotLineage(rows,*selected)){
        Binding candidate=e.binding;candidate.index=*selected;
        candidate.owner.profile=rows.records[*selected].id;candidate.lineage=*line;
        WinStore read{candidate};std::optional<State> saved;
        if(read.Peek(saved)&&saved&&saved->high_water==rows.records[*selected].wins){
          const auto value=SavedCount(candidate,rows.records[*selected].wins,e.calendar,saved);
          if(value&&SameStock(e.binding))return value;
        }
      }
    }
    std::optional<unsigned> common;
    for(std::size_t i=0;i<rows.count;++i){
      const auto line=MakeStockSlotLineage(rows,static_cast<U32>(i));
      if(!line)return {};
      Binding candidate=e.binding;candidate.index=static_cast<U32>(i);
      candidate.owner.profile=rows.records[i].id;candidate.lineage=*line;
      const auto count=PeekCount(candidate,rows.records[i].wins,e.calendar);
      if(!count||(common&&*common!=*count))return {};
      common=count;
    }
    return SameStock(e.binding)?common:std::nullopt;
  }
  void Process(const Event& e) {
    if(e.kind==Event::Kind::Withdraw){ResetWorker();return;}
    if(!AllowedGeneration(e.generation)){ResetWorker();return;}
    if(e.kind==Event::Kind::Restore||e.kind==Event::Kind::RestoreConsensus){
      // Ordinary native Start/Finish owns the writing ledger. Restoration
      // never displaces it or creates a file, and never changes high-water.
      if(e.kind==Event::Kind::Restore&&binding_&&*binding_==e.binding&&active_generation_==e.generation&&ledger_){
        Publish(e.calendar);return;
      }
      ResetWorker();
      const bool consensus=e.kind==Event::Kind::RestoreConsensus;
      const auto count=consensus?Consensus(e):PeekCount(e.binding,e.wins_before,e.calendar);
      const std::lock_guard lock(m_);
      if(!retired_&&generation_==e.generation&&submitted_&&*submitted_==e.binding&&
         submitted_consensus_==consensus&&!submitted_attempt_&&e.generation>invalid_through_){
        if(count){
          snapshot_=Snapshot{e.generation,e.calendar,*count};
          restored_=e.binding;restored_generation_=e.generation;
        }else snapshot_.reset();
#ifdef FA_QA_STOCK_HOME_RESTORE_TRACE
        std::fprintf(stderr,"FA_STOCK_HOME_RESTORE %s %u\n",count?"restored":"unavailable",count.value_or(0));
#endif
      }
      return;
    }
    if(e.kind==Event::Kind::Start){
      if(!e.attempt||e.attempt<=last_begin_)return;
      last_begin_=e.attempt;
      if(!binding_||*binding_!=e.binding||active_generation_!=e.generation){
        ResetWorker();binding_=e.binding;active_generation_=e.generation;
        store_.emplace(e.binding);ledger_.emplace();
        std::optional<State> saved;
        lease_={e.binding.owner,e.binding.runtime,e.binding.local_epoch,e.attempt};
        if(!store_->Open(saved)||!ledger_->Enter(lease_,e.calendar,saved,e.wins_before,
            [&](const State& s){return AllowedGeneration(e.generation)&&store_->Commit(s);})) {
          Publish({});ResetWorker();return;
        }
      } else {
        if(pending_)ledger_->Cancel(lease_,pending_);
        pending_=0;
        if(!SameStock(e.binding)||!ledger_->Advance(lease_,e.calendar,
            [&](const State& s){return AllowedGeneration(e.generation)&&store_->Commit(s);})) {
          Publish({});ResetWorker();return;
        }
      }
      if(ledger_->Start(lease_,e.attempt))pending_=e.attempt;
      Publish(e.calendar);
      return;
    }
    if(!ledger_||!binding_||*binding_!=e.binding||active_generation_!=e.generation||
       !pending_||pending_!=e.attempt)return;
    pending_=0;
    if(!SameStock(e.binding)){
      Publish({});ResetWorker();return;
    }
    if(e.wins_after==e.wins_before){
      ledger_->Cancel(lease_,e.attempt);
      if(!ledger_->Advance(lease_,e.calendar,
           [&](const State& s){return AllowedGeneration(e.generation)&&store_->Commit(s);})) {
        Publish({});ResetWorker();return;
      }
    } else {
      const Ledger::Finish f{lease_,e.attempt,e.completed_before,e.completed_after,
                             e.wins_before,e.wins_after,e.calendar};
      if(!ledger_->Accept(f,[&](const State& s){return AllowedGeneration(e.generation)&&store_->Commit(s);})) {
        Publish({});ResetWorker();return;
      }
    }
    // Existing native Finish and durable ledger accepted above. Record
    // exact after-counters, not a guessed ordinal or historical backfill.
    if(AllowedGeneration(e.generation)){
      StockStatisticsRows rows{e.binding.lineage.rows,e.binding.lineage.count};
      rows.records[e.binding.index].races=e.completed_after;
      rows.records[e.binding.index].wins=e.wins_after;
      (void)LastNativeFinish{e.binding}.Commit(rows,e.binding.index);
    }
    Publish(e.calendar);
  }
  void Tick(){
    if(!binding_||!ledger_){
      if(!restored_)return;
      if(!LiveGeneration(restored_generation_)||!SameStock(*restored_)){
        const std::lock_guard lock(m_);
        if(generation_==restored_generation_)snapshot_.reset();
        restored_.reset();restored_generation_=0;
      }
      return;
    }
    if(!LiveGeneration(active_generation_)){ResetWorker();return;}
    const auto c=CalendarNow();
    if(!c||!SameStock(*binding_)||!ledger_->Advance(lease_,*c,
         [&](const State& s){return LiveGeneration(active_generation_)&&store_->Commit(s);})) {
      Publish({});ResetWorker();return;
    }
    Publish(c);
  }
  void Run(std::stop_token stop) {
    try {
      for(;;){
        std::optional<Event> e;
        {
          std::unique_lock lock(m_);
          cv_.wait_for(lock,std::chrono::milliseconds(1000),[&]{return stop.stop_requested()||!queue_.empty();});
          if(stop.stop_requested()&&queue_.empty())break;
          if(!queue_.empty()){e=std::move(queue_.front());queue_.pop_front();}
        }
        try {if(e)Process(*e);else Tick();}
        catch(...){Publish({});ResetWorker();}
      }
    }catch(...){const std::lock_guard lock(m_);QueueFaultLocked();retired_=true;}
  }
  bool AppendLocked(Event e){
    if(retired_||queue_.size()>=32){QueueFaultLocked();return false;}
    try{queue_.push_back(std::move(e));cv_.notify_one();return true;}
    catch(...){QueueFaultLocked();return false;}
  }
 public:
  Worker():worker_([this](std::stop_token s){Run(s);}){}
  ~Worker(){worker_.request_stop();cv_.notify_all();if(worker_.joinable())worker_.join();}
  // App's proven title lifecycle / original primary owner changes only.
  void Withdraw()noexcept {
    try{
      const std::lock_guard lock(m_);InvalidateLocked();
      Event e{};e.kind=Event::Kind::Withdraw;e.generation=generation_;(void)AppendLocked(std::move(e));
    }catch(...){}
  }
  bool Restore(const Binding& b,U32 completed,U32 wins,std::optional<Calendar> c) noexcept try {
    const std::lock_guard lock(m_);
    if(retired_||!b.Valid()||wins>completed||!c||!Valid(*c))return false;
    if(submitted_attempt_)return false;
    if(submitted_&&*submitted_==b&&snapshot_&&!submitted_consensus_)return true;
    if(!submitted_||*submitted_!=b||submitted_consensus_){
      InvalidateLocked();if(retired_)return false;
      submitted_=b;
    }
    return AppendLocked({Event::Kind::Restore,generation_,0,b,*c,completed,0,wins,0});
  }catch(...){return false;}
  // Restores only an invariant count across verified native stock slots.
  // It creates no selection/attempt, never writes and cannot award a win.
  bool RestoreConsensus(const Binding& anchor,U32 row0_completed,U32 row0_wins,
                        std::optional<Calendar> c) noexcept try {
    const std::lock_guard lock(m_);
    if(retired_||!anchor.Valid()||anchor.index!=0||row0_wins>row0_completed||!c||!Valid(*c))return false;
    if(submitted_attempt_)return false;
    // Never displace the current exact activated race ledger with consensus.
    if(submitted_&&!submitted_consensus_)return false;
    if(submitted_&&*submitted_==anchor&&snapshot_)return true;
    InvalidateLocked();if(retired_)return false;
    submitted_=anchor;submitted_consensus_=true;
    return AppendLocked({Event::Kind::RestoreConsensus,generation_,0,anchor,*c,row0_completed,0,row0_wins,0});
  }catch(...){return false;}
  bool Start(const Binding& b,U64 attempt,U32 completed,U32 wins,
             std::optional<Calendar> c) noexcept try {
    const std::lock_guard lock(m_);
    if(retired_)return false;
    if(!b.Valid()||wins>completed||!attempt||attempt<=last_submission_attempt_||!c||!Valid(*c)){
      QueueFaultLocked();return false;
    }
    last_submission_attempt_=attempt;
    if(!submitted_||*submitted_!=b||submitted_consensus_){
      InvalidateLocked();
      if(retired_)return false;
      submitted_=b;
    }
    submitted_attempt_=attempt;
    return AppendLocked({Event::Kind::Start,generation_,attempt,b,*c,completed,0,wins,0});
  }catch(...){Withdraw();return false;}
  bool Finish(const Binding& b,U64 attempt,U32 completed_before,U32 completed_after,
              U32 wins_before,U32 wins_after,std::optional<Calendar> c) noexcept try {
    const std::lock_guard lock(m_);
    if(retired_||!submitted_||*submitted_!=b||!attempt||attempt!=submitted_attempt_)return false;
    submitted_attempt_=0;
    if(!c||!Valid(*c)||completed_before==UINT32_MAX||completed_after!=completed_before+1||
       wins_before>completed_before||wins_after<wins_before||wins_after-wins_before>1||wins_after>completed_after){
      QueueFaultLocked();return false;
    }
    return AppendLocked({Event::Kind::Finish,generation_,attempt,b,*c,
                         completed_before,completed_after,wins_before,wins_after});
  }catch(...){Withdraw();return false;}
  std::optional<unsigned> Visible(Calendar now) {
    const std::lock_guard lock(m_);
    if(retired_||!submitted_||!snapshot_||snapshot_->generation!=generation_||!Valid(now)||
       now.hemisphere!=snapshot_->calendar.hemisphere||
       Days(now.date)<Days(snapshot_->calendar.date))return {};
    const auto current=recomp::season::On(now.date,now.hemisphere);
    const auto stored=recomp::season::On(snapshot_->calendar.date,snapshot_->calendar.hemisphere);
    if(!current||!stored||current->start!=stored->start)return {};
    return snapshot_->count;
  }
};
inline Worker& Get(){static Worker worker;return worker;}
inline void NativeOwnerChanged() noexcept {try{Get().Withdraw();}catch(...) {}}
} // namespace seasonal_stock
inline std::optional<unsigned> ReadVerifiedSeasonalProgress(recomp::season::Date date,
    recomp::season::Hemisphere hemisphere,const recomp::season::Period& displayed) noexcept try {
  const auto current=recomp::season::On(date,hemisphere);
  if(!current||current->start!=displayed.start||current->season!=displayed.season)return {};
  return seasonal_stock::Get().Visible({date,hemisphere});
}catch(...){return {};}
} // namespace full_auto::progression_qa