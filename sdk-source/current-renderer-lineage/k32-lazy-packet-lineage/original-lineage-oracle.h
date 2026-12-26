#pragma once
// Private process-local observation only; never changes packets or bindings.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>
#include "full_auto_pretyped_bind_wire.h"
namespace fa_original_pretyped_draw {
using U=std::uint64_t;using W=std::uint32_t;
struct Node {U invocation,parent_packet;W base,capacity,read,write,kind;};
struct Snapshot {U occurrence;W depth,offset,physical,header,viz,initiator,thread;
 std::array<Node,8> chain;};
static_assert(std::is_trivially_copyable_v<Snapshot>);
inline full_auto_pretyped_bind::ActiveFn ActiveExport() noexcept {
 static const auto f=reinterpret_cast<full_auto_pretyped_bind::ActiveFn>(GetProcAddress(GetModuleHandleW(nullptr),"FullAutoPretypedPublicationActiveV1")); return f;
}
inline bool Enabled() noexcept {return ActiveExport()!=nullptr;}
inline bool Active() noexcept {const auto f=ActiveExport(); return f&&f();}
// Base command processor is statically linked into the D3D12 driver, so
// these inline TLS objects are shared directly by its two translation units.
inline thread_local Snapshot published{};
inline thread_local U next{};
inline U Next() noexcept {return next==UINT64_MAX?0:++next;}
inline thread_local std::array<Node,8> buffers{};
inline thread_local W depth{},overflow{};
inline thread_local U active_packet{};
inline thread_local Snapshot current{};
struct BufferScope {
 bool enabled{},pushed{};
 BufferScope(W kind,W base,W count,W read,W write) noexcept {
  if(!Enabled())return;enabled=true;
  if(overflow||depth>=buffers.size()){++overflow;return;}
  buffers[depth++]={Next(),active_packet,base&0x1FFFFFFFu,count,read,write,kind};pushed=true;
 }
 ~BufferScope(){if(pushed)--depth;else if(enabled)--overflow;}
};
struct PacketScope {
 bool enabled{};Snapshot saved{};U old{};
 PacketScope(W offset,W header) noexcept {
  if(!Enabled())return;enabled=true;saved=current;old=active_packet;
  current={};active_packet=Next();
  if(!overflow&&depth&&active_packet){
   current.occurrence=active_packet;current.depth=depth;current.offset=offset;
   current.physical=buffers[depth-1].base+offset;current.header=header;
   current.chain=buffers;current.thread=GetCurrentThreadId();
  }
 }
 ~PacketScope(){if(enabled){current=saved;active_packet=old;}}
};
// Publish only during the actual synchronous IssueDraw call; both translation
// units link into the same DLL. Nested callbacks cannot inherit an outer draw.
struct DrawScope {
 bool held{};Snapshot previous{};
 explicit DrawScope(W h,W viz,W init) noexcept {
  if(!Enabled())return;
  previous=published;published={};held=true;
  if(!current.occurrence||current.header!=h)return;
  auto v=current;v.viz=viz;v.initiator=init;published=v;
 }
 ~DrawScope(){if(held)published=previous;}
};
inline Snapshot Read() noexcept {
 const auto s=published;
 if(!s.occurrence||s.thread!=GetCurrentThreadId()||!s.depth||s.depth>s.chain.size())return {};
 return s;
}
}
