#pragma once
#include "full_auto_pretyped_draw.h"
#include "full_auto_home_glyph_wire.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string_view>
namespace full_auto_home_staging {
using u8=std::uint8_t;using u32=std::uint32_t;using u64=std::uint64_t;
inline constexpr u32 kBaseBytes=51112,kMipBytes=23528;
inline bool Enabled() {return full_auto_pretyped_draw::Enabled();}
inline thread_local std::array<u64,32> fetch_epoch{};
constexpr u32 PhysicalAlias(u32 word) {
 const auto v=word&0xFFFFF000u;
 if(v>=0xA0000000u&&v<0xC0000000u)return v-0xA0000000u;
 if(v>=0xC0000000u&&v<0xE0000000u)return v-0xC0000000u;
 if(v>=0xE0000000u&&v<0xFFD00000u)return v-0xE0000000u+4096u;
 return UINT32_MAX;
}
constexpr bool Covers(u32 lo,u32 size,u32 begin,u32 count) {
 return begin!=UINT32_MAX&&count&&size&&lo<=begin&&u64(lo)+size>=u64(begin)+count;
}
constexpr bool Overlaps(u32 lo,u32 size,u32 begin,u32 count) {
 return begin!=UINT32_MAX&&count&&size&&u64(lo)<u64(begin)+count&&u64(begin)<u64(lo)+size;
}
static_assert(PhysicalAlias(0xE0100345)==0x00101000&&PhysicalAlias(0xA0000FFF)==0&&
 PhysicalAlias(0x88000000)==UINT32_MAX&&Covers(0x1000,0x4000,0x2000,0x3000)&&
 !Covers(0x1000,0x3FFF,0x2000,0x3000)&&!Overlaps(0x1000,0x1000,0x2000,0x1000));
inline std::array<std::atomic<u64>,2> gpu_changes{};
struct Slot {u64 origin{},stream{},upload{};u32 role{};std::array<u32,6> fetch{};};
struct Published {bool ready{};u64 title{},session{};std::array<Slot,2> slots{};};
inline Published Publication(u64 expected=0) {
 using namespace full_auto::home_glyph;
 static auto fn=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(nullptr),"FullAutoHomeGlyphOriginQueryV1"));
 Snapshot s{};
 if(!fn||fn(kSnapshotAbi,expected,&s,sizeof(s))!=sizeof(s)||s.size!=sizeof(s)||s.abi!=kSnapshotAbi||!s.title_epoch||!s.title_session||!s.publication)return {};
 Published result{true,s.title_epoch,s.title_session,{}};
 for(unsigned j=0;j<2;++j){const auto& u=s.roles[j];if(u.role!=j+1||!u.origin_generation||!u.stream_generation||!u.upload_generation)continue;
 result.slots[j]={u.origin_generation,u.stream_generation,u.upload_generation,u.role,u.stock_fetch};}
 return result;
}
inline std::atomic<u64> unknown{};
struct Stage {
 u32 role{},physical_base{},physical_mip{};u64 origin{},stream{},slot_upload{},title{},session{};
 u64 base_seq{},mip_seq{},base_submit{},mip_submit{},base_gpu_epoch{},mip_gpu_epoch{},base_unknown{},mip_unknown{};
 std::array<u8,kBaseBytes> base{};
};
inline thread_local std::array<Stage,2> stages{};
inline thread_local u64 seq{};
inline void ObserveGpuWrite(u32 start,u32 bytes) {
 if(!Enabled())return;
 const auto state=Publication();
 if(!state.ready){unknown.fetch_add(1,std::memory_order_relaxed);return;}
 for(const auto& u:state.slots)if(u.upload&&u.role>=1&&u.role<=2&&
   (Overlaps(start,bytes,PhysicalAlias(u.fetch[1]),kBaseBytes)||
    Overlaps(start,bytes,PhysicalAlias(u.fetch[5]),kMipBytes)))
  gpu_changes[u.role-1].fetch_add(1,std::memory_order_release);
}
inline void ForgetGpuContent(){if(Enabled())unknown.fetch_add(1,std::memory_order_release);}
inline void Capture(const u8* upload,u32 start,u32 bytes,u64 submission) {
 if(!Enabled()||!upload||!bytes||!submission)return;
 
 const auto state=Publication();
 if(!state.ready){unknown.fetch_add(1,std::memory_order_relaxed);return;}
 for(const auto& u:state.slots){
  if(!u.upload||u.role<1||u.role>2)continue;
  
  const auto b=PhysicalAlias(u.fetch[1]),m=PhysicalAlias(u.fetch[5]);
  if(b==UINT32_MAX||m==UINT32_MAX||Overlaps(b,kBaseBytes,m,kMipBytes)){continue;}
  if(!Overlaps(start,bytes,b,kBaseBytes)&&!Overlaps(start,bytes,m,kMipBytes)){continue;}
  auto& t=stages[u.role-1];
  if(t.slot_upload!=u.upload||t.origin!=u.origin||t.stream!=u.stream||t.title!=state.title||t.session!=state.session){
    t={};t.role=u.role;t.origin=u.origin;t.stream=u.stream;t.slot_upload=u.upload;
    t.physical_base=b;t.physical_mip=m;t.title=state.title;t.session=state.session;
  }
  const auto e=gpu_changes[u.role-1].load(std::memory_order_acquire),g=unknown.load(std::memory_order_acquire);
  if(Overlaps(start,bytes,b,kBaseBytes)){
    t.base_seq=0;
    if(Covers(start,bytes,b,kBaseBytes)){
      std::memcpy(t.base.data(),upload+(b-start),t.base.size());
      t.base_seq=++seq;t.base_submit=submission;t.base_gpu_epoch=e;t.base_unknown=g;
    }
  }
  if(Overlaps(start,bytes,m,kMipBytes)){
    t.mip_seq=0;
    if(Covers(start,bytes,m,kMipBytes)){
      t.mip_seq=++seq;t.mip_submit=submission;t.mip_gpu_epoch=e;t.mip_unknown=g;
    }
  }
 }
}
inline bool Current(const Stage& t) {
 if(!t.role||!t.base_seq||!t.mip_seq)return false;
 const auto e=gpu_changes[t.role-1].load(std::memory_order_acquire),g=unknown.load(std::memory_order_acquire);
 return t.base_gpu_epoch==e&&t.mip_gpu_epoch==e&&t.base_unknown==g&&t.mip_unknown==g;
}
}
