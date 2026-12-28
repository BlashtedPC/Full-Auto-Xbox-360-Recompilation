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
namespace full_auto_pretyped_draw {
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
// Keep only compact packet identity on the fast path. The full chain is
// reconstructed only when the Home glyph provider actually asks for it.
struct PacketIdentity {U occurrence{};W depth{},offset{},physical{},header{};U innermost{};};
struct DrawScope;
inline thread_local const DrawScope* published{};
inline thread_local U next{};
inline U Next() noexcept {return next==UINT64_MAX?0:++next;}
inline thread_local std::array<Node,8> buffers{};
inline thread_local W depth{},overflow{};
inline thread_local U active_packet{};
inline thread_local PacketIdentity current{};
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
 bool enabled{};PacketIdentity saved{};U old{};
 PacketScope(W offset,W header) noexcept {
  if(!Enabled())return;enabled=true;saved=current;old=active_packet;
  current={};active_packet=Next();
  if(!overflow&&depth&&active_packet){
   current={active_packet,depth,offset,buffers[depth-1].base+offset,header,buffers[depth-1].invocation};
  }
 }
 ~PacketScope(){if(enabled){current=saved;active_packet=old;}}
};
// Publish only during the actual synchronous IssueDraw call; both translation
// units link into the same DLL. Nested callbacks cannot inherit an outer draw.
struct DrawScope {
 bool held{};const DrawScope* previous{};PacketIdentity packet{};W viz{},initiator{};
 explicit DrawScope(W h,W v,W init) noexcept {
  if(!Enabled())return;
  previous=published;published=this;held=true;
  if(!current.occurrence||current.header!=h)return;
  packet=current;viz=v;initiator=init;
 }
 ~DrawScope(){if(held)published=previous;}
};
inline Snapshot Read() noexcept {
 const auto* d=published;if(!d||!d->packet.occurrence)return {};
 const auto& p=d->packet;
 // A full snapshot is valid only for this exact live packet and its unchanged
 // ancestor stack. Nested callbacks cannot borrow a prior packet's identity.
 if(overflow||!p.depth||p.depth!=depth||p.depth>buffers.size()||current.occurrence!=p.occurrence||
    current.innermost!=p.innermost||buffers[p.depth-1].invocation!=p.innermost)return {};
 Snapshot s{};s.occurrence=p.occurrence;s.depth=p.depth;s.offset=p.offset;s.physical=p.physical;
 s.header=p.header;s.viz=d->viz;s.initiator=d->initiator;
 static thread_local const W thread_id=GetCurrentThreadId();s.thread=thread_id;s.chain=buffers;return s;
}

}
