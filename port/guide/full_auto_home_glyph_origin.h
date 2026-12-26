#pragma once
#include "full_auto_home_glyph_wire.h"
#include <atomic>
#include <bit>
#include <limits>
#include <string_view>

namespace full_auto {
std::uint8_t* GuestAddress(std::uint32_t,std::uint32_t);
std::uint32_t GuestTitleId();
std::uint64_t GuestHomeGlyphTitleEpoch() noexcept;
}
namespace full_auto::home_glyph {
inline constexpr std::uint32_t kTitle=0x534507D5u,kLength=46928u,kArchive=22801932u,kIndex=51980u;
inline constexpr std::array<std::uint32_t,2> kOffsets{3278279u,3661495u};
inline std::uint32_t be32(const std::uint8_t* p) noexcept {
  return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
}
inline const std::uint8_t* Read(std::uint32_t p,std::uint32_t n) {
  return p&&n&&p<=UINT32_MAX-(n-1)?GuestAddress(p,n):nullptr;
}
// SDK lifecycle is serialized by TitleApp; publish after title Load and before
// the original Launch creates guest threads, and withdraw on every stopped path.
inline std::atomic_uint64_t live_session{},live_guide_epoch{},launch_serial{};
inline void Activate(std::uint32_t title,std::uint64_t guide_epoch) noexcept {
  live_session.store(0,std::memory_order_release);
  live_guide_epoch.store(0,std::memory_order_release);
  if(title!=kTitle||!guide_epoch)return;
  const auto previous=launch_serial.load(std::memory_order_relaxed);
  if(previous==UINT64_MAX)return;
  launch_serial.store(previous+1,std::memory_order_relaxed);
  live_guide_epoch.store(guide_epoch,std::memory_order_release);
  live_session.store(previous+1,std::memory_order_release);
}
inline void Withdraw() noexcept {
  live_session.store(0,std::memory_order_release);
  live_guide_epoch.store(0,std::memory_order_release);
}
inline std::uint64_t Session() noexcept {
  const auto current=live_session.load(std::memory_order_acquire);
  const auto guide=live_guide_epoch.load(std::memory_order_acquire);
  return current&&guide&&guide==GuestHomeGlyphTitleEpoch()&&
         current==live_session.load(std::memory_order_acquire)?current:0;
}
inline std::uint64_t Epoch() noexcept {
  const auto current=Session();
  return current&&GuestTitleId()==kTitle?current:0;
}
struct MemoryReader {std::uint32_t receiver{},base{};};
struct Archive {std::uint32_t owner{}; MemoryReader memory{}; std::uint64_t generation{};};
struct RangeProof { std::uint32_t stream{},role{}; std::uint64_t origin{},generation{}; };
struct MapProof { RangeProof range{}; std::uint32_t source{}; };
struct UploadToken {MapProof map{}; std::uint64_t title{}; unsigned copies{},routes{}; bool failed{};};
struct State {
  std::uint64_t title{},publication{};
  std::array<MemoryReader,8> readers{};
  Archive archive{};
  std::array<RangeProof,2> range{};
  std::array<MapProof,2> mapped{};
  std::array<std::uint32_t,2> handles{};
  std::array<std::uint64_t,2> committed_stream{};
  std::array<RoleUpload,2> roles{};
};
inline State state{};
inline std::atomic_flag writing=ATOMIC_FLAG_INIT;
inline std::atomic_uint64_t failed_closed_epoch{};
inline std::uint64_t serial{};
// A render-thread query must not own the guest writer's try-lock: a
// concurrent EndUpload/Destroy would otherwise lose a lifetime transition.
// Publish only complete immutable snapshots using atomic words.  The unique
// generation is zero during a write, never reused within this process.
using SnapshotWords=std::array<std::uint64_t,sizeof(Snapshot)/sizeof(std::uint64_t)>;
static_assert(sizeof(SnapshotWords)==sizeof(Snapshot));
inline std::array<std::atomic_uint64_t,SnapshotWords{}.size()> published_words{};
inline std::atomic_uint64_t published_version{};
inline void InvalidatePublicationLocked() noexcept {
  published_version.store(0,std::memory_order_seq_cst);
}
inline void PublishLocked() noexcept {
  if(!state.publication)return;
  const Snapshot value{sizeof(Snapshot),kSnapshotAbi,
      live_guide_epoch.load(std::memory_order_acquire),state.title,state.publication,state.roles};
  const auto words=std::bit_cast<SnapshotWords>(value);
  for(unsigned i=0;i<words.size();++i)published_words[i].store(words[i],std::memory_order_seq_cst);
  published_version.store(state.publication,std::memory_order_seq_cst);
}
inline bool ReadPublished(Snapshot& out) noexcept {
  for(unsigned tries=0;tries<3;++tries){
    const auto version=published_version.load(std::memory_order_seq_cst);
    if(!version)continue;
    SnapshotWords words{};
    for(unsigned i=0;i<words.size();++i)words[i]=published_words[i].load(std::memory_order_seq_cst);
    if(published_version.load(std::memory_order_seq_cst)!=version)continue;
    const auto value=std::bit_cast<Snapshot>(words);
    if(value.publication!=version||value.size!=sizeof(Snapshot)||value.abi!=kSnapshotAbi)continue;
    out=value;return true;
  }
  return false;
}
struct Lock {
  bool held=!writing.test_and_set(std::memory_order_acquire);
  ~Lock(){if(held)writing.clear(std::memory_order_release);}
};
inline bool Check(Lock& lock,std::uint64_t e) noexcept {
  if(!lock.held||!e||e!=Session()||
     e==failed_closed_epoch.load(std::memory_order_acquire)||serial==UINT64_MAX)return false;
  if(state.title!=e){state={};state.title=e;}
  return true;
}
inline std::uint64_t Next() noexcept {
  if(serial==UINT64_MAX){failed_closed_epoch.store(state.title,std::memory_order_release);return 0;}
  return ++serial;
}
inline unsigned RoleAt(std::uint32_t sp) noexcept try {
  const auto* ptr=sp<=UINT32_MAX-80?Read(sp+80,4):nullptr;
  if(!ptr)return 0;
  const auto name=be32(ptr);
  if(!name||name>UINT32_MAX-64)return 0;
  for(unsigned i=0;i<2;++i){
    const std::string_view exact=i?"media\\button_rb.dds":"media\\button_a.dds";
    bool same=true;
    for(unsigned j=0;j<=exact.size();++j){
      const auto* pair=Read(name+j*2,2);
      if(!pair||pair[0]){same=false;break;}
      auto ch=pair[1];
      if(ch>='A'&&ch<='Z')ch+=32;
      if(ch=='/')ch=92;
      if(ch!=(j<exact.size()?static_cast<unsigned char>(exact[j]):0)){
        same=false;break;
      }
    }
    if(same)return i+1;
  }
  return 0;
}catch(...){return 0;}

inline void ExistingMemory(std::uint32_t receiver,std::uint32_t sp) noexcept try {
  const auto epoch=Epoch();
  if(!epoch||sp>UINT32_MAX-88)return;
  const auto* supplied=Read(sp+80,8);
  const auto* reader=Read(receiver,24);
  if(!supplied||!reader||be32(reader)!=0x82005934u)return;
  const auto ptr=be32(supplied),len=be32(supplied+4);
  if(len!=kArchive||!ptr||ptr>UINT32_MAX-len||be32(reader+4)!=ptr||
     be32(reader+8)!=len||be32(reader+12)!=0||be32(reader+16)!=1)return;
  Lock lock;if(!Check(lock,epoch))return;
  for(auto& row:state.readers)if(!row.receiver||row.receiver==receiver){
    row={receiver,ptr};return;
  }
}catch(...){}

inline void Header(std::uint32_t sp,std::uint32_t callback,std::uint32_t receiver,
                   std::uint32_t archive) noexcept try {
  const auto epoch=Epoch();
  if(!epoch||!archive||callback!=0x823A62F8u||sp>UINT32_MAX-134)return;
  const auto* data=Read(sp+112,22);
  const auto* reader=Read(receiver,24);
  if(!data||!reader||be32(data)!=0x5855495Au||be32(data+4)!=1||
     be32(data+8)!=kArchive||be32(data+12)!=0||be32(data+16)!=kIndex||
     ((unsigned(data[20])<<8)|data[21])!=760||be32(reader)!=0x82005934u||
     be32(reader+8)!=kArchive||be32(reader+12)!=22)return;
  Lock lock;if(!Check(lock,epoch))return;
  for(auto& row:state.readers)if(row.receiver==receiver&&row.base&&row.base==be32(reader+4)){
    const auto generation=Next();
    if(!generation)return;
    InvalidatePublicationLocked();
    state.archive={archive,row,generation};
    state.range={};state.mapped={};state.handles={};state.roles={};state.committed_stream={};
    state.publication=generation;PublishLocked();row={};return;
  }
}catch(...){}

inline void Range(unsigned role,std::uint32_t archive,std::uint32_t stream,
                  std::uint32_t index_entry) noexcept try {
  const auto epoch=Epoch();
  if(!epoch||role<1||role>2)return;
  const auto* a=Read(archive,24);
  const auto* s=Read(stream,28);
  const auto* e=Read(index_entry,8);
  const auto off=kOffsets[role-1];
  if(!a||!s||!e||be32(a+20)!=kIndex+22||be32(e)!=off-(kIndex+22)||be32(e+4)!=kLength||
     be32(s)!=0x82005898u||be32(s+4)!=off||be32(s+8)!=kLength||
     be32(s+12)!=kLength||be32(s+16)||be32(s+24)!=archive)return;
  Lock lock;
  if(!Check(lock,epoch)||!state.archive.generation||archive!=state.archive.owner||
     be32(a+4)!=state.archive.memory.receiver)return;
  const auto gen=Next();if(!gen)return;
  state.range[role-1]={stream,role,state.archive.generation,gen};
  state.mapped[role-1]={};
}catch(...){}

struct MapToken {RangeProof range{}; std::uint64_t title{};};
inline MapToken BeginMap(std::uint32_t stream,std::uint32_t reader,std::uint32_t callback,
                         std::uint32_t caller) noexcept try {
  const auto epoch=Epoch();
  if(!epoch||caller!=0x823A6E14u||callback!=0x82191008u)return {};
  const auto* s=Read(stream,28);
  const auto* r=Read(reader,24);
  if(!s||!r||be32(s)!=0x82005898u||be32(s+8)!=kLength||be32(s+16)||
     be32(r)!=0x82005934u||be32(r+8)!=kArchive)return {};
  Lock lock;
  if(!Check(lock,epoch)||!state.archive.generation||be32(s+24)!=state.archive.owner||
     reader!=state.archive.memory.receiver||be32(r+4)!=state.archive.memory.base)return {};
  for(const auto& row:state.range)if(row.generation&&row.stream==stream&&
       row.origin==state.archive.generation&&be32(s+4)==kOffsets[row.role-1])return {row,epoch};
  return {};
}catch(...){return {};}

inline void EndMap(const MapToken& t,std::uint32_t original_output) noexcept try {
  if(!t.range.generation)return;
  const auto* result=Read(original_output,4);
  if(!result)return;
  const auto ptr=be32(result);
  Lock lock;
  if(!Check(lock,t.title)||t.range.origin!=state.archive.generation||
     t.range.generation!=state.range[t.range.role-1].generation||
     ptr!=state.archive.memory.base+kOffsets[t.range.role-1])return;
  state.mapped[t.range.role-1]={t.range,ptr};
}catch(...){}

inline UploadToken BeginUpload(std::uint32_t caller,std::uint32_t data,std::uint32_t len) noexcept try {
  const auto epoch=Epoch();
  if(!epoch||caller!=0x824B5B5Cu||len!=kLength||!data)return {};
  Lock lock;if(!Check(lock,epoch))return {};
  for(auto& row:state.mapped)if(row.range.generation&&row.source==data&&
       row.range.origin==state.archive.generation){
    UploadToken token{row,epoch};row={};return token;
  }
  return {};
}catch(...){return {};}
inline void Copied(UploadToken& t,unsigned route,std::int32_t result) noexcept {
  if(!t.map.range.generation||route>3)return;
  if(result<0)t.failed=true;
  else if(t.copies<32){++t.copies;t.routes|=1u<<route;}
}
inline void EndUpload(const UploadToken& t,std::uint32_t handle,std::uint32_t sp) noexcept try {
  if(!t.map.range.generation||t.failed||!t.copies||!handle||sp>UINT32_MAX-1584)return;
  const auto* tex=Read(handle,40);
  const auto* dims=Read(sp+1564,20);
  if(!tex||!dims||be32(dims)!=234u||be32(dims+8)!=50u)return;
  const auto page=be32(tex+20)&0xFFFFF000u,mip=be32(tex+36)&0xFFFFF000u;
  if(!page||!mip)return;
  Lock lock;
  const auto i=t.map.range.role-1;
  if(!Check(lock,t.title)||t.map.range.origin!=state.archive.generation||
     t.map.range.generation!=state.range[i].generation||
     state.committed_stream[i]==t.map.range.generation)return;
  const auto generation=Next();if(!generation)return;
  InvalidatePublicationLocked();
  state.committed_stream[i]=t.map.range.generation;
  for(unsigned i=0;i<2;++i)if(state.handles[i]==handle){
    state.handles[i]=0;state.roles[i]={};
  }
  auto& row=state.roles[i];
  row={t.map.range.origin,t.map.range.generation,generation,(page>>12)&0x1FFFFu,
       (mip>>12)&0x1FFFFu,t.map.range.role,0,{}};
  for(unsigned w=0;w<6;++w)row.stock_fetch[w]=be32(tex+16+4*w);
  state.handles[i]=handle;
  state.publication=generation;PublishLocked();
}catch(...){}
inline void Destroy(std::uint32_t handle) noexcept {
  const auto epoch=Epoch();
  if(!epoch||!handle)return;
  Lock lock;
  if(!lock.held){
    // A missed lifetime transition must not let an earlier proof outlive
    // the object. Disable early publication for this title session.
    auto newest=failed_closed_epoch.load(std::memory_order_relaxed);
    while(newest<epoch&&!failed_closed_epoch.compare_exchange_weak(
        newest,epoch,std::memory_order_release,std::memory_order_relaxed)){}
    return;
  }
  if(!Check(lock,epoch))return;
  for(unsigned i=0;i<2;++i)if(state.handles[i]==handle){
    InvalidatePublicationLocked();state.handles[i]=0;state.roles[i]={};state.publication=Next();PublishLocked();
  }
}
inline std::uint32_t ReadSnapshot(std::uint32_t abi,std::uint64_t expected_epoch,
                                 Snapshot* out,std::uint32_t capacity) noexcept try {
  if(abi!=kSnapshotAbi||!out||capacity!=sizeof(Snapshot))return 0;
  // Exact SDK launch and Guide epochs are valid before typed Home is
  // published. Zero requests only a metadata snapshot to seed staging;
  // it never provides input-family, scene or draw authorization.
  const auto session=Session();
  const auto epoch=live_guide_epoch.load(std::memory_order_acquire);
  if(!session||!epoch||(expected_epoch&&expected_epoch!=epoch))return 0;
  const auto still_live=[&]() noexcept {
    return session==Session()&&epoch==GuestHomeGlyphTitleEpoch()&&
           epoch==live_guide_epoch.load(std::memory_order_acquire)&&
           session!=failed_closed_epoch.load(std::memory_order_acquire);
  };
  // Reader does not acquire the guest writer lock or initialize state.
  Snapshot value{};
  if(!still_live()||!ReadPublished(value)||value.title_session!=session||value.title_epoch!=epoch)return 0;
  if(!still_live()||published_version.load(std::memory_order_seq_cst)!=value.publication)return 0;
  *out=value;
  if(!still_live()||published_version.load(std::memory_order_seq_cst)!=value.publication){*out={};return 0;}
  return sizeof(Snapshot);
}catch(...){return 0;}
}

